/*******************************************************************************
   Copyright (c) 2014 IBM Corp.

   All rights reserved. This program and the accompanying materials
   are made available under the terms of the Eclipse Public License v1.0
   and Eclipse Distribution License v1.0 which accompany this distribution.

   The Eclipse Public License is available at
     http://www.eclipse.org/legal/epl-v10.html
   and the Eclipse Distribution License is available at
     http://www.eclipse.org/org/documents/edl-v10.php.

   Contributors:
      Ian Craggs - initial contribution
 *******************************************************************************/

#define MQTTCLIENT_QOS2 1

#include <SPI.h>
#include <WiFi.h>
#include <Wire.h>
#include <WifiIPStack.h>
#include <Countdown.h>
#include <MQTTClient.h>

// your network name also called SSID
char ssid[] = "NETGEAR42";
// your network password
char password[] = "dynamicplum866";

char printbuf[200];

// TMP116 I2C
#define TMP116_ADDR 0x49
#define TMP116_DEVICE_ID 0x0F
#define TMP116_Temp_Register 0x00

// ---------- TMP116 helpers ----------
int16_t readRegisterSigned(uint8_t reg) {
  Wire.beginTransmission(TMP116_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(TMP116_ADDR, (uint8_t)2);
  if (Wire.available() == 2) {
    uint8_t hi = Wire.read();
    uint8_t lo = Wire.read();
    int16_t raw = (int16_t)((hi << 8) | lo);
    return raw;
  } else {
    return (int16_t)0xFFFF;
  }
}

uint16_t readDEVICE_ID(uint8_t reg) {
  Wire.beginTransmission(TMP116_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(TMP116_ADDR, (uint8_t)2);
  if (Wire.available() == 2) {
    return (Wire.read() << 8) | Wire.read();
  } else {
    return 0xFFFF;
  }
}

float readTemperatureC() {
  int16_t raw = readRegisterSigned(TMP116_Temp_Register);
  if ((uint16_t)raw == 0xFFFF) return NAN; // error sentinel
  // TMP116 resolution: 0.0078125 °C per LSB
  float tempC = ((float)raw) * 0.0078125f;
  return tempC;
}

// optional incoming message handler (keeps parity with the example)
int arrivedcount = 0;
void messageArrived(MQTT::MessageData& md)
{
  MQTT::Message &message = md.message;
  sprintf(printbuf, "Message %d arrived: qos %d, retained %d, dup %d, packetid %d\n",
          ++arrivedcount, message.qos, message.retained, message.dup, message.id);
  Serial.print(printbuf);
  sprintf(printbuf, "Payload %s\n", (char*)message.payload);
  Serial.print(printbuf);
}

// ---------- IP stack and MQTT client (single instance) ----------
WifiIPStack ipstack;
MQTT::Client<WifiIPStack, Countdown> client = MQTT::Client<WifiIPStack, Countdown>(ipstack);
const char* topic = "lab/temp1";

// ---------- connect() using your original style ----------
void connect() {
  // Change hostname to your broker IP if needed (e.g. laptop mosquitto IP)
  char hostname[] = "192.168.1.5";
  int port = 1883;
  sprintf(printbuf, "Connecting to %s:%d\n", hostname, port);
  Serial.print(printbuf);

  int rc = ipstack.connect(hostname, port);
  if (rc != 1) {
    sprintf(printbuf, "rc from TCP connect is %d\n", rc);
    Serial.print(printbuf);
    return;
  }

  Serial.println("MQTT connecting");
  MQTTPacket_connectData data = MQTTPacket_connectData_initializer;
  data.MQTTVersion = 3;
  data.clientID.cstring = (char*)"lab/temp1";
  rc = client.connect(data);
  if (rc != 0) {
    sprintf(printbuf, "rc from MQTT connect is %d\n", rc);
    Serial.print(printbuf);
    return;
  }
  Serial.println("MQTT connected");

  // Optional: if you want to receive messages too, subscribe (publisher doesn't need this)
  // rc = client.subscribe(topic, MQTT::QOS0, messageArrived);
  // if (rc != 0) { sprintf(printbuf, "rc from MQTT subscribe is %d\n", rc); Serial.print(printbuf); }
}

// ---------- setup() ----------
void setup() {
  Serial.begin(115200);
  Wire.begin();

  Serial.print("Attempting to connect to Network named: ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(300);
  }

  Serial.println("\nYou're connected to the network");
  Serial.println("Waiting for an ip address");

  while (WiFi.localIP() == INADDR_NONE) {
    Serial.print(".");
    delay(300);
  }

  Serial.println("\nIP Address obtained");
  Serial.println(WiFi.localIP());

  // Optional: print TMP116 device id for sanity
  uint16_t devID = readDEVICE_ID(TMP116_DEVICE_ID);
  if (devID != 0xFFFF) {
    Serial.print("TMP116 Device ID: 0x");
    Serial.println(devID, HEX);
  } else {
    Serial.println("TMP116 Device ID read ERROR");
  }

  Serial.println("MQTT Temp Publisher starting");
  connect();
}

// ---------- loop(): publish temperature JSON every 2s ----------
const unsigned long PUBLISH_INTERVAL_MS = 2000;
unsigned long lastPublish = 0;

void loop() {
  // reconnect if needed
  if (!client.isConnected()) {
    connect();
  }

  unsigned long now = millis();
  if (now - lastPublish >= PUBLISH_INTERVAL_MS) {
    lastPublish = now;
    float temp = readTemperatureC();
    
    if (isnan(temp)) {
      Serial.println("TMP read error; skipping publish");
      client.yield(100);
      return;
    }

    // --- THE FIX: Manually format the float ---
    int wholePart = (int)temp;                           // Get the 28
    int decimalPart = abs((int)((temp - wholePart) * 100)); // Get the 15

    char payloadBuf[16];
    
    // We use %d (integer) which is guaranteed to work
    // %02d ensures "28.5" prints as "28.50" rather than "28.5"
    
    unsigned long ts = (unsigned long)(millis() / 1000);
    snprintf(payloadBuf, sizeof(payloadBuf), "%d.%02d, %lu", wholePart, decimalPart, ts);

    Serial.print("Publishing: ");
    Serial.println(payloadBuf); // This will now print correctly

    // Prepare MQTT message
    MQTT::Message message;
    message.qos = MQTT::QOS0;
    message.retained = false;
    message.dup = false;

    // 3. Point the message payload to the buffer directly
    message.payload = (void*)payloadBuf; 
    message.payloadlen = strlen(payloadBuf);

    int rc = client.publish(topic, message);

    
    if (rc != 0) {
      sprintf(printbuf, "publish rc=%d\n", rc);
      Serial.print(printbuf);
    }

    // Allow network handling
    client.yield(100);
  }

  // Background MQTT processing
  client.yield(100);
}
