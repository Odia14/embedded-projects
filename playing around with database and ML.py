#!/usr/bin/env python3
"""
Lab 5 – Temperature DB + ML Anomaly Detection
- Task #1 (every N seconds): acquire temperature via TCP from CC3220SF server and store in SQLite
- Task #2 (every M seconds): query recent data, plot, and run anomaly detection (z-score | IsolationForest)

Author: you
"""

import argparse
import os
import socket
import sqlite3
import threading
import time
from datetime import datetime, timedelta

import pandas as pd
import matplotlib.pyplot as plt

# Optional ML (IsolationForest). If unavailable, we’ll fall back to z-score.
try:
    from sklearn.ensemble import IsolationForest
    SKLEARN_OK = True
except Exception:
    SKLEARN_OK = False


# --------------------------
# Database helpers
# --------------------------
def init_db(db_path: str):
    os.makedirs(os.path.dirname(db_path), exist_ok=True)
    conn = sqlite3.connect(db_path, check_same_thread=False)
    with conn:
        conn.execute(
            """
            CREATE TABLE IF NOT EXISTS temperature_log (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                ts_utc TEXT NOT NULL,
                value REAL NOT NULL
            );
            """
        )
        conn.execute("CREATE INDEX IF NOT EXISTS idx_ts ON temperature_log(ts_utc);")
    return conn


def insert_reading(conn: sqlite3.Connection, value: float):
    ts = datetime.utcnow().isoformat(timespec="seconds")
    with conn:
        conn.execute("INSERT INTO temperature_log (ts_utc, value) VALUES (?, ?)", (ts, value))


def load_recent(conn: sqlite3.Connection, minutes: int) -> pd.DataFrame:
    cutoff = datetime.utcnow() - timedelta(minutes=minutes)
    q = """
        SELECT ts_utc, value
        FROM temperature_log
        WHERE ts_utc >= ?
        ORDER BY ts_utc ASC
    """
    df = pd.read_sql_query(q, conn, params=(cutoff.isoformat(timespec="seconds"),))
    if not df.empty:
        df["ts_utc"] = pd.to_datetime(df["ts_utc"], utc=True)
    return df


# --------------------------
# Sensor client (TCP)
# --------------------------
def read_temperature_from_server(server_ip: str, port: int, channel: str, timeout_s=3.0) -> float | None:
    """
    Talk to the LaunchPad TCP server:
      - Send the trigger text ("temperature")
      - Receive one or two lines; pick °C or °F based on `channel`
    Expected formats (examples):
      "C: 24.38" and "F: 75.88" (two separate recv()s or lines)
      or a single line containing "C: xx.xx, F: yy.yy"
    Return a float (chosen channel) or None on failure.
    """
    try:
        with socket.create_connection((server_ip, port), timeout=timeout_s) as s:
            s.sendall(b"temperature")
            s.settimeout(timeout_s)

            # Receive up to 2 chunks; many sketches send 2 println()s
            chunks = []
            for _ in range(2):
                try:
                    data = s.recv(1024)
                    if not data:
                        break
                    chunks.append(data.decode(errors="ignore"))
                    # tiny wait to allow second line
                    time.sleep(0.05)
                except socket.timeout:
                    break

            payload = "\n".join(chunks).strip()
            if not payload:
                return None

            # Parse flexible formats
            # Accept: "C: 23.5" or "Temp(C): 23.5" or "23.5 C" etc.
            val_c = None
            val_f = None

            lines = [ln.strip() for ln in payload.replace(",", "\n").splitlines() if ln.strip()]
            for ln in lines:
                low = ln.lower()
                # Find numbers
                nums = []
                cur = ""
                for ch in ln:
                    if ch in "0123456789.-":
                        cur += ch
                    else:
                        if cur:
                            nums.append(cur)
                            cur = ""
                if cur:
                    nums.append(cur)

                if "c" in low and nums:
                    try:
                        val_c = float(nums[0])
                    except:
                        pass
                if "f" in low and nums:
                    try:
                        val_f = float(nums[0])
                    except:
                        pass

                # Fallback: if line is just a number, assume °C
                if val_c is None and val_f is None and len(nums) == 1 and ("c" not in low and "f" not in low):
                    try:
                        val_c = float(nums[0])
                    except:
                        pass

            if channel == "c":
                # If we only have F, convert to C
                if val_c is None and val_f is not None:
                    val_c = (val_f - 32.0) * 5.0 / 9.0
                return val_c
            else:
                # channel == "f"
                if val_f is None and val_c is not None:
                    val_f = (val_c * 9.0 / 5.0) + 32.0
                return val_f

    except Exception:
        return None


# --------------------------
# Anomaly detection
# --------------------------
def zscore_flags(series: pd.Series, z_thresh: float = 3.0) -> pd.Series:
    """Return boolean Series True for anomalies."""
    if series.size < 5:
        return pd.Series([False] * series.size, index=series.index)
    mu = series.mean()
    sigma = series.std(ddof=0)
    if sigma == 0:
        return pd.Series([False] * series.size, index=series.index)
    z = (series - mu) / sigma
    return (z.abs() > z_thresh)


def isoforest_flags(series: pd.Series, contamination: float = 0.05, random_state: int = 42) -> pd.Series:
    """IsolationForest-based flags; falls back to all False if sklearn missing or data too short."""
    if not SKLEARN_OK or series.size < 10:
        return pd.Series([False] * series.size, index=series.index)
    model = IsolationForest(contamination=contamination, random_state=random_state)
    y = series.values.reshape(-1, 1)
    labels = model.fit_predict(y)  # -1 = outlier, 1 = normal
    return pd.Series(labels == -1, index=series.index)


# --------------------------
# Plotting
# --------------------------
def plot_series(df: pd.DataFrame, out_dir: str, method: str, flags: pd.Series | None):
    os.makedirs(out_dir, exist_ok=True)
    if df.empty:
        return None
    fig, ax = plt.subplots(figsize=(9, 4.5))
    ax.plot(df["ts_utc"], df["value"], marker="o", linewidth=1)
    ax.set_xlabel("Timestamp (UTC)")
    ax.set_ylabel("Temperature")
    ax.set_title(f"Temperature over time  |  Method: {method}")
    fig.autofmt_xdate()
    out_path = os.path.join(out_dir, f"temp_{int(time.time())}.png")
    fig.savefig(out_path, bbox_inches="tight", dpi=150)
    plt.close(fig)
    return out_path


# --------------------------
# Workers
# --------------------------
def acquisition_worker(conn: sqlite3.Connection, args: argparse.Namespace, stop_evt: threading.Event):
    print(f"[ACQ] Starting acquisition every {args.interval}s (server {args.server_ip}:{args.port}, channel={args.channel.upper()})")
    while not stop_evt.is_set():
        t0 = time.time()
        val = read_temperature_from_server(args.server_ip, args.port, args.channel, timeout_s=3.0)
        if val is not None:
            insert_reading(conn, float(val))
            print(f"[ACQ] {datetime.utcnow().isoformat(timespec='seconds')}  value={val:.3f}")
        else:
            print(f"[ACQ] {datetime.utcnow().isoformat(timespec='seconds')}  read FAILED")
        # sleep remainder
        dt = time.time() - t0
        time.sleep(max(0.0, args.interval - dt))


def viz_ml_worker(conn: sqlite3.Connection, args: argparse.Namespace, stop_evt: threading.Event):
    print(f"[ML ] Starting viz+ML every {args.viz_interval}s (window={args.window_min} min, method={args.method})")
    while not stop_evt.is_set():
        t0 = time.time()
        df = load_recent(conn, args.window_min)
        if not df.empty:
            df = df.reset_index(drop=True)
            # Choose detection method
            if args.method == "zscore" or not SKLEARN_OK:
                flags = zscore_flags(df["value"], z_thresh=args.zthresh)
            else:  # isoforest
                flags = isoforest_flags(df["value"], contamination=args.contamination)

            # Save plot
            out = plot_series(df, out_dir=args.plot_dir, method=args.method, flags=flags)

            # Print anomalies
            anoms = df[flags] if flags is not None else pd.DataFrame()
            if not anoms.empty:
                print(f"[ML ] Anomalies detected ({len(anoms)}):")
                for _, row in anoms.iterrows():
                    print(f"      {row['ts_utc'].isoformat()}  value={row['value']:.3f}")
            else:
                print("[ML ] No anomalies in the current window.")

            if out:
                print(f"[ML ] Plot saved: {out}")
        else:
            print("[ML ] Not enough data yet to analyze.")

        dt = time.time() - t0
        time.sleep(max(0.0, args.viz_interval - dt))


# --------------------------
# Main
# --------------------------
def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="Lab 5 – DB logging + ML anomaly detection for LaunchPad temperature readings")
    p.add_argument("--server-ip", default="192.168.1.2", help="LaunchPad TCP server IP")
    p.add_argument("--port", type=int, default=12000, help="LaunchPad TCP port")
    p.add_argument("--channel", choices=["c", "f"], default="c", help="Choose Celsius (c) or Fahrenheit (f) from the server output")
    p.add_argument("--db", default="./data/temp_log.sqlite", help="SQLite database path")
    p.add_argument("--plot-dir", default="./plots", help="Directory to save plots")
    p.add_argument("--interval", type=float, default=5.0, help="Acquisition period (seconds)")
    p.add_argument("--viz-interval", type=float, default=10.0, help="Visualization+ML period (seconds)")
    p.add_argument("--window-min", type=int, default=10, help="Rolling window size (minutes) for visualization/anomaly detection")
    p.add_argument("--method", choices=["zscore", "isoforest"], default="zscore", help="Anomaly detection method")
    p.add_argument("--zthresh", type=float, default=3.0, help="Z-score threshold (std devs)")
    p.add_argument("--contamination", type=float, default=0.05, help="IsolationForest expected outlier fraction")
    return p.parse_args()


def main():
    args = parse_args()
    conn = init_db(args.db)
    stop_evt = threading.Event()

    acq_t = threading.Thread(target=acquisition_worker, args=(conn, args, stop_evt), daemon=True)
    ml_t = threading.Thread(target=viz_ml_worker, args=(conn, args, stop_evt), daemon=True)

    acq_t.start()
    ml_t.start()

    print("[MAIN] Press Ctrl+C to stop.")
    try:
        while True:
            time.sleep(0.5)
    except KeyboardInterrupt:
        print("\n[MAIN] Stopping...")
        stop_evt.set()
        acq_t.join(timeout=3)
        ml_t.join(timeout=3)
        conn.close()
        print("[MAIN] Done.")


if __name__ == "__main__":
    main()
