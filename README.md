# iSunglasses

Sterownik elektronicznie przyciemnianych okularów przeciwsłonecznych zbudowany na bazie aktywnych okularów 3D (soczewki LCD), mikrokontrolera **ESP32-C3** (`esp32-c3-devkitm-1`) oraz mostka H **L298N**.

Projekt udostępnia prosty panel WWW (z własnego punktu dostępu WiFi na ESP32-C3) umożliwiający płynną regulację przyciemnienia suwakiem oraz dobór parametrów PWM/AC do testów, przy jednoczesnym zabezpieczeniu soczewek LCD przed wypalaniem.

---

## Najważniejsze funkcje

- **Panel WWW z suwakiem (`0–100%`)**: responsywny interfejs z presetami (`0%`, `25%`, `50%`, `75%`, `100%`), przyciskiem awaryjnego rozładowania `STOP — Rozładuj do 0V`, obsługą motywu jasnego/ciemnego oraz telemetrią na żywo.
- **Własny Access Point WiFi + mDNS**: działa niezależnie od routera (`SSID: iSunglasses`, adres `http://192.168.4.1` lub `http://isunglasses.local`).
- **Zmienny PWM i AC do testów**:
  - regulowana częstotliwość nośna PWM: `100 – 20 000 Hz` (domyślnie `2000 Hz`, rozdzielczość 10-bit),
  - regulowana częstotliwość odwracania polaryzacji AC: `10 – 250 Hz` (domyślnie `60 Hz`),
  - dwa tryby pracy mostka L298N:
    - **Aktywne rozładowanie (`ACTIVE_DISCHARGE`, domyślny)**: `ENA = HIGH`, PWM na `IN1`/`IN2` — w fazie OFF oba wyjścia zwierane są do masy (Fast Brake), co rozładowuje pojemność soczewki LCD do `0 V` i umożliwia płynną regulację przyciemnienia,
    - **Klasyczny Hi-Z (`ENA_COAST`)**: PWM na `ENA`, przełączanie polaryzacji na `IN1`/`IN2` (stan wysokiej impedancji w fazie OFF do testów porównawczych).
- **Ochrona przed wypalaniem soczewek LCD**:
  - **Brak składowej stałej (`0 V` DC średnio)**: przełączanie polaryzacji w precyzyjnym timerze `esp_timer` niezależnie od pętli głównej i WiFi; nowe nastawy są buforowane i zatwierdzane wyłącznie na granicy pełnego cyklu `(+ / -)`, dzięki czemu oba półokresy mają identyczny czas i wypełnienie.
  - **Dead-time (`30 µs`)**: przed każdym odwróceniem polaryzacji wyjścia są zwierane do `0 V`.
  - **Miękki start (soft-ramp)**: płynne dochodzenie do zadanego wypełnienia (`5%` na pełny cykl AC).
  - **Limit maksymalnego wypełnienia**: domyślnie `85%` (regulowane `20–100%` w panelu testowym).
  - **Auto-wyłączenie (`timeoutMin`)**: automatyczne wygaszenie i rozładowanie po zadanym czasie pracy (domyślnie `30 min`, `0` wyłącza limit).
  - **Watchdog timera AC (`250 ms`)**: awaryjne odcięcie wyjść w razie zatrzymania przełączania polaryzacji.

---

## Połączenia sprzętowe (ESP32-C3 ↔ L298N)

> **Uwaga:** Przed podłączeniem `ENA` do `GPIO 4` należy **zdjąć zworkę 5V/ENA** na module L298N oraz połączyć masy (`GND`) obu układów.

| Sygnał | Pin ESP32-C3 | Pin L298N | Opis |
| :--- | :--- | :--- | :--- |
| Enable (Kanał A) | `GPIO 4` | `ENA` | Załączenie mostka / PWM w trybie `ENA_COAST` |
| Input 1 | `GPIO 5` | `IN1` | Sterowanie polaryzacją `+` / PWM w trybie `ACTIVE_DISCHARGE` |
| Input 2 | `GPIO 6` | `IN2` | Sterowanie polaryzacją `-` / PWM w trybie `ACTIVE_DISCHARGE` |
| Wyjście na soczewki | — | `OUT1`, `OUT2` | Obie soczewki LCD podłączone do kanału A |
| Dioda statusowa | `GPIO 8` | — | Wbudowana dioda LED płytki ESP32-C3 |
| Masa | `GND` | `GND` | Wspólna masa zasilania i logiki |

### Sygnalizacja diody LED (`GPIO 8`)

- **Co `1500 ms`**: stan gotowości (`0 V`, przyciemnienie `0%` lub `STOP`).
- **Co `500 ms`**: soczewki aktywnie przyciemniane.
- **Co `200 ms`**: zadziałało zabezpieczenie (`Auto-wyłączenie` lub `Watchdog`).

---

## Struktura projektu

```text
├── include/
│   └── config.h          # Mapowanie pinów GPIO, dane WiFi AP, zakresy i limity bezpieczeństwa
├── src/
│   ├── main.cpp          # Inicjalizacja sterownika, serwera WWW, watchdoga i diody statusowej
│   ├── lens_driver.h     # Interfejs sterownika L298N oraz struktury stanu
│   ├── lens_driver.cpp   # Logika AC/PWM (esp_timer + LEDC) i zabezpieczenia przed wypalaniem
│   ├── web_server.h      # Deklaracja serwera HTTP i endpointów API
│   ├── web_server.cpp    # Tryb WiFi AP, mDNS oraz obsługa /, /api/state, /api/control
│   └── web_ui.h          # Osadzony w PROGMEM panel WWW (HTML/CSS/JS bez zależności zewnętrznych)
└── platformio.ini        # Konfiguracja PlatformIO dla esp32-c3-devkitm-1
```

---

## Budowanie i wgrywanie (PlatformIO)

Wymagane środowisko: [PlatformIO](https://platformio.org/) (docelowa płytka `esp32-c3-devkitm-1`, `framework = arduino`).

```bash
# Kompilacja firmware
pio run

# Wgranie przez USB (np. /dev/ttyACM1)
pio run -t upload --upload-port /dev/ttyACM1

# Podgląd logów szeregowych (115200 bps)
pio device monitor -b 115200
```

> Jeśli na systemie Linux pojawi się błąd `Permission denied: '/dev/ttyACM1'`, dodaj użytkownika do grupy `dialout` (`sudo usermod -aG dialout $USER`) i zaloguj się ponownie.

---

## Obsługa i API HTTP

1. Po uruchomieniu ESP32-C3 połącz się z siecią WiFi:
   - **SSID:** `iSunglasses`
   - **Hasło:** `12345678`
2. Otwórz w przeglądarce `http://192.168.4.1` (lub `http://isunglasses.local`).
3. Przed podłączeniem docelowych okularów zaleca się pomiar napięcia stałego (**DC**) multimetrem na zaciskach `OUT1–OUT2` — dla każdego poziomu suwaka wartość średnia DC powinna wynosić ~`0.00 V`.

### Endpointy REST

- `GET /` — zwraca stronę HTML panelu sterowania.
- `GET /api/state` — zwraca bieżący stan i konfigurację w formacie JSON (`tint`, `effDuty`, `pwmFreq`, `acFreq`, `driveMode`, `maxDuty`, `timeoutMin`, `remSec`, `active`, `timedOut`, `watchdog`, `cycles`).
- `POST /api/control` — przyjmuje parametry formularza (`application/x-www-form-urlencoded`): `tint`, `enabled`, `pwmFreq`, `acFreq`, `driveMode`, `maxDuty`, `timeoutMin` lub `stop=1`.
