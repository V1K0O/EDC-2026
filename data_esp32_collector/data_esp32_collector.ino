#include <Wire.h>

// MPU-6500 I2C address (0x68 is default, 0x69 if AD0 is pulled HIGH)
const int MPU_ADDR = 0x68; 

void setup() {
  Serial.begin(115200);
  
  // Initialize I2C on standard ESP32 pins (SDA=21, SCL=22)
  Wire.begin(21, 22); 

  // Wake up the MPU-6500 (it starts in sleep mode by default)
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B); // PWR_MGMT_1 register
  Wire.write(0);    // Set to 0 to wake up the sensor
  int error = Wire.endTransmission();

  if (error != 0) {
    Serial.println("Error connecting to MPU-6500. Check wiring!");
    while(1);
  }
  
  Serial.println("MPU-6500 successfully initialized!");
}

void loop() {
  // Start communication with MPU-6500
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B); // Starting register for Accelerometer X data (ACCEL_XOUT_H)
  Wire.endTransmission(false); // Restart, keep connection active

  // Request 14 bytes in total:
  // 6 bytes for Accel (X, Y, Z) + 2 bytes for Temp + 6 bytes for Gyro (X, Y, Z)
  Wire.requestFrom(MPU_ADDR, 14, true); 

  // Read and combine high and low bytes using bit shifts
  int16_t rawAccelX = (Wire.read() << 8) | Wire.read();
  int16_t rawAccelY = (Wire.read() << 8) | Wire.read();
  int16_t rawAccelZ = (Wire.read() << 8) | Wire.read();
  
  int16_t rawTemp   = (Wire.read() << 8) | Wire.read(); // Skipping temp calculations for now
  
  int16_t rawGyroX  = (Wire.read() << 8) | Wire.read();
  int16_t rawGyroY  = (Wire.read() << 8) | Wire.read();
  int16_t rawGyroZ  = (Wire.read() << 8) | Wire.read();

  // Convert raw values to standard units
  // Default sensitivity factors for MPU-6500 out of reset:
  // Accelerometer range: ±2g -> Sensitivity factor = 16384 LSB/g
  // Gyroscope range: ±250 deg/s -> Sensitivity factor = 131 LSB/(deg/s)
  
  float ax = (float)rawAccelX / 16384.0;
  float ay = (float)rawAccelY / 16384.0;
  float az = (float)rawAccelZ / 16384.0;

  float gx = (float)rawGyroX / 131.0;
  float gy = (float)rawGyroY / 131.0;
  float gz = (float)rawGyroZ / 131.0;

  // Print Accelerometer Data (in Gs)
  Serial.print("AccelX: "); Serial.print(ax);
  Serial.print(" | AccelY: "); Serial.print(ay);
  Serial.print(" | AccelZ: "); Serial.print(az);

  // Print Gyroscope Data (in degrees per second)
  Serial.print("  ||  GyroX: "); Serial.print(gx);
  Serial.print(" | GyroY: "); Serial.print(gy);
  Serial.print(" | GyroZ: "); Serial.println(gz);

  delay(200); // Small pause to read serial monitor comfortably
}