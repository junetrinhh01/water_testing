/***************************************************
 * ESP32-S3 TDS + LED + Blynk + LCD1602 + Ultrasonic
 * AUTO + MANUAL DRAIN
 ***************************************************/
#define BLYNK_PRINT Serial
#define BLYNK_TEMPLATE_ID "TMPL6cd7c6ywd"
#define BLYNK_TEMPLATE_NAME "Hệ thống cảnh báo nước thải"
#define BLYNK_AUTH_TOKEN "ZHAweAMYTyoFyjuS0qHIWovaSPYWRWY5"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

/* ===== WIFI ===== */
char ssid[] = "88888888";
char pass[] = "88888888";

/* ===== PIN ===== */
#define TDS_PIN     20
#define LED_GREEN   10
#define LED_YELLOW  11
#define LED_RED     12

#define TRIG_PIN    6
#define ECHO_PIN    7

#define PUMP_RELAY  15   // Relay bơm

/* ===== CONSTANT ===== */
#define TDS_K 0.83
#define TANK_HEIGHT 20
#define LEVEL_LIMIT 15
#define TDS_LIMIT   200

float temperature = 25.0;
BlynkTimer timer;

/* ===== MANUAL DRAIN ===== */
bool manualDrain = false;

/* ===== LCD ===== */
LiquidCrystal_I2C lcd(0x27, 16, 2);

/* ===== MEDIAN FILTER ===== */
int getMedian(int *arr, int size) {
  for (int i = 0; i < size - 1; i++) {
    for (int j = i + 1; j < size; j++) {
      if (arr[i] > arr[j]) {
        int t = arr[i];
        arr[i] = arr[j];
        arr[j] = t;
      }
    }
  }
  return arr[size / 2];
}

void setLED(bool g, bool y, bool r) {
  digitalWrite(LED_GREEN, g);
  digitalWrite(LED_YELLOW, y);
  digitalWrite(LED_RED, r);
}

/* ===== ULTRASONIC ===== */
float readDistanceCM() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return -1;

  return duration * 0.0343 / 2;
}

/* ===== BLYNK BUTTON ===== */
BLYNK_WRITE(V4) {        // Nút THAY NƯỚC
  manualDrain = param.asInt();
}

/* ===== READ SENSORS ===== */
void readSensors() {

  /* ===== TDS ===== */
  int samples[15];
  for (int i = 0; i < 15; i++) {
    samples[i] = analogRead(TDS_PIN);
    delay(5);
  }

  int adc = getMedian(samples, 15);
  float voltage = adc * 0.000805;
  float compensation = 1.0 + 0.02 * (temperature - 25.0);
  voltage /= compensation;

  float tds =
      (133.42 * voltage * voltage * voltage
     - 255.86 * voltage * voltage
     + 857.39 * voltage) * 0.5;
  tds *= TDS_K;

  /* ===== WATER QUALITY ===== */
  String status;
  if (tds <= 200) {
    setLED(HIGH, LOW, LOW);
    status = "GOOD";
  } else if (tds <= 400) {
    setLED(LOW, HIGH, LOW);
    status = "MEDIUM";
  } else {
    setLED(LOW, LOW, HIGH);
    status = "BAD";
  }

  /* ===== WATER LEVEL ===== */
  float distance = readDistanceCM();
  float level = (distance > 0) ? (TANK_HEIGHT - distance) : 0;
  if (level < 0) level = 0;
  if (level > TANK_HEIGHT) level = TANK_HEIGHT;

  /* ===== PUMP CONTROL ===== */
  bool pumpON = false;

  if (tds <= TDS_LIMIT) {                 // nước đạt chuẩn
    if (manualDrain || level > LEVEL_LIMIT) {
      pumpON = true;                      // bơm chạy
    }
  }

  // Relay ACTIVE HIGH (đúng theo code bạn đang dùng)
  digitalWrite(PUMP_RELAY, pumpON ? HIGH : LOW);

  /* ===== LCD ===== */
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("TDS:");
  lcd.print((int)tds);
  lcd.print("ppm");

  lcd.setCursor(0, 1);
  lcd.print("Lv:");
  lcd.print((int)level);
  lcd.print("cm ");
  lcd.print(pumpON ? "ON" : "OFF");

  if (manualDrain) lcd.print(" W");

  /* ===== BLYNK ===== */
  Blynk.virtualWrite(V0, (int)tds);
  Blynk.virtualWrite(V1, status);
  Blynk.virtualWrite(V2, (int)level);
  Blynk.virtualWrite(V3, pumpON ? 1 : 0);

  /* ===== SERIAL ===== */
  Serial.print("TDS:");
  Serial.print(tds, 0);
  Serial.print("ppm | Level:");
  Serial.print(level, 1);
  Serial.print("cm | Pump:");
  Serial.println(pumpON ? "ON" : "OFF");
}

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);

  pinMode(LED_GREEN, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_RED, OUTPUT);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  pinMode(PUMP_RELAY, OUTPUT);
  digitalWrite(PUMP_RELAY, LOW); // tắt bơm ban đầu

  Wire.begin(8, 9);
  lcd.init();
  lcd.backlight();

  lcd.print("Water Monitor");
  delay(1500);
  lcd.clear();

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  timer.setInterval(1500L, readSensors);
}

void loop() {
  Blynk.run();
  timer.run();
}
