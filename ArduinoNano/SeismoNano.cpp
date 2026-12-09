

#include <Wire.h>
#include <SoftwareSerial.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>

// ---------------- ПОДКЛЮЧЕНИЕ ----------------
SoftwareSerial lora(10, 11); // RX, TX LoRa
Adafruit_ADXL345_Unified accel = Adafruit_ADXL345_Unified();

const int sensorPin = A0;

// ---------- Коэффициенты ----------
float baselineADC = 512;
const float SEISMO_GAIN = 0.5f;

// ---------- ПОРОГИ СЕЙСМОГРАФА ----------
const float S_T1 = 50000.0f;
const float S_T2 = 500000.0f;
const float S_T3 = 5000000.0f;

// ---------- ПОРОГИ АКСЕЛЕРОМЕТРА ----------
const float A_T1 = 1.0f;
const float A_T2 = 3.0f;
const float A_T3 = 10.0f;

// ---------- ПОРОГИ МОДУЛЯ ----------
const float M_T1 = 10.5f;
const float M_T2 = 12.0f;
const float M_T3 = 15.0f;

// ---------------- ПАРАМЕТРЫ ОТПРАВКИ ----------------
const unsigned long PEAK_WINDOW = 200;
const unsigned long SEND_INTERVAL = 500;

unsigned long lastSend = 0;
unsigned long windowStart = 0;

// Пиковые значения за окно
float seismoPeak = 0;
float magnPeak = 0;
float scaledPeak = 0;

// ---------------- КЛАССИФИКАЦИЯ ----------------
int getLevel(float value, float t1, float t2, float t3) {
  if (value >= t3) return 3;
  if (value >= t2) return 2;
  if (value >= t1) return 1;
  return 0;
}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(115200);
  lora.begin(9600);

  Wire.begin();
  delay(100);

  if (!accel.begin()) {
    Serial.println("ADXL345 не найден");
    while (1) delay(10);
  }

  accel.setRange(ADXL345_RANGE_4_G);

  // Калибровка сейсмографа при старте
  long sum = 0;

  for (int i = 0; i < 50; i++) {
    sum += analogRead(sensorPin);
    delay(10);
  }

  baselineADC = (float)sum / 50.0f;

  windowStart = millis();
}

// ---------------- LOOP ----------------
void loop() {

  // ===== 1. ОБРАБОТКА СЕЙСМОГРАФА =====
  int raw = analogRead(sensorPin);

  baselineADC += 0.0005f * (raw - baselineADC);

  float val = abs(raw - baselineADC);

  // Возведение в куб
  float seismo =
    (val * SEISMO_GAIN) *
    (val * SEISMO_GAIN) *
    (val * SEISMO_GAIN);

  // ===== 2. ОБРАБОТКА АКСЕЛЕРОМЕТРА =====
  sensors_event_t event;
  accel.getEvent(&event);

  float ax = event.acceleration.x;
  float ay = event.acceleration.y;
  float az = event.acceleration.z;

  float magnitude = sqrt(ax * ax + ay * ay + az * az);

  // Квадрат разности
  float diff = magnitude - 10.0f;
  float accelScaled = diff * diff;

  // ===== 3. ПОИСК ПИКОВ =====
  if (seismo > seismoPeak) seismoPeak = seismo;
  if (magnitude > magnPeak) magnPeak = magnitude;
  if (accelScaled > scaledPeak) scaledPeak = accelScaled;

  // ===== 4. SERIAL PLOTTER =====
  Serial.print("Seismo:");
  Serial.print(seismo);

  Serial.print(",S_T1:");
  Serial.print(S_T1);

  Serial.print(",S_T2:");
  Serial.print(S_T2);

  Serial.print(",S_T3:");
  Serial.print(S_T3);

  Serial.print(",Accel:");
  Serial.print(accelScaled);

  Serial.print(",A_T1:");
  Serial.print(A_T1);

  Serial.print(",A_T2:");
  Serial.print(A_T2);

  Serial.print(",A_T3:");
  Serial.println(A_T3);

  // ===== 5. ОТПРАВКА ПО LORA =====
  unsigned long now = millis();

  if (now - windowStart >= PEAK_WINDOW) {

    int seismoLevel = getLevel(
      seismoPeak, S_T1, S_T2, S_T3
    );

    int magnLevel = getLevel(
      magnPeak, M_T1, M_T2, M_T3
    );

    int scaledLevel = getLevel(
      scaledPeak, A_T1, A_T2, A_T3
    );

    if (now - lastSend >= SEND_INTERVAL) {

      // Отправляем два числа по LoRa
      lora.print(seismoLevel);
      lora.print(",");
      lora.println(scaledLevel);

      // Выводим отправляемые числа в Serial Monitor
      Serial.print("LoRa TX: ");
      Serial.print(seismoLevel);
      Serial.print(",");
      Serial.println(scaledLevel);

      lastSend = now;
    }

    // Сброс пиков
    seismoPeak = 0;
    magnPeak = 0;
    scaledPeak = 0;

    windowStart = now;
  }

  delay(30);
}

  }

  delay(30);
}
