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
#include <WifiIPStack.h>
#include <Countdown.h>
#include <MQTTClient.h>

// your network name also called SSID
char ssid[] = "MBotNet-2G";
// your network password
char password[] = "i<3robots!mbotnet";

// LED Configuration
#define ALERT_TEMP_THRESHOLD 29.0
#ifndef RED_LED
#define RED_LED 64 
#endif

char printbuf[100];
int arrivedcount = 0;

// Variables for Logic
float currentTemp = 0.0;
bool isHighTemp = false;
unsigned long lastBlink = 0;
bool ledState = LOW;

void messageArrived(MQTT::MessageData& md)
{
  MQTT::Message &message = md.message;

  sprintf(printbuf, "Message %d arrived: qos %d, retained %d, dup %d, packetid %d\n",
          ++arrivedcount, message.qos, message.retained, message.dup, message.id);
  Serial.print(printbuf);
  
  // -- Logic to safely handle payload and check Temp --
  char payloadBuf[64];
  int len = message.payloadlen;
  if (len > 63) len = 63;
  memcpy(payloadBuf, (char*)message.payload, len);
  payloadBuf[len] = '\0'; // Ensure null termination

  sprintf(printbuf, "Raw Payload: %s\n", payloadBuf);
  Serial.print(printbuf);

  // --- PARSING UPDATE ---
  // Input Format: "28.23, 375"
  // We want to isolate "28.23" explicitly.
  
  // 1. Find the comma separator
  char* commaIndex = strchr(payloadBuf, ',');
  
  // 2. If a comma exists, replace it with a null terminator '\0'
  if (commaIndex != NULL) {
    *commaIndex = '\0'; 
  }
  // Now payloadBuf stops at the comma, effectively ignoring the timestamp.

  // 3. Parse Temp
  currentTemp = atof(payloadBuf);

  // --- NEW: Print the isolated temperature ---
  sprintf(printbuf, "Temperature: %.2f C\n", currentTemp);
  Serial.print(printbuf);
  
  // Update LED State
  if (currentTemp > ALERT_TEMP_THRESHOLD) {
    isHighTemp = true;
    sprintf(printbuf, "STATUS: HIGH TEMP ALERT\n");
    Serial.print(printbuf);
  } else {
    isHighTemp = false;
    digitalWrite(RED_LED, LOW);
    sprintf(printbuf, "STATUS: Normal\n");
    Serial.print(printbuf);
  }
}

WifiIPStack ipstack;
MQTT::Client<WifiIPStack, Countdown> client = MQTT::Client<WifiIPStack, Countdown>(ipstack);
const char* topic = "lab/temp1";

void connect()
{
  // Use public broker for testing, or change to "192.168.50.128" for local
  char hostname[] = "192.168.50.128"; 
  int port = 1883;
  
  sprintf(printbuf, "Connecting to %s:%d\n", hostname, port);
  Serial.print(printbuf);
  
  int rc = ipstack.connect(hostname, port);
  if (rc != 1)
  {
    sprintf(printbuf, "rc from TCP connect is %d\n", rc);
    Serial.print(printbuf);
  }

  Serial.println("MQTT connecting");
  MQTTPacket_connectData data = MQTTPacket_connectData_initializer;
  data.MQTTVersion = 3;
  data.clientID.cstring = (char*)"energia-subscriber-sf";
  
  rc = client.connect(data);
  if (rc != 0)
  {
    sprintf(printbuf, "rc from MQTT connect is %d\n", rc);
    Serial.print(printbuf);
  }
  Serial.println("MQTT connected");

  rc = client.subscribe(topic, MQTT::QOS2, messageArrived);
  if (rc != 0)
  {
    sprintf(printbuf, "rc from MQTT subscribe is %d\n", rc);
    Serial.print(printbuf);
  }
  Serial.println("MQTT subscribed");
}

void setup()
{
  Serial.begin(115200);
  
  // Setup LED
  pinMode(RED_LED, OUTPUT);
  digitalWrite(RED_LED, LOW);

  // attempt to connect to Wifi network:
  Serial.print("Attempting to connect to Network named: ");
  // print the network name (SSID);
  Serial.println(ssid);
  // Connect to WPA/WPA2 network. Change this line if using open or WEP network:
  WiFi.begin(ssid, password);
  while ( WiFi.status() != WL_CONNECTED) {
    // print dots while we wait to connect
    Serial.print(".");
    delay(300);
  }

  Serial.println("\nYou're connected to the network");
  Serial.println("Waiting for an ip address");

  while (WiFi.localIP() == INADDR_NONE) {
    // print dots while we wait for an ip addresss
    Serial.print(".");
    delay(300);
  }

  Serial.println("\nIP Address obtained");
  // We are connected and have an IP address.
  Serial.println(WiFi.localIP());

  Serial.println("MQTT Hello example");
  connect();
}

void loop()
{
  if (!client.isConnected())
    connect();

  // Process MQTT messages
  client.yield(100);

  // --- Custom LED Logic (Non-blocking blink) ---
  if (isHighTemp) {
    unsigned long now = millis();
    if (now - lastBlink > 200) { // Flash every 200ms
      lastBlink = now;
      ledState = !ledState;
      digitalWrite(RED_LED, ledState);
    }
  } else {
    digitalWrite(RED_LED, LOW);
  }
}
