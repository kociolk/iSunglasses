#pragma once

#include <pgmspace.h>

const char WEB_UI_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="pl">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <meta name="color-scheme" content="light dark">
  <title>iSunglasses — Sterownik LCD 100 Hz</title>
  <style>
    :root {
      color-scheme: light dark;

      --bg-light: #f3f5f8;
      --bg-dark: #101318;
      --card-light: #ffffff;
      --card-dark: #191e26;
      --border-light: #d6dde6;
      --border-dark: #2c3442;
      --text-light: #161b22;
      --text-dark: #edf2f7;
      --muted-light: #526071;
      --muted-dark: #9aa7b8;
      --track-light: #cfd8e3;
      --track-dark: #333e4f;
      --accent-light: #0d6efd;
      --accent-dark: #4dabf7;
      --danger-light: #c92a2a;
      --danger-dark: #ff6b6b;
      --ok-light: #198754;
      --ok-dark: #51cf66;
      --warn-light: #b85d00;
      --warn-dark: #ffa94d;

      --bg: var(--bg-light);
      --card: var(--card-light);
      --border: var(--border-light);
      --text: var(--text-light);
      --muted: var(--muted-light);
      --track: var(--track-light);
      --accent: var(--accent-light);
      --danger: var(--danger-light);
      --ok: var(--ok-light);
      --warn: var(--warn-light);

      @media (prefers-color-scheme: dark) {
        --bg: var(--bg-dark);
        --card: var(--card-dark);
        --border: var(--border-dark);
        --text: var(--text-dark);
        --muted: var(--muted-dark);
        --track: var(--track-dark);
        --accent: var(--accent-dark);
        --danger: var(--danger-dark);
        --ok: var(--ok-dark);
        --warn: var(--warn-dark);
      }

      @supports (color: light-dark(white, black)) {
        --bg: light-dark(var(--bg-light), var(--bg-dark));
        --card: light-dark(var(--card-light), var(--card-dark));
        --border: light-dark(var(--border-light), var(--border-dark));
        --text: light-dark(var(--text-light), var(--text-dark));
        --muted: light-dark(var(--muted-light), var(--muted-dark));
        --track: light-dark(var(--track-light), var(--track-dark));
        --accent: light-dark(var(--accent-light), var(--accent-dark));
        --danger: light-dark(var(--danger-light), var(--danger-dark));
        --ok: light-dark(var(--ok-light), var(--ok-dark));
        --warn: light-dark(var(--warn-light), var(--warn-dark));
      }

      accent-color: var(--accent);
    }

    * { box-sizing: border-box; }

    body {
      margin: 0;
      padding: 1rem;
      font-family: system-ui, -apple-system, sans-serif;
      background: var(--bg);
      color: var(--text);
      line-height: 1.45;
    }

    main {
      max-width: 34rem;
      margin: 0 auto;
      display: grid;
      gap: 1rem;
    }

    .card {
      background: var(--card);
      border: 1px solid var(--border);
      border-radius: 14px;
      padding: 1.15rem;
    }

    header {
      display: flex;
      justify-content: space-between;
      align-items: center;
      gap: 0.75rem;
      flex-wrap: wrap;
    }

    h1 {
      font-size: 1.25rem;
      margin: 0;
    }

    .badge {
      font-size: 0.8rem;
      font-weight: 600;
      padding: 0.25rem 0.6rem;
      border-radius: 999px;
      border: 1px solid var(--border);
      color: var(--muted);
    }

    .badge.active { color: var(--ok); border-color: var(--ok); }
    .badge.warn { color: var(--warn); border-color: var(--warn); }
    .badge.danger { color: var(--danger); border-color: var(--danger); }

    .tint-header {
      display: flex;
      justify-content: space-between;
      align-items: baseline;
      margin-bottom: 0.25rem;
    }

    .tint-value {
      font-size: 2.25rem;
      font-weight: 700;
      font-variant-numeric: tabular-nums;
    }

    .sub {
      font-size: 0.85rem;
      color: var(--muted);
    }

    /* Native accessible range slider */
    input[type="range"] {
      --slider-track-size: 0.65rem;
      --slider-thumb-size: 1.55rem;
      --slider-track-radius: 999px;
      --slider-thumb-radius: 50%;
      --slider-track-color: var(--track);
      --slider-fill-color: var(--accent);
      --slider-thumb-color: var(--accent);
      --attr-min: 0;
      --attr-max: 100;
      --control-value: 0;
      --slider-progress: calc(
        progress(var(--control-value), var(--attr-min), var(--attr-max)) * 100%
      );

      appearance: none;
      inline-size: 100%;
      block-size: 2.5rem;
      margin: 0;
      padding: 0;
      border: 0;
      background: transparent;
      cursor: pointer;
    }

    @supports not (opacity: progress(1, 0, 100)) {
      input[type="range"] {
        --slider-progress: calc(
          (var(--control-value) - var(--attr-min)) /
          (var(--attr-max) - var(--attr-min)) * 100%
        );
      }
    }

    input[type="range"]::-webkit-slider-runnable-track {
      block-size: var(--slider-track-size);
      border: 0;
      border-radius: var(--slider-track-radius);
      background: linear-gradient(
        to right,
        var(--slider-fill-color) var(--slider-progress),
        var(--slider-track-color) var(--slider-progress)
      );
    }

    input[type="range"]::-webkit-slider-thumb {
      -webkit-appearance: none;
      appearance: none;
      inline-size: var(--slider-thumb-size);
      block-size: var(--slider-thumb-size);
      margin-block-start: calc((var(--slider-track-size) - var(--slider-thumb-size)) / 2);
      border: 2px solid var(--card);
      border-radius: var(--slider-thumb-radius);
      background: var(--slider-thumb-color);
    }

    input[type="range"]::-moz-range-track {
      block-size: var(--slider-track-size);
      border: 0;
      border-radius: var(--slider-track-radius);
      background: var(--slider-track-color);
    }

    input[type="range"]::-moz-range-progress {
      block-size: var(--slider-track-size);
      border-radius: var(--slider-track-radius);
      background: var(--slider-fill-color);
    }

    input[type="range"]::-moz-range-thumb {
      inline-size: var(--slider-thumb-size);
      block-size: var(--slider-thumb-size);
      border: 2px solid var(--card);
      border-radius: var(--slider-thumb-radius);
      background: var(--slider-thumb-color);
    }

    input[type="range"]:focus-visible,
    button:focus-visible,
    select:focus-visible {
      outline: 2px solid var(--accent);
      outline-offset: 3px;
    }

    .presets {
      display: grid;
      grid-template-columns: repeat(5, 1fr);
      gap: 0.45rem;
      margin-top: 0.5rem;
    }

    button, select {
      font: inherit;
      color: var(--text);
      background: transparent;
      border: 1px solid var(--border);
      border-radius: 10px;
      padding: 0.55rem 0.5rem;
      cursor: pointer;
    }

    button:hover { border-color: var(--accent); }

    .presets button.is-selected {
      border-color: var(--accent);
      color: var(--accent);
      font-weight: 700;
    }

    .btn-stop {
      width: 100%;
      margin-top: 0.75rem;
      padding: 0.7rem 1rem;
      font-weight: 700;
      color: var(--danger);
      border-color: var(--danger);
    }

    .metrics {
      display: grid;
      grid-template-columns: repeat(2, 1fr);
      gap: 0.65rem;
      margin-top: 0.9rem;
      padding-top: 0.85rem;
      border-top: 1px solid var(--border);
      font-size: 0.85rem;
    }

    .metric-val {
      font-weight: 600;
      font-variant-numeric: tabular-nums;
    }

    details summary {
      cursor: pointer;
      font-weight: 600;
      list-style-position: inside;
    }

    .field-grid {
      display: grid;
      gap: 0.95rem;
      margin-top: 0.9rem;
    }

    .field-row {
      display: flex;
      justify-content: space-between;
      align-items: center;
      font-size: 0.9rem;
    }

    .note {
      font-size: 0.8rem;
      color: var(--muted);
      margin: 0.25rem 0 0;
    }
  </style>
</head>
<body>
  <main>
    <header class="card">
      <div>
        <h1>iSunglasses</h1>
        <div class="sub">Sterowanie fazowe 100 Hz · PWM1 / PWM2 (L298N)</div>
      </div>
      <span id="statusBadge" class="badge">Łączenie...</span>
    </header>

    <section class="card">
      <div class="tint-header">
        <label for="tintSlider">Przyciemnienie</label>
        <span id="tintLabel" class="tint-value">0%</span>
      </div>
      <input id="tintSlider" type="range" min="0" max="100" step="1" value="0" aria-valuetext="0 procent">

      <div class="presets">
        <button type="button" data-tint="0">0%</button>
        <button type="button" data-tint="25">25%</button>
        <button type="button" data-tint="50">50%</button>
        <button type="button" data-tint="75">75%</button>
        <button type="button" data-tint="100">100%</button>
      </div>

      <button id="stopBtn" class="btn-stop" type="button">STOP — Rozładuj do 0V</button>

      <div class="metrics">
        <div>
          <div class="sub">Przesunięcie fazy</div>
          <div id="phaseInfo" class="metric-val">0.0&deg;</div>
        </div>
        <div>
          <div class="sub">Względne V<sub>RMS</sub></div>
          <div id="rmsInfo" class="metric-val">0.0% Vpk</div>
        </div>
        <div>
          <div class="sub">Nośna PWM1 / PWM2</div>
          <div id="freqInfo" class="metric-val">100 Hz (10.0 ms)</div>
        </div>
        <div>
          <div class="sub">Składowa DC (sprzęt.)</div>
          <div class="metric-val">0.00 V (50% / 50%)</div>
        </div>
        <div>
          <div class="sub">Auto-wyłączenie</div>
          <div id="remTime" class="metric-val">--:--</div>
        </div>
        <div>
          <div class="sub">Wykonane cykle</div>
          <div id="cycleInfo" class="metric-val">0 cykli</div>
        </div>
      </div>
    </section>

    <details class="card">
      <summary>Parametry nośnej (100 Hz), fazy i ochrony LCD</summary>
      <div class="field-grid">
        <div>
          <div class="field-row">
            <label for="freqSlider">Częstotliwość nośna (PWM1 / PWM2)</label>
            <span id="freqVal" class="metric-val">100 Hz</span>
          </div>
          <input id="freqSlider" type="range" min="20" max="250" step="5" value="100">
          <p class="note">Domyślnie 100 Hz (okres T = 10 ms) — brak migotania i niskie straty przełączania w soczewce Samsung SSG-3100GB.</p>
        </div>

        <div>
          <div class="field-row">
            <label for="maxPhaseSlider">Limit maks. przesunięcia fazy</label>
            <span id="maxPhaseVal" class="metric-val">180&deg;</span>
          </div>
          <input id="maxPhaseSlider" type="range" min="30" max="180" step="5" value="180">
          <p class="note">180&deg; = pełna przeciwfaza (maksymalne V<sub>RMS</sub> i wygaszenie). Obniż przy testach wyższego napięcia step-up.</p>
        </div>

        <div>
          <div class="field-row">
            <label for="curveMode">Krzywa regulacji suwaka</label>
          </div>
          <select id="curveMode" style="width:100%;margin-top:0.35rem;">
            <option value="0">Liniowa faza (0&deg;&ndash;180&deg;, zalecana dla TN LCD)</option>
            <option value="1">Liniowe V_RMS (proporcjonalnie do napięcia skutecznego)</option>
          </select>
          <p class="note">Przy krzywej fazowej V<sub>RMS</sub> rośnie jak &radic;(faza/180&deg;), co szybko pokonuje próg zadziałania molekuł LCD.</p>
        </div>

        <div>
          <div class="field-row">
            <label for="timeoutSlider">Auto-wyłączenie (bezpieczeństwo)</label>
            <span id="timeoutVal" class="metric-val">30 min</span>
          </div>
          <input id="timeoutSlider" type="range" min="0" max="120" step="5" value="30">
          <p class="note">Po upływie czasu sterownik automatycznie rozładowuje soczewkę do 0 V (0 = bez limitu).</p>
        </div>
      </div>
    </details>
  </main>

  <script>
    const tintSlider = document.getElementById('tintSlider');
    const tintLabel = document.getElementById('tintLabel');
    const freqSlider = document.getElementById('freqSlider');
    const freqVal = document.getElementById('freqVal');
    const maxPhaseSlider = document.getElementById('maxPhaseSlider');
    const maxPhaseVal = document.getElementById('maxPhaseVal');
    const curveModeSel = document.getElementById('curveMode');
    const timeoutSlider = document.getElementById('timeoutSlider');
    const timeoutVal = document.getElementById('timeoutVal');
    const stopBtn = document.getElementById('stopBtn');
    const statusBadge = document.getElementById('statusBadge');
    const phaseInfoEl = document.getElementById('phaseInfo');
    const rmsInfoEl = document.getElementById('rmsInfo');
    const freqInfoEl = document.getElementById('freqInfo');
    const remTimeEl = document.getElementById('remTime');
    const cycleInfoEl = document.getElementById('cycleInfo');
    const presetBtns = Array.from(document.querySelectorAll('[data-tint]'));

    const sliders = [tintSlider, freqSlider, maxPhaseSlider, timeoutSlider];
    let isInteracting = false;
    let sendTimer = null;
    let ctrlSeq = 0;
    let inFlightCtrl = 0;

    function syncRangeVisual(el) {
      el.style.setProperty('--attr-min', el.min || 0);
      el.style.setProperty('--attr-max', el.max || 100);
      el.style.setProperty('--control-value', el.value);
    }

    function fmtTime(sec) {
      if (!sec || sec <= 0) return '--:--';
      const m = Math.floor(sec / 60);
      const s = sec % 60;
      return `${String(m).padStart(2, '0')}:${String(s).padStart(2, '0')}`;
    }

    function updateLocalLabels() {
      const tint = Number(tintSlider.value);
      tintLabel.textContent = `${tint}%`;
      tintSlider.setAttribute('aria-valuetext', `${tint} procent`);
      freqVal.textContent = `${freqSlider.value} Hz`;
      maxPhaseVal.textContent = `${maxPhaseSlider.value}\u00b0`;
      timeoutVal.textContent = Number(timeoutSlider.value) === 0 ? 'Wył.' : `${timeoutSlider.value} min`;
      presetBtns.forEach((btn) => {
        btn.classList.toggle('is-selected', Number(btn.dataset.tint) === tint);
      });
      sliders.forEach(syncRangeVisual);
    }

    async function postControl(params) {
      const seq = ++ctrlSeq;
      inFlightCtrl++;
      try {
        const body = new URLSearchParams(params);
        const res = await fetch('/api/control', {
          method: 'POST',
          headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
          body
        });
        if (res.ok && seq === ctrlSeq) {
          const data = await res.json();
          applyState(data, true);
        }
      } catch (_) {
      } finally {
        inFlightCtrl = Math.max(0, inFlightCtrl - 1);
      }
    }

    function scheduleSend(params) {
      clearTimeout(sendTimer);
      sendTimer = setTimeout(() => postControl(params), 55);
    }

    function applyState(st, skipSlidersIfBusy) {
      if (!skipSlidersIfBusy || !isInteracting) {
        tintSlider.value = st.tint;
        freqSlider.value = st.freq;
        maxPhaseSlider.value = st.maxPhase;
        curveModeSel.value = String(st.curveMode);
        timeoutSlider.value = st.timeoutMin;
        updateLocalLabels();
      }

      const periodMs = (1000 / Math.max(1, st.freq)).toFixed(1);
      phaseInfoEl.textContent = `${Number(st.phaseDeg).toFixed(1)}\u00b0`;
      rmsInfoEl.textContent = `${Number(st.rmsPct).toFixed(1)}% Vpk`;
      freqInfoEl.textContent = `${st.freq} Hz (${periodMs} ms)`;
      remTimeEl.textContent = st.timeoutMin === 0 ? 'Bez limitu' : fmtTime(st.remSec);
      cycleInfoEl.textContent = `${st.cycles} cykli`;

      statusBadge.className = 'badge';
      if (st.watchdog) {
        statusBadge.textContent = 'Watchdog STOP';
        statusBadge.classList.add('danger');
      } else if (st.timedOut) {
        statusBadge.textContent = 'Auto-wyłączono';
        statusBadge.classList.add('warn');
      } else if (st.active) {
        statusBadge.textContent = 'Aktywne AC (0V DC)';
        statusBadge.classList.add('active');
      } else {
        statusBadge.textContent = 'Czyste 0V (STOP)';
      }
    }

    async function pollState() {
      if (isInteracting || inFlightCtrl > 0) return;
      const seqBefore = ctrlSeq;
      try {
        const res = await fetch('/api/state');
        if (res.ok && seqBefore === ctrlSeq && !isInteracting && inFlightCtrl === 0) {
          applyState(await res.json(), true);
        }
      } catch (_) {
        statusBadge.textContent = 'Brak połączenia';
        statusBadge.className = 'badge danger';
      }
    }

    function bindSlider(el, buildParams) {
      el.addEventListener('input', () => {
        isInteracting = true;
        updateLocalLabels();
        scheduleSend(buildParams(el.value));
      });
      const commit = () => {
        if (!isInteracting) return;
        clearTimeout(sendTimer);
        isInteracting = false;
        postControl(buildParams(el.value));
      };
      el.addEventListener('change', commit);
      el.addEventListener('pointercancel', () => { isInteracting = false; });
      el.addEventListener('blur', () => { isInteracting = false; });
    }

    bindSlider(tintSlider, (v) => ({ tint: v, enabled: Number(v) > 0 ? 1 : 0 }));
    bindSlider(freqSlider, (v) => ({ freq: v }));
    bindSlider(maxPhaseSlider, (v) => ({ maxPhase: v }));
    bindSlider(timeoutSlider, (v) => ({ timeoutMin: v }));

    curveModeSel.addEventListener('change', () => {
      postControl({ curveMode: curveModeSel.value });
    });

    presetBtns.forEach((btn) => {
      btn.addEventListener('click', () => {
        const v = btn.dataset.tint;
        clearTimeout(sendTimer);
        isInteracting = false;
        tintSlider.value = v;
        updateLocalLabels();
        postControl({ tint: v, enabled: Number(v) > 0 ? 1 : 0 });
      });
    });

    stopBtn.addEventListener('click', () => {
      clearTimeout(sendTimer);
      isInteracting = false;
      tintSlider.value = 0;
      updateLocalLabels();
      postControl({ stop: 1 });
    });

    updateLocalLabels();
    pollState();
    setInterval(pollState, 1500);
  </script>
</body>
</html>
)rawliteral";
