#include <Wire.h>
#include <SoftwareSerial.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>
#include <math.h>

// =============== LORA ===============
SoftwareSerial lora(10, 11); // RX, TX

// =============== SENSORS ===============
const int COLLOK_PIN = A0;
const int SPRING_PIN = A1;

Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified(12345);

// =============== THRESHOLDS ===============
// Коллок
const float C_T1 = 8.0;
const float C_T2 = 25.0;
const float C_T3 = 60.0;

// Пружина
const float S_T1 = 8.0;
const float S_T2 = 25.0;
const float S_T3 = 60.0;

// ADXL345
const float A_T1 = 0.25;
const float A_T2 = 0.8;
const float A_T3 = 2.0;

// =============== TIMING ===============
const unsigned long PEAK_WINDOW = 120;
const unsigned long SEND_INTERVAL = 150;
const unsigned long PLOT_INTERVAL = 50;

// =============== BASELINES ===============
float collokBase = 512.0;
float springBase = 512.0;
float accelBase = 9.8;

// =============== PEAKS ===============
float collokPeak = 0;
float springPeak = 0;
float accelPeak = 0;

float collokPlot = 0;
float springPlot = 0;
float accelPlot = 0;

unsigned long peakTimer = 0;
unsigned long sendTimer = 0;
unsigned long plotTimer = 0;

// =============== LEVEL ===============
int getLevel(float value, float t1, float t2, float t3) {
  if (value >= t3) return 3;
  if (value >= t2) return 2;
  if (value >= t1) return 1;
  return 0;
}

// =============== BASELINE CALIBRATION ===============
void calibrateSensors() {
  long cSum = 0;
  long sSum = 0;

  for (int i = 0; i < 100; i++) {
    cSum += analogRead(COLLOK_PIN);
    sSum += analogRead(SPRING_PIN);
    delay(5);
  }

  collokBase = cSum / 100.0;
  springBase = sSum / 100.0;

  sensors_event_t event;
  float sum = 0;

  for (int i = 0; i < 50; i++) {
    accel.getEvent(&event);

    float mag = sqrt(
      event.acceleration.x * event.acceleration.x +
      event.acceleration.y * event.acceleration.y +
      event.acceleration.z * event.acceleration.z
    );

    sum += mag;
    delay(10);
  }

  accelBase = sum / 50.0;
}

// =============== READ SENSORS ===============
void readSensors() {
  int cRaw = analogRead(COLLOK_PIN);
  int sRaw = analogRead(SPRING_PIN);

  // Медленно обновляем нулевой уровень
  collokBase += 0.0005 * (cRaw - collokBase);
  springBase += 0.0005 * (sRaw - springBase);

  float cValue = fabs(cRaw - collokBase);
  float sValue = fabs(sRaw - springBase);

  sensors_event_t event;
  accel.getEvent(&event);

  float accelMagnitude = sqrt(
    event.acceleration.x * event.acceleration.x +
    event.acceleration.y * event.acceleration.y +
    event.acceleration.z * event.acceleration.z
  );

  float aValue = fabs(accelMagnitude - accelBase);

  // Пики за короткое окно
  if (cValue > collokPeak) collokPeak = cValue;
  if (sValue > springPeak) springPeak = sValue;
  if (aValue > accelPeak) accelPeak = aValue;

  // Значения для Serial Plotter
  if (cValue > collokPlot) collokPlot = cValue;
  if (sValue > springPlot) springPlot = sValue;
  if (aValue > accelPlot) accelPlot = aValue;
}

// =============== SERIAL PLOTTER ===============
void printPlot() {
  Serial.print("COLLOK:");
  Serial.print(collokPlot);

  Serial.print("\tSPRING:");
  Serial.print(springPlot);

  Serial.print("\tACCEL:");
  Serial.println(accelPlot);

  collokPlot = 0;
  springPlot = 0;
  accelPlot = 0;
}

// =============== SEND LORA ===============
void sendData() {
  int cLevel = getLevel(collokPeak, C_T1, C_T2, C_T3);
  int sLevel = getLevel(springPeak, S_T1, S_T2, S_T3);
  int aLevel = getLevel(accelPeak, A_T1, A_T2, A_T3);

  // Формат: коллок,пружина,акселерометр
  lora.print(cLevel);
  lora.print(",");
  lora.print(sLevel);
  lora.print(",");
  lora.println(aLevel);

  collokPeak = 0;
  springPeak = 0;
  accelPeak = 0;
}

// =============== SETUP ===============
void setup() {
  Serial.begin(115200);
  lora.begin(9600);

  Wire.begin();

  if (!accel.begin()) {
    Serial.println("ADXL345 NOT FOUND");
    while (1);
  }

  accel.setRange(ADXL345_RANGE_4_G);

  delay(1000);
  calibrateSensors();

  peakTimer = millis();
  sendTimer = millis();
  plotTimer = millis();

  Serial.println("COLLOK:0\tSPRING:0\tACCEL:0");
}

// =============== LOOP ===============
void loop() {
  readSensors();

  unsigned long now = millis();

  if (now - peakTimer >= PEAK_WINDOW) {
    peakTimer = now;
  }

  if (now - sendTimer >= SEND_INTERVAL) {
    sendTimer = now;
    sendData();
  }

  if (now - plotTimer >= PLOT_INTERVAL) {
    plotTimer = now;
    printPlot();
  }
}
