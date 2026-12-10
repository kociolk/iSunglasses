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

## Połączenia sprzętowe i schemat (ESP32-C3 + Przetwornica + L298N)

### Schemat ideowy połączeń

```text
  [ Zasilanie 5V (USB / Powerbank) ]
        │                    │
        │                    ▼
        │        [ Przetwornica Step-Up ]  (np. ustawiona na 8V–12V; uwaga: LM2596 to step-down,
        │          IN+          OUT+        do podnoszenia z 5V stosuje się np. XL6009 / MT3608)
        │           │            │
        ▼           ▼            ▼
  [ ESP32-C3 ]     GND ──────► [ L298N: zacisk śrubowy +12V / GND ]
   (logika 3.3V)                 │  Zworka 5V-EN (nad +12V/GND): ZAŁOŻONA dla 7V–12V
                                 │  (stabilizator 78M05 na płytce wytwarza wtedy 5V dla logiki)
                                 │
   GPIO 4 ──► [ Konwerter ] ──► ENA   (zworka ENA-+5V: ZDJĘTA!)
   GPIO 5 ──► [ poziomów  ] ──► IN1
   GPIO 6 ──► [ 3.3V -> 5V] ──► IN2
   GND    ────────────────────► GND   (OBOWIĄZKOWA wspólna masa ESP32-C3, przetwornicy i L298N!)
                                 │
                              OUT1, OUT2 ──► [ Soczewki LCD (obie równolegle) ]
```

> **Ważne o poziomach `3.3V` vs `5V` i zworkach na czerwonej płytce L298N:**
> 1. **Napięcie logiki (`3.3V` z ESP32-C3 na wejścia `ENA / IN1 / IN2`):** Według noty katalogowej ST L298N minimalne napięcie stanu wysokiego wynosi `Vih = 2.3 V` (przy `Vss = 5 V`), więc w oryginalnym układzie `3.3 V` powinno wystarczyć. W części modułów/klonów lub przy zasilaniu `Vss > 5 V` próg bywa jednak wyższy — wtedy między `GPIO 4/5/6` a `ENA/IN1/IN2` zastosuj konwerter poziomów `3.3V → 5V` (np. `74AHCT125` lub układ na `BSS138`).
> 2. **Zworka `5V-EN` (pozioma nad zaciskami `+12V` i `GND`):**
>    - Przy zasilaniu `+12V` z przetwornicy napięciem **`7 V – 12 V`**: **zostaw zworkę założoną** (wbudowany stabilizator `78M05` zasili logikę L298N napięciem `5 V`; z zacisku `+5V` można wtedy zasilić stronę `HV` konwertera poziomów).
>    - Jeśli podajesz na zacisk `+12V` tylko **`5 V`**: `78M05` ma spadek ~`2 V`, więc logika dostanie zaledwie ~`3 V` i mostek nie ruszy! W takim przypadku należy **zdjąć zworkę `5V-EN`** i podać stabilne `5 V` bezpośrednio na zacisk **`+5V`** (a przy okazji pamiętać, że sam mostek L298N ma ~`1.8–2.5 V` spadku napięcia na wyjściu `OUT1/OUT2`).
> 3. **Zworka `ENA` (pionowa nad pinem `ENA`):** Zdejmij ją przed podpięciem `GPIO 4`. *(Do szybkiego testu samego trybu `ACTIVE_DISCHARGE` możesz ją tymczasowo zostawić na `+5V` — wtedy `ENA` ma pewne `5 V` na stałe, a `IN1=0, IN2=0` nadal zwiera wyjścia do `0 V` przy `0%`).*
> 4. **Zworka `ENB` i piny `IN3 / IN4 / OUT3 / OUT4`:** Kanał B jest nieużywany (zworkę `ENB` można zostawić zdjętą).

| Sygnał | Pin ESP32-C3 | Pin L298N | Opis |
| :--- | :--- | :--- | :--- |
| Enable (Kanał A) | `GPIO 4` | `ENA` | Załączenie mostka / PWM w trybie `ENA_COAST` |
| Input 1 | `GPIO 5` | `IN1` | Sterowanie polaryzacją `+` / PWM w trybie `ACTIVE_DISCHARGE` |
| Input 2 | `GPIO 6` | `IN2` | Sterowanie polaryzacją `-` / PWM w trybie `ACTIVE_DISCHARGE` |
| Wyjście na soczewki | — | `OUT1`, `OUT2` | Obie soczewki LCD podłączone do kanału A |
| Dioda statusowa | `GPIO 8` | — | Wbudowana dioda LED płytki ESP32-C3 |
| Masa | `GND` | `GND` | Wspólna masa zasilania i logiki |

### Diagnostyka oscyloskopem (dlaczego na `OUT1/OUT2` może być `0 V`?)

- **Po starcie ESP32-C3 przyciemnienie wynosi `0%`:** wszystkie piny (`ENA`, `IN1`, `IN2`) są celowo w stanie `0 V`. Aby zobaczyć przebieg AC/PWM na oscyloskopie, połącz się z WiFi `iSunglasses`, otwórz `http://192.168.4.1` i przesuń suwak powyżej `0%`.
- **Sondowanie różnicowe / masa oscyloskopu:** nie podpinaj krokodylka masy sondy oscyloskopowej do `OUT1` lub `OUT2`, jeśli ESP32/L298N są zasilane z komputera przez USB! Mierz `OUT1` względem `GND` na kanale 1 i `OUT2` względem `GND` na kanale 2 (funkcja `MATH: CH1 - CH2`), żeby nie zrobić zwarcia przez masę uziemioną w PC/oscyloskopie.
- **Sprawdź napięcia wejściowe mostka:** zmierz multimetrem `Vss` (zacisk `+5V` względem `GND` — musi być `4.5–5.5 V`) oraz napięcie na zacisku `+12V` (zalecane min. `7–9 V` po przetwornicy).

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
