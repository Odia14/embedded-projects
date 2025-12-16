import time
from collections import deque

import paho.mqtt.client as mqtt
import matplotlib.pyplot as plt
from matplotlib.animation import FuncAnimation

BROKER_IP = "192.168.1.5"     # your broker IP
TOPIC = "lab/#"               # will match lab/temp1 and lab/temp2

MAX_POINTS = 200
data = {}                     # e.g. {"temp1": deque([...]), "temp2": deque([...])}
timestamps = deque(maxlen=MAX_POINTS)


def on_connect(client, userdata, flags, rc):
    print("on_connect rc =", rc)
    client.subscribe(TOPIC)
    print("Subscribed to", TOPIC)


def on_message(client, userdata, msg):
    global timestamps, data

    payload = msg.payload.decode().strip()
    print(f"RAW MQTT msg: topic={msg.topic}, payload={payload}")

    # topic will be like "lab/temp1" or "lab/temp2"
    topic_parts = msg.topic.split("/")
    sensor_name = topic_parts[-1]  # "temp1" or "temp2"

    # ---- NEW: only keep the first value before a comma ----
    # e.g. "27.76, 356" -> "27.76"
    payload_main = payload.split(",")[0].strip()
    # -------------------------------------------------------

    try:
        temp = float(payload_main)
    except ValueError:
        print("  >> Non-numeric payload, ignoring")
        return

    if sensor_name not in data:
        data[sensor_name] = deque(maxlen=MAX_POINTS)
        print(f"  >> Detected new sensor: {sensor_name}")

    data[sensor_name].append(temp)
    timestamps.append(time.time())

    print(f"  >> Stored {sensor_name} = {temp} °C")


client = mqtt.Client(client_id="temperature-plotter")
client.on_connect = on_connect
client.on_message = on_message
client.connect(BROKER_IP, 1883, 60)

# ------------ Plot setup ------------
plt.style.use("default")
fig, ax = plt.subplots()
lines = {}   # sensor_name -> Line2D

ax.set_xlabel("Sample index")
ax.set_ylabel("Temperature (°C)")
ax.set_title("Live Temperature Readings")


def update(frame):
    global lines

    if not data:
        # no data yet
        return []

    for sensor, values in data.items():
        # create a new line for each sensor dynamically
        if sensor not in lines:
            line, = ax.plot([], [], label=sensor)
            lines[sensor] = line
            ax.legend()

        y_data = list(values)
        x_data = list(range(len(y_data)))
        lines[sensor].set_data(x_data, y_data)

    # autoscale axes
    all_values = [v for values in data.values() for v in values]
    if all_values:
        ax.set_xlim(0, max(len(values) for values in data.values()))
        ax.set_ylim(min(all_values) - 1, max(all_values) + 1)

    return list(lines.values())


ani = FuncAnimation(fig, update, interval=1000)

client.loop_start()
plt.show()
