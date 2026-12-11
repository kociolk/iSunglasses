# Changelog

Wszystkie istotne zmiany w projekcie **iSunglasses** są dokumentowane w tym pliku.

## [0.2.0] - 2026-12-11

### Zmieniono (Architektura sterowania 100 Hz z przesunięciem fazowym)
- **Zsynchronizowana nośna `100 Hz` (`PWM1` / `PWM2`)**: zastąpiono poprzedni układ dwuczęstotliwościowy (`2000 Hz` PWM + osobny timer `60 Hz`) pojedynczym wspólnym timerem sprzętowym LEDC (12-bit, zegar XTAL `40 MHz`, domyślnie `100 Hz` / okres `10 ms`, zakres testowy `20–250 Hz`).
- **Regulacja przyciemnienia przesunięciem fazowym (`0°–180°`)**: oba kanały (`PIN_IN1` i `PIN_IN2`) pracują ze stałym wypełnieniem `50.00%` (`2048 / 4096` taktów), gwarantując sprzętowo `0.00 V` składowej stałej DC i aktywne zwieranie pojemności soczewki TN (Samsung SSG-3100GB) w przerwach `0 V`.
- **Bezpieczny start i aktualizacje fazy**: synchroniczny rozruch obu kanałów od fazy `0°` (`BASE_HPOINT = 20`), płynny soft-ramp (`~0,2 s` dla `0° → 180°`), blokada aktualizacji `hpoint` w oknie `±20` taktów wokół zboczy przełączania oraz mutex sprzętowy `_hwMutex` dla `emergencyStop()`.
- **API HTTP i panel WWW**:
  - `GET /api/state` i `POST /api/control` obsługują teraz `freq` (`20–250 Hz`), `maxPhase` (`30°–180°`), `curveMode` (`0` = liniowa faza, `1` = liniowe $V_{\text{RMS}}$), `timeoutMin` oraz zwracają `phaseDeg` i `rmsPct`.
  - Odświeżono interfejs WWW (telemetria kąta fazy `°`, względnego $V_{\text{RMS}}$ `%`, okresu nośnej, potwierdzania `0.00 V` DC) oraz zabezpieczono obsługę dynamicznych suwaków przed nakładaniem się zapytań (`ctrlSeq` / `inFlightCtrl`).
- **Dokumentacja**: zaktualizowano [README.md](README.md) o opis sterowania fazowego `100 Hz`, spadek napięcia na mostku L298N przy testach `5–14 V RMS` oraz zasady bezpiecznego pomiaru oscyloskopem (`MATH: CH1 - CH2`).

### Naprawiono
- Usunięto zawieszanie się płytki ESP32-C3 po włączeniu wyjścia (objawiające się zatrzymaniem diody LED i utratą WiFi przy działającym wyjściu PWM): zastąpiono `ledc_set_duty_and_update()` (wymagające niezainstalowanej usługi fade i spamujące logami błędów w `ESP_TIMER_TASK`) bezpośrednim zapisem `ledc_set_duty_with_hpoint()` + `ledc_update_duty()` oraz dodano awaryjne wyłączenie wyjścia w razie błędu LEDC.
- Usunięto ostrzeżenie kompilatora dotyczące przestarzałego pola `ledc_channel_config_t::intr_type`.

## [0.1.0] - 2026-12-10

### Dodano
- Pierwsza wersja sterownika iSunglasses dla ESP32-C3 + L298N (`2000 Hz` PWM + `60 Hz` odwracanie polaryzacji AC, auto-wyłączenie, watchdog, panel WWW przez WiFi AP i mDNS).
- Schemat połączeń, opis zworek L298N, poziomów logiki `3.3 V / 5 V` oraz podstawy diagnostyki oscyloskopem w `README.md`.
