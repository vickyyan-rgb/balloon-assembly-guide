#include <Arduino.h>

constexpr int button = 32;
constexpr int in1 = A1;
constexpr int in2 = A0;
bool rawPressed, stablePressed, running = false;
unsigned long changedAt, startedAt;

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
  if (running && now - startedAt >= 500) {
    analogWrite(in1, 0);
    running = false;
  }
  if (now - changedAt >= 30 && stablePressed != rawPressed) {
    stablePressed = rawPressed;
    if (stablePressed && !running) {
      analogWrite(in1, 102); // 40 percent PWM, same polarity as remote Up
      running = true;
      startedAt = now;
    }
  }
}
