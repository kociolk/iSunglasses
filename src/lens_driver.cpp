#include "lens_driver.h"

namespace {

uint32_t clampU32(int32_t val, uint32_t minVal, uint32_t maxVal) {
  if (val < static_cast<int32_t>(minVal)) return minVal;
  if (val > static_cast<int32_t>(maxVal)) return maxVal;
  return static_cast<uint32_t>(val);
}

uint64_t halfPeriodUsForAcFreq(uint16_t acFreqHz) {
  const uint32_t hz = (acFreqHz < AC_FREQ_MIN_HZ) ? AC_FREQ_MIN_HZ : acFreqHz;
  return 1000000ULL / (2ULL * static_cast<uint64_t>(hz));
}

} // namespace

bool LensDriver::begin() {
  // Force safe 0V state on all L298N control pins immediately at boot
  pinMode(PIN_ENA, OUTPUT);
  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  digitalWrite(PIN_ENA, LOW);
  digitalWrite(PIN_IN1, LOW);
  digitalWrite(PIN_IN2, LOW);

  _active = LensConfig{};
  _pending = _active;
  _hasPending = false;
  _nextHalfNegative = false;
  _rampedTintPct = 0;
  _cycleEffectiveDutyPct = 0;
  _cycleDutyTicks = 0;
  _cycleOutputActive = false;
  _wasDischarged = true;
  _timedOut = false;
  _watchdogTripped = false;
  _activeStartMs = 0;
  _lastTimerTickMs = millis();
  _cycleCount = 0;

  attachPwmForMode(_active.driveMode, _active.pwmFreqHz);
  applyZeroOutputs(true);

  esp_timer_create_args_t timerArgs = {};
  timerArgs.callback = &LensDriver::onAcTimerThunk;
  timerArgs.arg = this;
  timerArgs.dispatch_method = ESP_TIMER_TASK;
  timerArgs.name = "lcd_ac_timer";

  if (esp_timer_create(&timerArgs, &_acTimer) != ESP_OK) {
    return false;
  }

  _hwAcFreqHz = _active.acFreqHz;
  const uint64_t halfUs = halfPeriodUsForAcFreq(_active.acFreqHz);
  return esp_timer_start_periodic(_acTimer, halfUs) == ESP_OK;
}

void LensDriver::end() {
  if (_acTimer != nullptr) {
    esp_timer_stop(_acTimer);
    esp_timer_delete(_acTimer);
    _acTimer = nullptr;
  }
  detachAllPwmAndZero();
}

void LensDriver::setTint(uint8_t tintPct) {
  applyPartialConfig(tintPct, tintPct > 0 ? 1 : -1, -1, -1, -1, -1, -1);
}

void LensDriver::updateConfig(const LensConfig &newConfig) {
  portENTER_CRITICAL(&_mux);
  _pending = newConfig;
  _pending.tintPct = static_cast<uint8_t>(clampU32(_pending.tintPct, 0, 100));
  _pending.pwmFreqHz = clampU32(_pending.pwmFreqHz, PWM_FREQ_MIN_HZ, PWM_FREQ_MAX_HZ);
  _pending.acFreqHz = static_cast<uint16_t>(clampU32(_pending.acFreqHz, AC_FREQ_MIN_HZ, AC_FREQ_MAX_HZ));
  _pending.maxDutyPct = static_cast<uint8_t>(clampU32(_pending.maxDutyPct, MAX_DUTY_MIN_PCT, MAX_DUTY_MAX_PCT));
  _pending.timeoutMin = static_cast<uint16_t>(clampU32(_pending.timeoutMin, 0, TIMEOUT_MIN_MAX));
  _hasPending = true;
  if (_pending.enabled && _pending.tintPct > 0) {
    _clearSafetyFlagsOnUpdate = true;
  }
  portEXIT_CRITICAL(&_mux);
}

void LensDriver::applyPartialConfig(int tintPct, int enabled, int32_t pwmFreqHz, int32_t acFreqHz,
                                    int driveMode, int maxDutyPct, int timeoutMin) {
  portENTER_CRITICAL(&_mux);
  LensConfig next = _hasPending ? _pending : _active;

  if (tintPct >= 0) {
    next.tintPct = static_cast<uint8_t>(clampU32(tintPct, 0, 100));
    if (next.tintPct > 0 && enabled < 0) {
      next.enabled = true;
    }
  }
  if (enabled >= 0) {
    next.enabled = (enabled != 0);
  }
  if (pwmFreqHz >= 0) {
    next.pwmFreqHz = clampU32(pwmFreqHz, PWM_FREQ_MIN_HZ, PWM_FREQ_MAX_HZ);
  }
  if (acFreqHz >= 0) {
    next.acFreqHz = static_cast<uint16_t>(clampU32(acFreqHz, AC_FREQ_MIN_HZ, AC_FREQ_MAX_HZ));
  }
  if (driveMode == 0 || driveMode == 1) {
    next.driveMode = static_cast<DriveMode>(driveMode);
  }
  if (maxDutyPct >= 0) {
    next.maxDutyPct = static_cast<uint8_t>(clampU32(maxDutyPct, MAX_DUTY_MIN_PCT, MAX_DUTY_MAX_PCT));
  }
  if (timeoutMin >= 0) {
    next.timeoutMin = static_cast<uint16_t>(clampU32(timeoutMin, 0, TIMEOUT_MIN_MAX));
  }

  _pending = next;
  _hasPending = true;
  if (next.enabled && next.tintPct > 0) {
    _clearSafetyFlagsOnUpdate = true;
  }
  portEXIT_CRITICAL(&_mux);
}

void LensDriver::emergencyStop() {
  portENTER_CRITICAL(&_mux);
  _pending.enabled = false;
  _pending.tintPct = 0;
  _hasPending = true;
  _clearSafetyFlagsOnUpdate = false;

  _active.enabled = false;
  _active.tintPct = 0;
  _rampedTintPct = 0;
  _cycleEffectiveDutyPct = 0;
  _cycleDutyTicks = 0;
  _cycleOutputActive = false;
  _activeStartMs = 0;
  portEXIT_CRITICAL(&_mux);

  // Immediately short outputs to 0V briefly to discharge LCD, then disable bridge
  applyZeroOutputs(true);
}

void LensDriver::checkSafety() {
  bool shouldTrip = false;
  const uint32_t nowMs = millis();

  portENTER_CRITICAL(&_mux);
  if (_cycleOutputActive && (nowMs - _lastTimerTickMs) > AC_WATCHDOG_MS) {
    _watchdogTripped = true;
    shouldTrip = true;
  }
  portEXIT_CRITICAL(&_mux);

  if (shouldTrip) {
    emergencyStop();
  }
}

LensStatus LensDriver::getStatus() const {
  LensStatus st;
  const uint32_t nowMs = millis();

  portENTER_CRITICAL(&_mux);
  st.config = _hasPending ? _pending : _active;
  st.effectiveDutyPct = _cycleEffectiveDutyPct;
  st.rampedTintPct = _rampedTintPct;
  st.polarityPositive = !_nextHalfNegative;
  st.outputActive = _cycleOutputActive;
  st.timedOut = _timedOut;
  st.watchdogTripped = _watchdogTripped;
  st.cycleCount = _cycleCount;

  if (_cycleOutputActive && _active.timeoutMin > 0 && _activeStartMs > 0) {
    const uint32_t limitMs = static_cast<uint32_t>(_active.timeoutMin) * 60000UL;
    const uint32_t elapsedMs = nowMs - _activeStartMs;
    st.remainingSec = (elapsedMs >= limitMs) ? 0 : (limitMs - elapsedMs + 999UL) / 1000UL;
  } else {
    st.remainingSec = 0;
  }
  portEXIT_CRITICAL(&_mux);

  return st;
}

void LensDriver::onAcTimerThunk(void *arg) {
  auto *self = static_cast<LensDriver *>(arg);
  if (self != nullptr) {
    self->handleAcHalfCycle();
  }
}

void LensDriver::handleAcHalfCycle() {
  const uint32_t nowMs = millis();
  bool isFullCycleStart = false;
  bool needReconfigurePwm = false;
  bool needRestartTimer = false;
  DriveMode modeToUse = DriveMode::ACTIVE_DISCHARGE;
  uint32_t pwmFreqToUse = PWM_FREQ_DEFAULT_HZ;
  uint16_t acFreqToUse = AC_FREQ_DEFAULT_HZ;
  uint32_t dutyTicks = 0;
  bool outputActive = false;
  bool positiveHalf = true;

  portENTER_CRITICAL(&_mux);
  _lastTimerTickMs = nowMs;

  // Latch new settings ONLY at the start of a full (+ / -) AC cycle
  // so positive and negative half-cycles stay strictly balanced (0V DC avg).
  if (!_nextHalfNegative) {
    isFullCycleStart = true;

    if (_hasPending) {
      _active = _pending;
      _hasPending = false;
      if (_clearSafetyFlagsOnUpdate) {
        _timedOut = false;
        _watchdogTripped = false;
        _clearSafetyFlagsOnUpdate = false;
        if (_activeStartMs == 0) {
          _activeStartMs = nowMs;
        }
      }
    }

    const bool wantActive = _active.enabled && (_active.tintPct > 0) && !_timedOut && !_watchdogTripped;

    if (wantActive) {
      if (_activeStartMs == 0) {
        _activeStartMs = nowMs;
      }
      if (_active.timeoutMin > 0) {
        const uint32_t limitMs = static_cast<uint32_t>(_active.timeoutMin) * 60000UL;
        if ((nowMs - _activeStartMs) >= limitMs) {
          _timedOut = true;
          _active.enabled = false;
          _active.tintPct = 0;
          _pending.enabled = false;
          _pending.tintPct = 0;
        }
      }
    } else {
      _activeStartMs = 0;
    }

    const uint8_t targetTint = (_active.enabled && !_timedOut && !_watchdogTripped) ? _active.tintPct : 0;

    // Soft-ramp to prevent sudden electrical stress on LCD electrodes
    if (_rampedTintPct < targetTint) {
      const uint16_t nextVal = static_cast<uint16_t>(_rampedTintPct) + SOFT_RAMP_STEP_PCT;
      _rampedTintPct = (nextVal > targetTint) ? targetTint : static_cast<uint8_t>(nextVal);
    } else if (_rampedTintPct > targetTint) {
      if (_rampedTintPct <= targetTint + SOFT_RAMP_STEP_PCT) {
        _rampedTintPct = targetTint;
      } else {
        _rampedTintPct -= SOFT_RAMP_STEP_PCT;
      }
    }

    _cycleEffectiveDutyPct = static_cast<uint8_t>(
        (static_cast<uint16_t>(_rampedTintPct) * _active.maxDutyPct + 50U) / 100U);
    _cycleDutyTicks = computeDutyTicks(_rampedTintPct, _active.maxDutyPct);
    _cycleOutputActive = (_cycleDutyTicks > 0);

    if (!_pwmAttached || _active.driveMode != _hwAttachedMode || _active.pwmFreqHz != _hwPwmFreqHz) {
      needReconfigurePwm = true;
    }
    if (_active.acFreqHz != _hwAcFreqHz) {
      needRestartTimer = true;
    }
  }

  modeToUse = _active.driveMode;
  pwmFreqToUse = _active.pwmFreqHz;
  acFreqToUse = _active.acFreqHz;
  dutyTicks = _cycleDutyTicks;
  outputActive = _cycleOutputActive;
  positiveHalf = !_nextHalfNegative;

  if (_nextHalfNegative) {
    _cycleCount++;
  }
  _nextHalfNegative = !_nextHalfNegative;
  portEXIT_CRITICAL(&_mux);

  // Reconfigure hardware PWM / AC frequency outside spinlock at cycle start
  if (isFullCycleStart && needReconfigurePwm) {
    attachPwmForMode(modeToUse, pwmFreqToUse);
  }
  if (isFullCycleStart && needRestartTimer && _acTimer != nullptr) {
    _hwAcFreqHz = acFreqToUse;
    esp_timer_restart(_acTimer, halfPeriodUsForAcFreq(acFreqToUse));
  }

  if (!outputActive) {
    if (!_wasDischarged) {
      applyZeroOutputs(true);
      _wasDischarged = true;
    }
    return;
  }

  _wasDischarged = false;
  applyPolarityOutput(positiveHalf, dutyTicks, modeToUse);
}

void LensDriver::attachPwmForMode(DriveMode mode, uint32_t pwmFreqHz) {
  // Always zero outputs before reconfiguring LEDC channels
  if (_pwmAttached && mode == _hwAttachedMode) {
    // Only frequency changed; update existing LEDC channels cleanly
    if (mode == DriveMode::ACTIVE_DISCHARGE) {
      ledcWrite(PIN_IN1, 0);
      ledcWrite(PIN_IN2, 0);
      ledcChangeFrequency(PIN_IN1, pwmFreqHz, PWM_RES_BITS);
      ledcChangeFrequency(PIN_IN2, pwmFreqHz, PWM_RES_BITS);
    } else {
      ledcWrite(PIN_ENA, 0);
      ledcChangeFrequency(PIN_ENA, pwmFreqHz, PWM_RES_BITS);
    }
    _hwPwmFreqHz = pwmFreqHz;
    return;
  }

  detachAllPwmAndZero();

  if (mode == DriveMode::ACTIVE_DISCHARGE) {
    pinMode(PIN_ENA, OUTPUT);
    digitalWrite(PIN_ENA, LOW);
    ledcAttach(PIN_IN1, pwmFreqHz, PWM_RES_BITS);
    ledcAttach(PIN_IN2, pwmFreqHz, PWM_RES_BITS);
    ledcWrite(PIN_IN1, 0);
    ledcWrite(PIN_IN2, 0);
  } else {
    pinMode(PIN_IN1, OUTPUT);
    pinMode(PIN_IN2, OUTPUT);
    digitalWrite(PIN_IN1, LOW);
    digitalWrite(PIN_IN2, LOW);
    ledcAttach(PIN_ENA, pwmFreqHz, PWM_RES_BITS);
    ledcWrite(PIN_ENA, 0);
  }

  _hwAttachedMode = mode;
  _hwPwmFreqHz = pwmFreqHz;
  _pwmAttached = true;
}

void LensDriver::detachAllPwmAndZero() {
  if (_pwmAttached) {
    if (_hwAttachedMode == DriveMode::ACTIVE_DISCHARGE) {
      ledcWrite(PIN_IN1, 0);
      ledcWrite(PIN_IN2, 0);
      ledcDetach(PIN_IN1);
      ledcDetach(PIN_IN2);
    } else {
      ledcWrite(PIN_ENA, 0);
      ledcDetach(PIN_ENA);
    }
    _pwmAttached = false;
  }

  pinMode(PIN_ENA, OUTPUT);
  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  digitalWrite(PIN_ENA, LOW);
  digitalWrite(PIN_IN1, LOW);
  digitalWrite(PIN_IN2, LOW);
}

void LensDriver::applyZeroOutputs(bool disableBridge) {
  if (_pwmAttached && _hwAttachedMode == DriveMode::ACTIVE_DISCHARGE) {
    // Active brake (ENA=HIGH, IN1=0, IN2=0) briefly discharges LCD capacitance to 0V
    digitalWrite(PIN_ENA, HIGH);
    ledcWrite(PIN_IN1, 0);
    ledcWrite(PIN_IN2, 0);
    if (disableBridge) {
      delayMicroseconds(POLARITY_DEADTIME_US);
      digitalWrite(PIN_ENA, LOW);
    }
  } else if (_pwmAttached && _hwAttachedMode == DriveMode::ENA_COAST) {
    ledcWrite(PIN_ENA, 0);
    digitalWrite(PIN_IN1, LOW);
    digitalWrite(PIN_IN2, LOW);
  } else {
    digitalWrite(PIN_IN1, LOW);
    digitalWrite(PIN_IN2, LOW);
    if (disableBridge) {
      digitalWrite(PIN_ENA, LOW);
    }
  }
}

void LensDriver::applyPolarityOutput(bool positive, uint32_t dutyTicks, DriveMode mode) {
  if (mode == DriveMode::ACTIVE_DISCHARGE) {
    // 1. Short both outputs to GND (0V) for dead-time to discharge LCD cleanly
    digitalWrite(PIN_ENA, HIGH);
    ledcWrite(PIN_IN1, 0);
    ledcWrite(PIN_IN2, 0);
    delayMicroseconds(POLARITY_DEADTIME_US);

    // 2. Drive chosen polarity with PWM; opposite pin remains 0V (active brake in PWM off-time)
    if (positive) {
      ledcWrite(PIN_IN1, dutyTicks);
    } else {
      ledcWrite(PIN_IN2, dutyTicks);
    }
  } else {
    // ENA_COAST mode: disable ENA during dead-time, flip IN1/IN2, then apply PWM on ENA
    ledcWrite(PIN_ENA, 0);
    digitalWrite(PIN_IN1, LOW);
    digitalWrite(PIN_IN2, LOW);
    delayMicroseconds(POLARITY_DEADTIME_US);

    if (positive) {
      digitalWrite(PIN_IN1, HIGH);
      digitalWrite(PIN_IN2, LOW);
    } else {
      digitalWrite(PIN_IN1, LOW);
      digitalWrite(PIN_IN2, HIGH);
    }
    ledcWrite(PIN_ENA, dutyTicks);
  }
}

uint32_t LensDriver::computeDutyTicks(uint8_t tintPct, uint8_t maxDutyPct) const {
  if (tintPct == 0) {
    return 0;
  }
  const uint32_t scaledPct = static_cast<uint32_t>(tintPct) * static_cast<uint32_t>(maxDutyPct);
  // scaledPct is in 0..10000; map linearly to 0..PWM_MAX_TICKS
  uint32_t ticks = (scaledPct * PWM_MAX_TICKS + 5000UL) / 10000UL;
  if (ticks == 0) {
    ticks = 1;
  }
  if (ticks > PWM_MAX_TICKS) {
    ticks = PWM_MAX_TICKS;
  }
  return ticks;
}
