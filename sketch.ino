
#define BLYNK_PRINT Serial

#define BLYNK_TEMPLATE_ID "TMPL3IH1OQWSB"
#define BLYNK_TEMPLATE_NAME "SEVM"
#define BLYNK_AUTH_TOKEN "your_auth_token"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Wire.h>
#include <DHT.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <LiquidCrystal_I2C.h>

// Pin configuration
#define VOLTAGE 34
#define CURRENT 35
#define LOAD 32
#define DHTPIN 4
#define BUZZER 25
#define PARKING 26
#define CHARGING 27
#define GREEN 18
#define YELLOW 19
#define RED 23

DHT dht(DHTPIN, DHT22);
Adafruit_MPU6050 mpu;
LiquidCrystal_I2C lcd(0x27, 16, 2);
BlynkTimer timer;
int driverScore = 100;
String previousDrivingStatus = "";

bool mpuOK;
bool theft = false;

unsigned long lastReconnect = 0;

// Main EV monitoring function
void monitorEV() {

  float voltage = analogRead(VOLTAGE) * 60.0 / 4095;
  int batteryPercent = constrain(
  (int)((voltage - 40.0) * 100.0 / 14.0),
  0, 100
);
  float current = analogRead(CURRENT) * 20.0 / 4095;
  float load = analogRead(LOAD) * 100.0 / 4095;
  float temp = dht.readTemperature();

  bool parked = digitalRead(PARKING) == LOW;
  bool charging = digitalRead(CHARGING) == LOW;

  float ax = 0, ay = 0;

  if (mpuOK) {
    sensors_event_t a, g, t;
    mpu.getEvent(&a, &g, &t);

    ax = a.acceleration.x;
    ay = a.acceleration.y;
  }

  String status = "NORMAL";
  bool danger = false;
  bool warning = false;

  // MODULE 1: EV CHARGING MONITORING

  if (charging) {

    if (isnan(temp)) {
      status = "TEMP ERROR";
      warning = true;
    }
    else if (temp > 45) {
      status = "OVERHEAT";
      danger = true;
    }
    else if (current > 15) {
      status = "OVERCURRENT";
      danger = true;
    }
    else if (voltage > 55) {
      status = "OVERVOLTAGE";
      danger = true;
    }
    else if (voltage < 40) {
      status = "LOW VOLTAGE";
      warning = true;
    }
    else {
      status = "CHARGING";
    }
  }

  // MODULE 2: DRIVER BEHAVIOUR

  else if (!parked && mpuOK) {

    if (ax > 3) {
      status = "HARD ACCEL";
      warning = true;
    }
    else if (ax < -3) {
      status = "HARD BRAKE";
      warning = true;
    }
    else if (load > 80) {
      status = "HIGH LOAD";
      warning = true;
    }
    else {
      status = "SAFE DRIVING";
    }
  }

  // MODULE 3: ANTI-THEFT SYSTEM

  if (parked) {

    if (mpuOK && (abs(ax) > 2 || abs(ay) > 2)) {
      theft = true;
    }

    if (theft) {
      status = "THEFT ALERT";
      danger = true;
    }
    else if (!charging && !danger && !warning) {
      status = "SECURITY ON";
    }
  }
  else {
    theft = false;
  }

  // Sensor failure detection

  if (!mpuOK && !danger) {
    status = "MPU ERROR";
    warning = true;
  }

  // LED indications

  digitalWrite(GREEN, !danger && !warning);
  digitalWrite(YELLOW, warning && !danger);
  digitalWrite(RED, danger);

  // Buzzer control

  if (danger) {
    tone(BUZZER, 1000);
  }
  else {
    noTone(BUZZER);
  }

  // LCD display

  lcd.setCursor(0, 0);
  lcd.print("                ");
  lcd.setCursor(0, 0);
  lcd.print(status);

  lcd.setCursor(0, 1);
  lcd.print("                ");
  lcd.setCursor(0, 1);
  lcd.print(voltage, 1);
  lcd.print("V ");
  lcd.print(current, 1);
  lcd.print("A");

  // Serial Monitor

  Serial.println("-----------------------");

  Serial.print("Parking Switch: ");
  Serial.println(parked ? "ON" : "OFF");

  Serial.print("Charging Switch: ");
  Serial.println(charging ? "ON" : "OFF");

  Serial.print("Voltage: ");
  Serial.print(voltage);
  Serial.println(" V");

  Serial.print("Current: ");
  Serial.print(current);
  Serial.println(" A");

  Serial.print("Temperature: ");
  Serial.print(temp);
  Serial.println(" C");

  Serial.print("Motor Load: ");
  Serial.print(load);
  Serial.println(" %");

  Serial.print("Acceleration X: ");
  Serial.print(ax);
  Serial.println(" m/s2");

  Serial.print("WiFi: ");
  Serial.println(WiFi.status() == WL_CONNECTED
                 ? "ONLINE" : "OFFLINE");

  Serial.print("Blynk: ");
  Serial.println(Blynk.connected()
                 ? "CONNECTED" : "DISCONNECTED");

  Serial.print("Status: ");
  Serial.println(status);
  String chargingStatus = "NOT CHARGING";

if (charging) {
  if (isnan(temp)) {
    chargingStatus = "SENSOR ERROR";
  }
  else if (temp > 45) {
    chargingStatus = "TEMPERATURE FAULT";
  }
  else if (current > 15) {
    chargingStatus = "CURRENT FAULT";
  }
  else if (voltage > 55 || voltage < 40) {
    chargingStatus = "VOLTAGE FAULT";
  }
  else if (batteryPercent >= 100) {
    chargingStatus = "FULLY CHARGED";
  }
  else {
    chargingStatus = "CHARGING";
  }
}
if (!parked && !charging && mpuOK) {
  if (status != previousDrivingStatus) {
    if (status == "HARD ACCEL") {
      driverScore -= 5;
    }
    else if (status == "HARD BRAKE") {
      driverScore -= 5;
    }
    else if (status == "HIGH LOAD") {
      driverScore -= 10;
    }
  }

  driverScore = constrain(driverScore, 0, 100);
  previousDrivingStatus = status;
}
else {
  previousDrivingStatus = "";
}

  if (Blynk.connected()) {

    Blynk.virtualWrite(V0, voltage);
    Blynk.virtualWrite(V1, current);

    if (!isnan(temp)) {
      Blynk.virtualWrite(V2, temp);
    }

    Blynk.virtualWrite(V3, load);
    Blynk.virtualWrite(V4, ax);
    Blynk.virtualWrite(V5, status);
    Blynk.virtualWrite(V6, theft ? 1 : 0);
    Blynk.virtualWrite(V7, parked ? 1 : 0);
    Blynk.virtualWrite(V8, charging ? 1 : 0);
    Blynk.virtualWrite(V9, batteryPercent);
    Blynk.virtualWrite(V10, chargingStatus);
    Blynk.virtualWrite(V11, driverScore);
  }
}

// Setup function

void setup() {

  Serial.begin(115200);
  Wire.begin(21, 22);

  dht.begin();
  mpuOK = mpu.begin();

  lcd.init();
  lcd.backlight();

  pinMode(PARKING, INPUT_PULLUP);
  pinMode(CHARGING, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  pinMode(GREEN, OUTPUT);
  pinMode(YELLOW, OUTPUT);
  pinMode(RED, OUTPUT);

  lcd.setCursor(0, 0);
  lcd.print("SMART EV SYSTEM");

  lcd.setCursor(0, 1);
  lcd.print("Initializing...");

  Serial.println("SMART EV MONITORING SYSTEM");

  // Non-blocking WiFi initialization

  Blynk.begin(BLYNK_AUTH_TOKEN, "Wokwi-GUEST", "");
  Blynk.config(BLYNK_AUTH_TOKEN);

  timer.setInterval(2000L, monitorEV);

  delay(2000);
  lcd.clear();
}

// Main loop

void loop() {
  Blynk.run();
  timer.run();
}
