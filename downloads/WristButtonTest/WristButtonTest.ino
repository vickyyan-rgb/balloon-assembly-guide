#include <Arduino.h>

// 1st press: clockwise (in1, same polarity as remote Up) for runMs.
// 2nd press: counter-clockwise (in2) for the same time, so the tether comes back.
// Pressing again while it is still turning reverses right away by the time it actually ran.
constexpr int button = 32;
constexpr int in1 = A1;
constexpr int in2 = A0;
constexpr int pwm = 102;                // 40 percent PWM
constexpr unsigned long runMs = 500;    // how long one press turns
bool rawPressed, stablePressed;
bool out = false;                       // true after the 1st press: next press turns back
int running = 0;                        // 1 = in1 (clockwise), -1 = in2 (counter-clockwise)
unsigned long changedAt, startedAt, runFor, turnedMs = 0;

void stopMotor(unsigned long now) {
  if (running) {
    unsigned long ran = min(now - startedAt, runFor);
    if (running == 1) turnedMs += ran;
    else turnedMs -= min(ran, turnedMs);
  }
  analogWrite(in1, 0);
  analogWrite(in2, 0);
  running = 0;
}

void startMotor(int dir, unsigned long ms, unsigned long now) {
  if (!ms) return;
  analogWrite(dir == 1 ? in1 : in2, pwm);
  running = dir;
  runFor = ms;
  startedAt = now;
}

void setup() {
  pinMode(button, INPUT_PULLUP);
  pinMode(in1, OUTPUT);
  pinMode(in2, OUTPUT);
  digitalWrite(in1, LOW);
  digitalWrite(in2, LOW);
  rawPressed = stablePressed = digitalRead(button) == LOW;
  changedAt = millis();
}

void loop() {
  unsigned long now = millis();
  bool pressed = digitalRead(button) == LOW;
  if (pressed != rawPressed) {
    rawPressed = pressed;
    changedAt = now;
  }
  if (running && now - startedAt >= runFor) stopMotor(now);
  if (now - changedAt >= 30 && stablePressed != rawPressed) {
    stablePressed = rawPressed;
    if (stablePressed) {
      bool wasRunning = running != 0;
      stopMotor(now);
      if (wasRunning) delay(100);       // let it stop before turning the other way
      now = millis();
      out = !out;
      if (out) startMotor(1, runMs - min(turnedMs, runMs), now);  // clockwise, as before
      else startMotor(-1, turnedMs, now);                          // counter-clockwise back
    }
  }
}
