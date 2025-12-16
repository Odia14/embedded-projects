

#include <Wire.h>

// TMP116 default I2C address
#define TMP116_ADDR 0x49  

// Register addresses
#define TMP116_DEVICE_ID       0x0F

uint16_t readRegister(uint8_t reg) {
  Wire.beginTransmission(TMP116_ADDR);
  Wire.write(reg);
  Wire.endTransmission(false);
  Wire.requestFrom(TMP116_ADDR, 2);

  if (Wire.available() == 2) {
    return (Wire.read() << 8) | Wire.read();
  } else {
    return 0xFFFF; // error
  }
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
}

void loop() {
  delay(100);
  Serial.println("Reading TMP116 IDs...");
  uint16_t devID  = readRegister(TMP116_DEVICE_ID);
  Serial.print("Device ID: 0x");
  Serial.println(devID, HEX);

}
