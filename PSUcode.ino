#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_INA219.h>

#define OLED_Address 0x3C
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
Adafruit_SSD1306 oled(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire);
Adafruit_INA219 ina219;

#define TCAADDR 0x70

// Negative voltage measurement pin
const int negVoltagePin = A0;

// LM35 temperature sensor pins
const int lm35Pin1 = A1;           // First LM35 for POS rail
const int lm35Pin2 = A2;           // Second LM35 for NEG rail
const int fanPin = 9;              // Fan control pin

// Calibration points for negative voltage
const float v1 = -17.6;
const float a1 = 2.22;
const float v2 = -1.28;
const float a2 = 3.45;

// Slope + intercept
const float slope = (v2 - v1) / (a2 - a1);
const float intercept = v1 - (slope * a1);

// Fan control thresholds
const float fanOnThreshold = 40.0;
const float fanOffThreshold = 35.0;
float temperature1 = 0;
float temperature2 = 0;
int fanSpeed = 0;

// Function to select channel on TCA9548A
void tcaselect(uint8_t i) {
  if (i > 7) return;
  Wire.beginTransmission(TCAADDR);
  Wire.write(1 << i);
  Wire.endTransmission(); 
}

void setup() {
  Wire.begin();
  Serial.begin(9600);
  analogReference(DEFAULT);
  pinMode(fanPin, OUTPUT);
  
  // Initialize POS OLED (Channel 0)
  tcaselect(0);
  oled.begin(SSD1306_SWITCHCAPVCC, OLED_Address);
  oled.clearDisplay();
  oled.display();
  
  // Initialize NEG OLED (Channel 1)
  tcaselect(1);
  oled.begin(SSD1306_SWITCHCAPVCC, OLED_Address);
  oled.clearDisplay();
  oled.display();
  
  // Initialize INA219 on Channel 2
  tcaselect(2);
  if (!ina219.begin()) {
    Serial.println("Failed to find INA219 chip");
  }
  
  Serial.println("Dual Rail Power Monitor with Cooling System");
  Serial.println("============================================");
}

void loop() {
  // Read values from INA219 for positive rail
  tcaselect(2);
  float shuntvoltage = ina219.getShuntVoltage_mV();
  float busvoltage = ina219.getBusVoltage_V();
  float current_mA = ina219.getCurrent_mA();
  float loadvoltage = busvoltage + (shuntvoltage / 1000);
  float power_mW = ina219.getPower_mW();
  
  // Read negative voltage from A0
  long sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead(negVoltagePin);
    delay(5);
  }
  float vPin = (sum / 10.0 / 1023.0) * 5.0;
  float negVoltage = (slope * vPin) + intercept;
  
  // Read first LM35 sensor (A1 - for POS rail) with averaging
  long tempSum1 = 0;
  for (int i = 0; i < 20; i++) {
    tempSum1 += analogRead(lm35Pin1);
    delay(2);
  }
  float voltage1 = (tempSum1 / 20.0 / 1023.0) * 5.0;
  temperature1 = voltage1 * 100.0;
  
  // Read second LM35 sensor (A2 - for NEG rail) with averaging
  long tempSum2 = 0;
  for (int i = 0; i < 20; i++) {
    tempSum2 += analogRead(lm35Pin2);
    delay(2);
  }
  float voltage2 = (tempSum2 / 20.0 / 1023.0) * 5.0;
  temperature2 = voltage2 * 100.0;
  
  // Control fan based on either sensor exceeding threshold
  if (temperature1 > fanOnThreshold || temperature2 > fanOnThreshold) {
    fanSpeed = 255;  // Turn fan ON full speed
  } else if (temperature1 < fanOffThreshold && temperature2 < fanOffThreshold) {
    fanSpeed = 0;    // Turn fan OFF only when both are cool
  }
  // If temperatures are between 35-40°C, maintain current state
  
  analogWrite(fanPin, fanSpeed);
  
  // Display real-time data on POS OLED (Channel 0)
  displayPosData(loadvoltage, current_mA, power_mW, temperature1);
  
  // Display negative voltage on NEG OLED (Channel 1)
  displayNegData(negVoltage, temperature2);
  
  // Serial output
  Serial.print("POS: ");
  Serial.print(loadvoltage, 2);
  Serial.print("V ");
  Serial.print(current_mA, 1);
  Serial.print("mA | NEG: ");
  Serial.print(negVoltage, 2);
  Serial.print("V | Temp1: ");
  Serial.print(temperature1, 1);
  Serial.print("C | Temp2: ");
  Serial.print(temperature2, 1);
  Serial.print("C | Fan: ");
  Serial.print(map(fanSpeed, 0, 255, 0, 100));
  Serial.println("%");
  
  delay(300);
}

void displayPosData(float voltage, float current, float power, float temp) {
  tcaselect(0);
  oled.clearDisplay();
  oled.setTextColor(WHITE);
  oled.setTextSize(1);
  
  // Voltage
  oled.setCursor(0, 0);
  oled.print("V: ");
  oled.print(voltage, 2);
  oled.print(" V");
  
  // Current
  oled.setCursor(0, 16);
  oled.print("I: ");
  oled.print(current, 1);
  oled.print(" mA");
  
  // Power
  oled.setCursor(0, 32);
  oled.print("P: ");
  oled.print(power, 1);
  oled.print(" mW");
  
  // Temperature from A1
  oled.setCursor(0, 48);
  oled.print("T: ");
  oled.print(temp, 1);
  oled.print(" C");
  
  oled.display();
}

void displayNegData(float negVoltage, float temp) {
  tcaselect(1);
  oled.clearDisplay();
  oled.setTextColor(WHITE);
  oled.setTextSize(1);
  
  // Voltage - show negative voltage value
  oled.setCursor(0, 0);
  oled.print("V: ");
  oled.print(negVoltage, 2);
  oled.print(" V");
  
  // Current (no sensor, labels only)
  oled.setCursor(0, 16);
  oled.print("I:");
  
  // Power (no sensor, labels only)
  oled.setCursor(0, 32);
  oled.print("P:");
  
  // Temperature from A2
  oled.setCursor(0, 48);
  oled.print("T: ");
  oled.print(temp, 1);
  oled.print(" C");
  
  oled.display();
}