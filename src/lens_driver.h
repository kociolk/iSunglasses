#pragma once

#include <Arduino.h>
#include <esp_timer.h>
#include "config.h"

enum class DriveMode : uint8_t {
  ACTIVE_DISCHARGE = 0, // ENA=HIGH, PWM on IN1/IN2 (active brake discharges LCD in off-time)
  ENA_COAST = 1         // PWM on ENA, polarity flip on IN1/IN2 (Hi-Z off-time)
};

struct LensConfig {
  bool enabled = true;
  uint8_t tintPct = 0; // User slider 0..100%
  uint32_t pwmFreqHz = PWM_FREQ_DEFAULT_HZ;
  uint16_t acFreqHz = AC_FREQ_DEFAULT_HZ;
  DriveMode driveMode = DriveMode::ACTIVE_DISCHARGE;
  uint8_t maxDutyPct = MAX_DUTY_DEFAULT_PCT;
  uint16_t timeoutMin = TIMEOUT_MIN_DEFAULT;
};

struct LensStatus {
  LensConfig config;
  uint8_t effectiveDutyPct = 0; // Actual applied PWM duty after ramp & maxDuty cap
  uint8_t rampedTintPct = 0;    // Current smoothed tint 0..100%
  bool polarityPositive = true; // Current AC half-cycle polarity
  bool outputActive = false;    // True when bridge is actively driving LCD
  bool timedOut = false;        // True if auto-shutoff triggered
  bool watchdogTripped = false; // True if AC timer watchdog triggered
  uint32_t remainingSec = 0;    // Remaining seconds before auto-shutoff
  uint32_t cycleCount = 0;      // Completed full (+ / -) AC cycles
};

class LensDriver {
public:
  bool begin();
  void end();

  // Thread-safe setters (queued and applied cleanly at full AC cycle boundary)
  void setTint(uint8_t tintPct);
  void updateConfig(const LensConfig &newConfig);
  void applyPartialConfig(int tintPct, int enabled, int32_t pwmFreqHz, int32_t acFreqHz,
                          int driveMode, int maxDutyPct, int timeoutMin);
  void emergencyStop();

  // Watchdog / periodic safety check to call from loop()
  void checkSafety();

  LensStatus getStatus() const;

private:
  static void onAcTimerThunk(void *arg);
  void handleAcHalfCycle();

  void attachPwmForMode(DriveMode mode, uint32_t pwmFreqHz);
  void detachAllPwmAndZero();
  void applyZeroOutputs(bool disableBridge);
  void applyPolarityOutput(bool positive, uint32_t dutyTicks, DriveMode mode);
  uint32_t computeDutyTicks(uint8_t tintPct, uint8_t maxDutyPct) const;

  mutable portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
  esp_timer_handle_t _acTimer = nullptr;

  // Pending configuration written by API/UI, latched on full AC cycle start
  LensConfig _pending;
  bool _hasPending = false;
  bool _clearSafetyFlagsOnUpdate = false;

  // Active configuration locked for the duration of a full (+ / -) AC cycle
  LensConfig _active;
  DriveMode _hwAttachedMode = DriveMode::ACTIVE_DISCHARGE;
  uint32_t _hwPwmFreqHz = 0;
  uint16_t _hwAcFreqHz = 0;
  bool _pwmAttached = false;

  // AC half-cycle & burn-in protection runtime state
  bool _nextHalfNegative = false; // false => (+), true => (-)
  uint8_t _rampedTintPct = 0;
  uint8_t _cycleEffectiveDutyPct = 0;
  uint32_t _cycleDutyTicks = 0;
  bool _cycleOutputActive = false;
  bool _wasDischarged = true;

  bool _timedOut = false;
  bool _watchdogTripped = false;
  uint32_t _activeStartMs = 0;
  uint32_t _lastTimerTickMs = 0;
  uint32_t _cycleCount = 0;
};
