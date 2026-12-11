#pragma once

#include <Arduino.h>

// =============================================================================
// ESP32-C3 <-> L298N Pin Mapping (Channel A)
// Avoids strapping pins (GPIO 2, 8, 9), internal flash (12-17), and USB (18-19).
// =============================================================================
constexpr uint8_t PIN_ENA = 4;        // L298N ENA (remove onboard 5V jumper!)
constexpr uint8_t PIN_IN1 = 5;        // L298N IN1 (PWM1, 50% duty, phase 0 deg)
constexpr uint8_t PIN_IN2 = 6;        // L298N IN2 (PWM2, 50% duty, phase 0..180 deg)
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
// Phase-Shifted Bipolar PWM Carrier (100 Hz default for Samsung SSG-3100GB TN LCD)
// Both PWM1 and PWM2 run at exact 50% duty on one shared LEDC timer (12-bit).
// Dimming is achieved by shifting PWM2 phase from 0 deg (0 Vrms) to 180 deg (full Vrms).
// =============================================================================
constexpr uint8_t PWM_RES_BITS = 12; // 4096 ticks/period (XTAL 40 MHz supports 10..4000 Hz)
constexpr uint32_t PWM_PERIOD_TICKS = (1UL << PWM_RES_BITS);
constexpr uint32_t PWM_HALF_TICKS = PWM_PERIOD_TICKS / 2UL; // 2048 ticks = exact 50.00% duty

constexpr uint16_t CARRIER_FREQ_MIN_HZ = 20;
constexpr uint16_t CARRIER_FREQ_MAX_HZ = 250;
constexpr uint16_t CARRIER_FREQ_DEFAULT_HZ = 100; // T = 10 ms

// =============================================================================
// Burn-in Protection & Phase Limits (Ochrona przed wypalaniem elektrod ITO)
// =============================================================================
constexpr uint8_t MAX_PHASE_MIN_DEG = 30;
constexpr uint8_t MAX_PHASE_MAX_DEG = 180;
constexpr uint8_t MAX_PHASE_DEFAULT_DEG = 180; // Full 0..180 deg for empirical RMS testing

constexpr uint16_t TIMEOUT_MIN_DEFAULT = 30; // Auto shutoff after 30 min (0 = disabled)
constexpr uint16_t TIMEOUT_MIN_MAX = 120;

// Active brake discharge duration (us) when entering STOP / 0% state
constexpr uint32_t DISCHARGE_TIME_US = 100;

// Control timer runs at 3x carrier frequency (~3.33 ms @ 100 Hz) for edge-safe hpoint updates.
// Soft-ramp step per control tick in deci-degrees (3.0 deg/tick => 9.0 deg/10 ms => ~0.2s full 0->180 deg)
constexpr uint16_t SOFT_RAMP_STEP_DECIDEG = 30;

// Watchdog: max allowed interval without control timer tick while output is active
constexpr uint32_t CONTROL_WATCHDOG_MS = 250;
