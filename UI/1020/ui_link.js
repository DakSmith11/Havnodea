// Connects 1020.html to the Backend through the web gateway (Backend/web_gateway.py).
// The Backend owns all state. This page only sends requests and draws whatever it is told.
"use strict";
pdfjsLib.GlobalWorkerOptions.workerSrc = "vendor/pdf.worker.min.js";

let state = {};                 // latest copy of the Backend state
let shownPieceId = null;        // which piece the preview currently shows
let failure = null;             // {piece_id, message} when the OMR worker reports an error
let pdfDoc = null, pageNum = 1, pageCount = 1;

const $ = (id) => document.getElementById(id);
const PARTS = ["S", "A", "T", "B"];

// ----------------------------------------------------------------- talking to the Backend
async function send(name, data = {}) {
  try {
    const res = await fetch("/request", {method: "POST", body: JSON.stringify({name, data})});
    if (!res.ok) toast("The Backend is not answering", true);
  } catch (e) {
    toast("The Backend is not answering", true);
  }
}

function connect() {
  const events = new EventSource("/events");
  events.onmessage = (msg) => handle(JSON.parse(msg.data));
  events.onerror = () => { $("offline").style.display = "flex"; };   // EventSource retries by itself
}

function handle(ev) {
  if (ev.name === "backend_lost") { $("offline").style.display = "flex"; return; }
  $("offline").style.display = "none";
  if (ev.name === "snapshot") { state = ev.data; }
  else if (ev.name === "state_changed") {
    for (const [key, value] of Object.entries(ev.data)) {
      state[key] = (value && typeof value === "object" && !Array.isArray(value)) ? {...state[key], ...value} : value;
    }
    if ("piece_id" in ev.data) failure = null;
    if (ev.data.omr_done) failure = null;
  }
  else if (ev.name === "work_failed") {
    failure = {piece_id: ev.data.piece_id, message: ev.data.message || "unknown error"};
    toast("Could not read this sheet music: " + failure.message, true);
  }
  else if (ev.name === "request_rejected") { toast(ev.data.reason, true); return; }
  else if (ev.name === "library") { showResults(ev.data.pieces || []); return; }
  render();
}

// ----------------------------------------------------------------- drawing the state
function render() {
  const filters = state.filters || {};
  document.querySelectorAll(".satb-btn").forEach((b) => b.classList.toggle("active", filters[b.dataset.part] !== false));
  $("playBtn").textContent = state.is_playing ? "⏸" : "▶";
  $("measureInput").max = state.measure_count || "";
  $("measureInput").placeholder = state.measure_count ? "Measure 1-" + state.measure_count : "Measure #";
  if (document.activeElement !== $("volumeInput") && state.volume !== undefined) {
    $("volumeInput").value = state.volume; $("volumeText").textContent = state.volume;
  }

  const input = $("measureInput");
  if (document.activeElement !== input && state.current_measure) input.value = state.current_measure;

  const badge = $("remoteBadge");
  const bt = state.bluetooth || "disconnected";
  badge.className = "badge " + (bt === "connected" || bt === "scanning" ? bt : "");
  $("settingsRemote").textContent = bt === "connected" ? "Remote: connected" : bt === "scanning" ? "Remote: searching..." : "Remote: not connected";
  badge.textContent = bt === "connected" ? "Remote: connected" : bt === "scanning" ? "Remote: searching..." : "Remote: not connected";

  let status = "No piece selected";
  if (state.display_name) {
    status = failure && failure.piece_id === state.piece_id ? state.display_name + ": could not be read"
           : state.omr_done && state.audio === "loading" ? state.display_name + ": preparing the music..."
           : state.omr_done && state.audio === "failed" ? state.display_name + ": could not be prepared for playback"
           : state.omr_done ? state.display_name + ": ready"
           : state.display_name + ": reading sheet music...";
  }
  $("pieceStatus").textContent = status;

  if (state.piece_id !== shownPieceId) { shownPieceId = state.piece_id; showSheet(); }
}

// ----------------------------------------------------------------- sheet preview
function showSheet() {
  const img = $("sheetMusic"), canvas = $("pdfCanvas"), empty = $("sheetEmpty");
  img.style.display = canvas.style.display = "none";
  $("pageControls").style.display = "none";
  pdfDoc = null;
  if (!state.piece_id || !state.input_path) { empty.style.display = "block"; return; }
  const url = "/sheet?piece=" + encodeURIComponent(state.piece_id);
  empty.style.display = "none";
  if (state.input_path.toLowerCase().endsWith(".pdf")) {
    pdfjsLib.getDocument(url).promise.then((pdf) => {
      pdfDoc = pdf; pageCount = pdf.numPages; pageNum = 1;
      canvas.style.display = "block"; renderPage(); updatePager();
    }).catch(() => noPreview());
  } else {
    img.onerror = noPreview;
    img.src = url; img.style.display = "block";
  }
}

function noPreview() {
  $("sheetMusic").style.display = $("pdfCanvas").style.display = "none";
  $("sheetEmpty").innerHTML = "The original file could not be found.<br>The saved result can still be played.";
  $("sheetEmpty").style.display = "block";
}

function renderPage() {
  pdfDoc.getPage(pageNum).then((page) => {
    const canvas = $("pdfCanvas"), viewport = page.getViewport({scale: 1.2});
    canvas.height = viewport.height; canvas.width = viewport.width;
    page.render({canvasContext: canvas.getContext("2d"), viewport});
  });
}
function updatePager() {
  $("pageControls").style.display = pageCount > 1 ? "flex" : "none";
  $("pageIndicator").textContent = `Page ${pageNum} of ${pageCount}`;
  $("prevPageBtn").disabled = pageNum === 1;
  $("nextPageBtn").disabled = pageNum === pageCount;
}
function prevPage() { if (pageNum > 1) { pageNum--; renderPage(); updatePager(); } }
function nextPage() { if (pageNum < pageCount) { pageNum++; renderPage(); updatePager(); } }

// ----------------------------------------------------------------- adding sheet music
// In the desktop app the OS file dialog gives the real path, so nothing is copied or uploaded.
// The upload route below is only a fallback (for example, when testing the page in a browser).
async function openFileDialog() {
  if (window.pywebview && window.pywebview.api) {
    const path = await window.pywebview.api.choose_file();
    if (path) send("set_piece", {input_path: path});
    return;
  }
  $("libraryFileInput").click();
}

async function handleFileSelect(event) {
  const file = event.target.files[0];
  event.target.value = "";
  if (!file) return;
  toast("Adding " + file.name + "...");
  try {
    const res = await fetch("/upload?name=" + encodeURIComponent(file.name), {method: "POST", body: file});
    if (!res.ok) { toast(await res.text(), true); return; }
    const {path} = await res.json();
    send("set_piece", {input_path: path});
  } catch (e) {
    toast("Could not upload the file", true);
  }
}

// ----------------------------------------------------------------- measure box
function submitMeasure() {
  const value = parseInt($("measureInput").value, 10);
  if (!(value >= 1)) { toast("Type a measure number first"); return; }
  if (state.measure_count && value > state.measure_count) {          // the Backend checks too
    toast(`Measure ${value} does not exist. This piece has measures 1 to ${state.measure_count}.`, true); return;
  }
  send("go_to_measure", {measure: value});
}
$("measureInput").addEventListener("keydown", (e) => { if (e.key === "Enter") submitMeasure(); });

// ----------------------------------------------------------------- library search
let searchTimer = null;
function askLibrary() { send("get_library", {query: $("searchInput").value.trim()}); }
$("searchInput").addEventListener("input", () => { clearTimeout(searchTimer); searchTimer = setTimeout(askLibrary, 200); });
$("searchInput").addEventListener("focus", askLibrary);
$("searchInput").addEventListener("keydown", (e) => { if (e.key === "Escape") hideResults(); });
document.addEventListener("click", (e) => { if (!e.target.closest(".search-container")) hideResults(); });

function clearSearch() { $("searchInput").value = ""; $("searchInput").focus(); }
function goHome() { $("searchInput").value = ""; $("searchInput").focus(); }   // focusing lists the whole library

function hideResults() { $("results").style.display = "none"; }
function showResults(pieces) {
  const list = $("results");
  list.replaceChildren();
  if (!pieces.length) {
    const li = document.createElement("li"); li.className = "empty"; li.textContent = "Nothing in the library yet";
    list.append(li);
  }
  for (const p of pieces) {
    const li = document.createElement("li");
    const name = document.createElement("span"); name.textContent = p.display_name;
    const note = document.createElement("small"); note.textContent = p.omr_done ? "ready" : "not processed yet";
    li.append(name, note);
    li.onclick = () => { hideResults(); $("searchInput").value = ""; send("open_piece", {piece_id: p.piece_id}); };
    list.append(li);
  }
  list.style.display = "block";
}

// ----------------------------------------------------------------- settings
function openSettings() { $("settings").style.display = "flex"; }
function closeSettings() { $("settings").style.display = "none"; }
$("volumeInput").addEventListener("input", () => { $("volumeText").textContent = $("volumeInput").value; });
$("volumeInput").addEventListener("change", () => send("set_volume", {volume: Number($("volumeInput").value)}));

// ----------------------------------------------------------------- small message at the bottom
let toastTimer = null;
function toast(text, isError = false) {
  const t = $("toast");
  t.textContent = text; t.className = "toast" + (isError ? " error" : ""); t.style.display = "block";
  clearTimeout(toastTimer); toastTimer = setTimeout(() => { t.style.display = "none"; }, 4000);
}

connect();
