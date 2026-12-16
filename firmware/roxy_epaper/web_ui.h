// web_ui.h – Webseite des Displays (erzeugt aus web/index.html, dort bearbeiten)
#pragma once

static const char INDEX_HTML[] = R"rawliteral(<!DOCTYPE html>
<html lang="de">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Roxy-Display</title>
<style>
:root{--bg:#f4f3ef;--card:#fff;--ink:#1d1d1b;--muted:#6b6a65;--line:#e2e0d8;--accent:#1d1d1b;--err:#b3261e;--ok:#2e7d32;--warn:#8a5a00}
*{box-sizing:border-box}
body{margin:0;font:16px/1.5 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:var(--bg);color:var(--ink)}
main{max-width:860px;margin:0 auto;padding:16px}
h1{font-size:22px;font-weight:600;margin:4px 0 2px}
h2{font-size:17px;font-weight:600;margin:0 0 12px}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:16px;margin:14px 0}
.status{color:var(--muted);font-size:14px}
.status b{color:var(--ink);font-weight:600}
.row{display:flex;flex-wrap:wrap;gap:8px;align-items:center}
button,.filebtn{font:inherit;font-size:15px;padding:9px 14px;border-radius:10px;border:1px solid #c9c7be;background:#fff;color:var(--ink);cursor:pointer}
button:hover,.filebtn:hover{background:#f0efe9}
button.primary{background:var(--accent);color:#fff;border-color:var(--accent)}
button.primary:hover{background:#3a3a37}
button.danger{color:var(--err);border-color:#e6b8b4}
button:disabled{opacity:.45;cursor:default}
input[type=file]{display:none}
label.opt{display:flex;align-items:center;gap:6px;font-size:15px}
input[type=range]{width:180px}
.preview{width:100%;aspect-ratio:5/3;border:1px solid var(--line);border-radius:8px;background:#fff;image-rendering:pixelated;display:block;margin:12px 0}
.msg{font-size:14px;margin:8px 0 0;min-height:20px}
.msg.err{color:var(--err)}.msg.ok{color:var(--ok)}.msg.warn{color:var(--warn)}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(180px,1fr));gap:12px}
.motif{border:1px solid var(--line);border-radius:10px;padding:8px;background:#fff}
.motif.active{border:2px solid var(--accent);padding:7px}
.motif canvas{width:100%;aspect-ratio:5/3;display:block;border-radius:4px;background:#fff;border:1px solid var(--line)}
.motif .name{font-size:14px;margin:6px 0;display:flex;justify-content:space-between}
.motif .tag{font-size:12px;color:var(--muted)}
.motif .row button{font-size:13px;padding:6px 10px}
code{font:13px ui-monospace,Menlo,monospace;background:#f0efe9;padding:2px 6px;border-radius:6px;word-break:break-all}
ul.urls{list-style:none;padding:0;margin:0}
ul.urls li{display:flex;justify-content:space-between;align-items:center;gap:8px;padding:7px 0;border-top:1px solid var(--line);font-size:14px}
ul.urls li:first-child{border-top:0}
progress{width:100%;height:10px;margin-top:10px}
.hint{font-size:13px;color:var(--muted);margin:6px 0 0}
</style>
</head>
<body>
<main>
<h1>Roxy-Display</h1>
<div class="status" id="status">Verbinde …</div>

<section class="card">
  <h2>Anzeige steuern</h2>
  <div class="row">
    <button id="bNext">Nächstes Motiv</button>
    <button id="bShot">Letzter Bezug</button>
    <button id="bRefresh">Neu zeichnen</button>
    <button id="bPause">Pause für die App</button>
  </div>
  <p class="msg" id="ctlMsg"></p>
</section>

<section class="card">
  <h2>Neues Motiv hochladen</h2>
  <div class="row">
    <label class="filebtn" for="imgFile">Bild auswählen …</label>
    <input type="file" id="imgFile" accept="image/png,image/jpeg,image/gif,image/webp,image/bmp,image/svg+xml,.svg">
    <span class="hint" id="imgName">PNG, JPG, GIF, WebP, BMP oder SVG, höchstens 20 MB</span>
  </div>
  <div class="row" style="margin-top:12px">
    <label class="opt"><input type="radio" name="fit" value="contain" checked> Einpassen</label>
    <label class="opt"><input type="radio" name="fit" value="cover"> Füllen</label>
    <label class="opt">Schwelle <input type="range" id="thr" min="10" max="245" value="128"> <span id="thrVal">128</span></label>
    <label class="opt"><input type="checkbox" id="dither"> Raster (für Fotos)</label>
    <label class="opt"><input type="checkbox" id="invert"> Invertieren</label>
  </div>
  <canvas class="preview" id="preview" width="800" height="480"></canvas>
  <div class="row">
    <button class="primary" id="bUploadShow" disabled>Hochladen und anzeigen</button>
    <button id="bUpload" disabled>Nur hochladen</button>
  </div>
  <p class="msg" id="upMsg"></p>
  <p class="hint">Die Vorschau zeigt genau, was auf dem Display erscheint (800 × 480 Pixel, schwarz/weiß).</p>
</section>

<section class="card">
  <h2>Motive <span class="status" id="storage"></span></h2>
  <div class="grid" id="grid"></div>
  <p class="msg" id="gridMsg"></p>
</section>

<section class="card">
  <h2>Adressen für Kurzbefehle</h2>
  <ul class="urls" id="urls"></ul>
  <p class="hint">In der iOS-App „Kurzbefehle“: Aktion „Inhalte von URL abrufen“ mit einer dieser Adressen.</p>
</section>

<section class="card">
  <h2>Firmware-Update</h2>
  <div class="row">
    <label class="filebtn" for="fwFile">.bin-Datei auswählen …</label>
    <input type="file" id="fwFile" accept=".bin">
    <button class="primary" id="bFw" disabled>Update starten</button>
  </div>
  <progress id="fwProg" max="100" value="0" hidden></progress>
  <p class="msg" id="fwMsg"></p>
  <p class="hint">Arduino IDE: Sketch → „Kompilierte Binärdatei exportieren“, dann die Datei <code>roxy_epaper.ino.bin</code> aus dem Ordner <code>build</code> wählen.</p>
</section>
</main>

<script>
"use strict";
const W = 800, H = 480, DATA_LEN = W * H / 8, HDR_LEN = 16, FILE_LEN = HDR_LEN + DATA_LEN;
const MAX_IMG_BYTES = 20 * 1024 * 1024, MAX_IMG_DIM = 10000;
const MAX_FW_BYTES = 3 * 1024 * 1024;
const $ = id => document.getElementById(id);

function msg(el, text, kind) { el.textContent = text || ""; el.className = "msg" + (kind ? " " + kind : ""); }

// ---------- CRC-32 (wie zlib) ----------
const CRC_TABLE = (() => { const t = new Uint32Array(256); for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1; t[n] = c >>> 0; } return t; })();
function crc32(bytes) { let c = 0xFFFFFFFF; for (let i = 0; i < bytes.length; i++) c = CRC_TABLE[(c ^ bytes[i]) & 0xFF] ^ (c >>> 8); return (c ^ 0xFFFFFFFF) >>> 0; }

// ---------- Roxy-Bilddatei ----------
function buildFile(bits) {
  if (!(bits instanceof Uint8Array) || bits.length !== DATA_LEN) throw new Error("Interner Fehler: Bilddaten haben die falsche Größe.");
  const f = new Uint8Array(FILE_LEN), dv = new DataView(f.buffer);
  f.set([82, 88, 73, 77, 71, 49, 0, 0]);           // "RXIMG1\0\0"
  dv.setUint16(8, W, true); dv.setUint16(10, H, true);
  dv.setUint32(12, crc32(bits), true);
  f.set(bits, HDR_LEN);
  return f;
}
function parseFile(buf) {
  const f = new Uint8Array(buf);
  if (f.length !== FILE_LEN) throw new Error("Unerwartete Länge");
  const magic = [82, 88, 73, 77, 71, 49, 0, 0];
  for (let i = 0; i < 8; i++) if (f[i] !== magic[i]) throw new Error("Unbekanntes Format");
  return f.subarray(HDR_LEN);
}
function bitsToImageData(bits) {
  const img = new ImageData(W, H), d = img.data;
  for (let i = 0, p = 0; i < W * H; i++, p += 4) {
    const v = (bits[i >> 3] & (0x80 >> (i & 7))) ? 0 : 255;
    d[p] = d[p + 1] = d[p + 2] = v; d[p + 3] = 255;
  }
  return img;
}

// ---------- Server ----------
async function api(path, opts) {
  let r;
  try { r = await fetch(path, Object.assign({ cache: "no-store" }, opts)); }
  catch (e) { throw new Error("Display nicht erreichbar."); }
  let j = null;
  try { j = await r.json(); } catch (e) { /* keine JSON-Antwort */ }
  if (!r.ok || !j || j.ok === false) throw new Error((j && j.error) || ("Fehler " + r.status));
  return j;
}

// ---------- Status ----------
let state = null, lastGridKey = "";
async function refreshStatus() {
  try {
    state = await api("/api/status");
    const s = state;
    const roxy = s.roxy ? (s.brewing ? "Bezug läuft" : "verbunden" + (s.temp !== null ? ", " + s.temp.toFixed(0) + " °C" : "")) : "aus";
    const view = s.view === "shot" ? "Kaffeedaten" : (s.motifs.find(m => m.id === s.motif) || {}).name || "Motiv";
    $("status").innerHTML = `Roxy: <b>${roxy}</b> · Anzeige: <b>${view}</b>${s.pause ? ` · App-Pause noch ${Math.ceil(s.pause / 60)} min` : ""} · WLAN ${s.rssi} dBm · Version ${s.version}`;
    $("bPause").textContent = s.pause ? "App-Pause beenden" : "Pause für die App";
    $("storage").textContent = s.storage ? `· ${s.files} von ${s.maxFiles} eigenen Motiven, ${(s.free / 1048576).toFixed(1)} MB frei` : "· Speicher nicht verfügbar";
    const key = JSON.stringify([s.motifs, s.motif, s.view]);
    if (key !== lastGridKey) { lastGridKey = key; renderGrid(); }
    renderUrls();
  } catch (e) {
    $("status").textContent = e.message;
  }
}

// ---------- Motive ----------
const thumbCache = new Map();
async function loadThumb(id, canvas) {
  try {
    let img = thumbCache.get(id);
    if (!img) {
      const r = await fetch("/api/motif?id=" + id, { cache: "no-store" });
      if (!r.ok) throw new Error();
      const off = document.createElement("canvas"); off.width = W; off.height = H;
      off.getContext("2d").putImageData(bitsToImageData(parseFile(await r.arrayBuffer())), 0, 0);
      img = off; thumbCache.set(id, img);
    }
    const c = canvas.getContext("2d");
    c.imageSmoothingEnabled = true; c.imageSmoothingQuality = "high";
    c.drawImage(img, 0, 0, canvas.width, canvas.height);
  } catch (e) {
    const c = canvas.getContext("2d"); c.fillStyle = "#6b6a65"; c.font = "16px sans-serif"; c.fillText("Vorschau fehlt", 12, 30);
  }
}
async function renderGrid() {
  const g = $("grid"); g.innerHTML = "";
  for (const m of state.motifs) {
    const active = state.view === "motif" && m.id === state.motif;
    const el = document.createElement("div");
    el.className = "motif" + (active ? " active" : "");
    const cv = document.createElement("canvas"); cv.width = 400; cv.height = 240;
    const name = document.createElement("div"); name.className = "name";
    name.innerHTML = `<span></span><span class="tag">${m.builtin ? "eingebaut" : "Nr. " + m.id}</span>`;
    name.firstChild.textContent = m.name + (active ? " (aktiv)" : "");
    const row = document.createElement("div"); row.className = "row";
    const bShow = document.createElement("button"); bShow.textContent = "Anzeigen";
    bShow.onclick = () => action("/api/show?id=" + m.id, $("gridMsg"));
    row.appendChild(bShow);
    if (!m.builtin) {
      const bDel = document.createElement("button"); bDel.className = "danger"; bDel.textContent = "Löschen";
      bDel.onclick = async () => {
        if (!confirm(`„${m.name}“ wirklich löschen?`)) return;
        try { await api("/api/delete?id=" + m.id, { method: "POST" }); thumbCache.delete(m.id); msg($("gridMsg"), `„${m.name}“ gelöscht.`, "ok"); }
        catch (e) { msg($("gridMsg"), e.message, "err"); }
        refreshStatus();
      };
      row.appendChild(bDel);
    }
    el.append(cv, name, row); g.appendChild(el);
    loadThumb(m.id, cv);
  }
}
async function action(path, el) {
  try { await api(path, { method: "POST" }); msg(el, "Erledigt. Das Display aktualisiert sich gleich.", "ok"); }
  catch (e) { msg(el, e.message, "err"); }
  setTimeout(refreshStatus, 400);
}
$("bNext").onclick = () => action("/api/next", $("ctlMsg"));
$("bShot").onclick = () => action("/api/lastshot", $("ctlMsg"));
$("bRefresh").onclick = () => action("/api/refresh", $("ctlMsg"));
$("bPause").onclick = () => action("/api/pause", $("ctlMsg"));

function renderUrls() {
  const base = location.origin, ul = $("urls");
  const rows = [["Nächstes Motiv", "/api/next"], ["Letzter Bezug", "/api/lastshot"], ["Neu zeichnen", "/api/refresh"], ["App-Pause an/aus", "/api/pause"],
                ["Bestimmtes Motiv (hier: aktuelles)", "/api/show?id=" + (state ? state.motif : 1)]];
  const key = JSON.stringify(rows);
  if (ul.dataset.key === key) return;
  ul.dataset.key = key; ul.innerHTML = "";
  for (const [label, path] of rows) {
    const li = document.createElement("li");
    const left = document.createElement("span"); left.innerHTML = `${label}<br><code></code>`; left.querySelector("code").textContent = base + path;
    const b = document.createElement("button"); b.textContent = "Kopieren";
    b.onclick = async () => { try { await navigator.clipboard.writeText(base + path); b.textContent = "Kopiert"; } catch (e) { b.textContent = "Bitte markieren"; } setTimeout(() => b.textContent = "Kopieren", 1500); };
    li.append(left, b); ul.appendChild(li);
  }
}

// ---------- Bild umwandeln ----------
let srcImg = null, bits = null;
const ALLOWED = ["image/png", "image/jpeg", "image/gif", "image/webp", "image/bmp", "image/svg+xml"];

function setUploadEnabled(on) { $("bUpload").disabled = $("bUploadShow").disabled = !on; }

$("imgFile").onchange = () => {
  const f = $("imgFile").files[0];
  srcImg = null; bits = null; setUploadEnabled(false); msg($("upMsg"), "");
  if (!f) return;
  $("imgName").textContent = f.name;
  const isSvg = f.type === "image/svg+xml" || /\.svg$/i.test(f.name);
  if (!ALLOWED.includes(f.type) && !isSvg) { msg($("upMsg"), "Dieses Dateiformat wird nicht unterstützt. Bitte PNG, JPG, GIF, WebP, BMP oder SVG wählen.", "err"); return; }
  if (f.size === 0) { msg($("upMsg"), "Die Datei ist leer.", "err"); return; }
  if (f.size > MAX_IMG_BYTES) { msg($("upMsg"), "Die Datei ist größer als 20 MB.", "err"); return; }
  const url = URL.createObjectURL(f), img = new Image();
  const timer = setTimeout(() => { img.src = ""; msg($("upMsg"), "Das Bild lädt nicht (Zeitüberschreitung).", "err"); }, 15000);
  img.onload = () => {
    clearTimeout(timer); URL.revokeObjectURL(url);
    let w = img.naturalWidth, h = img.naturalHeight;
    if (isSvg && (!w || !h)) { w = W; h = H; }       // SVG ohne Größenangabe
    if (!w || !h) { msg($("upMsg"), "Das Bild hat keine gültige Größe.", "err"); return; }
    if (w > MAX_IMG_DIM || h > MAX_IMG_DIM) { msg($("upMsg"), `Das Bild ist zu groß (${w} × ${h} Pixel, höchstens ${MAX_IMG_DIM}).`, "err"); return; }
    srcImg = { img, w, h };
    convert();
  };
  img.onerror = () => { clearTimeout(timer); URL.revokeObjectURL(url); msg($("upMsg"), "Die Datei lässt sich nicht als Bild lesen. Ist sie beschädigt?", "err"); };
  img.src = url;
};

function convert() {
  if (!srcImg) return;
  const cv = document.createElement("canvas"); cv.width = W; cv.height = H;
  const c = cv.getContext("2d", { willReadFrequently: true });
  c.fillStyle = "#fff"; c.fillRect(0, 0, W, H);
  const cover = document.querySelector("input[name=fit]:checked").value === "cover";
  const sc = cover ? Math.max(W / srcImg.w, H / srcImg.h) : Math.min(W / srcImg.w, H / srcImg.h);
  const dw = srcImg.w * sc, dh = srcImg.h * sc;
  try { c.drawImage(srcImg.img, (W - dw) / 2, (H - dh) / 2, dw, dh); }
  catch (e) { msg($("upMsg"), "Das Bild lässt sich nicht verarbeiten.", "err"); return; }
  const px = c.getImageData(0, 0, W, H).data;
  const thr = +$("thr").value, dither = $("dither").checked, inv = $("invert").checked;
  const lum = new Float32Array(W * H);
  for (let i = 0, p = 0; i < W * H; i++, p += 4) lum[i] = 0.299 * px[p] + 0.587 * px[p + 1] + 0.114 * px[p + 2];
  const out = new Uint8Array(DATA_LEN);
  let black = 0;
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const i = y * W + x, old = lum[i], isBlack = old < thr;
    if (dither) {
      const err = old - (isBlack ? 0 : 255);
      if (x + 1 < W) lum[i + 1] += err * 7 / 16;
      if (y + 1 < H) { if (x > 0) lum[i + W - 1] += err * 3 / 16; lum[i + W] += err * 5 / 16; if (x + 1 < W) lum[i + W + 1] += err / 16; }
    }
    if (isBlack !== inv) { out[i >> 3] |= 0x80 >> (i & 7); black++; }
  }
  bits = out;
  $("preview").getContext("2d").putImageData(bitsToImageData(bits), 0, 0);
  const share = black / (W * H);
  if (share === 0) { msg($("upMsg"), "Das Ergebnis ist komplett weiß. Schwelle erhöhen oder „Invertieren“ ausschalten.", "warn"); setUploadEnabled(false); return; }
  if (share === 1) { msg($("upMsg"), "Das Ergebnis ist komplett schwarz. Schwelle verringern oder „Invertieren“ umschalten.", "warn"); setUploadEnabled(false); return; }
  msg($("upMsg"), share > 0.6 ? "Hinweis: sehr viel Schwarz. Bei ePaper wirken helle Motive meist besser." : "", share > 0.6 ? "warn" : "");
  setUploadEnabled(true);
}
$("thr").oninput = () => { $("thrVal").textContent = $("thr").value; convert(); };
for (const el of document.querySelectorAll("input[name=fit], #dither, #invert")) el.onchange = convert;

async function doUpload(show) {
  if (!bits) return;
  if (state && state.files >= state.maxFiles) { msg($("upMsg"), "Es sind schon " + state.maxFiles + " eigene Motive gespeichert. Bitte zuerst eines löschen.", "err"); return; }
  let file;
  try { file = buildFile(bits); } catch (e) { msg($("upMsg"), e.message, "err"); return; }
  const fd = new FormData();
  fd.append("file", new Blob([file], { type: "application/octet-stream" }), "motiv.rxi");
  setUploadEnabled(false); msg($("upMsg"), "Wird hochgeladen …");
  try {
    const j = await api("/api/image" + (show ? "?show=1" : ""), { method: "POST", body: fd });
    thumbCache.delete(j.id);
    msg($("upMsg"), show ? "Gespeichert als Motiv Nr. " + j.id + ". Das Display zeigt es gleich an." : "Gespeichert als Motiv Nr. " + j.id + ".", "ok");
  } catch (e) { msg($("upMsg"), e.message, "err"); }
  setUploadEnabled(true);
  refreshStatus();
}
$("bUpload").onclick = () => doUpload(false);
$("bUploadShow").onclick = () => doUpload(true);

// ---------- Firmware-Update ----------
let fwFile = null;
$("fwFile").onchange = async () => {
  fwFile = null; $("bFw").disabled = true; msg($("fwMsg"), "");
  const f = $("fwFile").files[0];
  if (!f) return;
  if (!/\.bin$/i.test(f.name)) { msg($("fwMsg"), "Bitte eine .bin-Datei wählen.", "err"); return; }
  if (/merged|bootloader|partitions/i.test(f.name)) { msg($("fwMsg"), "Das ist nicht die richtige Datei. Bitte roxy_epaper.ino.bin wählen (ohne „merged“, „bootloader“ oder „partitions“).", "err"); return; }
  if (f.size < 100 * 1024 || f.size > MAX_FW_BYTES) { msg($("fwMsg"), "Die Dateigröße passt nicht zu einer Firmware (100 KB bis 3 MB erwartet).", "err"); return; }
  const first = new Uint8Array(await f.slice(0, 1).arrayBuffer())[0];
  if (first !== 0xE9) { msg($("fwMsg"), "Das ist keine ESP32-Firmware.", "err"); return; }
  fwFile = f; $("bFw").disabled = false;
  msg($("fwMsg"), `${f.name} (${(f.size / 1024).toFixed(0)} KB) ist bereit.`);
};
$("bFw").onclick = () => {
  if (!fwFile || !confirm("Firmware jetzt installieren? Das Display startet danach neu.")) return;
  $("bFw").disabled = true; const prog = $("fwProg"); prog.hidden = false; prog.value = 0;
  const fd = new FormData(); fd.append("firmware", fwFile, fwFile.name);
  const x = new XMLHttpRequest();
  x.open("POST", "/api/update");
  x.upload.onprogress = e => { if (e.lengthComputable) prog.value = Math.round(e.loaded / e.total * 100); };
  x.onload = () => {
    let j = null; try { j = JSON.parse(x.responseText); } catch (e) {}
    if (x.status === 200 && j && j.ok) { msg($("fwMsg"), "Installiert. Das Display startet neu …", "ok"); waitForRestart(); }
    else { msg($("fwMsg"), "Update fehlgeschlagen: " + ((j && j.error) || "Fehler " + x.status), "err"); $("bFw").disabled = false; }
  };
  x.onerror = () => { msg($("fwMsg"), "Verbindung abgebrochen. Bitte erneut versuchen.", "err"); $("bFw").disabled = false; };
  x.send(fd);
  msg($("fwMsg"), "Wird übertragen …");
};
function waitForRestart() {
  let tries = 0;
  const t = setInterval(async () => {
    tries++;
    try { await api("/api/status"); clearInterval(t); msg($("fwMsg"), "Update abgeschlossen.", "ok"); setTimeout(() => location.reload(), 800); }
    catch (e) { if (tries > 40) { clearInterval(t); msg($("fwMsg"), "Das Display meldet sich nicht zurück. Bitte die Seite später neu laden.", "warn"); } }
  }, 3000);
}

refreshStatus();
setInterval(refreshStatus, 4000);
</script>
</body>
</html>
)rawliteral";
