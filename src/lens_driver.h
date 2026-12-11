#pragma once

#include <Arduino.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"

enum class CurveMode : uint8_t {
  LINEAR_PHASE = 0, // Slider 0..100% maps linearly to phase shift 0..maxPhaseDeg
  LINEAR_RMS = 1    // Slider 0..100% maps linearly to relative V_RMS (phase ~ pct^2)
};

struct LensConfig {
  bool enabled = true;
  uint8_t tintPct = 0; // User slider 0..100%
  uint16_t carrierFreqHz = CARRIER_FREQ_DEFAULT_HZ;
  uint8_t maxPhaseDeg = MAX_PHASE_DEFAULT_DEG;
  CurveMode curveMode = CurveMode::LINEAR_PHASE;
  uint16_t timeoutMin = TIMEOUT_MIN_DEFAULT;
};

struct LensStatus {
  LensConfig config;
  uint16_t phaseDeciDeg = 0;    // Current applied phase shift in 0.1 deg (0..1800)
  uint16_t rmsMilliPct = 0;     // Current relative V_RMS/V_pk in 0.1% (0..1000)
  uint8_t rampedTintPct = 0;    // Current smoothed tint 0..100%
  bool outputActive = false;    // True when bridge is actively driving LCD
  bool timedOut = false;        // True if auto-shutoff triggered
  bool watchdogTripped = false; // True if control timer watchdog triggered
  uint32_t remainingSec = 0;    // Remaining seconds before auto-shutoff
  uint32_t cycleCount = 0;      // Completed full AC carrier cycles
};

class LensDriver {
public:
  bool begin();
  void end();

  // Thread-safe setters (queued and applied cleanly by control timer)
  void setTint(uint8_t tintPct);
  void updateConfig(const LensConfig &newConfig);
  void applyPartialConfig(int tintPct, int enabled, int32_t carrierFreqHz,
                          int maxPhaseDeg, int curveMode, int timeoutMin);
  void emergencyStop();

  // Watchdog / periodic safety check to call from loop()
  void checkSafety();

  LensStatus getStatus() const;

private:
  enum class PhaseUpdateResult : uint8_t {
    OK = 0,
    DEFERRED_EDGE = 1,
    ERROR = 2
  };

  static void onControlTimerThunk(void *arg);
  void handleControlTick();

  bool startSynchronizedPwm(uint16_t freqHz);
  bool updateCarrierFrequency(uint16_t freqHz);
  PhaseUpdateResult applyPhaseTicksSafe(uint32_t nextPhaseTicks);
  void applyZeroOutputs(bool disableBridge);

  uint16_t computeTargetPhaseDeciDeg(const LensConfig &cfg) const;
  uint32_t phaseDeciDegToTicks(uint16_t phaseDeciDeg, bool forceNonZero) const;

  mutable portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
  SemaphoreHandle_t _hwMutex = nullptr;
  esp_timer_handle_t _controlTimer = nullptr;

  // Pending configuration written by API/UI, latched on control tick
  LensConfig _pending;
  bool _hasPending = false;
  bool _clearSafetyFlagsOnUpdate = false;

  // Active configuration
  LensConfig _active;
  uint16_t _hwFreqHz = 0;
  bool _pwmRunning = false;

  // Phase-shift & burn-in protection runtime state
  uint16_t _currentPhaseDeciDeg = 0;
  uint32_t _currentPhaseTicks = 0;
  uint16_t _currentRmsMilliPct = 0;
  uint8_t _rampedTintPct = 0;
  bool _outputActive = false;
  bool _wasDischarged = true;

  bool _timedOut = false;
  bool _watchdogTripped = false;
  uint32_t _activeStartMs = 0;
  uint32_t _lastTimerTickMs = 0;
  uint8_t _subCycleTick = 0;
  uint32_t _cycleCount = 0;
};
