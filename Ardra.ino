#include <Wire.h>
#include <U8g2lib.h>
#include <math.h>

U8G2_SH1106_128X64_NONAME_F_HW_I2C
u8g2(U8G2_R0, U8X8_PIN_NONE);

// ---------------- PINS ----------------
#define CURRENT1_PIN   34
#define CURRENT2_PIN   32
#define VOLTAGE_PIN    35

#define RELAY_PIN      26
#define BUZZER_PIN     25

// ---------------- LIMITS ----------------
float overload_limit = 5.0;      // Ampere
float theft_limit    = 0.80;     // Ampere difference

// ---------------- ADC ----------------
const float adcRef = 3.3;
const int adcMax = 4095;

// ACS712 30A module sensitivity
float currentSensitivity = 0.066;

// Voltage calibration factor
// CALIBRATE THIS USING MULTIMETER
float voltageScale = 0.089;

// ---------------- VARIABLES ----------------
float current1Zero = 1.65;
float current2Zero = 1.65;

float voltage = 0;
float currentMain = 0;
float currentLoad = 0;
float power = 0;

bool tripState = false;

// --------------------------------------------------
// ADC TO VOLTAGE
// --------------------------------------------------
float adcToVoltage(int adc)
{
  return ((float)adc * adcRef) / adcMax;
}

// --------------------------------------------------
// READ RMS CURRENT
// --------------------------------------------------
float readCurrentRMS(int pin, float zeroOffset)
{
  const int samples = 600;

  double sumSquares = 0;

  for (int i = 0; i < samples; i++)
  {
    int adc = analogRead(pin);

    float voltage =
      adcToVoltage(adc);

    float current =
      (voltage - zeroOffset)
      / currentSensitivity;

    sumSquares += current * current;

    delayMicroseconds(150);
  }

  float rmsCurrent =
    sqrt(sumSquares / samples);

  // Noise removal
  if (rmsCurrent < 0.08)
  {
    rmsCurrent = 0;
  }

  return rmsCurrent;
}

// --------------------------------------------------
// READ VOLTAGE
// --------------------------------------------------
float readVoltage()
{
  long sum = 0;

  for (int i = 0; i < 300; i++)
  {
    sum += analogRead(VOLTAGE_PIN);

    delayMicroseconds(100);
  }

  float avgADC = sum / 300.0;

  float voltage =
    avgADC * voltageScale;

  return voltage;
}

// --------------------------------------------------
// SENSOR CALIBRATION
// --------------------------------------------------
void calibrateSensors()
{
  long sum1 = 0;
  long sum2 = 0;

  for (int i = 0; i < 1000; i++)
  {
    sum1 += analogRead(CURRENT1_PIN);
    sum2 += analogRead(CURRENT2_PIN);

    delay(2);
  }

  current1Zero =
    adcToVoltage(sum1 / 1000.0);

  current2Zero =
    adcToVoltage(sum2 / 1000.0);

  Serial.println("Calibration Done");

  Serial.print("Current1 Zero: ");
  Serial.println(current1Zero);

  Serial.print("Current2 Zero: ");
  Serial.println(current2Zero);
}

// --------------------------------------------------
// RELAY
// --------------------------------------------------
void relayON()
{
  digitalWrite(RELAY_PIN, HIGH);
}

void relayOFF()
{
  digitalWrite(RELAY_PIN, LOW);
}

// --------------------------------------------------
// BUZZER
// --------------------------------------------------
void buzzerAlert()
{
  for (int i = 0; i < 2; i++)
  {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(150);

    digitalWrite(BUZZER_PIN, LOW);
    delay(150);
  }
}

// --------------------------------------------------
// OLED DISPLAY
// --------------------------------------------------
void updateDisplay(String status)
{
  u8g2.clearBuffer();

  u8g2.setFont(u8g2_font_6x10_tr);

  u8g2.setCursor(0, 10);
  u8g2.print("POWER THEFT SYSTEM");

  u8g2.setCursor(0, 24);
  u8g2.print("Voltage:");
  u8g2.print(voltage, 1);
  u8g2.print("V");

  u8g2.setCursor(0, 36);
  u8g2.print("Main I:");
  u8g2.print(currentMain, 2);
  u8g2.print("A");

  u8g2.setCursor(0, 48);
  u8g2.print("Load I:");
  u8g2.print(currentLoad, 2);
  u8g2.print("A");

  u8g2.setCursor(0, 60);
  u8g2.print("Power:");
  u8g2.print(power, 1);
  u8g2.print("W");

  u8g2.setCursor(90, 24);
  u8g2.print(status);

  u8g2.sendBuffer();
}

// --------------------------------------------------
// SETUP
// --------------------------------------------------
void setup()
{
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  analogReadResolution(12);

  analogSetPinAttenuation(
    CURRENT1_PIN,
    ADC_11db);

  analogSetPinAttenuation(
    CURRENT2_PIN,
    ADC_11db);

  analogSetPinAttenuation(
    VOLTAGE_PIN,
    ADC_11db);

  Wire.begin(21, 22);

  u8g2.begin();

  relayON();

  calibrateSensors();

  updateDisplay("START");

  delay(1500);
}

// --------------------------------------------------
// LOOP
// --------------------------------------------------
void loop()
{
  voltage =
    readVoltage();

  currentMain =
    readCurrentRMS(
      CURRENT1_PIN,
      current1Zero);

  currentLoad =
    readCurrentRMS(
      CURRENT2_PIN,
      current2Zero);

  // Apparent power
  power =
    voltage * currentLoad;

  float difference =
    fabs(currentMain - currentLoad);

  bool overload =
    currentLoad > overload_limit;

  bool theft =
    difference > theft_limit;

  // ---------------- PROTECTION ----------------
  if (overload)
  {
    tripState = true;

    relayOFF();

    updateDisplay("OVERLOAD");

    buzzerAlert();

    Serial.println("OVERLOAD DETECTED");
  }

  else if (theft)
  {
    tripState = true;

    relayOFF();

    updateDisplay("THEFT");

    buzzerAlert();

    Serial.println("POWER THEFT DETECTED");
  }

  else
  {
    tripState = false;

    relayON();

    updateDisplay("NORMAL");
  }

  // ---------------- SERIAL MONITOR ----------------
  Serial.print("Voltage: ");
  Serial.print(voltage);

  Serial.print(" V | Main: ");
  Serial.print(currentMain);

  Serial.print(" A | Load: ");
  Serial.print(currentLoad);

  Serial.print(" A | Diff: ");
  Serial.print(difference);

  Serial.print(" A | Power: ");
  Serial.print(power);

  Serial.println(" W");

  delay(1000);
}
