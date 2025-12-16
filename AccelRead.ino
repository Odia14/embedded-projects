#include <Wire.h>

#define BMA222E_ADDR 0x18

// Register addresses
#define BMA222E_X_LSB 0x02
#define BMA222E_X_MSB 0x03
#define BMA222E_Y_LSB 0x04
#define BMA222E_Y_MSB 0x05
#define BMA222E_Z_LSB 0x06
#define BMA222E_Z_MSB 0x07

void setup() {
  Serial.begin(115200);
  Wire.begin();
}

int8_t readAxis(uint8_t lsb_reg, uint8_t msb_reg) {
  // Read LSB (to unlock the MSB)
  Wire.beginTransmission(BMA222E_ADDR);
  Wire.write(lsb_reg);
  Wire.endTransmission(false);
  Wire.requestFrom(BMA222E_ADDR, 1);
  uint8_t lsb = Wire.read();  // not used, just unlocks MSB

  // Read MSB (actual data we want)
  Wire.beginTransmission(BMA222E_ADDR);
  Wire.write(msb_reg);
  Wire.endTransmission(false);
  Wire.requestFrom(BMA222E_ADDR, 1);
  return (int8_t)Wire.read(); // 8-bit signed value
}

void loop() {
  int8_t xRaw = readAxis(BMA222E_X_LSB, BMA222E_X_MSB);
  int8_t yRaw = readAxis(BMA222E_Y_LSB, BMA222E_Y_MSB);
  int8_t zRaw = readAxis(BMA222E_Z_LSB, BMA222E_Z_MSB);

  // Convert to g’s ( 1 LSB = 15.6 mg)
  float x = xRaw * 0.0156;
  float y = yRaw * 0.0156;
  float z = zRaw * 0.0156;

  Serial.print("X: "); Serial.print(x); Serial.print(" g, ");
  Serial.print("Y: "); Serial.print(y); Serial.print(" g, ");
  Serial.print("Z: "); Serial.print(z); Serial.println(" g");

  delay(100);
}
