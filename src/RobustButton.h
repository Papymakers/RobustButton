// =============================================================================
// RobustButton.h — Robust push-button for electrically noisy environments
//
// Handles TWO distinct problems that most debouncers ignore:
//
//   1) MECHANICAL BOUNCE — the contacts bounce for a few ms on press.
//   2) ELECTROMAGNETIC INTERFERENCE — a transient pulse (a relay or contactor
//      switching, a motor starting, an electricity meter's tariff changeover)
//      couples a spurious edge onto the line while NOBODY pressed anything.
//
// A hardware RC capacitor smooths mechanical bounce but does NOT distinguish a
// real press from a disturbance: it slows the transient down, it does not
// identify it. A sufficiently energetic EMI pulse passes straight through.
//
// This software filter asks a different question: "does the level PERSIST?"
// A real press lasts (tens of ms, the finger stays down); a transient is
// fleeting. By requiring the active level to still be present after a
// confirmation delay, every transient is rejected by nature, whatever its
// energy.
//
// Pattern (temporal discrimination, non-blocking):
//   - The ISR does NOTHING but set a flag + timestamp. No processing, no I2C,
//     no serial, no logic inside the interrupt. This is the golden rule.
//   - update(), called from loop(), waits the confirmation delay then RE-READS
//     the pin. Active level confirmed -> real press. Otherwise -> transient,
//     ignored (and counted, useful to diagnose a noisy environment).
//
// MIT License — Denis Mattera (Papy Makers)
// A French-commented copy is provided as documentation: RobustButton.fr.h.txt
// =============================================================================

#pragma once
#include <Arduino.h>

class RobustButton {
public:
  // activeLow = true  : button between the pin and GND, internal pull-up (default)
  // activeLow = false : button between the pin and VCC, external pull-down required
  RobustButton(uint8_t pin, bool activeLow = true)
    : _pin(pin), _activeLow(activeLow) {}

  // Call from setup(). Configures the pin and attaches the interrupt.
  // useInterrupt = false : pure polling mode (no ISR), for pins without
  //                        interrupt support or if you prefer avoiding ISRs.
  void begin(bool useInterrupt = true) {
    pinMode(_pin, _activeLow ? INPUT_PULLUP : INPUT);
    _lastLevel = _rawActive();
    _useInterrupt = useInterrupt;
    if (_useInterrupt) {
      attachInterruptArg(digitalPinToInterrupt(_pin),
                         _isrTrampoline, this,
                         _activeLow ? FALLING : RISING);
    }
  }

  // Call on every loop() iteration. Non-blocking.
  // Returns true ONCE, at the moment a press is confirmed.
  bool update() {
    bool justPressed = false;
    const unsigned long now = millis();

    // Candidate source: either the ISR raised the flag, or (polling mode)
    // we detect an active edge by direct reading.
    bool candidate = false;
    if (_useInterrupt) {
      noInterrupts();
      candidate = _isrFlag;
      _isrFlag  = false;
      interrupts();
    } else {
      bool level = _rawActive();
      if (level && !_lastLevel) candidate = true;
      _lastLevel = level;
    }

    // New candidate -> arm the confirmation window
    if (candidate && !_pending) {
      _pending      = true;
      _pendingStart = now;
    }

    // Confirmation window elapsed -> RE-READ the pin
    if (_pending && (now - _pendingStart >= _confirmMs)) {
      _pending = false;
      if (_rawActive()) {
        // Active level still present -> real press
        if (now - _lastAcceptedMs >= _debounceMs) {
          _lastAcceptedMs = now;
          justPressed = true;
        }
      } else {
        // The level vanished -> it was a transient (EMI glitch)
        _glitchCount++;
      }
    }

    return justPressed;
  }

  // Direct read of the current level (mechanical bounce simply filtered)
  bool isPressed() const { return _rawActive(); }

  // Number of glitches rejected since boot (environment diagnostics)
  uint32_t glitchCount() const { return _glitchCount; }
  void     resetGlitchCount()  { _glitchCount = 0; }

  // Settings (before or during operation)
  void setConfirmMs(uint16_t ms)  { _confirmMs  = ms; }  // confirmation window
  void setDebounceMs(uint16_t ms) { _debounceMs = ms; }  // anti-repeat interval

private:
  uint8_t  _pin;
  bool     _activeLow;
  bool     _useInterrupt   = true;

  volatile bool _isrFlag   = false;
  bool     _pending        = false;
  unsigned long _pendingStart   = 0;
  unsigned long _lastAcceptedMs = 0;
  bool     _lastLevel      = false;
  uint32_t _glitchCount    = 0;

  uint16_t _confirmMs      = 30;   // minimum duration of a real press (ms)
  uint16_t _debounceMs     = 50;   // minimum interval between accepted presses

  // "Active" level, accounting for active-low / active-high logic
  bool _rawActive() const {
    bool raw = digitalRead(_pin);
    return _activeLow ? (raw == LOW) : (raw == HIGH);
  }

  // ISR trampoline: the interrupt ONLY sets the flag + timestamp.
  // No logic, no peripheral access — that is the golden rule.
  static void IRAM_ATTR _isrTrampoline(void* arg) {
    RobustButton* self = static_cast<RobustButton*>(arg);
    self->_isrFlag = true;
  }
};
