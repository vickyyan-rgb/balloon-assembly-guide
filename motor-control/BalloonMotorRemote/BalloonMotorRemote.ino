#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include "page.h"

constexpr uint8_t in1 = A1, in2 = A0;
constexpr uint8_t button = 32;           // Existing normally-open wrist button to GND
constexpr bool clockwiseUsesIn1 = true;  // Calibrate facing the output shaft
WebServer server(80);
SemaphoreHandle_t lock;

enum Source : uint8_t { NONE, WEB, BUTTON };
int direction = 0;                       // -1 clockwise (up), 1 counter-clockwise (down), 0 stopped
Source source = NONE;
uint32_t startedAt = 0, endsAt = 0, stoppedAt = 0;

// Motor always runs at full speed (100 % duty).
// Time last set on the web page; the wrist button uses it too (default 0.5 s).
constexpr int fullPwm = 100;
int buttonPwm = fullPwm, buttonMs = 500;

// Wrist button: 1st press turns clockwise (same polarity as before),
// 2nd press turns counter-clockwise for the time that actually ran.
bool buttonOut = false;                  // true after the 1st press
int32_t reeledMs = 0;                    // clockwise button time not yet returned
int pendingDir = 0, pendingPwm = 0;      // queued button move, started after a 250 ms pause
uint32_t pendingMs = 0;

void drive(int dir, int pwmPercent) {
  uint8_t on = ((dir == -1) == clockwiseUsesIn1) ? in1 : in2;
  ledcWrite(on == in1 ? in2 : in1, 0);
  ledcWrite(on, pwmPercent * 255 / 100);
}

void stopLocked() {
  if (direction && source == BUTTON) {
    uint32_t ran = millis() - startedAt, length = endsAt - startedAt;
    if (ran > length) ran = length;
    reeledMs += direction == -1 ? int32_t(ran) : -int32_t(ran);
    if (reeledMs < 0) reeledMs = 0;
  }
  ledcWrite(in1, 0);
  ledcWrite(in2, 0);
  if (direction) stoppedAt = millis();
  direction = 0;
  source = NONE;
}

void startLocked(int dir, uint32_t ms, int pwmPercent, Source from) {
  if (!dir || !ms || pwmPercent < 1) return;
  direction = dir;
  source = from;
  startedAt = millis();
  endsAt = startedAt + ms;
  drive(dir, pwmPercent);
}

void buttonPressedLocked() {
  stopLocked();                          // a press also ends a web move
  pendingDir = 0;
  pendingPwm = buttonPwm;
  if (!buttonOut) {                      // 1st press: clockwise
    buttonOut = true;
    int32_t ms = buttonMs - reeledMs;
    if (ms > 0) { pendingDir = -1; pendingMs = ms; }
  } else {                               // 2nd press: counter-clockwise, same amount back
    buttonOut = false;
    if (reeledMs > 0) { pendingDir = 1; pendingMs = reeledMs; }
  }
}

// Runs every 10 ms, independent of HTTP parsing or a slow browser.
void motorWatch(void*) {
  int raw = digitalRead(button), stable = raw;   // a button held at boot is ignored
  uint32_t changedAt = millis();
  for (;;) {
    int reading = digitalRead(button);
    if (reading != raw) { raw = reading; changedAt = millis(); }
    xSemaphoreTake(lock, portMAX_DELAY);
    if (millis() - changedAt >= 30 && stable != raw) {
      stable = raw;
      if (stable == LOW) buttonPressedLocked();
    }
    // Web moves also stop if the phone leaves the Wi-Fi; button moves do not need a phone.
    if (direction && (int32_t(millis() - endsAt) >= 0 ||
        (source == WEB && WiFi.softAPgetStationNum() == 0))) stopLocked();
    if (pendingDir && !direction && millis() - stoppedAt >= 250) {
      startLocked(pendingDir, pendingMs, pendingPwm, BUTTON);
      pendingDir = 0;
    }
    xSemaphoreGive(lock);
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

int numberArg(const char* key, int maximum) {
  String s = server.arg(key);
  if (!s.length() || s.length() > 5) return -1;
  for (char c : s) if (c < '0' || c > '9') return -1;
  int v = s.toInt();
  return v <= maximum ? v : -1;
}

bool readSettings(int& pwm, int& ms) {
  pwm = fullPwm;                         // speed is fixed at max
  ms = numberArg("ms", 25000);
  return ms >= 0;
}

void moveMotor() {
  int pwm, ms;
  String which = server.arg("dir");
  if (!readSettings(pwm, ms) || (which != "down" && which != "up")) {
    server.send(400, "text/plain", "Invalid settings"); return;
  }
  xSemaphoreTake(lock, portMAX_DELAY);
  buttonPwm = pwm; buttonMs = ms;
  bool ready = !direction && !pendingDir && millis() - stoppedAt >= 250;
  if (ready && ms > 0) startLocked(which == "down" ? 1 : -1, ms, pwm, WEB);
  xSemaphoreGive(lock);
  server.send(ready ? 200 : 409, "text/plain", ready ? "OK" : "Busy");
}

void saveSettings() {
  int pwm, ms;
  if (!readSettings(pwm, ms)) { server.send(400, "text/plain", "Invalid settings"); return; }
  xSemaphoreTake(lock, portMAX_DELAY);
  buttonPwm = pwm; buttonMs = ms;
  xSemaphoreGive(lock);
  server.send(200, "text/plain", "OK");
}

void sendState() {
  xSemaphoreTake(lock, portMAX_DELAY);
  String json = String("{\"dir\":") + direction +
    ",\"src\":\"" + (source == BUTTON ? "button" : source == WEB ? "web" : "none") +
    "\",\"next\":\"" + (buttonOut ? "ccw" : "cw") +
    "\",\"speed\":" + buttonPwm + ",\"ms\":" + buttonMs + "}";
  xSemaphoreGive(lock);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  pinMode(button, INPUT_PULLUP);
  pinMode(in1, OUTPUT); pinMode(in2, OUTPUT);
  digitalWrite(in1, LOW); digitalWrite(in2, LOW);
  if (!ledcAttach(in1, 20000, 8) || !ledcAttach(in2, 20000, 8)) return;
  lock = xSemaphoreCreateMutex();
  if (!lock) { Serial.println("Motor lock failed"); return; }
  IPAddress address(192, 168, 4, 1);
  if (!WiFi.mode(WIFI_AP) ||
      !WiFi.softAPConfig(address, address, IPAddress(255, 255, 255, 0)) ||
      !WiFi.softAP("Balloon-Motor", "PebbleRun27")) {
    Serial.println("Balloon-Motor Wi-Fi startup failed");
    return;
  }
  if (xTaskCreate(motorWatch, "motor-watch", 4096, nullptr, 3, nullptr) != pdPASS) return;
  server.on("/", HTTP_GET, [](){server.send_P(200,"text/html; charset=utf-8",page);});
  server.on("/move", HTTP_POST, moveMotor);
  server.on("/settings", HTTP_POST, saveSettings);
  server.on("/stop", HTTP_POST, [](){
    xSemaphoreTake(lock, portMAX_DELAY); stopLocked(); pendingDir = 0; xSemaphoreGive(lock);
    server.send(200,"text/plain","OK");
  });
  server.on("/reset", HTTP_POST, [](){       // balloon is back at the start: next press is clockwise
    xSemaphoreTake(lock, portMAX_DELAY);
    stopLocked(); pendingDir = 0; buttonOut = false; reeledMs = 0;
    xSemaphoreGive(lock);
    server.send(200,"text/plain","OK");
  });
  server.on("/state", HTTP_GET, sendState);
  server.begin();
  Serial.print("Balloon-Motor ready: http://"); Serial.println(WiFi.softAPIP());
}
void loop() { server.handleClient(); delay(2); }
