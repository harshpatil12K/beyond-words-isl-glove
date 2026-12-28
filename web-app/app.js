// Default 15 active 4-finger combinations (Key = T-I-M-R where 1 = Bent, 0 = Flat)
const DEFAULT_SIGNS = [
  // 1-Finger signs
  { key: "1000", t: 1, i: 0, m: 0, r: 0, count: 1, phrase: "Hello" },
  { key: "0100", t: 0, i: 1, m: 0, r: 0, count: 1, phrase: "Thank you" },
  { key: "0010", t: 0, i: 0, m: 1, r: 0, count: 1, phrase: "I need water" },
  { key: "0001", t: 0, i: 0, m: 0, r: 1, count: 1, phrase: "Excuse me" },
  // 2-Finger signs
  { key: "1100", t: 1, i: 1, m: 0, r: 0, count: 2, phrase: "Yes, please" },
  { key: "1010", t: 1, i: 0, m: 1, r: 0, count: 2, phrase: "No, thank you" },
  { key: "0110", t: 0, i: 1, m: 1, r: 0, count: 2, phrase: "Help me" },
  { key: "1001", t: 1, i: 0, m: 0, r: 1, count: 2, phrase: "Good morning" },
  { key: "0101", t: 0, i: 1, m: 0, r: 1, count: 2, phrase: "I am hungry" },
  { key: "0011", t: 0, i: 0, m: 1, r: 1, count: 2, phrase: "Please wait" },
  // 3-Finger signs
  { key: "1110", t: 1, i: 1, m: 1, r: 0, count: 3, phrase: "How are you?" },
  { key: "1101", t: 1, i: 1, m: 0, r: 1, count: 3, phrase: "I am fine" },
  { key: "1011", t: 1, i: 0, m: 1, r: 1, count: 3, phrase: "Nice to meet you" },
  { key: "0111", t: 0, i: 1, m: 1, r: 1, count: 3, phrase: "Call my family" },
  // 4-Finger sign
  { key: "1111", t: 1, i: 1, m: 1, r: 1, count: 4, phrase: "I need a doctor" }
];

const STORAGE_KEY = "beyondwords_phrases_v1";
const BEND_THRESHOLD = 50; // Volume <= 50% (bent >= 50%) counts as BENT

// App state
let signs = loadSigns();
let activeFilter = "all";
let searchQuery = "";
let popupTimer = null;

// Finger levels: 100 = TOP (FLAT / 0% bent), 0 = BOTTOM (BENT / 100% bent)
const fingerVolume = {
  thumb: 100,
  index: 100,
  middle: 100,
  ring: 100
};

// Placeholder BLE UUIDs (will pair directly with ESP32 sketch in final step)
const BLE_SERVICE_UUID = "12345678-1234-5678-1234-56789abcdef0";
const BLE_CHAR_UUID = "12345678-1234-5678-1234-56789abcdef1";
let bleDevice = null;

// ---------- Storage ----------
function loadSigns() {
  try {
    const saved = localStorage.getItem(STORAGE_KEY);
    if (saved) {
      const parsed = JSON.parse(saved);
      if (Array.isArray(parsed) && parsed.length === DEFAULT_SIGNS.length) return parsed;
    }
  } catch (err) {
    console.warn("Could not read saved phrases:", err);
  }
  return DEFAULT_SIGNS.map((s) => ({ ...s }));
}

function saveSigns() {
  localStorage.setItem(STORAGE_KEY, JSON.stringify(signs));
}

// ---------- Mini Hand SVG for Cards ----------
function miniHandSvg(t, i, m, r) {
  const colFlat = "#d19a47";
  const colBent = "#5b4f44";
  const thumbFill = t ? colBent : colFlat;
  const idxFill = i ? colBent : colFlat;
  const midFill = m ? colBent : colFlat;
  const ringFill = r ? colBent : colFlat;

  return `
    <svg viewBox="0 0 64 64" width="52" height="52" aria-hidden="true">
      <rect x="20" y="34" width="24" height="20" rx="8" fill="#2c241d" stroke="#5b4f44" stroke-width="1.5"/>
      <!-- Thumb -->
      <rect x="${t ? 21 : 11}" y="${t ? 35 : 28}" width="7" height="${t ? 11 : 16}" rx="3.5"
        transform="${t ? "rotate(40 24 40)" : "rotate(-28 15 36)"}" fill="${thumbFill}" />
      <!-- Index -->
      <rect x="21" y="${i ? 25 : 10}" width="7" height="${i ? 12 : 26}" rx="3.5" fill="${idxFill}" />
      <!-- Middle -->
      <rect x="30" y="${m ? 24 : 7}" width="7" height="${m ? 13 : 29}" rx="3.5" fill="${midFill}" />
      <!-- Ring -->
      <rect x="39" y="${r ? 26 : 12}" width="6" height="${r ? 11 : 24}" rx="3" fill="${ringFill}" />
      <!-- Inactive Pinky -->
      <rect x="46" y="24" width="5" height="14" rx="2.5" fill="#3a3129" opacity="0.45" />
    </svg>
  `;
}

function fingerLabelText(sign) {
  return `T:${sign.t ? "Bent" : "Flat"} · I:${sign.i ? "Bent" : "Flat"} · M:${sign.m ? "Bent" : "Flat"} · R:${sign.r ? "Bent" : "Flat"}`;
}

function createPhraseCard(sign) {
  const card = document.createElement("button");
  card.type = "button";
  card.className = "phrase-card";
  const countLabel = sign.count === 1 ? "1 FINGER" : `${sign.count} FINGERS`;

  card.innerHTML = `
    <div class="card-visual">
      <span class="card-badge">${countLabel}</span>
      <span class="card-speak-pill" title="Speak phrase">
        <svg viewBox="0 0 24 24" width="14" height="14" fill="none" stroke="currentColor" stroke-width="2">
          <polygon points="11 5 6 9 2 9 2 15 6 15 11 19 11 5"></polygon>
          <path d="M15.54 8.46a5 5 0 0 1 0 7.07"></path>
        </svg>
      </span>
      ${miniHandSvg(sign.t, sign.i, sign.m, sign.r)}
    </div>
    <div class="card-body">
      <div class="card-top-row">
        <span class="card-phrase">${escapeHtml(sign.phrase)}</span>
        <span class="card-code">${sign.key}</span>
      </div>
      <div class="card-fingers">${fingerLabelText(sign)}</div>
    </div>
  `;

  card.addEventListener("click", () => {
    triggerPhrase(sign.phrase, fingerLabelText(sign));
    loadSignIntoStudio(sign);
  });

  return card;
}

function escapeHtml(str) {
  return str.replace(/[&<>"']/g, (c) => ({
    "&": "&amp;",
    "<": "&lt;",
    ">": "&gt;",
    '"': "&quot;",
    "'": "&#39;"
  }[c]));
}

function renderGrids() {
  // Hero right preview: first 4 signs
  const previewGrid = document.getElementById("heroPreviewGrid");
  previewGrid.innerHTML = "";
  signs.slice(0, 4).forEach((s) => previewGrid.appendChild(createPhraseCard(s)));

  // Main collection grid with search + filter
  const signsGrid = document.getElementById("signsGrid");
  signsGrid.innerHTML = "";
  const q = searchQuery.trim().toLowerCase();

  const filtered = signs.filter((s) => {
    const matchesFilter = activeFilter === "all" || String(s.count) === activeFilter;
    const matchesSearch =
      !q ||
      s.phrase.toLowerCase().includes(q) ||
      fingerLabelText(s).toLowerCase().includes(q) ||
      s.key.includes(q);
    return matchesFilter && matchesSearch;
  });

  if (filtered.length === 0) {
    signsGrid.innerHTML = `<p style="grid-column:1/-1;text-align:center;color:var(--muted-fg);padding:24px;">No matching phrases found.</p>`;
    return;
  }

  filtered.forEach((s) => signsGrid.appendChild(createPhraseCard(s)));
}

// ---------- Speech & Popup ----------
function triggerPhrase(phrase, metaText = "Sign Spoken") {
  if (!phrase) return;

  const popup = document.getElementById("speechPopup");
  document.getElementById("popupText").textContent = phrase;
  document.getElementById("popupMeta").textContent = metaText;
  popup.classList.remove("hidden");

  clearTimeout(popupTimer);
  popupTimer = setTimeout(() => popup.classList.add("hidden"), 4200);

  if ("speechSynthesis" in window) {
    window.speechSynthesis.cancel();
    const utter = new SpeechSynthesisUtterance(phrase);
    utter.rate = 0.98;
    window.speechSynthesis.speak(utter);
  }
}

// ---------- Customize Studio: Hand Kinematics + Volume Sliders ----------
function currentSignKey() {
  const t = 100 - fingerVolume.thumb >= BEND_THRESHOLD ? 1 : 0;
  const i = 100 - fingerVolume.index >= BEND_THRESHOLD ? 1 : 0;
  const m = 100 - fingerVolume.middle >= BEND_THRESHOLD ? 1 : 0;
  const r = 100 - fingerVolume.ring >= BEND_THRESHOLD ? 1 : 0;
  return { key: `${t}${i}${m}${r}`, t, i, m, r };
}

function updateHandModel() {
  const thumbBend = (100 - fingerVolume.thumb) / 100;  // 0 flat .. 1 bent
  const indexBend = (100 - fingerVolume.index) / 100;
  const middleBend = (100 - fingerVolume.middle) / 100;
  const ringBend = (100 - fingerVolume.ring) / 100;

  // Thumb sweeps inward across the palm from its anchored base (108, 218)
  const thumbAngle = -34 + thumbBend * 78;     // -34deg (flat out) -> +44deg (bent across palm)
  const thumbTipAngle = -6 + thumbBend * 42;   // -6deg -> +36deg knuckle curl
  document.getElementById("fingerThumb").setAttribute("transform", `rotate(${thumbAngle.toFixed(1)})`);
  document.getElementById("thumbTipGroup").setAttribute("transform", `rotate(${thumbTipAngle.toFixed(1)})`);

  // Index folds downward toward the palm
  const idxProxY = indexBend * 22;
  const idxScaleY = 1 - indexBend * 0.42;
  const idxTipY = indexBend * 52;
  document.getElementById("fingerIndex").setAttribute(
    "transform",
    `translate(0, ${idxProxY.toFixed(1)}) scale(1, ${idxScaleY.toFixed(2)})`
  );
  document.getElementById("idxTipGroup").setAttribute("transform", `translate(0, ${idxTipY.toFixed(1)})`);

  // Middle folds downward toward the palm
  const midProxY = middleBend * 24;
  const midScaleY = 1 - middleBend * 0.45;
  const midTipY = middleBend * 58;
  document.getElementById("fingerMiddle").setAttribute(
    "transform",
    `translate(0, ${midProxY.toFixed(1)}) scale(1, ${midScaleY.toFixed(2)})`
  );
  document.getElementById("midTipGroup").setAttribute("transform", `translate(0, ${midTipY.toFixed(1)})`);

  // Ring folds downward toward the palm
  const ringProxY = ringBend * 20;
  const ringScaleY = 1 - ringBend * 0.40;
  const ringTipY = ringBend * 48;
  document.getElementById("fingerRing").setAttribute(
    "transform",
    `translate(0, ${ringProxY.toFixed(1)}) scale(1, ${ringScaleY.toFixed(2)})`
  );
  document.getElementById("ringTipGroup").setAttribute("transform", `translate(0, ${ringTipY.toFixed(1)})`);

  // Update visual stroke highlights when bent
  document.getElementById("thumbDist").setAttribute("fill", thumbBend >= 0.5 ? "url(#bentGlowGrad)" : "url(#fingerGrad)");
  document.getElementById("idxDist").setAttribute("fill", indexBend >= 0.5 ? "url(#bentGlowGrad)" : "url(#fingerGrad)");
  document.getElementById("midDist").setAttribute("fill", middleBend >= 0.5 ? "url(#bentGlowGrad)" : "url(#fingerGrad)");
  document.getElementById("ringDist").setAttribute("fill", ringBend >= 0.5 ? "url(#bentGlowGrad)" : "url(#fingerGrad)");

  // Readout pills
  updateReadout("thumb", thumbBend);
  updateReadout("index", indexBend);
  updateReadout("middle", middleBend);
  updateReadout("ring", ringBend);

  // Sign key + phrase editor sync
  const { key, t, i, m, r } = currentSignKey();
  document.getElementById("signCodeBadge").textContent =
    `Sign: T ${t ? "Bent" : "Flat"} · I ${i ? "Bent" : "Flat"} · M ${m ? "Bent" : "Flat"} · R ${r ? "Bent" : "Flat"}`;

  const input = document.getElementById("customPhraseInput");
  const restHint = document.getElementById("restHint");

  if (key === "0000") {
    restHint.textContent = "Rest State (All Flat — No Speech)";
    input.value = "";
    input.disabled = true;
    document.getElementById("useSignBtn").disabled = true;
  } else {
    input.disabled = false;
    document.getElementById("useSignBtn").disabled = false;
    const match = signs.find((s) => s.key === key);
    restHint.textContent = `Active Combo #${key}`;
    input.value = match ? match.phrase : "";
  }
}

function updateReadout(finger, bendFraction) {
  const pct = Math.round(bendFraction * 100);
  const isBent = pct >= BEND_THRESHOLD;
  const label = finger.charAt(0).toUpperCase() + finger.slice(1);

  const pill = document.getElementById(`${finger}Readout`);
  pill.textContent = `${label}: ${pct}% bent`;
  pill.classList.toggle("is-bent", isBent);

  const stateTag = document.getElementById(`${finger}StateTag`);
  stateTag.textContent = isBent ? "BENT" : "FLAT";
  stateTag.classList.toggle("bent", isBent);
}

function setSliderVisual(track, volumePct) {
  const clamped = Math.max(0, Math.min(100, Math.round(volumePct)));
  const finger = track.dataset.finger;
  fingerVolume[finger] = clamped;

  track.setAttribute("aria-valuenow", String(clamped));
  track.querySelector(".vslider-fill").style.height = `${clamped}%`;

  const thumbY = (clamped / 100) * (track.clientHeight - 28);
  track.querySelector(".vslider-thumb").style.bottom = `${thumbY}px`;

  updateHandModel();
}

function initVolumeSliders() {
  document.querySelectorAll(".vslider-track").forEach((track) => {
    const updateFromPointer = (clientY) => {
      const rect = track.getBoundingClientRect();
      // Top of bar = 100% (FLAT), pulling down toward bottom = 0% (BENT)
      const ratio = 1 - (clientY - rect.top) / rect.height;
      setSliderVisual(track, ratio * 100);
    };

    track.addEventListener("pointerdown", (e) => {
      track.setPointerCapture(e.pointerId);
      updateFromPointer(e.clientY);
    });

    track.addEventListener("pointermove", (e) => {
      if (track.hasPointerCapture(e.pointerId)) {
        updateFromPointer(e.clientY);
      }
    });

    track.addEventListener("keydown", (e) => {
      const finger = track.dataset.finger;
      if (e.key === "ArrowDown") {
        e.preventDefault();
        setSliderVisual(track, fingerVolume[finger] - 10);
      } else if (e.key === "ArrowUp") {
        e.preventDefault();
        setSliderVisual(track, fingerVolume[finger] + 10);
      }
    });

    // Initial render
    setSliderVisual(track, fingerVolume[track.dataset.finger]);
  });
}

function loadSignIntoStudio(sign) {
  const tracks = document.querySelectorAll(".vslider-track");
  tracks.forEach((track) => {
    const f = track.dataset.finger;
    const isBent =
      f === "thumb" ? sign.t :
      f === "index" ? sign.i :
      f === "middle" ? sign.m :
      sign.r;
    setSliderVisual(track, isBent ? 15 : 100);
  });
}

// ---------- Web Bluetooth (Ready for ESP32 Sketch) ----------
async function connectBLE() {
  if (!navigator.bluetooth) {
    triggerPhrase("Open on Android Chrome over HTTPS to use Bluetooth", "BLE Browser Notice");
    return;
  }

  try {
    bleDevice = await navigator.bluetooth.requestDevice({
      filters: [{ namePrefix: "ISL" }],
      optionalServices: [BLE_SERVICE_UUID]
    });

    const server = await bleDevice.gatt.connect();
    const service = await server.getPrimaryService(BLE_SERVICE_UUID);
    const char = await service.getCharacteristic(BLE_CHAR_UUID);
    await char.startNotifications();

    char.addEventListener("characteristicvaluechanged", (e) => {
      const text = new TextDecoder().decode(e.target.value).trim();
      if (!text || text === "0000") return;
      const match = signs.find((s) => s.key === text);
      if (match) {
        triggerPhrase(match.phrase, `From Glove · Sign ${match.key}`);
      } else {
        triggerPhrase(text, "From Glove (BLE)");
      }
    });

    setConnectedUI(true);
    bleDevice.addEventListener("gattserverdisconnected", () => setConnectedUI(false));
    triggerPhrase("Glove connected", "Bluetooth Ready");
  } catch (err) {
    console.info("BLE connect cancelled or no ESP32 broadcasting yet:", err.message);
  }
}

function setConnectedUI(connected) {
  const btn = document.getElementById("connectBtn");
  const label = document.getElementById("bleLabel");
  btn.classList.toggle("connected", connected);
  label.textContent = connected ? "Connected" : "Connect";
}

// ---------- Event Bindings ----------
document.addEventListener("DOMContentLoaded", () => {
  initVolumeSliders();
  renderGrids();

  // Search & filters
  document.getElementById("phraseSearch").addEventListener("input", (e) => {
    searchQuery = e.target.value;
    renderGrids();
  });

  document.querySelectorAll(".filter-pill").forEach((pill) => {
    pill.addEventListener("click", () => {
      document.querySelectorAll(".filter-pill").forEach((p) => p.classList.remove("active"));
      pill.classList.add("active");
      activeFilter = pill.dataset.filter;
      renderGrids();
    });
  });

  // Navbar active state on click
  document.querySelectorAll(".nav-pill").forEach((link) => {
    link.addEventListener("click", () => {
      document.querySelectorAll(".nav-pill").forEach((l) => l.classList.remove("active"));
      link.classList.add("active");
    });
  });

  // Theme toggle (dark <-> light)
  document.getElementById("themeToggle").addEventListener("click", () => {
    const isDark = document.documentElement.classList.toggle("dark");
    document.getElementById("sunIcon").classList.toggle("hidden", !isDark);
    document.getElementById("moonIcon").classList.toggle("hidden", isDark);
  });

  // Connect buttons
  document.getElementById("connectBtn").addEventListener("click", connectBLE);
  document.getElementById("heroConnectBtn").addEventListener("click", connectBLE);

  // Customize buttons
  document.getElementById("testVoiceBtn").addEventListener("click", () => {
    const val = document.getElementById("customPhraseInput").value.trim();
    if (!val) {
      triggerPhrase("Pull a finger slider down first", "All Fingers Flat");
      return;
    }
    triggerPhrase(val, "Customize Preview");
  });

  document.getElementById("useSignBtn").addEventListener("click", () => {
    const { key, t, i, m, r } = currentSignKey();
    if (key === "0000") return;

    const newPhrase = document.getElementById("customPhraseInput").value.trim();
    if (!newPhrase) return;

    const match = signs.find((s) => s.key === key);
    if (match) {
      match.phrase = newPhrase;
      saveSigns();
      renderGrids();
      triggerPhrase(newPhrase, `Saved for Sign ${key}`);
      const fb = document.getElementById("editorFeedback");
      fb.textContent = `Saved "${newPhrase}" for T:${t ? "B" : "F"} I:${i ? "B" : "F"} M:${m ? "B" : "F"} R:${r ? "B" : "F"}`;
      setTimeout(() => { fb.textContent = ""; }, 3000);
    }
  });

  document.getElementById("resetPhrasesBtn").addEventListener("click", () => {
    signs = DEFAULT_SIGNS.map((s) => ({ ...s }));
    saveSigns();
    renderGrids();
    updateHandModel();
    const fb = document.getElementById("editorFeedback");
    fb.textContent = "Default phrases restored.";
    setTimeout(() => { fb.textContent = ""; }, 2500);
  });

  document.getElementById("closePopupBtn").addEventListener("click", () => {
    document.getElementById("speechPopup").classList.add("hidden");
  });
});
