#include "lens_driver.h"
#include <math.h>
#include "driver/ledc.h"
#include "soc/ledc_reg.h"

namespace {

constexpr ledc_mode_t LEDC_MODE = LEDC_LOW_SPEED_MODE;
constexpr ledc_timer_t LEDC_TIMER = LEDC_TIMER_0;
constexpr ledc_channel_t LEDC_CH_PWM1 = LEDC_CHANNEL_0;
constexpr ledc_channel_t LEDC_CH_PWM2 = LEDC_CHANNEL_1;

// Small base offset (> 0) ensures both channels start LOW while timer is paused at cnt=0,
// then rise on the exact same clock tick after ledc_timer_resume().
constexpr uint32_t BASE_HPOINT = 20;
static_assert(BASE_HPOINT + PWM_HALF_TICKS < PWM_PERIOD_TICKS, "BASE_HPOINT exceeds period");

// Guard margin (in 12-bit ticks) around rising/falling edges to avoid mid-edge hpoint updates
constexpr uint32_t EDGE_GUARD_TICKS = 20;

uint32_t clampU32(int32_t val, uint32_t minVal, uint32_t maxVal) {
  if (val < static_cast<int32_t>(minVal)) return minVal;
  if (val > static_cast<int32_t>(maxVal)) return maxVal;
  return static_cast<uint32_t>(val);
}

uint64_t controlTickUsForFreq(uint16_t carrierFreqHz) {
  const uint32_t hz = (carrierFreqHz < CARRIER_FREQ_MIN_HZ) ? CARRIER_FREQ_MIN_HZ : carrierFreqHz;
  // Run control tick at 3x carrier frequency (~120 deg apart) so consecutive ticks never stay in an edge band
  return 1000000ULL / (3ULL * static_cast<uint64_t>(hz));
}

bool isInCircularBand(uint32_t cnt, uint32_t edgeA, uint32_t edgeB, uint32_t guard) {
  const uint32_t period = PWM_PERIOD_TICKS;
  const uint32_t d = (edgeB + period - edgeA) % period;
  const uint32_t start = (d <= (period / 2U)) ? edgeA : edgeB;
  const uint32_t span = (d <= (period / 2U)) ? d : (period - d);

  const uint32_t expandedStart = (start + period - guard) % period;
  const uint32_t expandedSpan = span + (2U * guard);
  if (expandedSpan >= period) {
    return true;
  }
  return ((cnt + period - expandedStart) % period) <= expandedSpan;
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

  if (_hwMutex == nullptr) {
    _hwMutex = xSemaphoreCreateMutex();
    if (_hwMutex == nullptr) {
      return false;
    }
  }

  _active = LensConfig{};
  _pending = _active;
  _hasPending = false;
  _clearSafetyFlagsOnUpdate = false;
  _hwFreqHz = _active.carrierFreqHz;
  _pwmRunning = false;

  _currentPhaseDeciDeg = 0;
  _currentPhaseTicks = 0;
  _currentRmsMilliPct = 0;
  _rampedTintPct = 0;
  _outputActive = false;
  _wasDischarged = true;

  _timedOut = false;
  _watchdogTripped = false;
  _activeStartMs = 0;
  _lastTimerTickMs = millis();
  _subCycleTick = 0;
  _cycleCount = 0;

  esp_timer_create_args_t timerArgs = {};
  timerArgs.callback = &LensDriver::onControlTimerThunk;
  timerArgs.arg = this;
  timerArgs.dispatch_method = ESP_TIMER_TASK;
  timerArgs.name = "lcd_phase_ctrl";

  if (esp_timer_create(&timerArgs, &_controlTimer) != ESP_OK) {
    return false;
  }

  const uint64_t tickUs = controlTickUsForFreq(_active.carrierFreqHz);
  return esp_timer_start_periodic(_controlTimer, tickUs) == ESP_OK;
}

void LensDriver::end() {
  if (_controlTimer != nullptr) {
    esp_timer_stop(_controlTimer);
    esp_timer_delete(_controlTimer);
    _controlTimer = nullptr;
  }

  if (_hwMutex != nullptr) {
    xSemaphoreTake(_hwMutex, portMAX_DELAY);
  }
  applyZeroOutputs(true);
  _pwmRunning = false;
  if (_hwMutex != nullptr) {
    xSemaphoreGive(_hwMutex);
  }
}

void LensDriver::setTint(uint8_t tintPct) {
  applyPartialConfig(tintPct, tintPct > 0 ? 1 : 0, -1, -1, -1, -1);
}

void LensDriver::updateConfig(const LensConfig &newConfig) {
  portENTER_CRITICAL(&_mux);
  _pending = newConfig;
  _pending.tintPct = static_cast<uint8_t>(clampU32(_pending.tintPct, 0, 100));
  _pending.carrierFreqHz = static_cast<uint16_t>(
      clampU32(_pending.carrierFreqHz, CARRIER_FREQ_MIN_HZ, CARRIER_FREQ_MAX_HZ));
  _pending.maxPhaseDeg = static_cast<uint8_t>(
      clampU32(_pending.maxPhaseDeg, MAX_PHASE_MIN_DEG, MAX_PHASE_MAX_DEG));
  _pending.timeoutMin = static_cast<uint16_t>(clampU32(_pending.timeoutMin, 0, TIMEOUT_MIN_MAX));
  _hasPending = true;
  if (_pending.enabled && _pending.tintPct > 0) {
    _clearSafetyFlagsOnUpdate = true;
  }
  portEXIT_CRITICAL(&_mux);
}

void LensDriver::applyPartialConfig(int tintPct, int enabled, int32_t carrierFreqHz,
                                    int maxPhaseDeg, int curveMode, int timeoutMin) {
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
  if (carrierFreqHz >= 0) {
    next.carrierFreqHz = static_cast<uint16_t>(
        clampU32(carrierFreqHz, CARRIER_FREQ_MIN_HZ, CARRIER_FREQ_MAX_HZ));
  }
  if (maxPhaseDeg >= 0) {
    next.maxPhaseDeg = static_cast<uint8_t>(
        clampU32(maxPhaseDeg, MAX_PHASE_MIN_DEG, MAX_PHASE_MAX_DEG));
  }
  if (curveMode == 0 || curveMode == 1) {
    next.curveMode = static_cast<CurveMode>(curveMode);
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
  _currentPhaseDeciDeg = 0;
  _currentPhaseTicks = 0;
  _currentRmsMilliPct = 0;
  _rampedTintPct = 0;
  _outputActive = false;
  _wasDischarged = true;
  _activeStartMs = 0;
  portEXIT_CRITICAL(&_mux);

  if (_hwMutex != nullptr) {
    xSemaphoreTake(_hwMutex, portMAX_DELAY);
  }
  applyZeroOutputs(true);
  _pwmRunning = false;
  if (_hwMutex != nullptr) {
    xSemaphoreGive(_hwMutex);
  }
}

void LensDriver::checkSafety() {
  bool shouldTrip = false;
  const uint32_t nowMs = millis();

  portENTER_CRITICAL(&_mux);
  if (_outputActive && (nowMs - _lastTimerTickMs) > CONTROL_WATCHDOG_MS) {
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
  st.phaseDeciDeg = _outputActive
      ? static_cast<uint16_t>((_currentPhaseTicks * 1800UL + (PWM_HALF_TICKS / 2UL)) / PWM_HALF_TICKS)
      : 0;
  st.rmsMilliPct = _outputActive ? _currentRmsMilliPct : 0;
  st.rampedTintPct = _rampedTintPct;
  st.outputActive = _outputActive;
  st.timedOut = _timedOut;
  st.watchdogTripped = _watchdogTripped;
  st.cycleCount = _cycleCount;

  if (_outputActive && _active.timeoutMin > 0 && _activeStartMs > 0) {
    const uint32_t limitMs = static_cast<uint32_t>(_active.timeoutMin) * 60000UL;
    const uint32_t elapsedMs = nowMs - _activeStartMs;
    st.remainingSec = (elapsedMs >= limitMs) ? 0 : (limitMs - elapsedMs + 999UL) / 1000UL;
  } else {
    st.remainingSec = 0;
  }
  portEXIT_CRITICAL(&_mux);

  return st;
}

void LensDriver::onControlTimerThunk(void *arg) {
  auto *self = static_cast<LensDriver *>(arg);
  if (self != nullptr) {
    self->handleControlTick();
  }
}

void LensDriver::handleControlTick() {
  const uint32_t nowMs = millis();

  uint16_t targetPhaseDeciDeg = 0;
  uint16_t freqToUse = CARRIER_FREQ_DEFAULT_HZ;
  uint16_t curPhase = 0;
  uint32_t curPhaseTicks = 0;
  bool needRestartTimer = false;
  bool wasRunning = false;

  portENTER_CRITICAL(&_mux);
  _lastTimerTickMs = nowMs;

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

  targetPhaseDeciDeg = (_active.enabled && !_timedOut && !_watchdogTripped)
      ? computeTargetPhaseDeciDeg(_active)
      : 0;

  freqToUse = _active.carrierFreqHz;
  if (freqToUse != _hwFreqHz) {
    needRestartTimer = true;
  }

  curPhase = _currentPhaseDeciDeg;
  curPhaseTicks = _currentPhaseTicks;
  wasRunning = _pwmRunning;
  portEXIT_CRITICAL(&_mux);

  if (needRestartTimer && _controlTimer != nullptr) {
    esp_timer_restart(_controlTimer, controlTickUsForFreq(freqToUse));
  }

  // Compute next soft-ramped phase shift
  uint16_t nextPhase = curPhase;
  if (curPhase < targetPhaseDeciDeg) {
    const uint32_t stepped = static_cast<uint32_t>(curPhase) + SOFT_RAMP_STEP_DECIDEG;
    nextPhase = (stepped > targetPhaseDeciDeg) ? targetPhaseDeciDeg : static_cast<uint16_t>(stepped);
  } else if (curPhase > targetPhaseDeciDeg) {
    if (curPhase <= targetPhaseDeciDeg + SOFT_RAMP_STEP_DECIDEG) {
      nextPhase = targetPhaseDeciDeg;
    } else {
      nextPhase = curPhase - SOFT_RAMP_STEP_DECIDEG;
    }
  }

  if (_hwMutex != nullptr) {
    xSemaphoreTake(_hwMutex, portMAX_DELAY);
  }

  // Re-check emergencyStop didn't clear state while waiting for _hwMutex
  bool abortedByStop = false;
  portENTER_CRITICAL(&_mux);
  if ((!_active.enabled || _active.tintPct == 0 || _timedOut || _watchdogTripped) && targetPhaseDeciDeg > 0) {
    abortedByStop = true;
  }
  wasRunning = _pwmRunning;
  portEXIT_CRITICAL(&_mux);

  if (abortedByStop) {
    if (_hwMutex != nullptr) {
      xSemaphoreGive(_hwMutex);
    }
    return;
  }

  if (nextPhase == 0 && targetPhaseDeciDeg == 0) {
    // Fully ramped down to 0 deg => discharge LCD capacitance to 0V and disable bridge
    if (!_wasDischarged || wasRunning) {
      applyZeroOutputs(true);
    }
    _pwmRunning = false;
    if (_hwMutex != nullptr) {
      xSemaphoreGive(_hwMutex);
    }

    portENTER_CRITICAL(&_mux);
    _hwFreqHz = freqToUse;
    _currentPhaseDeciDeg = 0;
    _currentPhaseTicks = 0;
    _currentRmsMilliPct = 0;
    _rampedTintPct = 0;
    _outputActive = false;
    _wasDischarged = true;
    portEXIT_CRITICAL(&_mux);
    return;
  }

  if (!wasRunning) {
    if (!startSynchronizedPwm(freqToUse)) {
      applyZeroOutputs(true);
      _pwmRunning = false;
      if (_hwMutex != nullptr) {
        xSemaphoreGive(_hwMutex);
      }
      return;
    }
    _pwmRunning = true;
    if (_hwMutex != nullptr) {
      xSemaphoreGive(_hwMutex);
    }

    // First 3.3ms establishes clean 0 deg (0V differential) 50%/50% lockstep; ramping begins on next tick
    portENTER_CRITICAL(&_mux);
    _hwFreqHz = freqToUse;
    _currentPhaseDeciDeg = 0;
    _currentPhaseTicks = 0;
    _currentRmsMilliPct = 0;
    _rampedTintPct = 0;
    _wasDischarged = false;
    _outputActive = true;
    portEXIT_CRITICAL(&_mux);
    return;
  }

  if (needRestartTimer) {
    updateCarrierFrequency(freqToUse);
  }

  const uint32_t nextPhaseTicks = phaseDeciDegToTicks(nextPhase, nextPhase > 0);
  PhaseUpdateResult phaseRes = PhaseUpdateResult::OK;
  bool phaseUpdated = (nextPhaseTicks == curPhaseTicks);
  if (!phaseUpdated) {
    phaseRes = applyPhaseTicksSafe(nextPhaseTicks);
    if (phaseRes == PhaseUpdateResult::ERROR) {
      applyZeroOutputs(true);
      _pwmRunning = false;
      if (_hwMutex != nullptr) {
        xSemaphoreGive(_hwMutex);
      }

      portENTER_CRITICAL(&_mux);
      _active.enabled = false;
      _active.tintPct = 0;
      _pending.enabled = false;
      _pending.tintPct = 0;
      _currentPhaseDeciDeg = 0;
      _currentPhaseTicks = 0;
      _currentRmsMilliPct = 0;
      _rampedTintPct = 0;
      _outputActive = false;
      _wasDischarged = true;
      _watchdogTripped = true;
      portEXIT_CRITICAL(&_mux);
      return;
    }
    phaseUpdated = (phaseRes == PhaseUpdateResult::OK);
  }

  if (_hwMutex != nullptr) {
    xSemaphoreGive(_hwMutex);
  }

  portENTER_CRITICAL(&_mux);
  _hwFreqHz = freqToUse;
  _wasDischarged = false;
  _outputActive = true;

  if (phaseUpdated) {
    _currentPhaseTicks = nextPhaseTicks;
    _currentPhaseDeciDeg = nextPhase;
  }

  const float ratio = sqrtf(static_cast<float>(_currentPhaseTicks) / static_cast<float>(PWM_HALF_TICKS));
  uint16_t rmsMilli = static_cast<uint16_t>(ratio * 1000.0f + 0.5f);
  if (rmsMilli > 1000U) {
    rmsMilli = 1000U;
  }
  _currentRmsMilliPct = rmsMilli;

  const uint16_t maxDeciDeg = static_cast<uint16_t>(_active.maxPhaseDeg) * 10U;
  _rampedTintPct = (maxDeciDeg > 0)
      ? static_cast<uint8_t>((static_cast<uint32_t>(_currentPhaseDeciDeg) * 100UL + maxDeciDeg / 2U) / maxDeciDeg)
      : 0;

  _subCycleTick++;
  if (_subCycleTick >= 3) {
    _subCycleTick = 0;
    _cycleCount++;
  }
  portEXIT_CRITICAL(&_mux);
}

bool LensDriver::startSynchronizedPwm(uint16_t freqHz) {
  ledc_timer_config_t timerConf = {};
  timerConf.speed_mode = LEDC_MODE;
  timerConf.duty_resolution = static_cast<ledc_timer_bit_t>(PWM_RES_BITS);
  timerConf.timer_num = LEDC_TIMER;
  timerConf.freq_hz = freqHz;
  timerConf.clk_cfg = LEDC_USE_XTAL_CLK;

  if (ledc_timer_config(&timerConf) != ESP_OK) {
    return false;
  }

  // Pause & reset timer at cnt=0 (< BASE_HPOINT) so both channels start LOW and rise in lockstep
  ledc_timer_pause(LEDC_MODE, LEDC_TIMER);
  ledc_timer_rst(LEDC_MODE, LEDC_TIMER);

  ledc_channel_config_t ch1Conf = {};
  ch1Conf.gpio_num = PIN_IN1;
  ch1Conf.speed_mode = LEDC_MODE;
  ch1Conf.channel = LEDC_CH_PWM1;
  ch1Conf.timer_sel = LEDC_TIMER;
  ch1Conf.duty = PWM_HALF_TICKS;
  ch1Conf.hpoint = BASE_HPOINT;
  ch1Conf.sleep_mode = LEDC_SLEEP_MODE_NO_ALIVE_NO_PD;
  ch1Conf.flags.output_invert = 0;

  if (ledc_channel_config(&ch1Conf) != ESP_OK) {
    return false;
  }

  ledc_channel_config_t ch2Conf = ch1Conf;
  ch2Conf.gpio_num = PIN_IN2;
  ch2Conf.channel = LEDC_CH_PWM2;
  ch2Conf.hpoint = BASE_HPOINT;

  if (ledc_channel_config(&ch2Conf) != ESP_OK) {
    return false;
  }

  ledc_timer_resume(LEDC_MODE, LEDC_TIMER);
  digitalWrite(PIN_ENA, HIGH);
  return true;
}

bool LensDriver::updateCarrierFrequency(uint16_t freqHz) {
  return ledc_set_freq(LEDC_MODE, LEDC_TIMER, freqHz) == ESP_OK;
}

LensDriver::PhaseUpdateResult LensDriver::applyPhaseTicksSafe(uint32_t nextPhaseTicks) {
  const uint32_t oldH = BASE_HPOINT + _currentPhaseTicks;
  const uint32_t newH = BASE_HPOINT + nextPhaseTicks;
  const uint32_t oldL = (oldH + PWM_HALF_TICKS) % PWM_PERIOD_TICKS;
  const uint32_t newL = (newH + PWM_HALF_TICKS) % PWM_PERIOD_TICKS;

  const uint32_t cnt = REG_READ(LEDC_LSTIMER0_VALUE_REG) & LEDC_LSTIMER0_CNT_M;
  if (isInCircularBand(cnt, oldH, newH, EDGE_GUARD_TICKS) ||
      isInCircularBand(cnt, oldL, newL, EDGE_GUARD_TICKS)) {
    return PhaseUpdateResult::DEFERRED_EDGE;
  }

  // Use ledc_set_duty_with_hpoint + ledc_update_duty directly so no LEDC fade ISR service is required.
  if (ledc_set_duty_with_hpoint(LEDC_MODE, LEDC_CH_PWM2, PWM_HALF_TICKS, newH) != ESP_OK) {
    return PhaseUpdateResult::ERROR;
  }
  if (ledc_update_duty(LEDC_MODE, LEDC_CH_PWM2) != ESP_OK) {
    return PhaseUpdateResult::ERROR;
  }
  return PhaseUpdateResult::OK;
}

void LensDriver::applyZeroOutputs(bool disableBridge) {
  if (_pwmRunning) {
    ledc_stop(LEDC_MODE, LEDC_CH_PWM1, 0);
    ledc_stop(LEDC_MODE, LEDC_CH_PWM2, 0);
  }

  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  digitalWrite(PIN_IN1, LOW);
  digitalWrite(PIN_IN2, LOW);

  // Brief active brake (ENA=HIGH, IN1=0, IN2=0) shorts both LCD terminals to GND (0V)
  digitalWrite(PIN_ENA, HIGH);
  delayMicroseconds(DISCHARGE_TIME_US);

  if (disableBridge) {
    digitalWrite(PIN_ENA, LOW);
  }
}

uint16_t LensDriver::computeTargetPhaseDeciDeg(const LensConfig &cfg) const {
  if (!cfg.enabled || cfg.tintPct == 0) {
    return 0;
  }

  const uint32_t maxDeciDeg = static_cast<uint32_t>(cfg.maxPhaseDeg) * 10UL;
  if (cfg.curveMode == CurveMode::LINEAR_RMS) {
    const uint32_t pctSq = static_cast<uint32_t>(cfg.tintPct) * static_cast<uint32_t>(cfg.tintPct);
    uint32_t deci = (pctSq * maxDeciDeg + 5000UL) / 10000UL;
    if (deci == 0) {
      deci = 1;
    }
    return static_cast<uint16_t>(deci);
  }

  return static_cast<uint16_t>((static_cast<uint32_t>(cfg.tintPct) * maxDeciDeg + 50UL) / 100UL);
}

uint32_t LensDriver::phaseDeciDegToTicks(uint16_t phaseDeciDeg, bool forceNonZero) const {
  if (phaseDeciDeg == 0) {
    return 0;
  }
  uint32_t ticks = (static_cast<uint32_t>(phaseDeciDeg) * PWM_HALF_TICKS + 900UL) / 1800UL;
  if (forceNonZero && ticks == 0) {
    ticks = 1;
  }
  if (ticks > PWM_HALF_TICKS) {
    ticks = PWM_HALF_TICKS;
  }
  return ticks;
}
