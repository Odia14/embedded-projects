/*
  WiFiUDP Web Server

 A simple web server that shows the value of the analog input pins.
 using a WiFiUDP shield.

 This example is written for a network using WPA encryption. For
 WEP or WPA, change the WiFiUDP.begin() call accordingly.

 Circuit:
 * WiFiUDP shield attached
 * Analog inputs attached to pins A0 through A5 (optional)

 created 13 July 2010
 by dlf (Metodo2 srl)
 modified 31 May 2012
 by Tom Igoe
 modified 22 Oct 2025
 by Noah Adeyeye (fixed UDP logic)
*/
#include <SPI.h>
#include <WiFi.h>
#include <WiFiUdp.h>

// your network name also called SSID
char ssid[] = "MBotNet-2G";
// your network password
char pass[] = "i<3robots!mbotnet";

int status = WL_IDLE_STATUS;
IPAddress server(192,168,50,105);  // destination device

WiFiUDP Udp;                     // UDP object
unsigned int udpPort = 12001;    // destination UDP port (and local listening port)

void setup() {
  Serial.begin(115200);
  Serial.println("Attempting to connect to WPA network...");
  Serial.print("SSID: ");
  Serial.println(ssid);

  WiFi.begin(ssid, pass);
  delay(300);

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Couldn't get a WiFi connection");
    // don't do anything else:
    while (true) {
      delay(1000);
    }
  }

  // --- reached only if connected ---
  Serial.println("Connected to WiFi");
  Serial.print("Local IP: ");
  Serial.println(WiFi.localIP());

  // Start UDP (bind local port so we can receive replies)
  if (!Udp.begin(udpPort)) {
    Serial.println("Failed to initialize UDP");
    while (true) { delay(1000); }
  }
  Serial.println("UDP initialized");

  // Send first message
  Serial.println("Sending initial UDP message...");
  Udp.beginPacket(server, udpPort);
  Udp.print("Hello (UDP): are you getting this message?");
  Udp.endPacket();
  Serial.println("UDP message sent!");
}

void loop() {
  // Periodically send a UDP message
  static unsigned long lastSend = 0;
  if (millis() - lastSend > 5000) {  // every 5 seconds
    Udp.beginPacket(server, udpPort);
    Udp.print("Hello this is Noah");
    Udp.endPacket();
    lastSend = millis();
    Serial.println("Sent Message");
  }

  // Listen for incoming UDP packets
  int packetSize = Udp.parsePacket();
  if (packetSize) {
    char buffer[256];
    int len = Udp.read(buffer, sizeof(buffer) - 1);
    if (len > 0) buffer[len] = '\0';
    Serial.print("Received UDP message from: ");
    Serial.print(Udp.remoteIP());
    Serial.print(" Server:");
    Serial.print(Udp.remotePort());
    Serial.print(" -> ");
    Serial.println(buffer);

    // Optional: reply back to sender
    // Udp.beginPacket(Udp.remoteIP(), Udp.remotePort());
    // Udp.print("ACK: message received");
    // Udp.endPacket();
  }

  delay(10); // small delay to avoid busy-looping the CPU
}
