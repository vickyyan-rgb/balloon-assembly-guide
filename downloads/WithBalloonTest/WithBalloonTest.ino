#include <Arduino.h>

// WithBalloonTest - based on WristButtonTest.
// One button press runs: clockwise at full speed 15 s -> stop 8 s -> counterclockwise full speed 15 s -> stop.
// Wiring is identical to WristButtonTest:
//   A1/GPIO25 -> DRV8833 AIN1, A0/GPIO26 -> DRV8833 AIN2, NO button GPIO32 -> GND.
// Clockwise (viewed from the output shaft) = in1 driven, same polarity as remote "Up".
// If the direction is reversed, swap AOUT1/AOUT2 or swap the in1/in2 pins below.
// Button presses during a running sequence are ignored.

constexpr int button = 32;
constexpr int in1 = A1;
constexpr int in2 = A0;

constexpr unsigned long debounceMs = 30;
constexpr unsigned long clockwiseMs = 15000;
constexpr unsigned long pauseMs = 8000;
constexpr unsigned long counterclockwiseMs = 15000;

enum Phase { IDLE, CLOCKWISE, PAUSE, COUNTERCLOCKWISE };

Phase phase = IDLE;
bool rawPressed, stablePressed;
unsigned long changedAt, phaseStartedAt;

void motorStop() {
  digitalWrite(in1, LOW);
  digitalWrite(in2, LOW);
}

void motorClockwise() {      // full speed: 100% duty
  digitalWrite(in2, LOW);
  digitalWrite(in1, HIGH);
}

void motorCounterclockwise() {
  digitalWrite(in1, LOW);
  digitalWrite(in2, HIGH);
}

void enterPhase(Phase next, unsigned long now) {
  phase = next;
  phaseStartedAt = now;
  switch (next) {
    case CLOCKWISE:        motorClockwise();        break;
    case COUNTERCLOCKWISE: motorCounterclockwise(); break;
    default:               motorStop();             break;
  }
}

void setup() {
  pinMode(button, INPUT_PULLUP);
  pinMode(in1, OUTPUT);
  pinMode(in2, OUTPUT);
  motorStop();
  rawPressed = stablePressed = digitalRead(button) == LOW;
  changedAt = millis();
}

void loop() {
  unsigned long now = millis();

  // Debounce the button
  bool pressed = digitalRead(button) == LOW;
  if (pressed != rawPressed) {
    rawPressed = pressed;
    changedAt = now;
  }
  if (now - changedAt >= debounceMs && stablePressed != rawPressed) {
    stablePressed = rawPressed;
    if (stablePressed && phase == IDLE) {
      enterPhase(CLOCKWISE, now);
    }
  }

  // Run the timed sequence
  unsigned long elapsed = now - phaseStartedAt;
  switch (phase) {
    case CLOCKWISE:
      if (elapsed >= clockwiseMs) enterPhase(PAUSE, now);
      break;
    case PAUSE:
      if (elapsed >= pauseMs) enterPhase(COUNTERCLOCKWISE, now);
      break;
    case COUNTERCLOCKWISE:
      if (elapsed >= counterclockwiseMs) enterPhase(IDLE, now);
      break;
    default:
      break;
  }
}
