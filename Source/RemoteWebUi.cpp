#include "RemoteWebUi.h"
#include "Utf8Text.h"

namespace RemoteWebUi
{
    juce::String getManifestJson()
    {
        return utf8Text(R"JSON({
  "name": "CueStage Remote",
  "short_name": "CueStage",
  "start_url": "/",
  "display": "standalone",
  "background_color": "#1a1a1a",
  "theme_color": "#143024"
})JSON");
    }

    juce::String getIndexHtml()
    {
        // MSVC の単一文字列リテラル上限 (16380 バイト) を避けるため、HTML/CSS/JS を分割して結合する
        const char* partHeadAndCss = R"HTML(<!DOCTYPE html>
<html lang="ja">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no, viewport-fit=cover">
<meta name="theme-color" content="#143024">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
<link rel="manifest" href="/manifest.json">
<title>CueStage Remote</title>
<style>
  :root {
    --bg: #1c1c1c;
    --panel: #252525;
    --row-even: #2c2c2c;
    --row-odd: #242424;
    --border: #383838;
    --text: #f2f2f2;
    --muted: #9e9e9e;
    --blue: #1e90ff;
    --green: #32cd32;
    --now-bg: #143024;
    --danger: #9e2a2b;
    --danger-armed: #e63946;
    --accent: #2c6bed;
  }
  * { box-sizing: border-box; -webkit-tap-highlight-color: transparent; }
  html, body {
    margin: 0; padding: 0; height: 100%; width: 100%;
    background: var(--bg); color: var(--text);
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", "Hiragino Sans", "Yu Gothic UI", sans-serif;
    overflow: hidden; touch-action: manipulation;
  }
  .app {
    display: flex; flex-direction: column; height: 100dvh; width: 100%;
    padding-top: env(safe-area-inset-top);
    padding-bottom: env(safe-area-inset-bottom);
  }
  header {
    display: flex; align-items: center; justify-content: space-between; gap: 6px;
    padding: 8px 10px; background: #141414; border-bottom: 1px solid var(--border);
    flex-shrink: 0;
  }
  .brand { display: flex; align-items: center; gap: 8px; min-width: 0; }
  .brand-title { font-weight: 700; font-size: 15px; white-space: nowrap; }
  .pill {
    font-size: 11px; padding: 3px 8px; border-radius: 999px; font-weight: 600;
    background: #333; color: #ddd; white-space: nowrap;
  }
  .pill.ok { background: #174a2b; color: #8af7a8; }
  .pill.warn { background: #5a3c12; color: #ffd080; }
  .pill.err { background: #5a1818; color: #ff9c9c; }
  .header-actions { display: flex; gap: 6px; flex-shrink: 0; }
  .mini-btn {
    border: 1px solid #4a4a4a; background: #2c2c2c; color: var(--text);
    border-radius: 8px; padding: 6px 9px; font-size: 12px; font-weight: 600;
  }
  .mini-btn.active { background: #1d4e89; border-color: #4aa3ff; color: #fff; }
  .mini-btn.locked { background: #6b3d00; border-color: #f4a261; color: #fff; }
  .now-playing {
    background: var(--now-bg); border-bottom: 1px solid #24503c;
    padding: 8px 12px; flex-shrink: 0;
  }
  .now-top { display: flex; justify-content: space-between; align-items: baseline; gap: 8px; }
  .now-title {
    font-size: 14px; font-weight: 600; white-space: nowrap; overflow: hidden; text-overflow: ellipsis;
  }
  .now-clock { font-variant-numeric: tabular-nums; font-size: 13px; color: #a7f3c0; flex-shrink: 0; }
  .interrupt-bar {
    margin-top: 4px; font-size: 12px; color: #ffb3b3; display: none;
  }
  .interrupt-bar.active { display: block; }
  .cue-list {
    flex: 1; overflow-y: auto; -webkit-overflow-scrolling: touch;
    background: #202020;
  }
  .cue-empty {
    padding: 32px 16px; text-align: center; color: var(--muted); font-size: 14px;
  }
  .cue-row {
    display: flex; align-items: center; gap: 8px;
    padding: 10px 10px 10px 12px; border-bottom: 1px solid #2f2f2f;
    background: var(--row-even); position: relative; min-height: 52px;
    user-select: none;
  }
  .cue-row:nth-child(odd) { background: var(--row-odd); }
  .cue-row.selected { background: rgba(30, 144, 255, 0.34); }
  .cue-row.playing { box-shadow: inset 0 0 0 9999px rgba(50, 205, 50, 0.16); }
  .status-dot {
    width: 12px; height: 12px; border-radius: 50%; flex-shrink: 0;
    border: 1.5px solid #777; background: transparent;
  }
  .cue-row.playing .status-dot { background: var(--green); border-color: var(--green); }
  .color-bar { width: 4px; height: 30px; border-radius: 2px; flex-shrink: 0; }
  .cue-num { width: 32px; font-size: 13px; color: #cfcfcf; font-variant-numeric: tabular-nums; flex-shrink: 0; }
  .cue-info { flex: 1; min-width: 0; }
  .cue-name { font-size: 15px; font-weight: 600; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
  .cue-meta { display: flex; gap: 6px; align-items: center; margin-top: 2px; font-size: 11px; color: var(--muted); }
  .tag { padding: 1px 5px; border-radius: 4px; background: #343434; color: #d0d0d0; }
  .tag.auto { color: #7ef29a; }
  .row-play-btn {
    border: 1px solid #4d4d4d; background: #333; color: #fff;
    border-radius: 8px; width: 40px; height: 36px; font-size: 14px;
    display: flex; align-items: center; justify-content: center; flex-shrink: 0;
  }
  .row-play-btn:active { background: #4f4f4f; }
  .controls {
    background: #171717; border-top: 1px solid var(--border);
    padding: 8px; display: flex; flex-direction: column; gap: 6px; flex-shrink: 0;
  }
  .controls.readonly { opacity: 0.45; pointer-events: none; }
  .btn-grid-4 { display: grid; grid-template-columns: repeat(4, 1fr); gap: 6px; }
  .btn-grid-5 { display: grid; grid-template-columns: repeat(5, 1fr); gap: 6px; }
  .ctrl-btn {
    border: 1px solid #444; background: #2c2c2c; color: var(--text);
    border-radius: 10px; min-height: 46px; padding: 6px 4px;
    font-size: 13px; font-weight: 700; display: flex; flex-direction: column;
    align-items: center; justify-content: center; line-height: 1.15;
  }
  .ctrl-btn:active { transform: scale(0.97); background: #3e3e3e; }
  .ctrl-btn.primary { background: #1e5bb8; border-color: #4688f1; }
  .ctrl-btn.play { background: #1e6b3a; border-color: #3bb26b; }
  .ctrl-btn.danger { background: var(--danger); border-color: #c94a4b; }
  .ctrl-btn.armed { background: var(--danger-armed); border-color: #ff9999; }
  .ctrl-btn.toggle-on { background: #1d4e89; border-color: #4aa3ff; }
  .ctrl-btn .sub { font-size: 10px; font-weight: 500; opacity: 0.85; margin-top: 2px; }
  .vol-row {
    display: flex; align-items: center; gap: 6px; padding-top: 2px;
  }
  .vol-row .ctrl-btn { min-height: 38px; padding: 4px 8px; font-size: 12px; flex-shrink: 0; }
  .vol-slider-wrap { display: flex; align-items: center; gap: 6px; flex: 1; min-width: 0; }
  .vol-slider-wrap input[type=range] { flex: 1; accent-color: #4aa3ff; height: 28px; }
  .vol-val { width: 42px; text-align: right; font-size: 12px; font-variant-numeric: tabular-nums; }
  .toast {
    position: fixed; left: 50%; bottom: 180px; transform: translateX(-50%);
    background: rgba(20, 20, 20, 0.94); border: 1px solid #666; color: #fff;
    padding: 8px 14px; border-radius: 999px; font-size: 13px; z-index: 50;
    opacity: 0; pointer-events: none; transition: opacity 0.2s; max-width: 90%; text-align: center;
  }
  .toast.show { opacity: 1; }
  .modal-backdrop {
    position: fixed; inset: 0; background: rgba(0,0,0,0.78); z-index: 100;
    display: none; align-items: center; justify-content: center; padding: 20px;
  }
  .modal-backdrop.show { display: flex; }
  .modal {
    background: #242424; border: 1px solid #444; border-radius: 14px;
    padding: 18px; width: 100%; max-width: 320px;
  }
  .modal h2 { margin: 0 0 8px; font-size: 17px; }
  .modal p { margin: 0 0 12px; font-size: 13px; color: #ccc; }
  .modal input {
    width: 100%; padding: 10px 12px; font-size: 18px; letter-spacing: 3px;
    border-radius: 8px; border: 1px solid #555; background: #141414; color: #fff;
    margin-bottom: 12px; text-align: center;
  }
  .modal button {
    width: 100%; padding: 11px; border: none; border-radius: 8px;
    background: var(--accent); color: #fff; font-size: 15px; font-weight: 700;
  }
</style>
</head>
)HTML";

        const char* partBody = R"HTML(<body>
<div class="app">
  <header>
    <div class="brand">
      <span class="brand-title">CueStage</span>
      <span id="connPill" class="pill warn">接続中...</span>
      <span id="clientsPill" class="pill" style="display:none"></span>
    </div>
    <div class="header-actions">
      <button id="wakeBtn" class="mini-btn" type="button">常時ON</button>
      <button id="safetyBtn" class="mini-btn active" type="button">安全確認</button>
      <button id="lockBtn" class="mini-btn" type="button">操作可</button>
    </div>
  </header>

  <div class="now-playing">
    <div class="now-top">
      <div id="nowText" class="now-title">再生中: なし</div>
      <div id="nowClock" class="now-clock"></div>
    </div>
    <div id="interruptBar" class="interrupt-bar"></div>
  </div>

  <div id="cueList" class="cue-list">
    <div class="cue-empty">CueStage に接続しています...</div>
  </div>

  <div id="controls" class="controls">
    <div class="btn-grid-4">
      <button class="ctrl-btn primary" data-action="go" type="button">Go</button>
      <button class="ctrl-btn play" data-action="play" type="button">再生</button>
      <button class="ctrl-btn" data-action="stop" type="button">停止</button>
      <button id="stopAllBtn" class="ctrl-btn danger" data-action="stop_all" data-guard="1" type="button">全停止</button>
    </div>
    <div class="btn-grid-5">
      <button id="prevBtn" class="ctrl-btn" data-action="prev_song" type="button">前の曲</button>
      <button id="nextBtn" class="ctrl-btn" data-action="next_song" type="button">次の曲</button>
      <button id="fadeInBtn" class="ctrl-btn" data-action="fade_in" type="button">フェードIN<span id="fadeInSub" class="sub">2.0s</span></button>
      <button id="fadeOutBtn" class="ctrl-btn" data-action="fade_out" type="button">フェードOUT<span id="fadeOutSub" class="sub">2.0s</span></button>
      <button id="interruptBtn" class="ctrl-btn danger" data-action="interrupt" data-guard="1" type="button">割り込み</button>
    </div>
    <div class="vol-row">
      <button id="randomBtn" class="ctrl-btn" type="button">ランダム</button>
      <button id="autoVolBtn" class="ctrl-btn" type="button">自動音量</button>
      <button id="muteBtn" class="ctrl-btn" type="button">ミュート</button>
      <div class="vol-slider-wrap">
        <input id="volSlider" type="range" min="0" max="100" step="1" value="100">
        <span id="volVal" class="vol-val">100%</span>
      </div>
    </div>
  </div>
</div>

<div id="toast" class="toast"></div>

<div id="pinModal" class="modal-backdrop">
  <div class="modal">
    <h2>PIN 認証</h2>
    <p id="pinMsg">CueStage のリモート操作 PIN を入力してください。</p>
    <input id="pinInput" type="password" inputmode="numeric" autocomplete="off" placeholder="PIN">
    <button id="pinSubmit" type="button">接続</button>
  </div>
</div>
)HTML";

        const char* partScript = R"HTML(<script>
(() => {
  const els = {
    connPill: document.getElementById('connPill'),
    clientsPill: document.getElementById('clientsPill'),
    wakeBtn: document.getElementById('wakeBtn'),
    safetyBtn: document.getElementById('safetyBtn'),
    lockBtn: document.getElementById('lockBtn'),
    nowText: document.getElementById('nowText'),
    nowClock: document.getElementById('nowClock'),
    interruptBar: document.getElementById('interruptBar'),
    cueList: document.getElementById('cueList'),
    controls: document.getElementById('controls'),
    prevBtn: document.getElementById('prevBtn'),
    nextBtn: document.getElementById('nextBtn'),
    fadeInSub: document.getElementById('fadeInSub'),
    fadeOutSub: document.getElementById('fadeOutSub'),
    randomBtn: document.getElementById('randomBtn'),
    autoVolBtn: document.getElementById('autoVolBtn'),
    muteBtn: document.getElementById('muteBtn'),
    volSlider: document.getElementById('volSlider'),
    volVal: document.getElementById('volVal'),
    toast: document.getElementById('toast'),
    pinModal: document.getElementById('pinModal'),
    pinMsg: document.getElementById('pinMsg'),
    pinInput: document.getElementById('pinInput'),
    pinSubmit: document.getElementById('pinSubmit')
  };

  let ws = null;
  let state = null;
  let reconnectTimer = null;
  let reconnectDelayMs = 1000;
  let readonlyMode = false;
  let safetyConfirm = true;
  let wakeLock = null;
  let armedBtn = null;
  let armedTimer = null;
  let draggingVol = false;
  let volSendTimer = null;
  let lastSelectedId = null;
  let toastTimer = null;

  const urlParams = new URLSearchParams(location.search);
  let pin = urlParams.get('pin') || sessionStorage.getItem('cuestage_pin') || '';
  if (pin) sessionStorage.setItem('cuestage_pin', pin);

  function showToast(msg) {
    els.toast.textContent = msg;
    els.toast.classList.add('show');
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => els.toast.classList.remove('show'), 2400);
  }

  function makeReqId() {
    if (window.crypto && crypto.randomUUID) return crypto.randomUUID();
    return String(Date.now()) + '-' + Math.random().toString(16).slice(2);
  }

  function setConnStatus(kind, text) {
    els.connPill.className = 'pill ' + kind;
    els.connPill.textContent = text;
  }

  function sendCommand(action, extra = {}) {
    if (readonlyMode) {
      showToast('閲覧専用モードです');
      return;
    }
    if (!ws || ws.readyState !== WebSocket.OPEN) {
      showToast('未接続のため送信できません');
      return;
    }
    const payload = Object.assign({ type: 'command', requestId: makeReqId(), action }, extra);
    ws.send(JSON.stringify(payload));
  }

  function clearArmed() {
    if (armedBtn) {
      armedBtn.classList.remove('armed');
      armedBtn.textContent = armedBtn.dataset.origLabel || armedBtn.textContent;
      armedBtn = null;
    }
    clearTimeout(armedTimer);
  }

  function handleGuardedAction(btn, action) {
    if (readonlyMode) { showToast('閲覧専用モードです'); return; }
    if (!safetyConfirm) { sendCommand(action); return; }
    if (armedBtn === btn) {
      clearArmed();
      sendCommand(action);
      return;
    }
    clearArmed();
    if (!btn.dataset.origLabel) btn.dataset.origLabel = btn.textContent;
    armedBtn = btn;
    btn.classList.add('armed');
    btn.textContent = 'もう一度押す';
    armedTimer = setTimeout(clearArmed, 3000);
  }

  function renderCueList() {
    if (!state || !Array.isArray(state.cues)) return;
    if (state.cues.length === 0) {
      els.cueList.innerHTML = '<div class="cue-empty">キューがありません</div>';
      return;
    }
    const playingSet = new Set((state.playing || []).map(p => p.cueId));
    const frag = document.createDocumentFragment();
    let selectedRowEl = null;

    for (const cue of state.cues) {
      const row = document.createElement('div');
      row.className = 'cue-row';
      if (cue.id === state.selectedCueId) {
        row.classList.add('selected');
        selectedRowEl = row;
      }
      if (playingSet.has(cue.id)) row.classList.add('playing');

      const dot = document.createElement('span');
      dot.className = 'status-dot';
      row.appendChild(dot);

      const bar = document.createElement('span');
      bar.className = 'color-bar';
      bar.style.background = cue.colorHex || '#4a90e2';
      row.appendChild(bar);

      const num = document.createElement('span');
      num.className = 'cue-num';
      num.textContent = cue.cueNumber || '';
      row.appendChild(num);

      const info = document.createElement('div');
      info.className = 'cue-info';
      const nameEl = document.createElement('div');
      nameEl.className = 'cue-name';
      nameEl.textContent = cue.name || '(無題)';
      info.appendChild(nameEl);

      const meta = document.createElement('div');
      meta.className = 'cue-meta';
      const dur = document.createElement('span');
      dur.textContent = cue.durationText || '';
      meta.appendChild(dur);
      if (cue.isWait) {
        const t = document.createElement('span'); t.className = 'tag'; t.textContent = '待機'; meta.appendChild(t);
      }
      if (cue.autoAdvance) {
        const t = document.createElement('span'); t.className = 'tag auto'; t.textContent = '自動→'; meta.appendChild(t);
      }
      if (cue.loop) {
        const t = document.createElement('span'); t.className = 'tag'; t.textContent = 'ループ'; meta.appendChild(t);
      }
      info.appendChild(meta);
      row.appendChild(info);

      const playBtn = document.createElement('button');
      playBtn.type = 'button';
      playBtn.className = 'row-play-btn';
      playBtn.textContent = '▶';
      playBtn.addEventListener('click', (e) => {
        e.stopPropagation();
        sendCommand('play_cue', { cueId: cue.id });
      });
      row.appendChild(playBtn);

      row.addEventListener('click', () => {
        sendCommand('select_cue', { cueId: cue.id });
      });
      row.addEventListener('dblclick', () => {
        sendCommand('play_cue', { cueId: cue.id });
      });

      frag.appendChild(row);
    }

    els.cueList.innerHTML = '';
    els.cueList.appendChild(frag);

    if (selectedRowEl && state.selectedCueId !== lastSelectedId) {
      lastSelectedId = state.selectedCueId;
      selectedRowEl.scrollIntoView({ block: 'nearest', behavior: 'smooth' });
    }
  }

  function renderState() {
    if (!state) return;
    els.nowText.textContent = state.nowPlayingText || '再生中: なし';
    els.nowClock.textContent = state.playbackTimeText || '';
    if (state.interrupt && state.interrupt.active) {
      els.interruptBar.textContent = state.interrupt.statusText || '割り込み再生中';
      els.interruptBar.classList.add('active');
    } else {
      els.interruptBar.classList.remove('active');
    }

    if (typeof state.connectedClients === 'number' && state.connectedClients > 0) {
      els.clientsPill.style.display = 'inline-block';
      els.clientsPill.textContent = state.connectedClients + '台';
    } else {
      els.clientsPill.style.display = 'none';
    }

    els.prevBtn.disabled = !state.canPlayPrev;
    els.nextBtn.disabled = !state.canPlayNext;
    els.fadeInSub.textContent = Number(state.fadeInSeconds ?? 2).toFixed(1) + 's';
    els.fadeOutSub.textContent = Number(state.fadeOutSeconds ?? 2).toFixed(1) + 's';
    els.randomBtn.classList.toggle('toggle-on', !!state.randomEnabled);
    els.autoVolBtn.classList.toggle('toggle-on', !!state.autoVolumeEnabled);
    els.muteBtn.classList.toggle('toggle-on', !!state.masterMuted);
    els.muteBtn.textContent = state.masterMuted ? '解除' : 'ミュート';

    if (!draggingVol && typeof state.masterVolumePercent === 'number') {
      const v = Math.round(state.masterVolumePercent);
      els.volSlider.value = String(v);
      els.volVal.textContent = v + '%';
    }

    renderCueList();
  }

  function connect() {
    clearTimeout(reconnectTimer);
    setConnStatus('warn', '接続中...');
    const proto = location.protocol === 'https:' ? 'wss:' : 'ws:';
    const wsUrl = `${proto}//${location.host}/ws?role=remote&pin=${encodeURIComponent(pin)}`;
    const socket = new WebSocket(wsUrl);
    ws = socket;

    socket.onopen = () => {
      reconnectDelayMs = 1000;
      els.pinModal.classList.remove('show');
      setConnStatus('ok', '接続中');
    };

    socket.onmessage = (ev) => {
      let msg = null;
      try { msg = JSON.parse(ev.data); } catch (_) { return; }
      if (!msg || !msg.type) return;

      if (msg.type === 'snapshot') {
        state = msg;
        renderState();
      } else if (msg.type === 'playback_tick') {
        if (state) {
          state.playbackTimeText = msg.playbackTimeText || '';
          state.playing = msg.playing || state.playing;
          els.nowClock.textContent = state.playbackTimeText;
        }
      } else if (msg.type === 'error') {
        if (msg.code === 'auth_failed') {
          els.pinMsg.textContent = 'PIN が一致しません。再度入力してください。';
          els.pinModal.classList.add('show');
          setConnStatus('err', '認証エラー');
          socket.close();
          return;
        }
        showToast(msg.message || 'エラーが発生しました');
      }
    };

    socket.onclose = (ev) => {
      if (ws !== socket) return;
      if (ev.code === 4001) {
        els.pinMsg.textContent = 'PIN が必要です。CueStage 側の設定を確認してください。';
        els.pinModal.classList.add('show');
        setConnStatus('err', '認証必要');
        return;
      }
      setConnStatus('warn', '再接続中...');
      reconnectTimer = setTimeout(connect, reconnectDelayMs);
      reconnectDelayMs = Math.min(3000, reconnectDelayMs + 500);
    };

    socket.onerror = () => {
      try { socket.close(); } catch (_) {}
    };
  }

  document.querySelectorAll('.ctrl-btn[data-action]').forEach((btn) => {
    btn.addEventListener('click', () => {
      const action = btn.dataset.action;
      if (btn.dataset.guard === '1') {
        handleGuardedAction(btn, action);
      } else {
        clearArmed();
        sendCommand(action);
      }
    });
  });

  els.randomBtn.addEventListener('click', () => {
    sendCommand('set_random', { value: !(state && state.randomEnabled) });
  });
  els.autoVolBtn.addEventListener('click', () => {
    sendCommand('set_auto_volume', { value: !(state && state.autoVolumeEnabled) });
  });
  els.muteBtn.addEventListener('click', () => {
    sendCommand('set_master_mute', { value: !(state && state.masterMuted) });
  });

  els.volSlider.addEventListener('pointerdown', () => { draggingVol = true; });
  els.volSlider.addEventListener('pointerup', () => { draggingVol = false; });
  els.volSlider.addEventListener('change', () => {
    draggingVol = false;
    const v = Number(els.volSlider.value);
    els.volVal.textContent = v + '%';
    sendCommand('set_master_volume', { value: v });
  });
  els.volSlider.addEventListener('input', () => {
    const v = Number(els.volSlider.value);
    els.volVal.textContent = v + '%';
    clearTimeout(volSendTimer);
    volSendTimer = setTimeout(() => sendCommand('set_master_volume', { value: v }), 60);
  });

  els.lockBtn.addEventListener('click', () => {
    readonlyMode = !readonlyMode;
    els.lockBtn.textContent = readonlyMode ? '閲覧専用' : '操作可';
    els.lockBtn.classList.toggle('locked', readonlyMode);
    els.controls.classList.toggle('readonly', readonlyMode);
    clearArmed();
  });

  els.safetyBtn.addEventListener('click', () => {
    safetyConfirm = !safetyConfirm;
    els.safetyBtn.classList.toggle('active', safetyConfirm);
    clearArmed();
    showToast(safetyConfirm ? '全停止・割り込みは2回押しで確認します' : '安全確認をオフにしました');
  });

  async function toggleWakeLock() {
    if (!('wakeLock' in navigator)) {
      showToast('このブラウザは画面常時ONに非対応です');
      return;
    }
    try {
      if (wakeLock) {
        await wakeLock.release();
        wakeLock = null;
        els.wakeBtn.classList.remove('active');
        showToast('画面常時ONを解除しました');
      } else {
        wakeLock = await navigator.wakeLock.request('screen');
        wakeLock.addEventListener('release', () => {
          wakeLock = null;
          els.wakeBtn.classList.remove('active');
        });
        els.wakeBtn.classList.add('active');
        showToast('画面常時ONを有効にしました');
      }
    } catch (_) {
      showToast('画面常時ONを開始できませんでした');
    }
  }
  els.wakeBtn.addEventListener('click', toggleWakeLock);

  els.pinSubmit.addEventListener('click', () => {
    pin = els.pinInput.value.trim();
    sessionStorage.setItem('cuestage_pin', pin);
    els.pinModal.classList.remove('show');
    connect();
  });
  els.pinInput.addEventListener('keydown', (e) => {
    if (e.key === 'Enter') els.pinSubmit.click();
  });

  connect();
})();
</script>
</body>
</html>
)HTML";

        juce::String html;
        html << utf8Text(partHeadAndCss) << utf8Text(partBody) << utf8Text(partScript);
        return html;
    }
}
