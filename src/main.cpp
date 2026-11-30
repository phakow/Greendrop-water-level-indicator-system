/*
 * GreenDrop - Water Level Alarm (C++ / PlatformIO version)
 * Board: Arduino Nano (ATmega328P)
 *
 * Same logic as the .ino sketch, written as a standard C++ source file.
 * Build and upload with PlatformIO:  pio run -t upload
 */
#if defined(__has_include)
#  if __has_include(<Arduino.h>)
#    include <Arduino.h>   // Arduino core API
#  else
// Allow editor IntelliSense to parse this file when the Arduino include path
// is unavailable. PlatformIO builds should find and include Arduino.h above.
// Provide the fixed-width types needed by this sketch without relying on
// system headers when IntelliSense has no configured include path.
typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
static constexpr uint8_t LOW = 0;
static constexpr uint8_t HIGH = 1;
static constexpr uint8_t INPUT_PULLUP = 2;
static constexpr uint8_t OUTPUT = 1;
void pinMode(uint8_t pin, uint8_t mode);
int digitalRead(uint8_t pin);
void digitalWrite(uint8_t pin, uint8_t value);
unsigned long millis();
#  endif
#else
#  include <Arduino.h>
#endif


// ===================== PIN CONFIGURATION =====================
const uint8_t PIN_HALF   = 2;   // 500L float switch
const uint8_t PIN_FULL   = 3;   // 1000L float switch
const uint8_t PIN_BUZZER = 8;   // Active buzzer

// ===================== SETTINGS (EDIT THESE) =====================
// Half-full notification (500L)
const uint8_t  HALF_BEEP_COUNT = 3;     // number of beeps
const uint16_t HALF_BEEP_ON_MS  = 300;  // beep length (ms)
const uint16_t HALF_BEEP_OFF_MS = 200;  // gap between beeps (ms)

// Full alarm (1000L)
const uint16_t FULL_ALARM_ON_MS  = 200; // pulse length (ms)
const uint16_t FULL_ALARM_OFF_MS = 200; // pause between pulses (ms)

// Debounce: a switch state must stay unchanged this long to be accepted.
// Raise it if waves still cause false alarms (e.g. 3000 = 3 seconds).
const uint16_t DEBOUNCE_MS = 2000;

// ===================== DEBOUNCED INPUT HELPER =====================
struct DebouncedInput {
  uint8_t       pin;
  bool          rawLast;        // last raw reading
  bool          stableState;    // accepted (filtered) state: true = water reached
  unsigned long lastChangeTime; // when the raw reading last changed
};

DebouncedInput halfSwitch = {PIN_HALF, false, false, 0};
DebouncedInput fullSwitch = {PIN_FULL, false, false, 0};

// Reads the pin and updates the filtered state. Returns the stable state.
// Float switch to GND + INPUT_PULLUP: LOW means "water has reached the switch".
bool updateDebounce(DebouncedInput &in) {
  bool raw = (digitalRead(in.pin) == LOW);

  if (raw != in.rawLast) {          // reading changed -> restart the timer
    in.rawLast = raw;
    in.lastChangeTime = millis();
  }

  // Reading has stayed the same long enough -> accept it
  if ((millis() - in.lastChangeTime) >= DEBOUNCE_MS) {
    in.stableState = raw;
  }
  return in.stableState;
}

// ===================== BUZZER STATE =====================
// Half-full beep sequence (non-blocking)
bool          halfNotified   = false; // true once the 3 beeps were started
bool          halfBeeping    = false; // sequence currently running
bool          halfBuzzerOn   = false;
uint8_t       halfBeepsDone  = 0;
unsigned long halfPhaseStart = 0;

// Full alarm (non-blocking)
bool          fullAlarmActive = false;
bool          fullBuzzerOn    = false;
unsigned long fullPhaseStart  = 0;

void buzzer(bool on) {
  digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
}

// ===================== 1000L FULL ALARM =====================
void runFullAlarm(unsigned long now) {
  if (!fullAlarmActive) {           // alarm just started: begin with a pulse
    fullAlarmActive = true;
    fullBuzzerOn    = true;
    fullPhaseStart  = now;
    buzzer(true);
    return;
  }

  unsigned long limit = fullBuzzerOn ? FULL_ALARM_ON_MS : FULL_ALARM_OFF_MS;
  if (now - fullPhaseStart >= limit) {  // time to toggle
    fullBuzzerOn   = !fullBuzzerOn;
    fullPhaseStart = now;
    buzzer(fullBuzzerOn);
  }
}

void stopFullAlarm() {
  if (fullAlarmActive) {
    fullAlarmActive = false;
    fullBuzzerOn    = false;
    buzzer(false);
  }
}

// ===================== 500L HALF-FULL BEEPS =====================
void startHalfBeeps(unsigned long now) {
  halfBeeping    = true;
  halfBeepsDone  = 0;
  halfBuzzerOn   = true;
  halfPhaseStart = now;
  buzzer(true);
}

void stopHalfBeeps() {
  halfBeeping  = false;
  halfBuzzerOn = false;
  buzzer(false);
}

void runHalfBeeps(unsigned long now) {
  if (!halfBeeping) return;

  if (halfBuzzerOn) {
    // Beep is on; turn it off when its time is up
    if (now - halfPhaseStart >= HALF_BEEP_ON_MS) {
      halfBuzzerOn = false;
      halfBeepsDone++;
      halfPhaseStart = now;
      buzzer(false);

      if (halfBeepsDone >= HALF_BEEP_COUNT) {  // all beeps finished
        halfBeeping = false;
      }
    }
  } else {
    // Gap between beeps; start the next beep when the gap is over
    if (now - halfPhaseStart >= HALF_BEEP_OFF_MS) {
      halfBuzzerOn   = true;
      halfPhaseStart = now;
      buzzer(true);
    }
  }
}

// ===================== SETUP =====================
void setup() {
  pinMode(PIN_HALF, INPUT_PULLUP);
  pinMode(PIN_FULL, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  buzzer(false);

  // Start with "not triggered" so a tank already at 500L/1000L at power-up
  // is still announced after the debounce time.
  unsigned long now = millis();
  halfSwitch.lastChangeTime = now;
  fullSwitch.lastChangeTime = now;
}

// ===================== MAIN LOOP =====================
void loop() {
  unsigned long now = millis();

  bool halfReached = updateDebounce(halfSwitch);
  bool fullReached = updateDebounce(fullSwitch);

  // --- Re-arm the half notification once water drops below 500L ---
  if (!halfReached) {
    halfNotified = false;
    if (halfBeeping) stopHalfBeeps();   // cancel if water dropped mid-beep
  }

  // --- Priority 1: 1000L alarm overrides everything ---
  if (fullReached) {
    if (halfBeeping) stopHalfBeeps();   // silence any half-full beeps
    runFullAlarm(now);
    return;
  }
  stopFullAlarm();

  // --- Priority 2: 500L notification (once per fill) ---
  if (halfReached && !halfNotified) {
    halfNotified = true;
    startHalfBeeps(now);
  }
  runHalfBeeps(now);
}