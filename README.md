# iSunglasses

Sterownik elektronicznie przyciemnianych okularów przeciwsłonecznych zbudowany na bazie soczewki TN z aktywnych okularów 3D (**Samsung SSG-3100GB**), mikrokontrolera **ESP32-C3** (`esp32-c3-devkitm-1`) oraz mostka H **L298N**.

Projekt udostępnia responsywny panel WWW (z własnego punktu dostępu WiFi na ESP32-C3), umożliwiający płynną i dynamiczną regulację przyciemnienia poprzez **przesunięcie fazowe** dwóch przebiegów 100 Hz o wypełnieniu 50% (`PWM1` / `PWM2`), przy sprzętowo gwarantowanej zerowej składowej stałej DC.

---

## Zasada działania i najważniejsze funkcje

- **Sterowanie fazowe 100 Hz (`PWM1` / `PWM2` w przeciwfazie)**:
  - Oba kanały (`IN1` i `IN2`) generują sprzętowo (jeden wspólny timer LEDC, 12-bit, zegar XTAL `40 MHz`) przebieg prostokątny **50% / 50%** o częstotliwości nośnej **`100 Hz`** (okres $T = 10\text{ ms}$; zakres testowy `20–250 Hz`).
  - Przyciemnienie regulowane jest płynnie przez **przesunięcie fazowe $\varphi \in [0^\circ, 180^\circ]$** między `PWM1` a `PWM2`:
    - `0°` (`0%`) — oba wyjścia w fazie lub rozładowane do `0 V`: $V_{\text{RMS}} = 0\text{ V}$ (pełne otwarcie / przejrzystość),
    - `0° < φ < 180°` — na wyjściu różnicowym `OUT1–OUT2` powstaje symetryczny przebieg trójpoziomowy $+V_{\text{pk}} \rightarrow 0\text{ V} \rightarrow -V_{\text{pk}} \rightarrow 0\text{ V}$ (z aktywnym zwieraniem pojemności LCD do `0 V` w przerwach), gdzie $V_{\text{RMS}} = V_{\text{pk}} \sqrt{\varphi / 180^\circ}$,
    - `180°` (`100%`) — pełna przeciwfaza ($\pm V_{\text{pk}}$), $V_{\text{RMS}} = V_{\text{pk}}$ (maksymalne wygaszenie).
- **Panel WWW na żywo (`0–100%`)**:
  - Dynamiczne suwaki (wysyłka zmian co ~`55 ms` podczas przesuwania), presety (`0%`, `25%`, `50%`, `75%`, `100%`), przycisk awaryjny `STOP — Rozładuj do 0V`, motyw jasny/ciemny oraz telemetria na żywo (`Faza °`, `Względne V_RMS %`, `Częstotliwość`, `Auto-wyłączenie`, `Cykle`).
- **Własny Access Point WiFi + mDNS**: działa niezależnie od routera (`SSID: iSunglasses`, adres `http://192.168.4.1` lub `http://isunglasses.local`).
- **Ochrona elektrod ITO przed wypalaniem**:
  - **Sprzętowe `0.00 V` DC**: oba kanały pracują ze stałym wypełnieniem `50.00%` (`2048 / 4096` taktów) na jednym timerze sprzętowym — brak dryftu i asymetrii nawet pod obciążeniem WiFi.
  - **Bezpieczna aktualizacja fazy (`hpoint`)**: aktualizacje fazy są wygładzane (`soft-ramp` ok. `0.2 s` dla pełnego skoku) i blokowane w wąskim oknie wokół zboczy przełączania, by uniknąć przekłamań pojedynczych impulsów.
  - **Aktywne rozładowanie przy `0%` / `STOP`**: w stanie spoczynku wyjścia `IN1=0, IN2=0` są krótko zwierane (`ENA=HIGH`, `100 µs`) w celu rozładowania pojemności LCD, po czym mostek jest wyłączany (`ENA=LOW`).
  - **Limit maks. fazy (`30°–180°`)**, **Auto-wyłączenie (`0–120 min`, domyślnie `30 min`)** oraz **Watchdog timera (`250 ms`)**.

---

## Połączenia sprzętowe i schemat (ESP32-C3 + Przetwornica + L298N)

```text
  [ Zasilanie 5V (USB / Powerbank) ]
        │                    │
        │                    ▼
        │        [ Przetwornica Step-Up ]  (np. XL6009 / MT3608; dla 5–14 V RMS na LCD
        │          IN+          OUT+        uwzględnij spadek ~2–2.5 V na mostku L298N!)
        │           │            │
        ▼           ▼            ▼
  [ ESP32-C3 ]     GND ──────► [ L298N: zacisk śrubowy +12V / GND ]
   (logika 3.3V)                 │  Zworka 5V-EN (nad +12V/GND): ZAŁOŻONA dla 7V–15V
                                 │
   GPIO 4 ──► [ Konwerter ] ──► ENA   (zworka ENA-+5V: ZDJĘTA!)
   GPIO 5 ──► [ poziomów  ] ──► IN1   (PWM1: 100 Hz, 50%, faza 0°)
   GPIO 6 ──► [ 3.3V -> 5V] ──► IN2   (PWM2: 100 Hz, 50%, faza 0°..180°)
   GND    ────────────────────► GND   (OBOWIĄZKOWA wspólna masa ESP32-C3, przetwornicy i L298N!)
                                 │
                              OUT1, OUT2 ──► [ Soczewka LCD (np. Samsung SSG-3100GB) ]
```

> **Uwagi praktyczne (L298N i dobór 5–14 V RMS):**
> 1. **Spadek napięcia na L298N:** L298N jest mostkiem bipolarnym (Darlington), więc wprowadza spadek ok. `2.0–2.5 V` między zaciskiem zasilania `+12V` a wyjściem `OUT1–OUT2`. Szukając na biurku napięcia nasycenia soczewki (`5–14 V RMS`), mierz napięcie **bezpośrednio na wyjściu `OUT1–OUT2`** przy fazie `180°` (suwak `100%`), a nie na samej przetwornicy.
> 2. **Zworka `5V-EN`:** Dla zasilania mostka powyżej `7 V` (np. `8–16 V`) zostaw zworkę `5V-EN` założoną (wbudowany stabilizator `78M05` zasili logikę `5 V`).
> 3. **Poziomy `3.3V -> 5V`:** Jeśli przy wyższym `Vss` klon L298N nie przełącza stabilnie od `3.3 V`, użyj konwertera poziomów (np. `74AHCT125`).

### Diagnostyka oscyloskopem (JAK PODŁĄCZYĆ BEZPIECZNIE)

- **NIE podpinaj krokodylka masy sondy do `OUT1` ani `OUT2`**, jeśli używasz oscyloskopu stacjonarnego (uziemionego przez PE) przy zasilaniu ESP32 z PC przez USB! Grozi to twardym zwarciem wyjścia mostka do ziemi!
- **Prawidłowe podłączenie na oscyloskopie 2-kanałowym:**
  - Oba krokodylki masy podepnij do wspólnego **`GND`** układu.
  - **CH1** $\rightarrow$ **`OUT1`**, **CH2** $\rightarrow$ **`OUT2`**.
  - Włącz funkcję matematyczną **`MATH: CH1 - CH2`**.
  - Na `CH1` i `CH2` zobaczysz prostokąty `100 Hz` (`0..+Vpk`, 50% wypełnienia) przesuwające się względem siebie, a na `MATH: CH1 - CH2` zobaczysz prawdziwy dwubiegunowy przebieg na soczewce (`+Vpk / 0 / -Vpk`) z pomiarem `Vrms` i `Mean ≈ 0.00 V`.
- **Oscyloskop 1-kanałowy uziemiony:** mierz po kolei `OUT1` względem `GND` i `OUT2` względem `GND` (bezpośrednio między `OUT1` i `OUT2` możesz mierzyć wyłącznie **w pełni izolowanym/bateryjnym** oscyloskopem bez podpiętego USB/ładowarki oraz pływającym **multimetrem bateryjnym** na `DC V`, który powinien wskazywać `~0.00 V`).

---

## Budowanie i wgrywanie (PlatformIO)

```bash
# Kompilacja firmware
pio run

# Wgranie przez USB
pio run -t upload

# Podgląd logów szeregowych (115200 bps)
pio device monitor -b 115200
```

## API HTTP

- `GET /` — strona HTML panelu sterowania.
- `GET /api/state` — bieżący stan JSON (`enabled`, `tint`, `rampedTint`, `phaseDeg`, `rmsPct`, `freq`, `maxPhase`, `curveMode`, `timeoutMin`, `remSec`, `active`, `timedOut`, `watchdog`, `cycles`).
- `POST /api/control` — parametry `application/x-www-form-urlencoded`: `tint`, `enabled`, `freq`, `maxPhase`, `curveMode`, `timeoutMin` lub `stop=1`.
