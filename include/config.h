#pragma once

#include <Arduino.h>

// =============================================================================
// ESP32-C3 <-> L298N Pin Mapping (Channel A)
// Avoids strapping pins (GPIO 2, 8, 9), internal flash (12-17), and USB (18-19).
// =============================================================================
constexpr uint8_t PIN_ENA = 4;        // L298N ENA (remove onboard 5V jumper!)
constexpr uint8_t PIN_IN1 = 5;        // L298N IN1
constexpr uint8_t PIN_IN2 = 6;        // L298N IN2
constexpr uint8_t PIN_STATUS_LED = 8; // Onboard status LED on ESP32-C3

// =============================================================================
// WiFi Access Point & mDNS Configuration
// =============================================================================
constexpr char AP_SSID[] = "iSunglasses";
constexpr char AP_PASS[] = "12345678";
constexpr char MDNS_HOST[] = "isunglasses";
constexpr uint8_t AP_CHANNEL = 6;
constexpr uint8_t AP_MAX_CONN = 4;

// =============================================================================
// PWM & AC Polarity Ranges (Test & Safety Limits)
// =============================================================================
constexpr uint8_t PWM_RES_BITS = 10; // 0..1023 ticks (supports >= 20 kHz on ESP32-C3)
constexpr uint32_t PWM_MAX_TICKS = (1UL << PWM_RES_BITS) - 1UL;

constexpr uint32_t PWM_FREQ_MIN_HZ = 100;
constexpr uint32_t PWM_FREQ_MAX_HZ = 20000;
constexpr uint32_t PWM_FREQ_DEFAULT_HZ = 2000;

constexpr uint16_t AC_FREQ_MIN_HZ = 10;
constexpr uint16_t AC_FREQ_MAX_HZ = 250;
constexpr uint16_t AC_FREQ_DEFAULT_HZ = 60;

// =============================================================================
// Burn-in Protection (Ochrona przed wypalaniem soczewek LCD)
// =============================================================================
constexpr uint8_t MAX_DUTY_MIN_PCT = 20;
constexpr uint8_t MAX_DUTY_MAX_PCT = 100;
constexpr uint8_t MAX_DUTY_DEFAULT_PCT = 85; // Safe default cap for higher L298N Vcc

constexpr uint16_t TIMEOUT_MIN_DEFAULT = 30; // Auto shutoff after 30 min (0 = disabled)
constexpr uint16_t TIMEOUT_MIN_MAX = 120;

// Dead-time between polarity flips to short/discharge capacitive LCD & prevent cross-conduction
constexpr uint32_t POLARITY_DEADTIME_US = 30;

// Soft-ramp step per full AC cycle (in % of tint). E.g. 5% per cycle at 60 Hz => ~0.33s full ramp
constexpr uint8_t SOFT_RAMP_STEP_PCT = 5;

// Watchdog: max allowed interval without AC timer tick while output is active
constexpr uint32_t AC_WATCHDOG_MS = 250;
