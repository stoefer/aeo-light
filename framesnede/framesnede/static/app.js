const state = {
  inputDir: "",
  frames: [],
  index: 0,
  info: null,
  offsets: null,
  sideChoice: "auto",
  lockedSide: null,
  band: 0.36,
  sensitivity: 50,
  edge: "dark",
  lastScan: null,
  previousScan: null,
  duplicates: [],
  mode: "scan",
  sound: false,
  soundAttached: false,
  pictureEdge: null,
  referenceSize: null,
  selected: "left",
  token: 0,
  drag: null,
  view: { zoom: 1, panX: 0, panY: 0, scale: 1 },
  browse: { purpose: "input", path: "", images: 0 },
  polling: false,
  picking: false,
  jobRunning: false,
  jobStartedAt: 0,
  aborting: false,
  outputCount: null,
  outputExists: false,
  outputCountToken: 0,
  completed: new Set(),
  skipped: new Set(),
  faults: new Set(),
  keptFaults: [],
  keptMessages: {},
  fullRescan: false,
  imprints: [],
  projectName: "",
  restore: null,
  pendingOffsets: null,
  pendingReference: null,
  pausing: false,
  anchorMode: "hole",
  fallback: false,
  perfPad: { left: 0, top: 0, right: 0, bottom: 0 },
  useManualWindow: false,
  cropLocked: false,
  pair: null,
  drawFrame: false,
  skippedOnly: false,
};

const el = (id) => document.getElementById(id);
const stage = el("stage");
const world = el("world");
const frame = el("frame");
const overlay = el("overlay");

function init() {
  el("openInput").addEventListener("click", () => openFolder(el("inputPath").value));
  el("inputPath").addEventListener("keydown", (event) => {
    if (event.key === "Enter") openFolder(el("inputPath").value);
  });
  el("browseInput").addEventListener("click", () => chooseFolder("input"));
  el("browseOutput").addEventListener("click", () => chooseFolder("output"));
  el("loadDemo").addEventListener("click", loadDemo);
  el("emptyDemo").addEventListener("click", loadDemo);
  el("prev").addEventListener("click", () => step(-1));
  el("next").addEventListener("click", () => step(1));
  el("scrub").addEventListener("input", () => {
    const value = Number(el("scrub").value);
    if (!state.skippedOnly) {
      loadFrame(value);
      return;
    }
    const indices = skippedIndices();
    if (!indices.length) return;
    const pos = Math.max(0, Math.min(indices.length - 1, value));
    loadFrame(indices[pos]);
  });
  el("gotoForm").addEventListener("submit", (event) => {
    event.preventDefault();
    goToFrame();
  });
  el("skippedOnly").addEventListener("change", () => setSkippedOnly(el("skippedOnly").checked));
  el("removeFrame").addEventListener("click", removeFrame);
  el("insertBefore").addEventListener("click", () => openInsert("before"));
  el("insertAfter").addEventListener("click", () => openInsert("after"));
  el("makeTween").addEventListener("click", makeTween);
  el("addImprint").addEventListener("click", addImprint);
  if (!state.imprints.length) state.imprints = [blankImprint()];
  renderImprints();
  el("side").addEventListener("change", onSideChange);
  el("edge").addEventListener("change", onEdgeChange);
  el("band").addEventListener("input", onBand);
  el("sensitivity").addEventListener("input", onSensitivity);
  el("pairOn").addEventListener("change", onPairToggle);
  el("pairSensitivity").addEventListener("input", onPairSensitivity);
  el("resetDetection").addEventListener("click", resetDetection);
  el("scanErrors").addEventListener("click", requestScan);
  el("rescanFaults").addEventListener("click", requestRescan);
  el("rescanFolder").addEventListener("click", requestRescanFolder);
  el("restoreFaults").addEventListener("click", restoreKeptFaults);
  el("findDuplicates").addEventListener("click", startDuplicates);
  const storedShift = localStorage.getItem("framesnede-shift-pixels");
  if (storedShift) applyShiftPixels(storedShift);
  el("shiftPixels").addEventListener("input", rememberShiftPixels);
  el("extractDuplicates").addEventListener("click", extractDuplicates);
  el("relock").addEventListener("click", () => {
    state.sideChoice = "auto";
    state.lockedSide = null;
    el("side").value = "auto";
    state.perfPad = { left: 0, top: 0, right: 0, bottom: 0 };
    confirmAction(el("relock"), "Klaar", "De kant wordt opnieuw gezocht.");
    loadFrame(state.index);
  });
  el("resetLines").addEventListener("click", resetLines);
  el("drawFrame").addEventListener("click", toggleDrawFrame);
  el("resetPerf").addEventListener("click", () => {
    setPerfPad({ left: 0, top: 0, right: 0, bottom: 0 });
    confirmAction(el("resetPerf"), "Terug", "Het venster volgt weer de meting.");
  });
  for (const input of [el("perfLeft"), el("perfRight"), el("perfTop"), el("perfBottom")]) {
    input.addEventListener("change", commitPerfPad);
    input.addEventListener("keydown", (event) => {
      if (event.key === "Enter") {
        event.preventDefault();
        commitPerfPad();
      }
    });
  }
  for (const input of [
    el("offLeft"),
    el("offRight"),
    el("offTop"),
    el("offBottom"),
    el("offSoundLeft"),
    el("offSoundRight"),
  ]) {
    input.addEventListener("change", commitFields);
    input.addEventListener("keydown", (event) => {
      if (event.key === "Enter") {
        event.preventDefault();
        commitFields();
      }
    });
  }
  for (const button of document.querySelectorAll("[data-nudge]")) {
    button.addEventListener("click", () => {
      const line = button.dataset.nudge;
      const step = Number(button.dataset.step);
      if (String(line).startsWith("perf-")) nudgePerf(line.slice(5), step);
      else nudge(line, step);
    });
  }
  for (const row of document.querySelectorAll(".offset")) {
    row.addEventListener("click", (event) => {
      if (event.target.closest("button, input")) return;
      state.selected = row.dataset.line;
      markSelected();
      draw();
      stage.focus();
    });
  }
  el("viewScan").addEventListener("click", () => setMode("scan"));
  el("viewCrop").addEventListener("click", () => setMode("crop"));
  el("viewSound").addEventListener("click", () => setMode("sound"));
  el("soundEnabled").addEventListener("change", toggleSound);
  el("soundSeparate").addEventListener("change", () => {
    if (el("soundSeparate").checked) setSoundAttached(false);
  });
  el("soundAttached").addEventListener("change", () => {
    if (el("soundAttached").checked) setSoundAttached(true);
  });
  el("zoomOut").addEventListener("click", () => zoomBy(1 / 1.2));
  el("zoomIn").addEventListener("click", () => zoomBy(1.2));
  el("zoomFit").addEventListener("click", () => {
    state.view.zoom = 1;
    state.view.panX = 0;
    state.view.panY = 0;
    layout();
  });
  el("zoomOne").addEventListener("click", zoomOneToOne);
  el("process").addEventListener("click", startProcess);
  el("retrySkipped").addEventListener("click", startRetry);
  el("pause").addEventListener("click", pauseJob);
  el("saveProject").addEventListener("click", saveProject);
  el("newProject").addEventListener("click", newProject);
  el("loadProject").addEventListener("click", openSavedProject);
  el("closeProject").addEventListener("click", closeProject);
  el("cropLock").addEventListener("change", () => {
    state.cropLocked = el("cropLock").checked;
    if (pairGuard) return;
    if (!state.cropLocked && state.pair) {
      clearPair(true);
      setStatus("De tweede referentie gaat uit. De lijnen en de perforatievierkanten zitten niet meer aan elkaar vast.");
      return;
    }
    setStatus(state.cropLocked
      ? "De maat staat vast. Sleep het kader om het te verplaatsen. Het blijft aan de perforatie hangen."
      : "");
    paintChrome();
    draw();
  });
  el("projectList").addEventListener("change", paintChrome);
  el("cancel").addEventListener("click", abortJob);
  el("scanCancel").addEventListener("click", abortJob);
  el("dupCancel").addEventListener("click", abortJob);
  el("outputPath").addEventListener("input", scheduleOutputCount);
  el("closeModal").addEventListener("click", closeModal);
  el("useDir").addEventListener("click", useDirectory);
  el("jumpForm").addEventListener("submit", (event) => {
    event.preventDefault();
    browse(el("jumpPath").value);
  });
  el("modal").addEventListener("click", (event) => {
    if (event.target === el("modal")) closeModal();
  });

  stage.addEventListener("pointerdown", onPointerDown);
  stage.addEventListener("pointermove", onPointerMove);
  stage.addEventListener("pointerup", onPointerUp);
  stage.addEventListener("pointercancel", onPointerUp);
  stage.addEventListener("wheel", onWheel, { passive: false });
  stage.addEventListener("keydown", onKeyDown);
  window.addEventListener("keydown", (event) => {
    if (event.key === "Escape") closeModal();
  });
  new ResizeObserver(() => {
    if (state.info) layout();
  }).observe(stage);
  bindPanels();
  refreshProjectList();

  window.__framesnede = {
    state: () => ({
      offsets: state.offsets ? { ...state.offsets } : null,
      index: state.index,
      lockedSide: state.lockedSide,
      sideChoice: state.sideChoice,
      perforation: state.info && state.info.perforation,
      perfPad: { ...state.perfPad },
      width: state.info && state.info.width,
      height: state.info && state.info.height,
      mode: state.mode,
      sound: state.sound,
      soundAttached: state.soundAttached,
      inputDir: state.inputDir,
      sensitivity: state.sensitivity,
    edge: state.edge,
      band: state.band,
      shiftPixels: shiftPixelsValue(),
      cropLocked: state.cropLocked,
      skippedOnly: state.skippedOnly,
    }),
    etaText,
  };
}

async function loadDemo() {
  setStatus("Voorbeeldframes maken…");
  try {
    const opened = await post("/api/demo", {});
    applyOpened(opened);
  } catch (error) {
    setStatus(error.message, true);
  }
}

async function openFolder(path) {
  setStatus("Map openen…");
  try {
    const opened = await post("/api/open", { path });
    applyOpened(opened);
  } catch (error) {
    state.restore = null;
    setStatus(error.message, true);
  }
}

function applyOpened(opened) {
  const restore = state.restore;
  state.restore = null;
  state.inputDir = opened.path;
  state.frames = opened.frames;
  state.index = 0;
  state.info = null;
  state.offsets = null;
  state.anchorMode = "hole";
  state.fallback = false;
  state.lockedSide = null;
  state.sideChoice = "auto";
  state.referenceSize = null;
  state.mode = "scan";
  state.sound = false;
  state.soundAttached = false;
  state.pendingOffsets = null;
  state.pendingReference = null;
  el("soundEnabled").checked = false;
  el("soundSeparate").checked = true;
  el("soundAttached").checked = false;
  state.view = { zoom: 1, panX: 0, panY: 0, scale: 1 };
  el("side").value = "auto";
  el("inputPath").value = opened.path;
  if (restore) {
    state.completed = new Set(restore.completed || []);
    state.skipped = new Set(restore.skipped || []);
    state.projectName = restore.name || "";
    el("projectName").value = state.projectName;
    el("outputPath").value = restore.output_dir || "";
    state.band = Number(restore.band);
    state.sensitivity = Number(restore.sensitivity);
    state.edge = restore.edge === "clear" ? "clear" : "dark";
    el("edge").value = state.edge;
    paintEdgeHint();
    el("band").value = String(Math.round(state.band * 100));
    el("bandLabel").textContent = `${el("band").value}%`;
    el("sensitivity").value = String(state.sensitivity);
    el("sensitivityLabel").textContent = String(state.sensitivity);
    state.sideChoice = restore.side;
    state.lockedSide = restore.side;
    el("side").value = restore.side;
    state.sound = Boolean(restore.sound);
    state.soundAttached = Boolean(restore.sound_attached);
    el("soundEnabled").checked = state.sound;
    el("soundSeparate").checked = !state.soundAttached;
    el("soundAttached").checked = state.soundAttached;
    state.pendingOffsets = restore.offsets ? { ...restore.offsets } : null;
    state.pendingReference = restore.reference_size || null;
    state.perfPad = clampPad(restore.perf_pad);
    state.useManualWindow = Boolean(restore.manual_window);
    state.cropLocked = Boolean(restore.crop_locked);
    pairGuard = true;
    el("cropLock").checked = state.cropLocked;
    pairGuard = false;
    applyStoredPair(restore.pair);
    if ("shift_pixels" in restore) applyShiftPixels(restore.shift_pixels);
    const present = new Set(opened.frames);
    state.faults = new Set((restore.faults || []).filter((name) => present.has(name)));
    state.keptFaults = (restore.kept_faults || []).filter((name) => present.has(name));
    state.keptMessages = {};
    state.imprints = Array.isArray(restore.imprints) && restore.imprints.length
      ? restore.imprints.slice(0, 9).map(normalizeImprint)
      : [blankImprint()];
    scheduleOutputCount();
  } else {
    state.completed = new Set();
    state.skipped = new Set();
    state.faults = new Set();
    state.keptFaults = [];
    state.keptMessages = {};
    state.imprints = [blankImprint()];
    state.projectName = folderTitle(opened.path);
    state.perfPad = { left: 0, top: 0, right: 0, bottom: 0 };
    state.useManualWindow = false;
    state.cropLocked = false;
    pairGuard = true;
    el("cropLock").checked = false;
    pairGuard = false;
    applyStoredPair(null);
    el("projectName").value = state.projectName;
  }
  state.lastScan = null;
  state.previousScan = null;
  state.fullRescan = false;
  state.skippedOnly = state.faults.size > 0;
  el("skippedOnly").checked = state.skippedOnly;
  renderImprints();
  world.hidden = true;
  el("empty").hidden = false;
  el("viewScan").classList.add("active");
  el("viewCrop").classList.remove("active");
  el("viewSound").classList.remove("active");
  el("scrub").max = String(Math.max(0, opened.count - 1));
  el("scrub").value = "0";
  state.duplicates = [];
  el("dupSummary").textContent = "";
  el("dupList").hidden = true;
  el("dupList").value = "";
  el("extractDuplicates").hidden = true;
  el("dupHint").hidden = true;
  paintCounts();
  renderScans();
  closeModal();
  setStatus("");
  const start = state.skippedOnly ? (skippedIndices()[0] ?? 0) : 0;
  const shown = loadFrame(start);
  if (restore && el("outputPath").value.trim()) {
    Promise.resolve(shown).then(() => refreshParkedFrames());
  }
}

async function loadFrame(index) {
  if (!state.frames.length) return;
  index = Math.max(0, Math.min(state.frames.length - 1, index));
  const request = ++state.token;
  state.drag = null;
  el("perfSummary").textContent = "Perforatie meten…";
  try {
    const info = await getJson(
      `/api/frame?index=${index}&side=${encodeURIComponent(requestSide())}&band=${state.band}&sensitivity=${state.sensitivity}&edge=${state.edge}${pairQuery()}`
    );
    if (request !== state.token) return;
    const previous = state.info;
    const sameFrame = previous && previous.name && previous.name === info.name;
    const hadHole = previous && previous.perforation && state.offsets;
    if (!info.perforation && sameFrame && hadHole) {
      state.index = index;
      setStatus(
        "De perforatie van dit frame is niet opnieuw gemeten. De lijnen en het perforatievlak blijven staan.",
        true
      );
      await showImage(info.preview_url, request);
      return;
    }
    state.index = index;
    state.info = info;
    info.manual = false;
    if (!info.perforation && info.manual_perforation) {
      info.perforation = info.manual_perforation;
      info.suggestion = info.manual_suggestion || null;
      info.manual = true;
      info.message = "Geen perforatie gemeten.";
      info.anchor_text =
        "Zet het groene venster op het zichtbare stuk van het gat. Je kunt het over het hele beeld schuiven. Frames zonder gemeten perforatie gebruiken dit venster.";
    }
    info.rawPerforation = info.perforation ? { ...info.perforation } : null;
    info.perforation = adjustedPerforation(info.rawPerforation, state.perfPad, info.width, info.height);
    if (info.perforation && state.sideChoice === "auto" && !state.lockedSide && !info.manual) {
      state.lockedSide = info.perforation.side;
    }
    adoptFrame(info);
    paintChrome();
    await showImage(info.preview_url, request);
  } catch (error) {
    if (request !== state.token) return;
    setStatus(error.message, true);
  }
}

function showImage(url, request) {
  return new Promise((resolve) => {
    let done = false;
    const finish = () => {
      if (done || request !== state.token) return;
      done = true;
      world.hidden = false;
      el("empty").hidden = true;
      layout();
      resolve();
    };
    frame.onload = finish;
    frame.onerror = () => {
      if (request !== state.token) return;
      setStatus("Het voorbeeldbeeld kon niet geladen worden.", true);
      resolve();
    };
    frame.src = url;
    if (frame.complete && frame.naturalWidth) finish();
  });
}

function requestSide() {
  if (state.sideChoice !== "auto") return state.sideChoice;
  if (state.lockedSide) return state.lockedSide;
  return "auto";
}

function onSideChange() {
  const hadPair = Boolean(state.pair);
  if (hadPair) clearPair(false);
  state.sideChoice = el("side").value;
  state.lockedSide = state.sideChoice === "auto" ? null : state.sideChoice;
  state.perfPad = { left: 0, top: 0, right: 0, bottom: 0 };
  state.offsets = null;
  state.anchorMode = "hole";
  state.fallback = false;
  if (hadPair)
    setStatus("De tweede referentie gaat uit omdat de kant verandert.");
  loadFrame(state.index);
}

function adoptFrame(info) {
  if (state.pendingOffsets) {
    state.offsets = state.pendingOffsets;
    state.pendingOffsets = null;
    state.anchorMode = "hole";
    state.fallback = false;
    if (state.pendingReference) {
      state.referenceSize = state.pendingReference;
      state.pendingReference = null;
    }
    return;
  }
  if (info.perforation && info.suggestion && (state.fallback || !state.offsets)) {
    state.offsets = offsetsFromBox(info.suggestion, info.perforation);
    state.anchorMode = "hole";
    state.fallback = false;
    applyChosenSound(info);
    state.referenceSize = { width: info.width, height: info.height };
    return;
  }
  if (info.perforation && state.anchorMode === "corner" && state.offsets) {
    const perf = info.perforation;
    const shifted = {
      left: state.offsets.left - perf.anchor_x,
      right: state.offsets.right - perf.anchor_x,
      top: state.offsets.top - perf.anchor_y,
      bottom: state.offsets.bottom - perf.anchor_y,
    };
    if (state.offsets.sound_left != null && state.offsets.sound_right != null) {
      const vertical = perf.side === "left" || perf.side === "right";
      const anchor = vertical ? perf.anchor_x : perf.anchor_y;
      shifted.sound_left = state.offsets.sound_left - anchor;
      shifted.sound_right = state.offsets.sound_right - anchor;
    }
    state.offsets = shifted;
    state.anchorMode = "hole";
    state.fallback = false;
    if (!state.referenceSize) {
      state.referenceSize = { width: info.width, height: info.height };
    }
    return;
  }
  if (!info.perforation && !state.offsets) {
    const marginX = Math.max(8, Math.round(info.width * 0.12));
    const marginY = Math.max(8, Math.round(info.height * 0.12));
    state.offsets = {
      left: marginX,
      top: marginY,
      right: Math.max(marginX + 8, info.width - marginX),
      bottom: Math.max(marginY + 8, info.height - marginY),
    };
    state.anchorMode = "corner";
    state.fallback = true;
  }
}

function onBand() {
  state.band = Number(el("band").value) / 100;
  el("bandLabel").textContent = `${el("band").value}%`;
  loadFrame(state.index);
}

function onSensitivity() {
  state.sensitivity = Number(el("sensitivity").value);
  el("sensitivityLabel").textContent = el("sensitivity").value;
  loadFrame(state.index);
}

let pairGuard = false;

function clearPair(reload) {
  pairGuard = true;
  state.pair = null;
  el("pairOn").checked = false;
  pairGuard = false;
  paintChrome();
  if (reload) loadFrame(state.index);
  else draw();
}

function onPairToggle() {
  if (pairGuard) return;
  if (!el("pairOn").checked) {
    clearPair(true);
    setStatus("De tweede referentie staat uit. Het kader hangt weer aan één perforatie.");
    return;
  }
  if (!state.cropLocked) {
    state.cropLocked = true;
    el("cropLock").checked = true;
  }
  const info = state.info;
  const raw = info && info.rawPerforation;
  const partner = info && info.partner;
  const dx = raw && partner ? partner.anchor_x - raw.anchor_x : 0;
  const dy = raw && partner ? partner.anchor_y - raw.anchor_y : 0;
  if (!raw || !partner || !info.width || !info.height || (Math.abs(dx) < 4 && Math.abs(dy) < 4)) {
    pairGuard = true;
    el("pairOn").checked = false;
    pairGuard = false;
    setStatus("Er is geen tweede perforatie op dit frame om vast te zetten.", true);
    return;
  }
  state.pair = {
    enabled: true,
    sensitivity: Number(el("pairSensitivity").value),
    dx,
    dy,
    primary_x: raw.anchor_x / info.width,
    primary_y: raw.anchor_y / info.height,
    primary_w: raw.width,
    primary_h: raw.height,
    side: raw.side,
  };
  setStatus("De twee perforaties en de lijnen zitten aan elkaar vast. Lukt het ene gat niet, dan geldt het andere.");
  loadFrame(state.index);
}

function onPairSensitivity() {
  const value = Number(el("pairSensitivity").value);
  el("pairSensitivityLabel").textContent = String(value);
  if (!state.pair) return;
  state.pair = { ...state.pair, sensitivity: value };
  loadFrame(state.index);
}

function applyStoredPair(raw) {
  pairGuard = true;
  if (raw && raw.enabled && state.cropLocked && raw.side) {
    state.pair = {
      enabled: true,
      sensitivity: Number(raw.sensitivity) || 40,
      dx: raw.dx,
      dy: raw.dy,
      primary_x: raw.primary_x,
      primary_y: raw.primary_y,
      primary_w: raw.primary_w,
      primary_h: raw.primary_h,
      side: raw.side,
    };
    el("pairOn").checked = true;
    el("pairSensitivity").value = String(state.pair.sensitivity);
    el("pairSensitivityLabel").textContent = String(state.pair.sensitivity);
  } else {
    state.pair = null;
    el("pairOn").checked = false;
  }
  pairGuard = false;
}

function pairPayload() {
  if (!state.pair || !state.cropLocked) return null;
  return { ...state.pair, enabled: true, sensitivity: Number(el("pairSensitivity").value) };
}

function pairQuery() {
  const pair = pairPayload();
  if (!pair) return "";
  return `&pair=1&pdx=${pair.dx}&pdy=${pair.dy}&px=${pair.primary_x}&py=${pair.primary_y}&pw=${pair.primary_w}&ph=${pair.primary_h}&pside=${encodeURIComponent(pair.side)}&psens=${pair.sensitivity}`;
}

function partnerBox(perf) {
  const pair = state.pair;
  if (!pair || !perf || !state.cropLocked) return null;
  let x = perf.anchor_x + pair.dx;
  let y = perf.anchor_y + pair.dy;
  if (perf.side === "left") x -= perf.width;
  else if (perf.side === "top") y -= perf.height;
  return { x, y, w: perf.width, h: perf.height };
}

function paintEdgeHint() {
  el("edgeHint").textContent = state.edge === "clear"
    ? "Het gat is helderder dan de gekleurde filmrand. Hoger vindt een zwakker gat. De zoekzone moet het hele gat bevatten."
    : "50 is de beginwaarde. Hoger laat een lichtere rand nog als zwart tellen. Lager eist een donkerdere rand.";
}

function onEdgeChange() {
  state.edge = el("edge").value === "clear" ? "clear" : "dark";
  paintEdgeHint();
  loadFrame(state.index);
}

function resetDetection() {
  state.band = 0.36;
  state.sensitivity = 50;
  el("band").value = "36";
  el("bandLabel").textContent = "36%";
  el("sensitivity").value = "50";
  el("sensitivityLabel").textContent = "50";
  confirmAction(el("resetDetection"), "Terug", "Standaardwaarden gezet: gevoeligheid 50, zoekzone 36%.");
  loadFrame(state.index);
}

function skippedIndices() {
  const faults = state.faults.size > 0;
  const names = faults ? state.faults : state.skipped;
  const indices = [];
  state.frames.forEach((name, index) => {
    if (!names.has(name)) return;
    if (!faults && state.completed.has(name)) return;
    indices.push(index);
  });
  return indices;
}

function nearestSkipped(indices) {
  for (const index of indices) {
    if (index >= state.index) return index;
  }
  return indices[indices.length - 1];
}

function setSkippedOnly(on) {
  if (!on) {
    state.skippedOnly = false;
    el("skippedOnly").checked = false;
    paintChrome();
    return;
  }
  const indices = skippedIndices();
  if (!indices.length) {
    state.skippedOnly = false;
    el("skippedOnly").checked = false;
    setTransportHint("Er zijn geen overgeslagen frames.", true);
    setStatus("Er zijn geen overgeslagen frames.", true);
    return;
  }
  state.skippedOnly = true;
  el("skippedOnly").checked = true;
  if (!indices.includes(state.index)) loadFrame(nearestSkipped(indices));
  else paintChrome();
}

function syncSkippedView() {
  if (!state.skippedOnly) return;
  const indices = skippedIndices();
  if (!indices.length) {
    state.skippedOnly = false;
    el("skippedOnly").checked = false;
    return;
  }
  if (!indices.includes(state.index)) loadFrame(indices[0]);
}

let removeTimer = 0;

function disarmRemove() {
  window.clearTimeout(removeTimer);
  removeTimer = 0;
  const button = el("removeFrame");
  if (button && !button.classList.contains("confirmed")) button.textContent = "Verwijder frame";
}

async function removeFrame() {
  if (!state.frames.length || state.jobRunning) return;
  if (!removeTimer) {
    el("removeFrame").textContent = "Ja, haal weg";
    setTransportHint("Het frame verhuist naar de map verwijderd in de bronmap. Het bestand blijft daar staan.");
    removeTimer = window.setTimeout(disarmRemove, 5000);
    return;
  }
  disarmRemove();
  const index = state.index;
  el("removeFrame").disabled = true;
  try {
    const result = await post("/api/frame/remove", { index });
    await applySequence(result, result.index);
    el("removeFrame").textContent = "Verwijder frame";
    confirmAction(el("removeFrame"), "Weg", result.message);
    setTransportHint(result.message);
  } catch (error) {
    setStatus(error.message, true);
    setTransportHint(error.message, true);
    paintChrome();
  }
}

async function openInsert(where) {
  if (!state.frames.length || state.jobRunning) return;
  disarmRemove();
  state.browse.purpose = where === "before" ? "insert-before" : "insert-after";
  state.browse.insertWhere = where;
  el("useDir").hidden = true;
  el("modalTitle").textContent = where === "before" ? "Frame -" : "Frame +";
  el("modal").hidden = false;
  await browse(state.inputDir || "");
}

async function insertPicked(path) {
  closeModal();
  setStatus("Frame toevoegen…");
  try {
    const result = await post("/api/frame/insert", {
      index: state.index,
      where: state.browse.insertWhere,
      path,
    });
    await applySequence(result, result.index);
    setStatus(result.message);
    setTransportHint(result.message);
  } catch (error) {
    setStatus(error.message, true);
    setTransportHint(error.message, true);
  }
}

function wholeInRange(text, min, max) {
  const value = /^\d+$/.test(text.trim()) ? Number(text) : NaN;
  return Number.isInteger(value) && value >= min && value <= max ? value : NaN;
}

async function makeTween() {
  if (state.frames.length < 2 || state.jobRunning) return;
  disarmRemove();
  const count = wholeInRange(el("tweenCount").value, 1, 4);
  const span = wholeInRange(el("tweenSpan").value, 1, 4);
  if (Number.isNaN(count)) {
    setTransportHint("Kies 1 tot 4 tussenframes.", true);
    setStatus("Kies 1 tot 4 tussenframes.", true);
    return;
  }
  if (Number.isNaN(span)) {
    setTransportHint("Het bereik is 1 tot 4 frames.", true);
    setStatus("Het bereik is 1 tot 4 frames.", true);
    return;
  }
  if (state.index + span >= state.frames.length) {
    const message = "Het bereik loopt voorbij het laatste frame.";
    setTransportHint(message, true);
    setStatus(message, true);
    return;
  }
  el("makeTween").disabled = true;
  setStatus(count === 1 ? "Tussenframe maken…" : "Tussenframes maken…");
  try {
    const result = await post("/api/frame/tween", { index: state.index, count, span });
    await applySequence(result, result.index);
    confirmAction(el("makeTween"), "Klaar", result.message);
    setTransportHint(result.message);
  } catch (error) {
    setStatus(error.message, true);
    setTransportHint(error.message, true);
    paintChrome();
  }
}

async function refreshParkedFrames() {
  const outputDir = el("outputPath").value.trim();
  if (!state.inputDir || !outputDir || state.jobRunning) return;
  try {
    const collected = await post("/api/collect-skipped", { output_dir: outputDir });
    const current = state.frames[state.index];
    state.frames = collected.frames || [];
    const kept = state.frames.indexOf(current);
    state.index = kept >= 0 ? kept : Math.max(0, Math.min(state.index, Math.max(0, state.frames.length - 1)));
    paintCounts();
    paintChrome();
    if (state.frames.length) await loadFrame(state.index);
  } catch (error) {
    setStatus(error.message, true);
  }
}

async function applySequence(result, index) {
  const names = result.frames || [];
  state.frames = names;
  const keep = new Set(names);
  state.skipped = new Set([...state.skipped].filter((name) => keep.has(name)));
  state.faults = new Set([...state.faults].filter((name) => keep.has(name)));
  state.completed = new Set([...state.completed].filter((name) => keep.has(name)));
  if (!names.length) {
    state.index = 0;
    state.info = null;
    state.skippedOnly = false;
    el("skippedOnly").checked = false;
    world.hidden = true;
    el("empty").hidden = false;
    frame.removeAttribute("src");
    overlay.replaceChildren();
    paintChrome();
    return;
  }
  let next = Math.max(0, Math.min(index, names.length - 1));
  if (state.skippedOnly) {
    const indices = skippedIndices();
    if (!indices.length) {
      state.skippedOnly = false;
      el("skippedOnly").checked = false;
    } else if (!indices.includes(next)) {
      next = indices.find((item) => item >= next) ?? indices[indices.length - 1];
    }
  }
  await loadFrame(next);
}

function goToFrame() {
  const count = state.frames.length;
  if (!count) return;
  const text = el("gotoFrame").value.trim();
  const number = /^\d+$/.test(text) ? Number(text) : NaN;
  if (!Number.isInteger(number) || number < 1 || number > count) {
    const message = `Kies een frame tussen 1 en ${count}.`;
    setTransportHint(message, true);
    setStatus(message, true);
    return;
  }
  const index = number - 1;
  if (state.skippedOnly && !skippedIndices().includes(index)) {
    const message = state.faults.size
      ? `Frame ${number} hoort niet bij de foute frames.`
      : `Frame ${number} is niet overgeslagen.`;
    setTransportHint(message, true);
    setStatus(message, true);
    return;
  }
  loadFrame(index);
}

function setTransportHint(message, isError) {
  const hint = el("transportHint");
  hint.hidden = !message;
  hint.textContent = message || "";
  hint.classList.toggle("error", Boolean(isError) && Boolean(message));
}

function step(delta) {
  if (!state.skippedOnly) {
    loadFrame(state.index + delta);
    return;
  }
  const indices = skippedIndices();
  const pos = indices.indexOf(state.index);
  const next = indices[pos + delta];
  if (next == null) return;
  loadFrame(next);
}

function resetLines() {
  const info = state.info;
  if (!info || !info.perforation || !info.suggestion) {
    confirmAction(el("resetLines"), "", "Er is geen perforatie om het kader op te zetten.", true);
    return;
  }
  state.offsets = offsetsFromBox(info.suggestion, info.perforation);
  state.anchorMode = "hole";
  state.fallback = false;
  applyChosenSound(info);
  if (!state.referenceSize) {
    state.referenceSize = { width: info.width, height: info.height };
  }
  confirmAction(el("resetLines"), "Gezet", "De lijnen staan op het standaard filmkader.");
  paintChrome();
  layout();
}

function toggleSound() {
  state.sound = el("soundEnabled").checked;
  if (!state.sound) {
    restorePictureEdge();
    state.soundAttached = false;
    state.pictureEdge = null;
    el("soundSeparate").checked = true;
    if (state.mode === "sound") state.mode = "scan";
  } else if (state.soundAttached) {
    setSoundAttached(true);
    return;
  } else {
    applySoundSuggestion();
  }
  setStatus("");
  paintChrome();
  layout();
}

function farKey(side) {
  if (side === "right") return "left";
  if (side === "top") return "bottom";
  if (side === "bottom") return "top";
  return "right";
}

function applyChosenSound(info) {
  if (!state.sound || !state.offsets || !info || !info.perforation) return;
  if (state.soundAttached && info.attached) {
    const key = farKey(info.perforation.side);
    state.pictureEdge = state.offsets[key];
    state.offsets[key] = offsetsFromBox(info.attached, info.perforation)[key];
    delete state.offsets.sound_left;
    delete state.offsets.sound_right;
    return;
  }
  applySoundSuggestion();
}

function restorePictureEdge() {
  if (state.pictureEdge == null || !state.offsets || !state.info || !state.info.perforation) return;
  state.offsets[farKey(state.info.perforation.side)] = state.pictureEdge;
  state.pictureEdge = null;
}

function setSoundAttached(attached) {
  state.soundAttached = attached;
  if (attached && state.mode === "sound") state.mode = "scan";
  if (!state.offsets || !state.info || !state.info.perforation) {
    paintChrome();
    layout();
    return;
  }
  if (attached) {
    const info = state.info;
    const key = farKey(info.perforation.side);
    if (state.pictureEdge == null) state.pictureEdge = state.offsets[key];
    if (info.attached) {
      state.offsets[key] = offsetsFromBox(info.attached, info.perforation)[key];
    }
    delete state.offsets.sound_left;
    delete state.offsets.sound_right;
  } else {
    restorePictureEdge();
    applySoundSuggestion();
  }
  setStatus("");
  paintChrome();
  layout();
}

function applySoundSuggestion() {
  const info = state.info;
  if (!state.offsets || !info || !info.perforation || !info.soundtrack) return;
  if (state.offsets.sound_left != null && state.offsets.sound_right != null) return;
  const added = soundOffsetsFromBox(info.soundtrack, info.perforation);
  state.offsets = { ...state.offsets, ...added };
}

function soundOffsetsFromBox(box, perforation) {
  const vertical = perforation.side === "left" || perforation.side === "right";
  return {
    sound_left: vertical ? box.left - perforation.anchor_x : box.top - perforation.anchor_y,
    sound_right: vertical ? box.right - perforation.anchor_x : box.bottom - perforation.anchor_y,
  };
}

function soundIsVertical() {
  const side = (state.info && state.info.perforation && state.info.perforation.side) || state.lockedSide;
  return side !== "top" && side !== "bottom";
}

function offsetsFromBox(box, perforation) {
  return {
    left: box.left - perforation.anchor_x,
    right: box.right - perforation.anchor_x,
    top: box.top - perforation.anchor_y,
    bottom: box.bottom - perforation.anchor_y,
  };
}

function readOffset(value) {
  const text = String(value).trim().replace(/\s+/g, "").replaceAll("−", "-").replace(",", ".");
  if (!/^[+-]?\d+(?:\.\d+)?$/.test(text)) return null;
  const number = Number(text);
  return Number.isFinite(number) ? Math.round(number) : null;
}

function reviewHoldsCrop() {
  return state.skippedOnly && !state.cropLocked;
}

function commitFields() {
  if (reviewHoldsCrop()) {
    syncFields();
    return;
  }
  const next = {
    left: readOffset(el("offLeft").value),
    right: readOffset(el("offRight").value),
    top: readOffset(el("offTop").value),
    bottom: readOffset(el("offBottom").value),
  };
  if ([next.left, next.right, next.top, next.bottom].some((value) => value == null)) {
    const started = ["offLeft", "offRight", "offTop", "offBottom"].some((id) => el(id).value.trim());
    if (started) setStatus("Vul de vier afstanden in als hele pixels.", true);
    return;
  }
  if (state.offsets && state.offsets.sound_left != null) {
    next.sound_left = state.offsets.sound_left;
    next.sound_right = state.offsets.sound_right;
  }
  if (state.sound && !state.soundAttached) {
    const soundLeft = readOffset(el("offSoundLeft").value);
    const soundRight = readOffset(el("offSoundRight").value);
    if (soundLeft == null || soundRight == null) {
      if (el("offSoundLeft").value.trim() || el("offSoundRight").value.trim()) {
        setStatus("Vul beide afstanden van de geluidstrack in.", true);
      }
      return;
    }
    next.sound_left = soundLeft;
    next.sound_right = soundRight;
  }
  if (next.right - next.left < 8 || next.bottom - next.top < 8) {
    setStatus("De uitsnede is te klein.", true);
    paintChrome();
    return;
  }
  if (state.sound && !state.soundAttached && next.sound_right - next.sound_left < 4) {
    setStatus("De geluidstrack is te smal.", true);
    paintChrome();
    return;
  }
  state.offsets = next;
  state.fallback = false;
  setStatus("");
  paintChrome();
  layout();
}

function shiftCrop(dx, dy) {
  if (!state.offsets) return;
  state.offsets = {
    ...state.offsets,
    left: state.offsets.left + dx,
    right: state.offsets.right + dx,
    top: state.offsets.top + dy,
    bottom: state.offsets.bottom + dy,
  };
  state.fallback = false;
  paintChrome();
  draw();
}

function pictureLine(line) {
  return line === "left" || line === "right" || line === "top" || line === "bottom";
}

function nudge(line, stepPx) {
  if (!state.offsets) return;
  if (pictureLine(line) && reviewHoldsCrop()) return;
  if (state.cropLocked && pictureLine(line)) {
    state.selected = line;
    if (line === "left" || line === "right") shiftCrop(stepPx, 0);
    else shiftCrop(0, stepPx);
    stage.focus();
    return;
  }
  state.selected = line;
  const next = { ...state.offsets, [line]: state.offsets[line] + stepPx };
  if (next.right - next.left < 8 || next.bottom - next.top < 8) return;
  if (next.sound_left != null && next.sound_right - next.sound_left < 4) return;
  state.offsets = next;
  state.fallback = false;
  paintChrome();
  draw();
  stage.focus();
}

function setMode(mode) {
  if ((mode === "crop" || mode === "sound") && !state.offsets) return;
  if (mode === "sound" && (!state.sound || state.soundAttached)) return;
  state.mode = mode;
  state.view.zoom = 1;
  state.view.panX = 0;
  state.view.panY = 0;
  el("viewScan").classList.toggle("active", mode === "scan");
  el("viewCrop").classList.toggle("active", mode === "crop");
  el("viewSound").classList.toggle("active", mode === "sound");
  layout();
}

function paintChrome() {
  const info = state.info;
  const count = state.frames.length;
  const skipped = skippedIndices();
  const only = state.skippedOnly && skipped.length > 0;
  const pos = only ? skipped.indexOf(state.index) : state.index;
  const last = only ? skipped.length - 1 : Math.max(0, count - 1);
  const scrub = el("scrub");
  if (only && pos >= 0) {
    scrub.max = String(Math.max(0, skipped.length - 1));
    scrub.value = String(pos);
    el("frameLabel").textContent = `Overgeslagen ${pos + 1} / ${skipped.length} · frame ${state.index + 1}`;
  } else {
    scrub.max = String(Math.max(0, count - 1));
    scrub.value = String(count ? state.index : 0);
    el("frameLabel").textContent = count ? `${state.index + 1} / ${count}` : "Geen frames";
  }
  el("prev").disabled = !count || pos <= 0;
  el("next").disabled = !count || (pos >= 0 && pos >= last);
  const goto = el("gotoFrame");
  goto.disabled = !count || state.jobRunning;
  if (document.activeElement !== goto) goto.value = count ? String(state.index + 1) : "";
  el("gotoButton").disabled = !count || state.jobRunning;
  el("skippedOnly").disabled = !count || state.jobRunning;
  const editable = count > 0 && !state.jobRunning;
  el("removeFrame").disabled = !editable;
  el("insertBefore").disabled = !editable;
  el("insertAfter").disabled = !editable;
  el("tweenSpan").disabled = !editable || count < 2;
  el("tweenCount").disabled = !editable || count < 2;
  el("makeTween").disabled = !editable || count < 2;
  const addImprintButton = el("addImprint");
  if (addImprintButton) addImprintButton.disabled = state.imprints.length >= 9 || state.jobRunning;
  if (state.skippedOnly && skipped.length) {
    setTransportHint(state.cropLocked
      ? "De maat staat vast. Sleep het kader of gebruik de pijltjes om de uitsnede te verschuiven."
      : "De uitsnede staat stil. Zet de maat vast om ze te verschuiven.");
  } else if (!state.skippedOnly) {
    setTransportHint("");
  }
  el("frameMeta").textContent = info
    ? `${info.name} · ${info.width}×${info.height}`
    : state.inputDir || "Geen map geopend";
  if (!info) {
    el("perfSummary").textContent = "Nog niet gemeten.";
    el("anchorText").textContent = "";
  } else if (info.manual) {
    el("perfSummary").textContent =
      "Geen perforatie gemeten. Zet het groene venster op het zichtbare stuk van het gat.";
    el("anchorText").textContent = info.anchor_text || "";
  } else if (!info.perforation) {
    el("perfSummary").textContent = info.message;
    el("anchorText").textContent = state.anchorMode === "corner"
      ? "Geen perforatie. De getallen zijn pixels vanaf de linkerbovenhoek. Ze schuiven pas mee zodra een gat gevonden is."
      : "";
  } else {
    const perf = info.perforation;
    const locked = state.lockedSide ? ` Vastgezet op ${sideLabel(state.lockedSide)}.` : "";
    el("perfSummary").textContent =
      `${info.message} ${perf.width}×${perf.height} px, zekerheid ${Math.round(perf.confidence * 100)}%.${locked}`;
    el("anchorText").textContent = info.anchor_text || "";
    if (padActive()) el("perfSummary").textContent += " Venster bijgesteld.";
  }
  const sizeWarning =
    info &&
    state.referenceSize &&
    (info.width !== state.referenceSize.width || info.height !== state.referenceSize.height);
  if (sizeWarning) {
    setStatus("Dit frame heeft een andere afmeting dan het referentiekader. Het wordt bij de verwerking overgeslagen.", true);
  }
  syncFields();
  markSelected();
  el("viewSound").hidden = !state.sound || state.soundAttached;
  el("soundChoices").hidden = !state.sound;
  el("soundPanel").hidden = !state.sound || state.soundAttached;
  el("soundAttachedHint").hidden = !state.sound || !state.soundAttached;
  const ready = Boolean(state.offsets && state.inputDir);
  if (!state.jobRunning) {
    el("process").disabled = !ready;
    el("scanErrors").disabled = !ready;
    el("findDuplicates").disabled = !ready;
    el("extractDuplicates").disabled = state.duplicates.length === 0;
    el("shiftPixels").disabled = false;
  }
  const busy = state.jobRunning;
  el("saveProject").disabled = busy || !state.inputDir;
  el("newProject").disabled = busy;
  el("loadProject").disabled = busy || !el("projectList").value;
  el("closeProject").disabled = busy || !state.inputDir;
  el("projectList").disabled = busy;
  el("projectName").disabled = busy;
  paintProcessButton();
  paintRetry();
  paintRescan();
  paintProjectHint();
  paintCounts();
  el("resetLines").disabled = !(info && info.perforation && info.suggestion);
}

function syncFields() {
  const offsets = state.offsets;
  for (const [id, key] of [
    ["offLeft", "left"],
    ["offRight", "right"],
    ["offTop", "top"],
    ["offBottom", "bottom"],
  ]) {
    const input = el(id);
    input.disabled = !state.info || state.cropLocked || reviewHoldsCrop();
    if (document.activeElement === input) continue;
    if (offsets) input.value = String(offsets[key]);
  }
  const soundFields = [
    ["offSoundLeft", "sound_left"],
    ["offSoundRight", "sound_right"],
  ];
  for (const [id, key] of soundFields) {
    const input = el(id);
    input.disabled = !state.info || !state.sound;
    if (document.activeElement === input) continue;
    if (offsets && offsets[key] != null) input.value = String(offsets[key]);
  }
  const labels = soundIsVertical()
    ? ["Geluid, linkse lijn", "Geluid, rechtse lijn"]
    : ["Geluid, bovenste lijn", "Geluid, onderste lijn"];
  el("soundLeftLabel").textContent = labels[0];
  el("soundRightLabel").textContent = labels[1];
  const withTrack = state.sound && state.soundAttached ? " Het geluidspoor zit in dit kader." : "";
  el("cropSize").textContent = offsets
    ? `Uitsnede ${offsets.right - offsets.left} × ${offsets.bottom - offsets.top} px. Die maat blijft gelijk.${withTrack}`
    : "Nog geen kader";
  el("cropLockHint").hidden = !state.cropLocked;
  el("lineHint").textContent = reviewHoldsCrop()
    ? "Je bekijkt alleen de overgeslagen frames. Zet de maat vast om de uitsnede te verschuiven. De lijnen schuiven dan samen en de maat blijft gelijk."
    : state.cropLocked
    ? "De maat staat vast. Sleep het kader om het te verplaatsen. Het blijft aan de perforatie hangen, zodat het op elk volgend frame op dezelfde plaats staat."
    : "Sleep de twee verticale en de twee horizontale lijnen. De getallen zijn de afstand tot de ankerhoek van de perforatie. Die afstand blijft voor elk volgend frame gelijk.";
  el("nudgeHint").textContent = state.cropLocked
    ? "Pijltjes verplaatsen het hele kader. Shift verplaatst 10 pixels. De afstand tot de perforatie blijft daarna gelijk."
    : "Positief is rechts of omlaag vanaf de ankerhoek. Pijltjes verplaatsen de gekozen lijn met 1 px, Shift met 10.";
  for (const button of document.querySelectorAll("[data-nudge]")) {
    if (pictureLine(button.dataset.nudge)) {
      button.disabled = !state.info || state.cropLocked || reviewHoldsCrop();
    }
  }
  const soundSpan = offsets && offsets.sound_right != null ? offsets.sound_right - offsets.sound_left : 0;
  el("soundSize").textContent = state.sound && offsets && offsets.sound_right != null
    ? soundIsVertical()
      ? `Geluidstrack ${soundSpan} px breed, even hoog als het beeld.`
      : `Geluidstrack ${soundSpan} px hoog, even breed als het beeld.`
    : "";
  syncPerfFields();
}

function markSelected() {
  for (const row of document.querySelectorAll(".offset")) {
    row.classList.toggle("selected", row.dataset.line === state.selected);
  }
}

function sideLabel(side) {
  return { left: "links", right: "rechts", top: "boven", bottom: "onder" }[side] || side;
}

function layout() {
  if (!state.info) return;
  const geo = geometry();
  state.view.scale = geo.scale;
  world.style.width = `${state.info.preview_width}px`;
  world.style.height = `${state.info.preview_height}px`;
  world.style.transform = `translate(${geo.left}px, ${geo.top}px) scale(${geo.scale})`;
  const focus = focusedRect();
  if (focus && state.mode !== "scan") {
    const previewWidth = state.info.preview_width;
    const previewHeight = state.info.preview_height;
    const top = Math.max(0, focus.y);
    const left = Math.max(0, focus.x);
    const right = Math.max(0, previewWidth - (focus.x + focus.width));
    const bottom = Math.max(0, previewHeight - (focus.y + focus.height));
    world.style.clipPath = `inset(${top}px ${right}px ${bottom}px ${left}px)`;
  } else {
    world.style.clipPath = "none";
  }
  el("zoomLabel").textContent = `${Math.round(state.view.zoom * 100)}%`;
  draw();
}

function geometry() {
  const bounds = stage.getBoundingClientRect();
  const previewWidth = state.info.preview_width;
  const previewHeight = state.info.preview_height;
  let focusX = previewWidth / 2;
  let focusY = previewHeight / 2;
  let focusW = previewWidth;
  let focusH = previewHeight;
  const focus = focusedRect();
  if (focus && state.mode !== "scan") {
    focusW = Math.max(8, focus.width);
    focusH = Math.max(8, focus.height);
    focusX = focus.x + focus.width / 2;
    focusY = focus.y + focus.height / 2;
  }
  const fit = Math.min(bounds.width / focusW, bounds.height / focusH);
  const scale = fit * state.view.zoom;
  return {
    scale,
    left: bounds.width / 2 - focusX * scale + state.view.panX,
    top: bounds.height / 2 - focusY * scale + state.view.panY,
  };
}

function focusedRect() {
  if (state.mode === "sound") return soundOnPreview();
  if (state.mode === "crop") return cropOnPreview();
  return null;
}

function soundOnPreview() {
  const info = state.info;
  if (!info || !info.perforation || !state.offsets || state.offsets.sound_left == null) return null;
  const perf = info.perforation;
  const picture = cropOnPreview();
  const scaleX = info.preview_width / info.width;
  const scaleY = info.preview_height / info.height;
  const start = Math.min(state.offsets.sound_left, state.offsets.sound_right);
  const end = Math.max(state.offsets.sound_left, state.offsets.sound_right);
  if (soundIsVertical()) {
    const left = (perf.anchor_x + start) * scaleX;
    const right = (perf.anchor_x + end) * scaleX;
    return {
      x: left,
      y: picture.y,
      width: right - left,
      height: picture.height,
      left,
      right,
      top: picture.top,
      bottom: picture.bottom,
    };
  }
  const top = (perf.anchor_y + start) * scaleY;
  const bottom = (perf.anchor_y + end) * scaleY;
  return {
    x: picture.x,
    y: top,
    width: picture.width,
    height: bottom - top,
    left: picture.left,
    right: picture.right,
    top,
    bottom,
  };
}

function anchorOf() {
  const perf = state.info && state.info.perforation;
  if (perf && state.anchorMode !== "corner") return { x: perf.anchor_x, y: perf.anchor_y };
  return { x: 0, y: 0 };
}

function cropOnPreview() {
  const info = state.info;
  const offsets = state.offsets;
  if (!info || !offsets) return null;
  const anchor = anchorOf();
  const scaleX = info.preview_width / info.width;
  const scaleY = info.preview_height / info.height;
  const left = (anchor.x + offsets.left) * scaleX;
  const right = (anchor.x + offsets.right) * scaleX;
  const top = (anchor.y + offsets.top) * scaleY;
  const bottom = (anchor.y + offsets.bottom) * scaleY;
  return { x: left, y: top, width: right - left, height: bottom - top, left, right, top, bottom };
}

function draw() {
  const info = state.info;
  overlay.replaceChildren();
  if (!info) return;
  if (!state.offsets) {
    if (state.drag && state.drag.kind === "frame") {
      overlay.setAttribute("viewBox", `0 0 ${info.preview_width} ${info.preview_height}`);
      overlay.innerHTML = frameRubber();
    }
    return;
  }
  const crop = cropOnPreview();
  if (!crop) return;
  const pw = info.preview_width;
  const ph = info.preview_height;
  const scale = state.view.scale || 1;
  const unit = 1 / scale;
  overlay.setAttribute("viewBox", `0 0 ${pw} ${ph}`);
  const sound = state.sound ? soundOnPreview() : null;
  const perf = info.perforation;
  const scaleX = pw / info.width;
  const scaleY = ph / info.height;
  const parts = [];
  if (state.mode === "scan" && perf) {
    const holeX = perf.x * scaleX;
    const holeY = perf.y * scaleY;
    const holeW = perf.width * scaleX;
    const holeH = perf.height * scaleY;
    const soundHole = sound
      ? `<rect x="${sound.left}" y="${sound.top}" width="${sound.width}" height="${sound.height}" fill="black"/>`
      : "";
    parts.push(
      `<defs><mask id="dimMask" maskUnits="userSpaceOnUse" x="0" y="0" width="${pw}" height="${ph}">` +
        `<rect width="${pw}" height="${ph}" fill="white"/>` +
        `<rect x="${crop.left}" y="${crop.top}" width="${crop.width}" height="${crop.height}" fill="black"/>` +
        `<rect x="${holeX}" y="${holeY}" width="${holeW}" height="${holeH}" fill="black"/>` +
        soundHole +
      `</mask></defs>`,
      `<rect width="${pw}" height="${ph}" fill="rgba(0,0,0,0.55)" mask="url(#dimMask)"/>`
    );
  }
  if (perf && state.anchorMode !== "corner") {
    const holeX = perf.x * scaleX;
    const holeY = perf.y * scaleY;
    const holeW = perf.width * scaleX;
    const holeH = perf.height * scaleY;
    parts.push(
      `<rect x="${holeX}" y="${holeY}" width="${holeW}" height="${holeH}" fill="none" stroke="#8dcea0" stroke-width="${1.6 * unit}" stroke-dasharray="${6 * unit} ${4 * unit}"/>`
    );
    const handle = 4.5 * unit;
    const handles = [
      [holeX, holeY + holeH / 2],
      [holeX + holeW, holeY + holeH / 2],
      [holeX + holeW / 2, holeY],
      [holeX + holeW / 2, holeY + holeH],
    ];
    for (const [hx, hy] of handles) {
      parts.push(
        `<rect x="${hx - handle}" y="${hy - handle}" width="${handle * 2}" height="${handle * 2}" fill="#8dcea0" stroke="#120f0a" stroke-width="${unit}"/>`
      );
    }
    const ax = perf.anchor_x * scaleX;
    const ay = perf.anchor_y * scaleY;
    parts.push(
      `<line x1="${ax - 8 * unit}" y1="${ay}" x2="${ax + 8 * unit}" y2="${ay}" stroke="#8dcea0" stroke-width="${1.6 * unit}"/>`,
      `<line x1="${ax}" y1="${ay - 8 * unit}" x2="${ax}" y2="${ay + 8 * unit}" stroke="#8dcea0" stroke-width="${1.6 * unit}"/>`
    );
    const partner = partnerBox(perf);
    if (partner) {
      parts.push(
        `<rect x="${partner.x * scaleX}" y="${partner.y * scaleY}" width="${partner.w * scaleX}" height="${partner.h * scaleY}" fill="rgba(141,206,160,0.12)" stroke="#b7e6c6" stroke-width="${1.6 * unit}" stroke-dasharray="${5 * unit} ${4 * unit}"/>`
      );
    }
  }
  const lines = [
    ["left", "v", crop.left, fmt(state.offsets.left)],
    ["right", "v", crop.right, fmt(state.offsets.right)],
    ["top", "h", crop.top, fmt(state.offsets.top)],
    ["bottom", "h", crop.bottom, fmt(state.offsets.bottom)],
  ];
  for (const [name, axis, pos, text] of lines) {
    const selected = name === state.selected;
    const color = axis === "v" ? "#ffd15a" : "#3ec1ff";
    const width = (selected ? 2.6 : 1.5) * unit;
    if (axis === "v") {
      parts.push(`<line x1="${pos}" y1="0" x2="${pos}" y2="${ph}" stroke="#120f0a" stroke-width="${width + 2 * unit}"/>`);
      parts.push(`<line data-line="${name}" x1="${pos}" y1="0" x2="${pos}" y2="${ph}" stroke="${color}" stroke-width="${width}"/>`);
    } else {
      parts.push(`<line x1="0" y1="${pos}" x2="${pw}" y2="${pos}" stroke="#120f0a" stroke-width="${width + 2 * unit}"/>`);
      parts.push(`<line data-line="${name}" x1="0" y1="${pos}" x2="${pw}" y2="${pos}" stroke="${color}" stroke-width="${width}"/>`);
    }
    if (selected) parts.push(label(text, axis, pos, crop, unit));
  }
  if (sound) {
    const soundLines = soundIsVertical()
      ? [
          ["sound_left", "v", sound.left, fmt(state.offsets.sound_left)],
          ["sound_right", "v", sound.right, fmt(state.offsets.sound_right)],
        ]
      : [
          ["sound_left", "h", sound.top, fmt(state.offsets.sound_left)],
          ["sound_right", "h", sound.bottom, fmt(state.offsets.sound_right)],
        ];
    for (const [name, axis, pos, text] of soundLines) {
      const selected = name === state.selected;
      const width = (selected ? 2.6 : 1.5) * unit;
      const dash = `${5 * unit} ${4 * unit}`;
      if (axis === "v") {
        parts.push(`<line x1="${pos}" y1="0" x2="${pos}" y2="${ph}" stroke="#120f0a" stroke-width="${width + 2 * unit}"/>`);
        parts.push(`<line data-line="${name}" x1="${pos}" y1="0" x2="${pos}" y2="${ph}" stroke="#ff8a3d" stroke-width="${width}" stroke-dasharray="${dash}"/>`);
      } else {
        parts.push(`<line x1="0" y1="${pos}" x2="${pw}" y2="${pos}" stroke="#120f0a" stroke-width="${width + 2 * unit}"/>`);
        parts.push(`<line data-line="${name}" x1="0" y1="${pos}" x2="${pw}" y2="${pos}" stroke="#ff8a3d" stroke-width="${width}" stroke-dasharray="${dash}"/>`);
      }
      if (selected) parts.push(label(text, axis, pos, sound, unit));
    }
  }
  parts.push(imprintMarkup(crop, scaleX, scaleY));
  parts.push(frameRubber());
  overlay.innerHTML = parts.join("");
}

function label(text, axis, pos, crop, unit) {
  const font = 13 * unit;
  const pad = 5 * unit;
  const boxW = (text.length * 7.2 + 8) * unit;
  const boxH = 18 * unit;
  let x = axis === "v" ? pos + 8 * unit : 12 * unit;
  let y = axis === "v" ? crop.top + 12 * unit : pos + 8 * unit;
  return `<g><rect x="${x}" y="${y}" width="${boxW}" height="${boxH}" rx="${4 * unit}" fill="rgba(14,12,10,0.88)"/><text x="${x + pad}" y="${y + boxH - pad}" fill="#f4f0e8" font-size="${font}" font-family="Liberation Sans, sans-serif">${text}</text></g>`;
}

function fmt(value) {
  const rounded = Math.round(value);
  return `${rounded > 0 ? "+" : ""}${rounded} px`;
}

function toggleDrawFrame() {
  if (!state.info) return;
  state.drawFrame = !state.drawFrame;
  el("drawFrame").textContent = state.drawFrame ? "Sleep de rechthoek" : "Teken frame";
  setStatus(state.drawFrame
    ? "Sleep een rechthoek om het beeld. Die rechthoek wordt het kader."
    : "Het kader blijft staan.");
  stage.style.cursor = state.drawFrame ? "crosshair" : "grab";
}

function commitDrawnFrame(drag) {
  const info = state.info;
  if (!info) return;
  const x0 = Math.round(Math.min(drag.x0, drag.x1) * info.width / info.preview_width);
  const y0 = Math.round(Math.min(drag.y0, drag.y1) * info.height / info.preview_height);
  const x1 = Math.round(Math.max(drag.x0, drag.x1) * info.width / info.preview_width);
  const y1 = Math.round(Math.max(drag.y0, drag.y1) * info.height / info.preview_height);
  state.drawFrame = false;
  el("drawFrame").textContent = "Teken frame";
  stage.style.cursor = "grab";
  if (x1 - x0 < 8 || y1 - y0 < 8) {
    setStatus("Teken een grotere rechthoek om het beeld.", true);
    draw();
    return;
  }
  const anchor = anchorOf();
  state.offsets = {
    ...(state.offsets || {}),
    left: x0 - anchor.x,
    right: x1 - anchor.x,
    top: y0 - anchor.y,
    bottom: y1 - anchor.y,
  };
  state.fallback = false;
  if (info.perforation) state.anchorMode = "hole";
  if (!state.referenceSize) state.referenceSize = { width: info.width, height: info.height };
  setStatus("Het kader volgt de getekende rechthoek. Verschuif het groene venster om het op de perforatie te zetten.");
  syncFields();
  draw();
}

function frameRubber() {
  if (!state.drag || state.drag.kind !== "frame" || !state.info) return "";
  const x = Math.min(state.drag.x0, state.drag.x1);
  const y = Math.min(state.drag.y0, state.drag.y1);
  const w = Math.abs(state.drag.x1 - state.drag.x0);
  const h = Math.abs(state.drag.y1 - state.drag.y0);
  const unit = 1 / (state.view.scale || 1);
  return `<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="rgba(240,193,74,0.16)" stroke="#f0c14a" stroke-width="${2 * unit}" stroke-dasharray="${6 * unit} ${4 * unit}"/>`;
}

function onPointerDown(event) {
  if (!state.info) return;
  stage.focus();
  if (state.drawFrame && event.button === 0) {
    const point = screenToPreview(event.clientX, event.clientY);
    if (!point) return;
    state.drag = { kind: "frame", x0: point.x, y0: point.y, x1: point.x, y1: point.y };
    stage.classList.add("dragging");
    stage.setPointerCapture(event.pointerId);
    draw();
    return;
  }
  const target = event.button === 0 && !event.altKey ? hitTarget(event) : null;
  if (target && target.kind === "perf") {
    state.selected = target.edge === "move" ? state.selected : `perf-${target.edge}`;
    state.drag = {
      kind: "perf",
      edge: target.edge,
      x: event.clientX,
      y: event.clientY,
      pad: { ...state.perfPad },
    };
    stage.classList.add("dragging");
    stage.setPointerCapture(event.pointerId);
    markSelected();
    draw();
    return;
  }
  if (target && target.kind === "crop") {
    state.drag = {
      kind: "crop",
      axis: target.axis,
      x: event.clientX,
      y: event.clientY,
      offsets: { ...state.offsets },
    };
    stage.classList.add("dragging");
    stage.setPointerCapture(event.pointerId);
    return;
  }
  const line = target && target.kind === "line" ? target.line : null;
  if (line) {
    state.selected = line;
    state.drag = { kind: "line", line };
    stage.classList.add("dragging");
    stage.setPointerCapture(event.pointerId);
    markSelected();
    draw();
    return;
  }
  if (event.button === 0 || event.button === 1) {
    state.drag = { kind: "pan", x: event.clientX, y: event.clientY, panX: state.view.panX, panY: state.view.panY };
    stage.classList.add("dragging");
    stage.setPointerCapture(event.pointerId);
  }
}

function onPointerMove(event) {
  if (!state.drag) {
    if (state.drawFrame) {
      stage.style.cursor = "crosshair";
      return;
    }
    const target = hitTarget(event);
    if (!target) stage.style.cursor = "grab";
    else if (target.kind === "crop") stage.style.cursor = "move";
    else if (target.kind === "line") stage.style.cursor = lineIsVertical(target.line) ? "ew-resize" : "ns-resize";
    else if (target.edge === "move") stage.style.cursor = "move";
    else stage.style.cursor = target.edge === "left" || target.edge === "right" ? "ew-resize" : "ns-resize";
    return;
  }
  if (state.drag.kind === "frame") {
    const point = screenToPreview(event.clientX, event.clientY);
    if (!point) return;
    state.drag.x1 = point.x;
    state.drag.y1 = point.y;
    draw();
    return;
  }
  if (state.drag.kind === "perf") {
    movePerf(event);
    return;
  }
  if (state.drag.kind === "crop") {
    moveCrop(event);
    return;
  }
  if (state.drag.kind === "pan") {
    state.view.panX = state.drag.panX + (event.clientX - state.drag.x);
    state.view.panY = state.drag.panY + (event.clientY - state.drag.y);
    layout();
    return;
  }
  moveLine(state.drag.line, event);
}

function onPointerUp() {
  const drag = state.drag;
  state.drag = null;
  stage.classList.remove("dragging");
  if (drag && drag.kind === "frame") {
    commitDrawnFrame(drag);
    return;
  }
  if (state.mode !== "scan") layout();
}

function onWheel(event) {
  if (!state.info) return;
  event.preventDefault();
  const before = geometry();
  const bounds = stage.getBoundingClientRect();
  const px = event.clientX - bounds.left;
  const py = event.clientY - bounds.top;
  const worldX = (px - before.left) / before.scale;
  const worldY = (py - before.top) / before.scale;
  const factor = event.deltaY < 0 ? 1.12 : 1 / 1.12;
  state.view.zoom = clamp(state.view.zoom * factor, 0.25, 16);
  const next = geometry();
  const baseLeft = next.left - state.view.panX;
  const baseTop = next.top - state.view.panY;
  state.view.panX = px - worldX * next.scale - baseLeft;
  state.view.panY = py - worldY * next.scale - baseTop;
  layout();
}

function zoomBy(factor) {
  state.view.zoom = clamp(state.view.zoom * factor, 0.25, 16);
  layout();
}

function zoomOneToOne() {
  if (!state.info) return;
  const bounds = stage.getBoundingClientRect();
  const focus = state.mode !== "scan" && state.offsets ? focusedRect() : null;
  const focusW = focus ? Math.max(8, focus.width) : state.info.preview_width;
  const focusH = focus ? Math.max(8, focus.height) : state.info.preview_height;
  const fitNow = Math.min(bounds.width / focusW, bounds.height / focusH);
  state.view.zoom = clamp(1 / fitNow, 0.25, 16);
  state.view.panX = 0;
  state.view.panY = 0;
  layout();
}

function hitTarget(event) {
  if (!state.info || !state.offsets) return null;
  const point = screenToPreview(event.clientX, event.clientY);
  if (!point) return null;
  const rect = frame.getBoundingClientRect();
  const thresh = 10 / (rect.width / state.info.preview_width);
  let line = closestLine(point, thresh);
  const perf = hitPerf(point, thresh);
  if (perf && perf.edge !== "move" && (!line || perf.dist <= line.dist)) {
    return { kind: "perf", edge: perf.edge, dist: perf.dist };
  }
  if (line && pictureLine(line.name) && reviewHoldsCrop()) line = null;
  if (line && state.cropLocked && pictureLine(line.name)) {
    const axis = line.name === "left" || line.name === "right" ? "x" : "y";
    return { kind: "crop", axis };
  }
  if (line) return { kind: "line", line: line.name, dist: line.dist };
  if (state.cropLocked && pointInsideCrop(point) && !(perf && perf.edge === "move")) {
    return { kind: "crop", axis: "both" };
  }
  if (perf && perf.edge === "move") return { kind: "perf", edge: "move", dist: perf.dist };
  return null;
}

function pointInsideCrop(point) {
  const crop = cropOnPreview();
  if (!crop) return false;
  return point.x >= crop.left && point.x <= crop.right && point.y >= crop.top && point.y <= crop.bottom;
}

function closestLine(point, thresh) {
  const crop = cropOnPreview();
  if (!crop) return null;
  const lines = [
    ["left", Math.abs(point.x - crop.left)],
    ["right", Math.abs(point.x - crop.right)],
    ["top", Math.abs(point.y - crop.top)],
    ["bottom", Math.abs(point.y - crop.bottom)],
  ];
  const sound = state.sound ? soundOnPreview() : null;
  if (sound) {
    if (soundIsVertical()) {
      lines.push(["sound_left", Math.abs(point.x - sound.left)]);
      lines.push(["sound_right", Math.abs(point.x - sound.right)]);
    } else {
      lines.push(["sound_left", Math.abs(point.y - sound.top)]);
      lines.push(["sound_right", Math.abs(point.y - sound.bottom)]);
    }
  }
  lines.sort((a, b) => a[1] - b[1]);
  return lines[0][1] <= thresh ? { name: lines[0][0], dist: lines[0][1] } : null;
}

function hitPerf(point, thresh) {
  const box = perfOnPreview();
  if (!box) return null;
  const withinX = point.x >= box.left - thresh && point.x <= box.right + thresh;
  const withinY = point.y >= box.top - thresh && point.y <= box.bottom + thresh;
  const edges = [];
  if (withinY) {
    edges.push(["left", Math.abs(point.x - box.left)]);
    edges.push(["right", Math.abs(point.x - box.right)]);
  }
  if (withinX) {
    edges.push(["top", Math.abs(point.y - box.top)]);
    edges.push(["bottom", Math.abs(point.y - box.bottom)]);
  }
  edges.sort((a, b) => a[1] - b[1]);
  if (edges.length && edges[0][1] <= thresh) return { edge: edges[0][0], dist: edges[0][1] };
  const inside = point.x >= box.left && point.x <= box.right && point.y >= box.top && point.y <= box.bottom;
  if (inside) return { edge: "move", dist: thresh };
  return null;
}

function perfOnPreview() {
  const info = state.info;
  const perf = info && info.perforation;
  if (!info || !perf || state.anchorMode === "corner") return null;
  const scaleX = info.preview_width / info.width;
  const scaleY = info.preview_height / info.height;
  return {
    left: perf.x * scaleX,
    right: (perf.x + perf.width) * scaleX,
    top: perf.y * scaleY,
    bottom: (perf.y + perf.height) * scaleY,
  };
}

function hitLine(event) {
  if (!state.info || !state.offsets) return null;
  const point = screenToPreview(event.clientX, event.clientY);
  if (!point) return null;
  const rect = frame.getBoundingClientRect();
  const thresh = 10 / (rect.width / state.info.preview_width);
  const crop = cropOnPreview();
  const lines = [
    ["left", Math.abs(point.x - crop.left)],
    ["right", Math.abs(point.x - crop.right)],
    ["top", Math.abs(point.y - crop.top)],
    ["bottom", Math.abs(point.y - crop.bottom)],
  ];
  const sound = state.sound ? soundOnPreview() : null;
  if (sound) {
    if (soundIsVertical()) {
      lines.push(["sound_left", Math.abs(point.x - sound.left)]);
      lines.push(["sound_right", Math.abs(point.x - sound.right)]);
    } else {
      lines.push(["sound_left", Math.abs(point.y - sound.top)]);
      lines.push(["sound_right", Math.abs(point.y - sound.bottom)]);
    }
  }
  lines.sort((a, b) => a[1] - b[1]);
  return lines[0][1] <= thresh ? lines[0][0] : null;
}

function screenToPreview(clientX, clientY) {
  const rect = frame.getBoundingClientRect();
  if (!rect.width || !rect.height) return null;
  return {
    x: ((clientX - rect.left) / rect.width) * state.info.preview_width,
    y: ((clientY - rect.top) / rect.height) * state.info.preview_height,
  };
}

function moveCrop(event) {
  if (reviewHoldsCrop()) return;
  const info = state.info;
  const point = screenToPreview(event.clientX, event.clientY);
  const origin = screenToPreview(state.drag.x, state.drag.y);
  if (!info || !point || !origin || !state.drag.offsets) return;
  let dx = Math.round(point.x * info.width / info.preview_width) - Math.round(origin.x * info.width / info.preview_width);
  let dy = Math.round(point.y * info.height / info.preview_height) - Math.round(origin.y * info.height / info.preview_height);
  if (state.drag.axis === "x") dy = 0;
  if (state.drag.axis === "y") dx = 0;
  const base = state.drag.offsets;
  state.offsets = {
    ...base,
    left: base.left + dx,
    right: base.right + dx,
    top: base.top + dy,
    bottom: base.bottom + dy,
  };
  state.fallback = false;
  syncFields();
  draw();
}

function moveLine(line, event) {
  if (pictureLine(line) && reviewHoldsCrop()) return;
  const point = screenToPreview(event.clientX, event.clientY);
  if (!point || !state.offsets) return;
  const info = state.info;
  const fullX = clamp(Math.round(point.x * info.width / info.preview_width), 0, info.width);
  const fullY = clamp(Math.round(point.y * info.height / info.preview_height), 0, info.height);
  const anchor = anchorOf();
  const next = { ...state.offsets };
  if (line === "left") next.left = Math.min(fullX, anchor.x + next.right - 8) - anchor.x;
  if (line === "right") next.right = Math.max(fullX, anchor.x + next.left + 8) - anchor.x;
  if (line === "top") next.top = Math.min(fullY, anchor.y + next.bottom - 8) - anchor.y;
  if (line === "bottom") next.bottom = Math.max(fullY, anchor.y + next.top + 8) - anchor.y;
  if (line === "sound_left" || line === "sound_right") {
    const vertical = soundIsVertical();
    const pos = vertical ? fullX : fullY;
    const soundAnchor = vertical ? anchor.x : anchor.y;
    if (line === "sound_left") next.sound_left = Math.min(pos, soundAnchor + next.sound_right - 4) - soundAnchor;
    if (line === "sound_right") next.sound_right = Math.max(pos, soundAnchor + next.sound_left + 4) - soundAnchor;
  }
  state.offsets = next;
  state.fallback = false;
  syncFields();
  draw();
}

function clampPad(pad) {
  const source = pad || {};
  const number = (value) => {
    const parsed = Number(value);
    if (!Number.isFinite(parsed)) return 0;
    return clamp(Math.round(parsed), -100000, 100000);
  };
  return {
    left: number(source.left),
    top: number(source.top),
    right: number(source.right),
    bottom: number(source.bottom),
  };
}

function padActive() {
  const pad = state.perfPad;
  return Boolean(pad && (pad.left || pad.top || pad.right || pad.bottom));
}

function adjustedPerforation(raw, pad, width, height) {
  if (!raw) return null;
  const shift = clampPad(pad);
  let x1 = raw.x - shift.left;
  let y1 = raw.y - shift.top;
  let x2 = raw.x + raw.width + shift.right;
  let y2 = raw.y + raw.height + shift.bottom;
  const limitX = Math.max(0, width - 2);
  const limitY = Math.max(0, height - 2);
  x1 = clamp(x1, 0, limitX);
  y1 = clamp(y1, 0, limitY);
  x2 = clamp(x2, x1 + 1, Math.max(1, width));
  y2 = clamp(y2, y1 + 1, Math.max(1, height));
  if (x2 - x1 < 4) x2 = Math.min(Math.max(1, width), x1 + 4);
  if (y2 - y1 < 4) y2 = Math.min(Math.max(1, height), y1 + 4);
  const side = raw.side;
  let anchorX = x1;
  let anchorY = y1;
  let anchor = "inner-left";
  if (side === "left") {
    anchorX = x2;
    anchorY = y1;
    anchor = "inner-top";
  } else if (side === "right") {
    anchorX = x1;
    anchorY = y1;
    anchor = "inner-top";
  } else if (side === "top") {
    anchorX = x1;
    anchorY = y2;
    anchor = "inner-left";
  }
  return {
    x: Math.round(x1),
    y: Math.round(y1),
    width: Math.round(x2 - x1),
    height: Math.round(y2 - y1),
    side,
    confidence: raw.confidence,
    anchor_x: Math.round(anchorX),
    anchor_y: Math.round(anchorY),
    anchor,
  };
}

function setPerfPad(pad) {
  const next = clampPad(pad);
  const raw = state.info && state.info.rawPerforation;
  if (raw) {
    if (raw.width + next.left + next.right < 8) {
      const overflow = 8 - (raw.width + next.left + next.right);
      if (Math.abs(next.right) >= Math.abs(next.left)) next.right += overflow;
      else next.left += overflow;
    }
    if (raw.height + next.top + next.bottom < 8) {
      const overflow = 8 - (raw.height + next.top + next.bottom);
      if (Math.abs(next.bottom) >= Math.abs(next.top)) next.bottom += overflow;
      else next.top += overflow;
    }
  }
  state.perfPad = next;
  if (state.info && state.info.manual) state.useManualWindow = padActive();
  else if (!padActive()) state.useManualWindow = false;
  if (state.info && state.info.rawPerforation) {
    state.info.perforation = adjustedPerforation(
      state.info.rawPerforation,
      state.perfPad,
      state.info.width,
      state.info.height
    );
  }
  syncPerfFields();
  if (state.info) {
    paintChrome();
    draw();
  }
}

function nudgePerf(side, step) {
  if (!state.info || !state.info.rawPerforation) return;
  state.selected = `perf-${side}`;
  setPerfPad({ ...state.perfPad, [side]: state.perfPad[side] + step });
  stage.focus();
}

function commitPerfPad() {
  const left = readPad(el("perfLeft").value);
  const right = readPad(el("perfRight").value);
  const top = readPad(el("perfTop").value);
  const bottom = readPad(el("perfBottom").value);
  if (left == null || right == null || top == null || bottom == null) {
    setStatus("Vul de venstercorrectie in als hele pixels.", true);
    syncPerfFields();
    return;
  }
  setPerfPad({ left, right, top, bottom });
  setStatus("");
}

function readPad(value) {
  const text = String(value).trim();
  if (!/^-?\d+$/.test(text)) return null;
  return clamp(Number(text), -100000, 100000);
}

function syncPerfFields() {
  const pad = state.perfPad;
  const raw = state.info && state.info.rawPerforation;
  for (const [id, key] of [
    ["perfLeft", "left"],
    ["perfRight", "right"],
    ["perfTop", "top"],
    ["perfBottom", "bottom"],
  ]) {
    const input = el(id);
    input.disabled = !raw;
    if (document.activeElement === input) continue;
    input.value = String(pad[key]);
  }
  const perf = state.info && state.info.perforation;
  el("perfWindowSize").textContent = perf
    ? `Venster ${perf.width} × ${perf.height} px.`
    : "Nog geen venster";
  el("resetPerf").disabled = !raw;
}

function movePerf(event) {
  const info = state.info;
  const raw = info && info.rawPerforation;
  const point = screenToPreview(event.clientX, event.clientY);
  if (!raw || !point || !state.drag) return;
  const fullX = Math.round(point.x * info.width / info.preview_width);
  const fullY = Math.round(point.y * info.height / info.preview_height);
  const pad = { ...state.drag.pad };
  if (state.drag.edge === "move") {
    const origin = screenToPreview(state.drag.x, state.drag.y);
    if (!origin) return;
    let dx = fullX - Math.round(origin.x * info.width / info.preview_width);
    let dy = fullY - Math.round(origin.y * info.height / info.preview_height);
    const base = state.drag.pad;
    const x1 = raw.x - base.left;
    const y1 = raw.y - base.top;
    const x2 = raw.x + raw.width + base.right;
    const y2 = raw.y + raw.height + base.bottom;
    dx = clamp(dx, -x1, info.width - x2);
    dy = clamp(dy, -y1, info.height - y2);
    pad.left = base.left - dx;
    pad.right = base.right + dx;
    pad.top = base.top - dy;
    pad.bottom = base.bottom + dy;
  } else if (state.drag.edge === "left") pad.left = raw.x - fullX;
  else if (state.drag.edge === "right") pad.right = fullX - (raw.x + raw.width);
  else if (state.drag.edge === "top") pad.top = raw.y - fullY;
  else if (state.drag.edge === "bottom") pad.bottom = fullY - (raw.y + raw.height);
  setPerfPad(pad);
}

function onKeyDown(event) {
  if (state.selected && String(state.selected).startsWith("perf-")) {
    const side = state.selected.slice(5);
    const step = event.shiftKey ? 10 : 1;
    if ((side === "left" || side === "right") && (event.key === "ArrowLeft" || event.key === "ArrowRight")) {
      const outward = side === "left" ? event.key === "ArrowLeft" : event.key === "ArrowRight";
      nudgePerf(side, outward ? step : -step);
      event.preventDefault();
    }
    if ((side === "top" || side === "bottom") && (event.key === "ArrowUp" || event.key === "ArrowDown")) {
      const outward = side === "top" ? event.key === "ArrowUp" : event.key === "ArrowDown";
      nudgePerf(side, outward ? step : -step);
      event.preventDefault();
    }
    return;
  }
  if (!state.offsets || !state.selected) return;
  const stepPx = event.shiftKey ? 10 : 1;
  const line = state.selected;
  if (pictureLine(line) && reviewHoldsCrop()) return;
  if (state.cropLocked && pictureLine(line)) {
    if (event.key === "ArrowLeft") shiftCrop(-stepPx, 0);
    else if (event.key === "ArrowRight") shiftCrop(stepPx, 0);
    else if (event.key === "ArrowUp") shiftCrop(0, -stepPx);
    else if (event.key === "ArrowDown") shiftCrop(0, stepPx);
    else return;
    event.preventDefault();
    return;
  }
  const horizontalKeys = event.key === "ArrowLeft" || event.key === "ArrowRight";
  const verticalKeys = event.key === "ArrowUp" || event.key === "ArrowDown";
  if (lineIsVertical(line) && horizontalKeys) {
    nudge(line, event.key === "ArrowLeft" ? -stepPx : stepPx);
    event.preventDefault();
  }
  if (!lineIsVertical(line) && verticalKeys) {
    nudge(line, event.key === "ArrowUp" ? -stepPx : stepPx);
    event.preventDefault();
  }
}

function lineIsVertical(line) {
  if (line === "left" || line === "right") return true;
  if (line === "top" || line === "bottom") return false;
  return soundIsVertical();
}

async function startProcess() {
  if (!state.offsets || !state.inputDir) return;
  const outputDir = el("outputPath").value.trim();
  if (!outputDir) {
    setStatus("Kies een doelmap.", true);
    return;
  }
  if (outputDir === state.inputDir) {
    setStatus("De doelmap moet een andere map zijn dan de bronmap.", true);
    return;
  }
  const side = state.lockedSide || (state.info && state.info.perforation && state.info.perforation.side);
  if (!side) {
    setStatus("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten.", true);
    return;
  }
  el("failures").replaceChildren();
  beginJob("process");
  setStatus("Bezig met uitsnijden…");
  try {
    const offsets = { ...state.offsets };
    if (!state.sound || state.soundAttached) {
      delete offsets.sound_left;
      delete offsets.sound_right;
    }
    const left = remainingFrames();
    const resume = state.completed.size > 0 && left > 0 && left < state.frames.length;
    await post("/api/process", {
      output_dir: outputDir,
      side,
      band: state.band,
      sensitivity: state.sensitivity,
    edge: state.edge,
      offsets,
      reference_size: state.referenceSize,
      resume,
      project: state.projectName || el("projectName").value.trim(),
      sound: state.sound,
      sound_attached: state.soundAttached,
      perf_pad: { ...state.perfPad },
      skipped: [...state.skipped],
      shift_pixels: shiftPixelsValue(),
      manual_window: state.useManualWindow,
      crop_locked: state.cropLocked,
      pair: pairPayload(),
      faults: [...state.faults],
      kept_faults: [...state.keptFaults],
      imprints: state.imprints.map(normalizeImprint),
    });
    pollJob();
  } catch (error) {
    setStatus(error.message, true);
    endJob();
  }
}

async function startRetry() {
  if (!state.offsets || !state.inputDir || !state.skipped.size) return;
  const outputDir = el("outputPath").value.trim();
  if (!outputDir) {
    setStatus("Kies een doelmap.", true);
    return;
  }
  if (outputDir === state.inputDir) {
    setStatus("De doelmap moet een andere map zijn dan de bronmap.", true);
    return;
  }
  const side = state.lockedSide || (state.info && state.info.perforation && state.info.perforation.side);
  if (!side) {
    setStatus("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten.", true);
    return;
  }
  el("failures").replaceChildren();
  beginJob("process");
  setStatus("Overgeslagen frames toevoegen…");
  try {
    const offsets = { ...state.offsets };
    if (!state.sound || state.soundAttached) {
      delete offsets.sound_left;
      delete offsets.sound_right;
    }
    await post("/api/process", {
      output_dir: outputDir,
      side,
      band: state.band,
      sensitivity: state.sensitivity,
    edge: state.edge,
      offsets,
      reference_size: state.referenceSize,
      retry_skipped: true,
      skipped: [...state.skipped],
      project: state.projectName || el("projectName").value.trim(),
      sound: state.sound,
      sound_attached: state.soundAttached,
      perf_pad: { ...state.perfPad },
      shift_pixels: shiftPixelsValue(),
      manual_window: state.useManualWindow,
      crop_locked: state.cropLocked,
      pair: pairPayload(),
      faults: [...state.faults],
      kept_faults: [...state.keptFaults],
      imprints: state.imprints.map(normalizeImprint),
    });
    pollJob();
  } catch (error) {
    setStatus(error.message, true);
    endJob();
  }
}

function jobSettings() {
  const side = state.lockedSide || (state.info && state.info.perforation && state.info.perforation.side);
  const offsets = { ...state.offsets };
  if (!state.sound || state.soundAttached) {
    delete offsets.sound_left;
    delete offsets.sound_right;
  }
  return { side, offsets };
}

let scanTimer = 0;

function disarmScan() {
  window.clearTimeout(scanTimer);
  scanTimer = 0;
  const button = el("scanErrors");
  if (button && !button.classList.contains("confirmed")) button.textContent = "Toon foute frames";
}

function requestScan() {
  if (state.jobRunning || !state.offsets || !state.inputDir) return;
  disarmRescan();
  disarmFolder();
  if (!scanTimer) {
    el("scanErrors").textContent = "Ja, scan";
    setStatus("De scan kan even duren. Klik nogmaals om de foute frames te zoeken.");
    scanTimer = window.setTimeout(disarmScan, 5000);
    return;
  }
  disarmScan();
  startScan();
}

async function startScan(fullRescan) {
  if (!state.offsets || !state.inputDir) return;
  const { side, offsets } = jobSettings();
  if (!side) {
    setStatus("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten.", true);
    return;
  }
  state.fullRescan = Boolean(fullRescan);
  rememberFaults();
  if (state.lastScan) state.previousScan = state.lastScan;
  state.lastScan = null;
  renderScans();
  el("scanSummary").textContent = state.fullRescan ? "Hele map opnieuw meten…" : "Map scannen…";
  beginJob("scan");
  try {
    await post("/api/scan", {
      side,
      band: state.band,
      sensitivity: state.sensitivity,
    edge: state.edge,
      offsets,
      reference_size: state.referenceSize,
      perf_pad: { ...state.perfPad },
      pair: pairPayload(),
    });
    pollJob();
  } catch (error) {
    state.fullRescan = false;
    setStatus(error.message, true);
    endJob();
  }
}

let rescanTimer = 0;
let folderTimer = 0;

function keptNames() {
  const present = new Set(state.frames);
  return state.keptFaults.filter((name) => present.has(name));
}

function sameFaultList(names) {
  if (names.length !== state.faults.size) return false;
  return names.every((name) => state.faults.has(name));
}

function rememberFaults() {
  if (!state.faults.size) return;
  const messages = {};
  for (const item of (state.lastScan && state.lastScan.failures) || []) {
    if (item && item.name) messages[item.name] = item.message;
  }
  state.keptMessages = messages;
  state.keptFaults = state.frames.filter((name) => state.faults.has(name));
}

function paintRescan() {
  const button = el("rescanFaults");
  const folder = el("rescanFolder");
  const restore = el("restoreFaults");
  const hint = el("rescanHint");
  if (!button || !folder || !restore || !hint) return;
  const count = state.faults.size;
  const ready = Boolean(state.offsets && state.inputDir);
  const previous = keptNames();
  button.hidden = count === 0;
  folder.hidden = !(ready && (count || previous.length || state.lastScan || state.previousScan));
  restore.hidden = !previous.length || sameFaultList(previous);
  hint.hidden = button.hidden && folder.hidden && restore.hidden;
  if (!state.jobRunning) {
    button.disabled = count === 0 || !ready;
    folder.disabled = !ready;
    restore.disabled = !previous.length;
  }
  if (count && !rescanTimer) {
    button.textContent = count === 1 ? "Her-scan het foute frame" : `Her-scan ${count} foute frames`;
  }
  if (!folderTimer) folder.textContent = "Her-scan de hele map";
  if (!previous.length) return;
  restore.textContent = previous.length === 1
    ? "Zet het vorige foute frame terug"
    : `Zet ${previous.length} vorige foute frames terug`;
}

function disarmRescan() {
  window.clearTimeout(rescanTimer);
  rescanTimer = 0;
  if (!state.jobRunning) paintRescan();
}

function requestRescan() {
  if (state.jobRunning || !state.faults.size || !state.offsets || !state.inputDir) return;
  disarmScan();
  disarmFolder();
  if (!rescanTimer) {
    el("rescanFaults").textContent = "Ja, her-scan";
    setStatus("Alleen de foute frames worden opnieuw gemeten. De lijst van vóór de scan blijft bewaard. Klik nogmaals om te starten.");
    rescanTimer = window.setTimeout(disarmRescan, 5000);
    return;
  }
  disarmRescan();
  startRescan();
}

async function startRescan() {
  if (!state.offsets || !state.inputDir || !state.faults.size) return;
  const { side, offsets } = jobSettings();
  if (!side) {
    setStatus("Er is nog geen perforatie gevonden om de lijnen aan vast te zetten.", true);
    return;
  }
  state.fullRescan = false;
  rememberFaults();
  if (state.lastScan) state.previousScan = state.lastScan;
  state.lastScan = null;
  renderScans();
  el("scanSummary").textContent = "Foute frames opnieuw meten…";
  beginJob("scan");
  try {
    await post("/api/scan", {
      side,
      band: state.band,
      sensitivity: state.sensitivity,
    edge: state.edge,
      offsets,
      reference_size: state.referenceSize,
      perf_pad: { ...state.perfPad },
      pair: pairPayload(),
      only: [...state.faults],
    });
    pollJob();
  } catch (error) {
    setStatus(error.message, true);
    endJob();
  }
}

function disarmFolder() {
  window.clearTimeout(folderTimer);
  folderTimer = 0;
  if (!state.jobRunning) paintRescan();
}

function requestRescanFolder() {
  if (state.jobRunning || !state.offsets || !state.inputDir) return;
  disarmScan();
  disarmRescan();
  if (!folderTimer) {
    el("rescanFolder").textContent = "Ja, hele map";
    setStatus("De hele map wordt opnieuw gemeten. De foute frames van vóór de scan blijven bewaard. Klik nogmaals om te starten.");
    folderTimer = window.setTimeout(disarmFolder, 5000);
    return;
  }
  disarmFolder();
  startScan(true);
}

function restoreKeptFaults() {
  const names = keptNames();
  if (!names.length || state.jobRunning) return;
  state.faults = new Set(names);
  if (state.lastScan) state.previousScan = state.lastScan;
  state.lastScan = {
    sensitivity: state.sensitivity,
    edge: state.edge,
    band: state.band,
    total: state.frames.length,
    failed: names.length,
    failures: names.map((name) => ({ name, message: state.keptMessages[name] || "Vorige detectie." })),
  };
  renderScans();
  setSkippedOnly(true);
  paintRescan();
  const summary = names.length === 1
    ? "Het vorige foute frame staat weer in de lijst."
    : `${names.length} vorige foute frames staan weer in de lijst.`;
  setStatus(summary);
}

function bindPanels() {
  const saved = readPanels();
  for (const section of document.querySelectorAll("aside > section[data-panel]")) {
    setPanel(section, saved[section.dataset.panel] !== false, false);
    section.querySelector(".panel-toggle").addEventListener("click", () => {
      setPanel(section, section.classList.contains("collapsed"), true);
    });
  }
}

function readPanels() {
  try {
    const raw = JSON.parse(localStorage.getItem("framesnede-panels") || "{}");
    return raw && typeof raw === "object" ? raw : {};
  } catch (error) {
    return {};
  }
}

function setPanel(section, open, store) {
  section.classList.toggle("collapsed", !open);
  const button = section.querySelector(".panel-toggle");
  if (button) button.setAttribute("aria-expanded", open ? "true" : "false");
  if (!store) return;
  const saved = readPanels();
  saved[section.dataset.panel] = open;
  localStorage.setItem("framesnede-panels", JSON.stringify(saved));
}

function openPanel(name) {
  const section = document.querySelector(`aside > section[data-panel="${name}"]`);
  if (section && section.classList.contains("collapsed")) setPanel(section, true, true);
}

function beginJob(kind) {
  disarmScan();
  disarmRescan();
  disarmFolder();
  openPanel("project");
  state.jobRunning = true;
  state.jobStartedAt = performance.now();
  state.aborting = false;
  state.outputBase = state.outputExists ? state.outputCount || 0 : 0;
  state.pausing = false;
  el("process").disabled = true;
  el("retrySkipped").disabled = true;
  el("scanErrors").disabled = true;
  el("rescanFaults").disabled = true;
  el("rescanFolder").disabled = true;
  el("restoreFaults").disabled = true;
  el("findDuplicates").disabled = true;
  el("extractDuplicates").disabled = true;
  el("shiftPixels").disabled = true;
  const scan = kind === "scan";
  const duplicates = kind === "duplicates";
  const quiet = scan || duplicates;
  el("pause").hidden = quiet;
  el("pause").disabled = true;
  el("pause").textContent = "Pauzeren";
  el("scanCancel").hidden = !scan;
  el("dupCancel").hidden = !duplicates;
  el("scanProgressWrap").hidden = !scan;
  el("dupProgressWrap").hidden = !duplicates;
  el("scanProgressBar").style.width = "0";
  el("dupProgressBar").style.width = "0";
  el("scanProgressText").textContent = "";
  el("dupProgressText").textContent = "";
  el("scanEta").hidden = !scan;
  el("dupEta").hidden = !duplicates;
  el("progressEta").hidden = quiet;
  el("scanEtaValue").textContent = "resterende tijd berekenen…";
  el("dupEtaValue").textContent = "resterende tijd berekenen…";
  el("progressEtaValue").textContent = "resterende tijd berekenen…";
  el("cancel").hidden = quiet;
  el("cancel").disabled = false;
  el("scanCancel").disabled = false;
  el("dupCancel").disabled = false;
  el("cancel").textContent = "Afbreken";
  el("scanCancel").textContent = "Afbreken";
  el("dupCancel").textContent = "Afbreken";
  el("progressWrap").hidden = quiet;
  if (!quiet) el("progressBar").style.width = "0";
}

function endJob() {
  state.jobRunning = false;
  state.aborting = false;
  state.pausing = false;
  el("pause").hidden = true;
  el("pause").disabled = false;
  el("pause").textContent = "Pauzeren";
  el("cancel").hidden = true;
  el("scanCancel").hidden = true;
  el("dupCancel").hidden = true;
  el("cancel").disabled = false;
  el("scanCancel").disabled = false;
  el("dupCancel").disabled = false;
  el("cancel").textContent = "Afbreken";
  el("scanCancel").textContent = "Afbreken";
  el("dupCancel").textContent = "Afbreken";
  el("scanProgressWrap").hidden = true;
  el("dupProgressWrap").hidden = true;
  el("scanProgressText").textContent = "";
  el("dupProgressText").textContent = "";
  el("scanEta").hidden = true;
  el("dupEta").hidden = true;
  el("progressEta").hidden = true;
  paintChrome();
}

async function pauseJob() {
  if (!state.jobRunning || state.pausing) return;
  state.pausing = true;
  el("pause").disabled = true;
  el("cancel").disabled = true;
  el("pause").textContent = "Pauzeren…";
  try {
    await post("/api/pause", projectPayload());
  } catch (error) {
    state.pausing = false;
    el("pause").disabled = false;
    el("cancel").disabled = false;
    el("pause").textContent = "Pauzeren";
    setStatus(error.message, true);
  }
}

async function abortJob() {
  state.aborting = true;
  state.pausing = false;
  el("cancel").disabled = true;
  el("scanCancel").disabled = true;
  el("dupCancel").disabled = true;
  el("cancel").textContent = "Afbreken…";
  el("scanCancel").textContent = "Afbreken…";
  el("dupCancel").textContent = "Afbreken…";
  try {
    await post("/api/cancel", {});
  } catch (error) {
    setStatus(error.message, true);
  }
}

function frameWord(count) {
  return count === 1 ? "1 frame" : `${count} frames`;
}

function folderTitle(path) {
  const parts = String(path || "").split(/[\\/]/).filter(Boolean);
  return parts.length ? parts[parts.length - 1] : "Project";
}

function remainingFrames() {
  if (!state.frames.length) return 0;
  if (!state.completed.size) return state.frames.length;
  let left = 0;
  for (const name of state.frames) if (!state.completed.has(name)) left += 1;
  return left;
}

function paintProcessButton() {
  const left = remainingFrames();
  const resume = state.completed.size > 0 && left > 0 && left < state.frames.length;
  el("process").textContent = resume ? "Ga verder met de resterende bestanden" : "Verwerk de map";
}

function paintRetry() {
  const names = [];
  for (const name of state.skipped) {
    if (!state.completed.has(name) && !names.includes(name)) names.push(name);
  }
  const button = el("retrySkipped");
  const hint = el("retryHint");
  button.hidden = names.length === 0;
  hint.hidden = names.length === 0;
  if (!state.jobRunning) button.disabled = !(state.offsets && state.inputDir);
  if (!names.length) return;
  button.textContent = names.length === 1
    ? "Voeg het overgeslagen frame toe"
    : `Voeg ${names.length} overgeslagen frames toe`;
  hint.textContent = "Pas de gevoeligheid, de zoekzone of het perforatievenster aan. Deze knop probeert daarna alleen de overgeslagen frames. Frames die al klaar zijn blijven staan.";
}

function paintProjectHint() {
  const name = el("projectName").value.trim() || state.projectName;
  const left = remainingFrames();
  if (state.inputDir && state.completed.size && left === 0) {
    el("projectHint").textContent = `Project ${name}. Alle ${state.completed.size} bestanden zijn klaar. Verwerk de map schrijft ze opnieuw.`;
    return;
  }
  if (state.inputDir && state.completed.size) {
    el("projectHint").textContent = `Project ${name}. ${state.completed.size} bestanden zijn klaar, nog ${left}.`;
    return;
  }
  el("projectHint").textContent = "Bewaar de bronmap, de doelmap en de lijnen onder een naam. Zonder naam gebruikt FrameSnede de naam van de bronmap. Bewaren vervangt een project met dezelfde naam.";
}

function formatDuration(ms) {
  const seconds = Math.max(0, Math.round(ms / 1000));
  if (seconds < 60) return `${seconds} s`;
  const minutes = Math.floor(seconds / 60);
  const rest = seconds % 60;
  if (minutes < 60) return rest ? `${minutes} min ${rest} s` : `${minutes} min`;
  const hours = Math.floor(minutes / 60);
  const minuteRest = minutes % 60;
  return minuteRest ? `${hours} u ${minuteRest} min` : `${hours} u`;
}

function etaText(current, total, startedAt) {
  const done = Math.max(0, current - 1);
  if (!total || done < 1 || !startedAt) return "resterende tijd berekenen…";
  const remaining = ((performance.now() - startedAt) / done) * (total - done);
  if (remaining < 1000) return "nog minder dan een seconde";
  return `nog ${formatDuration(remaining)}`;
}

function paintJobProgress(job) {
  const total = job.total || 0;
  const current = job.current || 0;
  const percent = total ? Math.min(100, Math.round((current / total) * 100)) : 0;
  const scan = job.kind === "scan";
  const duplicates = job.kind === "duplicates";
  const bar = duplicates ? el("dupProgressBar") : scan ? el("scanProgressBar") : el("progressBar");
  const text = duplicates ? el("dupProgressText") : scan ? el("scanProgressText") : el("progressText");
  bar.style.width = `${percent}%`;
  bar.parentElement.setAttribute("aria-valuenow", String(percent));
  const pausing = state.pausing || job.pausing;
  const eta = pausing
    ? "pauzeren na dit frame"
    : state.aborting || job.stopping
      ? "afbreken na dit frame"
      : etaText(current, total, state.jobStartedAt);
  if (!scan && !duplicates && state.jobRunning) el("pause").disabled = state.pausing;
  const name = job.name ? ` · ${job.name}` : "";
  text.textContent = total ? `${current} / ${total} · ${percent}%${name}` : "";
  const etaBox = duplicates ? el("dupEta") : scan ? el("scanEta") : el("progressEta");
  const etaValue = duplicates ? el("dupEtaValue") : scan ? el("scanEtaValue") : el("progressEtaValue");
  etaBox.hidden = false;
  etaValue.textContent = eta;
  if (job.kind === "process") {
    const written = job.succeeded || 0;
    state.outputCount = state.outputBase + written;
    if (written > 0) state.outputExists = true;
    paintCounts();
  }
}

function scheduleOutputCount() {
  clearTimeout(scheduleOutputCount.timer);
  scheduleOutputCount.timer = setTimeout(refreshOutputCount, 300);
}

async function refreshOutputCount() {
  const path = el("outputPath").value.trim();
  const token = ++state.outputCountToken;
  if (!path) {
    state.outputCount = null;
    state.outputExists = false;
    paintCounts();
    return;
  }
  try {
    const result = await getJson(`/api/count?path=${encodeURIComponent(path)}`);
    if (token !== state.outputCountToken || state.jobRunning) return;
    state.outputCount = result.images;
    state.outputExists = result.exists;
  } catch (error) {
    if (token !== state.outputCountToken || state.jobRunning) return;
    state.outputCount = null;
    state.outputExists = false;
  }
  paintCounts();
}

function paintCounts() {
  const opened = Boolean(state.inputDir);
  el("inputCount").textContent = opened
    ? `${frameWord(state.frames.length)} in deze map`
    : "Geen map geopend.";
  const input = opened ? `Bronmap: ${frameWord(state.frames.length)}` : "Bronmap: geen map geopend";
  const path = el("outputPath").value.trim();
  let output = "Doelmap: niet gekozen";
  if (path && state.outputExists) output = `Doelmap: ${frameWord(state.outputCount || 0)}`;
  else if (path) output = "Doelmap: nog geen map";
  el("inputFolderCount").textContent = input;
  el("outputFolderCount").textContent = output;
}

function scanLines(scan) {
  if (!scan || !scan.failures.length) return "Geen foute frames.";
  return scan.failures.map((failure) => `${failure.name}: ${failure.message}`).join("\n");
}

function renderScans() {
  const current = state.lastScan;
  const previous = state.previousScan;
  el("scanList").hidden = !current;
  el("scanList").value = current ? scanLines(current) : "";
  el("scanPrevious").hidden = !previous;
  el("scanPreviousLabel").hidden = !previous;
  if (previous) {
    const zone = Math.round(previous.band * 100);
    el("scanPreviousLabel").textContent =
      `Vorige scan · gevoeligheid ${previous.sensitivity}, zoekzone ${zone}% · ${previous.failed} van ${previous.total} fout`;
    el("scanPrevious").value = scanLines(previous);
  }
  if (!current || !previous) {
    el("scanCompare").textContent = "";
    return;
  }
  const before = new Set(previous.failures.map((failure) => failure.name));
  const after = new Set(current.failures.map((failure) => failure.name));
  let recovered = 0;
  let added = 0;
  for (const name of before) if (!after.has(name)) recovered += 1;
  for (const name of after) if (!before.has(name)) added += 1;
  el("scanCompare").textContent =
    `${recovered} frames die toen fout waren, zijn nu goed. ${added} frames zijn nu extra fout.`;
}

const IMPRINT_PLACES = [
  ["top-left", "Linksboven"],
  ["top-center", "Boven midden"],
  ["top-right", "Rechtsboven"],
  ["middle-left", "Links midden"],
  ["middle-center", "Midden"],
  ["middle-right", "Rechts midden"],
  ["bottom-left", "Linksonder"],
  ["bottom-center", "Onder midden"],
  ["bottom-right", "Rechtsonder"],
];

const IMPRINT_AXIS = {
  "top-left": ["left", "top"],
  "top-center": ["center", "top"],
  "top-right": ["right", "top"],
  "middle-left": ["left", "middle"],
  "middle-center": ["center", "middle"],
  "middle-right": ["right", "middle"],
  "bottom-left": ["left", "bottom"],
  "bottom-center": ["center", "bottom"],
  "bottom-right": ["right", "bottom"],
};

function blankImprint() {
  return normalizeImprint({ end: Math.max(1, state.frames.length || 1) });
}

function whole(value, min, max, fallback) {
  const text = String(value ?? "").trim();
  const number = /^-?\d+$/.test(text) ? Number(text) : (Number.isInteger(value) ? value : NaN);
  if (!Number.isInteger(number)) return fallback;
  return clamp(number, min, max);
}

function normalizeImprint(raw) {
  const item = raw || {};
  const known = IMPRINT_PLACES.some(([value]) => value === item.place);
  return {
    text: String(item.text || "").replace(/[\r\n]/g, " ").slice(0, 80),
    place: known ? item.place : "bottom-center",
    shift: whole(item.shift, -4000, 4000, 0),
    start: whole(item.start, 1, 1000000, 1),
    end: whole(item.end, 1, 1000000, Math.max(1, state.frames.length || 1)),
    transparency: whole(item.transparency, 0, 100, 0),
    color: /^#[0-9a-fA-F]{6}$/.test(item.color || "") ? String(item.color).toLowerCase() : "#ffffff",
    size: whole(item.size, 8, 400, 36),
  };
}

function renderImprints() {
  const list = el("imprintList");
  if (!list) return;
  list.replaceChildren();
  state.imprints.forEach((item, index) => {
    const card = document.createElement("article");
    card.className = "imprint";
    const options = IMPRINT_PLACES.map(([value, label]) => `<option value="${value}">${label}</option>`).join("");
    const number = index + 1;
    card.innerHTML =
      `<label>Tekst<input class="imprint-text" type="text" maxlength="80" spellcheck="false" autocomplete="off" aria-label="Inprinttekst ${number}"></label>` +
      `<label>Plaats<select class="imprint-place" aria-label="Plaats van inprint ${number}">${options}</select></label>` +
      `<div class="imprint-grid">` +
        `<label>Kleur<input class="imprint-color" type="color" aria-label="Kleur van inprint ${number}"></label>` +
        `<label>Transparantie<input class="imprint-transparency" type="number" min="0" max="100" step="1" aria-label="Transparantie van inprint ${number}"></label>` +
        `<label>Grootte<input class="imprint-size" type="number" min="8" max="400" step="1" aria-label="Grootte van inprint ${number}"></label>` +
        `<label>Omlaag<input class="imprint-shift" type="number" min="-4000" max="4000" step="1" aria-label="Verschuiving omlaag van inprint ${number}"></label>` +
        `<label>Van frame<input class="imprint-start" type="number" min="1" step="1" aria-label="Eerste frame van inprint ${number}"></label>` +
        `<label>Tot frame<input class="imprint-end" type="number" min="1" step="1" aria-label="Laatste frame van inprint ${number}"></label>` +
      `</div>` +
      `<div class="imprint-nudge">` +
        `<button type="button" data-dir="-1" aria-label="Inprint ${number} een pixel omhoog">Omhoog</button>` +
        `<button type="button" data-dir="1" aria-label="Inprint ${number} een pixel omlaag">Omlaag</button>` +
        `<button type="button" class="imprint-remove">Weg</button>` +
      `</div>`;
    card.querySelector(".imprint-text").value = item.text;
    card.querySelector(".imprint-place").value = item.place;
    card.querySelector(".imprint-color").value = item.color;
    card.querySelector(".imprint-transparency").value = String(item.transparency);
    card.querySelector(".imprint-size").value = String(item.size);
    card.querySelector(".imprint-shift").value = String(item.shift);
    card.querySelector(".imprint-start").value = String(item.start);
    card.querySelector(".imprint-end").value = String(item.end);
    bindImprint(card, item);
    list.appendChild(card);
  });
  const add = el("addImprint");
  if (add) add.disabled = state.imprints.length >= 9 || state.jobRunning;
}

function bindImprint(card, item) {
  const text = card.querySelector(".imprint-text");
  text.addEventListener("input", () => {
    item.text = text.value.replace(/[\r\n]/g, " ").slice(0, 80);
    draw();
  });
  card.querySelector(".imprint-place").addEventListener("change", (event) => {
    item.place = event.target.value;
    draw();
  });
  card.querySelector(".imprint-color").addEventListener("input", (event) => {
    item.color = event.target.value;
    draw();
  });
  bindWhole(card.querySelector(".imprint-transparency"), item, "transparency", 0, 100, 0);
  bindWhole(card.querySelector(".imprint-size"), item, "size", 8, 400, 36);
  bindWhole(card.querySelector(".imprint-shift"), item, "shift", -4000, 4000, 0);
  bindWhole(card.querySelector(".imprint-start"), item, "start", 1, 1000000, 1);
  bindWhole(card.querySelector(".imprint-end"), item, "end", 1, 1000000, 1);
  for (const button of card.querySelectorAll(".imprint-nudge button[data-dir]")) {
    button.addEventListener("click", (event) => {
      const step = event.shiftKey ? 10 : 1;
      item.shift = clamp(item.shift + Number(button.dataset.dir) * step, -4000, 4000);
      card.querySelector(".imprint-shift").value = String(item.shift);
      draw();
    });
  }
  card.querySelector(".imprint-remove").addEventListener("click", () => {
    const index = state.imprints.indexOf(item);
    if (index >= 0) state.imprints.splice(index, 1);
    if (!state.imprints.length) state.imprints.push(blankImprint());
    renderImprints();
    draw();
  });
}

function bindWhole(input, item, key, min, max, fallback) {
  input.addEventListener("input", () => {
    item[key] = whole(input.value, min, max, item[key]);
    draw();
  });
  input.addEventListener("change", () => {
    item[key] = whole(input.value, min, max, fallback);
    input.value = String(item[key]);
    draw();
  });
}

function addImprint() {
  if (state.imprints.length >= 9 || state.jobRunning) return;
  state.imprints.push(blankImprint());
  renderImprints();
  const fields = document.querySelectorAll("#imprintList .imprint-text");
  const last = fields[fields.length - 1];
  if (last) last.focus();
  draw();
}

function imprintForFrame(item, frameNumber) {
  const text = String(item.text || "").trim();
  if (!text || item.transparency >= 100) return null;
  let start = item.start;
  let end = item.end;
  if (end < start) {
    const swap = start;
    start = end;
    end = swap;
  }
  if (frameNumber < start || frameNumber > end) return null;
  return { ...item, text };
}

function imprintMarkup(crop, scaleX, scaleY) {
  const shown = state.imprints
    .map((item) => imprintForFrame(item, state.index + 1))
    .filter(Boolean);
  if (!shown.length) return "";
  const parts = [
    `<clipPath id="imprintClip"><rect x="${crop.left}" y="${crop.top}" width="${crop.width}" height="${crop.height}"/></clipPath>`,
    `<g clip-path="url(#imprintClip)" pointer-events="none">`,
  ];
  for (const item of shown) {
    const [horizontal, vertical] = IMPRINT_AXIS[item.place] || ["center", "bottom"];
    const marginX = 12 * scaleX;
    const marginY = 12 * scaleY;
    const shift = item.shift * scaleY;
    let x = crop.left + crop.width / 2;
    let anchor = "middle";
    if (horizontal === "left") {
      x = crop.left + marginX;
      anchor = "start";
    } else if (horizontal === "right") {
      x = crop.right - marginX;
      anchor = "end";
    }
    let y = crop.top + crop.height / 2 + shift;
    let baseline = "central";
    if (vertical === "top") {
      y = crop.top + marginY + shift;
      baseline = "hanging";
    } else if (vertical === "bottom") {
      y = crop.bottom - marginY + shift;
      baseline = "text-after-edge";
    }
    const alpha = (100 - item.transparency) / 100;
    parts.push(
      `<text x="${x}" y="${y}" fill="${item.color}" fill-opacity="${alpha}" font-size="${item.size * scaleY}" font-family="Liberation Sans, Nimbus Sans, sans-serif" text-anchor="${anchor}" dominant-baseline="${baseline}">${escapeXml(item.text)}</text>`
    );
  }
  parts.push("</g>");
  return parts.join("");
}

function escapeXml(value) {
  return String(value).replace(/[&<>"]/g, (ch) => ({
    "&": "&amp;",
    "<": "&lt;",
    ">": "&gt;",
    '"': "&quot;",
  }[ch]));
}

function projectPayload() {
  const settings = state.offsets ? jobSettings() : { side: state.lockedSide, offsets: null };
  return {
    name: el("projectName").value.trim(),
    input_dir: state.inputDir || el("inputPath").value.trim(),
    output_dir: el("outputPath").value.trim(),
    side: settings.side,
    band: state.band,
    sensitivity: state.sensitivity,
    edge: state.edge,
    offsets: settings.offsets,
    sound: state.sound,
    sound_attached: state.soundAttached,
    perf_pad: { ...state.perfPad },
    reference_size: state.referenceSize,
    skipped: [...state.skipped],
    faults: [...state.faults],
    kept_faults: [...state.keptFaults],
    imprints: state.imprints.map(normalizeImprint),
    shift_pixels: shiftPixelsValue(),
    manual_window: state.useManualWindow,
    crop_locked: state.cropLocked,
    pair: pairPayload(),
  };
}

function shiftPixelsValue() {
  const raw = el("shiftPixels").value.trim();
  if (!raw) return null;
  const value = Math.round(Number(raw));
  if (!Number.isFinite(value) || value < 1 || value > 4000) return null;
  return value;
}

function applyShiftPixels(value) {
  if (value == null || value === "") {
    el("shiftPixels").value = "";
    localStorage.removeItem("framesnede-shift-pixels");
    return;
  }
  const number = Math.round(Number(value));
  if (!Number.isFinite(number) || number < 1 || number > 4000) return;
  el("shiftPixels").value = String(number);
  localStorage.setItem("framesnede-shift-pixels", String(number));
}

function rememberShiftPixels() {
  const raw = el("shiftPixels").value.trim();
  if (!raw) {
    localStorage.removeItem("framesnede-shift-pixels");
    return;
  }
  const value = shiftPixelsValue();
  if (value != null) localStorage.setItem("framesnede-shift-pixels", String(value));
}

async function saveProject() {
  if (!state.inputDir) {
    confirmAction(el("saveProject"), "", "Open eerst een bronmap.", true);
    return;
  }
  try {
    const saved = await post("/api/project", projectPayload());
    state.projectName = saved.name;
    el("projectName").value = saved.name;
    state.completed = new Set(saved.completed || []);
    state.skipped = new Set(saved.skipped || []);
    state.faults = new Set(saved.faults || []);
    state.keptFaults = Array.isArray(saved.kept_faults) ? saved.kept_faults : state.keptFaults;
    syncSkippedView();
    await refreshProjectList(saved.name);
    confirmAction(el("saveProject"), "Bewaard", saved.message);
    paintChrome();
  } catch (error) {
    confirmAction(el("saveProject"), "", error.message, true);
  }
}

async function closeProject() {
  if (state.jobRunning) return;
  if (!state.inputDir) {
    confirmAction(el("closeProject"), "", "Er is geen project geopend.", true);
    return;
  }
  state.token += 1;
  try {
    await post("/api/close", {});
  } catch (error) {
    setStatus(error.message, true);
    return;
  }
  state.inputDir = "";
  state.frames = [];
  state.index = 0;
  state.info = null;
  state.offsets = null;
  state.anchorMode = "hole";
  state.fallback = false;
  state.lockedSide = null;
  state.sideChoice = "auto";
  state.referenceSize = null;
  state.mode = "scan";
  state.sound = false;
  state.soundAttached = false;
  state.pendingOffsets = null;
  state.pendingReference = null;
  state.projectName = "";
  state.completed = new Set();
  state.skipped = new Set();
  state.faults = new Set();
  state.keptFaults = [];
  state.keptMessages = {};
  state.fullRescan = false;
  state.lastScan = null;
  state.previousScan = null;
  state.imprints = [blankImprint()];
  renderImprints();
  renderScans();
  state.restore = null;
  state.perfPad = { left: 0, top: 0, right: 0, bottom: 0 };
  state.useManualWindow = false;
  state.cropLocked = false;
  applyStoredPair(null);
  state.skippedOnly = false;
  state.duplicates = [];
  state.outputCount = null;
  state.outputExists = false;
  el("cropLock").checked = false;
  el("skippedOnly").checked = false;
  el("gotoFrame").value = "";
  el("projectName").value = "";
  el("projectList").value = "";
  el("inputPath").value = "";
  el("outputPath").value = "";
  el("side").value = "auto";
  el("soundEnabled").checked = false;
  el("soundSeparate").checked = true;
  el("soundAttached").checked = false;
  el("viewScan").classList.add("active");
  el("viewCrop").classList.remove("active");
  el("viewSound").classList.remove("active");
  world.hidden = true;
  el("empty").hidden = false;
  frame.removeAttribute("src");
  overlay.replaceChildren();
  el("scrub").max = "0";
  el("scrub").value = "0";
  el("dupSummary").textContent = "";
  el("dupList").hidden = true;
  el("dupList").value = "";
  el("extractDuplicates").hidden = true;
  el("dupHint").hidden = true;
  const projectResult = el("projectResult");
  projectResult.hidden = true;
  projectResult.textContent = "";
  paintChrome();
  paintCounts();
  setStatus("Project gesloten.");
}

function newProject() {
  state.completed = new Set();
  state.skipped = new Set();
  state.faults = new Set();
  state.keptFaults = [];
  state.keptMessages = {};
  state.imprints = [blankImprint()];
  renderImprints();
  draw();
  state.skippedOnly = false;
  el("skippedOnly").checked = false;
  state.projectName = state.inputDir ? folderTitle(state.inputDir) : "Project";
  el("projectName").value = state.projectName;
  el("projectList").value = "";
  paintChrome();
  confirmAction(
    el("newProject"),
    "Klaar",
    `Nieuw project. De naam is ${state.projectName}. Pas die aan of bewaar hem zo.`
  );
}

async function openSavedProject() {
  const name = el("projectList").value;
  if (!name) {
    confirmAction(el("loadProject"), "", "Kies een project.", true);
    return;
  }
  try {
    const project = await getJson(`/api/project?name=${encodeURIComponent(name)}`);
    state.restore = project;
    await openFolder(project.input_dir);
    if (!state.inputDir || state.projectName !== project.name) return;
    const left = project.remaining == null ? remainingFrames() : project.remaining;
    confirmAction(el("loadProject"), "Geopend", `Project ${project.name} geopend. Nog ${frameWord(left)}.`);
    paintProjectHint();
    await refreshProjectList(project.name);
  } catch (error) {
    state.restore = null;
    confirmAction(el("loadProject"), "", error.message, true);
  }
}

async function refreshProjectList(selectName) {
  try {
    const data = await getJson("/api/projects");
    const select = el("projectList");
    const current = selectName || select.value;
    select.replaceChildren(new Option("Kies een project…", ""));
    for (const project of data.projects || []) {
      const done = project.done ? ` · ${project.done} klaar` : "";
      select.append(new Option(`${project.name}${done}`, project.name));
    }
    if ([...select.options].some((option) => option.value === current)) select.value = current;
  } catch (error) {
    if (!state.jobRunning) setStatus(error.message, true);
  }
}

async function pollJob() {
  if (state.polling) return;
  state.polling = true;
  let job = null;
  try {
    job = await getJson("/api/job", 4000);
    if (!state.jobRunning) return;
    paintJobProgress(job);
    if (job.kind !== "scan" && job.kind !== "duplicates") {
      el("failures").replaceChildren(
        ...(job.failures || []).map((failure) => {
          const item = document.createElement("li");
          item.textContent = `${failure.name}: ${failure.message}`;
          return item;
        })
      );
    }
    if (job.running && job.kind === "scan") {
      const eta = state.aborting || job.stopping ? "Afbreken na dit frame." : etaText(job.current || 0, job.total || 0, state.jobStartedAt);
      const scanLabel = job.rescan || state.fullRescan ? "Her-scan" : "Scannen";
      el("scanSummary").textContent = job.total
        ? `${scanLabel}… ${job.current} / ${job.total}. ${eta}`
        : (job.rescan ? "Foute frames opnieuw meten…" : (state.fullRescan ? "Hele map opnieuw meten…" : "Map scannen…"));
    }
    if (job.running && job.kind === "duplicates") {
      el("dupSummary").textContent = job.total
        ? `Dubbele opnames zoeken… ${job.current} / ${job.total}.`
        : "Dubbele opnames zoeken…";
    }
    if (!job.running) {
      if (job.kind === "process" && Array.isArray(job.skipped)) {
        state.skipped = new Set(job.skipped);
        syncSkippedView();
      }
      if (Array.isArray(job.completed) && (job.project_name || job.retry || job.paused)) {
        state.completed = new Set(job.completed);
      }
      if (job.project_name) {
        state.projectName = job.project_name;
        el("projectName").value = job.project_name;
      }
      endJob();
      if (job.project_name) refreshProjectList(job.project_name);
      if (job.kind === "process") {
        refreshOutputCount();
        if (!job.paused && !job.cancelled && !job.error) refreshParkedFrames();
      }
      if (job.kind === "scan") {
        finishScan(job);
        return;
      }
      if (job.kind === "duplicates") {
        finishDuplicates(job);
        return;
      }
      const summary = job.retry
        ? retrySummary(job)
        : job.geluid_dir
          ? `${job.succeeded} frames uitgesneden, ${job.failed} overgeslagen. Geluid in ${job.geluid_dir}.`
          : `${job.succeeded} frames uitgesneden, ${job.failed} overgeslagen.`;
      el("progressText").textContent = job.report_path ? `${summary} Rapport: ${job.report_path}` : summary;
      if (job.error) {
        setStatus(job.error, true);
        el("progressText").textContent = job.error;
      } else if (job.paused) {
        const left = job.remaining == null ? remainingFrames() : job.remaining;
        const paused = `Gepauzeerd. Project ${job.project_name} bewaard. Nog ${frameWord(left)}.`;
        setStatus(paused);
        el("progressText").textContent = paused;
      } else if (job.cancelled) {
        setStatus(`Gestopt. ${job.succeeded} frames weggeschreven, ${job.failed} overgeslagen.`);
      } else {
        setStatus(summary);
      }
    }
  } catch (error) {
    // Een trage of afgebroken statusvraag stopt de teller niet. Het werk
    // loopt op de achtergrond door; de volgende vraag haalt de stand op.
    if (!state.jobRunning) return;
    if (error.name !== "TimeoutError" && error.name !== "AbortError" && error.name !== "TypeError") {
      setStatus(error.message, true);
    }
  } finally {
    state.polling = false;
  }
  if (state.jobRunning) setTimeout(pollJob, 300);
}

function retrySummary(job) {
  const added = job.succeeded || 0;
  const still = (job.skipped || []).length;
  const addedText = added === 1 ? "1 overgeslagen frame toegevoegd" : `${added} overgeslagen frames toegevoegd`;
  if (!still) return `${addedText}.`;
  const stillText = still === 1 ? "1 blijft over" : `${still} blijven over`;
  return `${addedText}, ${stillText}.`;
}

async function startDuplicates() {
  if (!state.offsets || !state.inputDir) return;
  const { side } = jobSettings();
  if (!side) {
    setStatus("Er is nog geen perforatie gevonden om de opnames te vergelijken.", true);
    return;
  }
  const typed = el("shiftPixels").value.trim();
  const shiftPixels = shiftPixelsValue();
  if (typed && shiftPixels == null) {
    setStatus("De verschuiving moet tussen 1 en 4000 pixels liggen.", true);
    return;
  }
  state.duplicates = [];
  el("dupList").hidden = true;
  el("dupList").value = "";
  el("extractDuplicates").hidden = true;
  el("dupHint").hidden = true;
  el("dupSummary").textContent = "Dubbele opnames zoeken…";
  beginJob("duplicates");
  try {
    await post("/api/duplicates", {
      side,
      band: state.band,
      sensitivity: state.sensitivity,
    edge: state.edge,
      shift_pixels: shiftPixels,
    });
    pollJob();
  } catch (error) {
    setStatus(error.message, true);
    endJob();
  }
}

function finishDuplicates(job) {
  if (job.error) {
    el("dupSummary").textContent = job.error;
    setStatus(job.error, true);
    return;
  }
  state.duplicates = job.duplicates || [];
  const count = state.duplicates.length;
  const stopped = job.cancelled ? "Gestopt. " : "";
  if (!count) {
    el("dupSummary").textContent = `${stopped}Geen dubbele opnames gevonden.`;
    el("dupList").hidden = true;
    el("extractDuplicates").hidden = true;
    el("dupHint").hidden = true;
    setStatus(el("dupSummary").textContent);
    return;
  }
  el("dupSummary").textContent = count === 1
    ? `${stopped}1 afwijkende opname.`
    : `${stopped}${count} afwijkende opnames.`;
  el("dupList").hidden = false;
  el("dupList").value = state.duplicates.map((item) => item.message).join("\n");
  el("extractDuplicates").hidden = false;
  el("extractDuplicates").disabled = false;
  el("extractDuplicates").textContent = count === 1
    ? "Haal die opname uit de bronmap"
    : "Haal ze uit de bronmap";
  el("dupHint").hidden = false;
  setStatus(el("dupSummary").textContent);
}

async function extractDuplicates() {
  if (!state.duplicates.length || state.jobRunning) return;
  el("extractDuplicates").disabled = true;
  try {
    const result = await post("/api/duplicates/extract", {
      names: state.duplicates.map((item) => item.name),
    });
    const current = state.frames[state.index];
    state.frames = result.frames || [];
    state.duplicates = [];
    el("dupList").hidden = true;
    el("extractDuplicates").hidden = true;
    el("dupHint").hidden = true;
    const moved = (result.moved || []).length;
    const folder = result.folder || "dubbel";
    el("dupSummary").textContent = moved === 1
      ? `1 opname verhuisd naar ${folder}. De andere opname blijft staan.`
      : `${moved} opnames verhuisd naar ${folder}. De andere opnames blijven staan.`;
    el("scrub").max = String(Math.max(0, state.frames.length - 1));
    let index = state.frames.indexOf(current);
    if (index < 0) index = Math.min(state.index, Math.max(0, state.frames.length - 1));
    paintCounts();
    confirmAction(el("extractDuplicates"), "Klaar", el("dupSummary").textContent);
    loadFrame(index);
  } catch (error) {
    el("extractDuplicates").disabled = false;
    confirmAction(el("extractDuplicates"), "", error.message, true);
  }
}

function finishScan(job) {
  const zone = Math.round((job.band_fraction || state.band) * 100);
  const sensitivity = job.sensitivity == null ? state.sensitivity : job.sensitivity;
  if (job.error) {
    state.fullRescan = false;
    el("scanSummary").textContent = job.error;
    setStatus(job.error, true);
    return;
  }
  state.lastScan = {
    sensitivity,
    band: job.band_fraction == null ? state.band : job.band_fraction,
    total: job.total || 0,
    failed: job.failed || 0,
    failures: job.failures || [],
  };
  const fresh = [];
  const failedNames = new Set();
  for (const failure of job.failures || []) {
    if (failure.name && !failedNames.has(failure.name)) {
      failedNames.add(failure.name);
      fresh.push(failure);
    }
  }
  const checked = new Set(job.checked || []);
  let failures = fresh;
  if (job.rescan) {
    const old = new Map(((state.previousScan && state.previousScan.failures) || []).map((item) => [item.name, item]));
    const kept = [];
    for (const name of state.frames) {
      if (!state.faults.has(name)) continue;
      if (checked.has(name) && !failedNames.has(name)) continue;
      kept.push(failedNames.has(name) ? fresh.find((item) => item.name === name) : (old.get(name) || { name, message: "Nog niet opnieuw gemeten." }));
    }
    failures = kept;
  }
  const unchecked = job.rescan ? [...state.faults].filter((name) => !checked.has(name)).length : 0;
  const names = failures.map((item) => item.name);
  state.faults = new Set(names);
  state.lastScan.failures = failures;
  state.lastScan.failed = names.length;
  if (job.rescan) state.lastScan.total = state.frames.length;
  const stopped = job.cancelled ? "Gestopt. " : "";
  let summary;
  if (job.rescan) {
    const recovered = Math.max(0, (job.succeeded || 0));
    summary = `${stopped}Her-scan, gevoeligheid ${sensitivity}, zoekzone ${zone}%: ${job.failed} van ${job.total} nog fout.`;
    if (recovered) summary += recovered === 1 ? " 1 frame is nu goed." : ` ${recovered} frames zijn nu goed.`;
    if (unchecked) summary += unchecked === 1
      ? " 1 frame is nog niet opnieuw gemeten."
      : ` ${unchecked} frames zijn nog niet opnieuw gemeten.`;
  } else if (state.fullRescan) {
    summary = `${stopped}Her-scan van de hele map, gevoeligheid ${sensitivity}, zoekzone ${zone}%: ${job.failed} van ${job.total} fout.`;
  } else {
    summary = `${stopped}Gevoeligheid ${sensitivity}, zoekzone ${zone}%: ${job.failed} van ${job.total} fout.`;
  }
  state.fullRescan = false;
  const keptLeft = state.keptFaults.filter((name) => !state.faults.has(name));
  if (keptLeft.length) summary += " De vorige foute frames kun je terugzetten.";
  if (names.length) summary += " Alleen overgeslagen loopt nu langs de foute frames.";
  el("scanSummary").textContent = summary;
  el("scanProgressText").textContent = "";
  renderScans();
  paintRescan();
  if (names.length) {
    setSkippedOnly(true);
  } else if (state.skippedOnly && !skippedIndices().length) {
    state.skippedOnly = false;
    el("skippedOnly").checked = false;
    paintChrome();
  }
  setStatus(summary);
}

async function chooseFolder(purpose) {
  if (state.picking) return;
  state.picking = true;
  const field = purpose === "input" ? el("inputPath") : el("outputPath");
  try {
    const picked = await post("/api/pick-folder", {
      purpose,
      initial: field.value.trim(),
    });
    if (!picked.available) {
      await openModal(purpose);
      return;
    }
    if (picked.cancelled) return;
    field.value = picked.path;
    if (purpose === "output") {
      refreshOutputCount();
      return;
    }
    if (picked.images) {
      await openFolder(picked.path);
      return;
    }
    setStatus("Die map bevat geen beelden. Kies een onderliggende map.", true);
    await openModal(purpose);
  } catch (error) {
    setStatus(error.message, true);
    await openModal(purpose);
  } finally {
    state.picking = false;
  }
}

async function openModal(purpose) {
  state.browse.purpose = purpose;
  el("useDir").hidden = false;
  el("modalTitle").textContent = purpose === "input" ? "Bronmap" : "Doelmap";
  el("modal").hidden = false;
  const start = purpose === "input" ? el("inputPath").value : el("outputPath").value;
  await browse(start || state.inputDir || "");
}

function closeModal() {
  el("modal").hidden = true;
  el("useDir").hidden = false;
}

function childPath(parent, name) {
  const base = String(parent || "").replace(/[\\/]+$/, "");
  const sep = String(parent).includes("\\") ? "\\" : "/";
  return `${base}${sep}${name}`;
}

async function browse(path) {
  try {
    const query = String(path || "").replaceAll("\\", "/");
    const files = state.browse.purpose.startsWith("insert") ? "&files=1" : "";
    const data = await getJson(`/api/browse?path=${encodeURIComponent(query)}${files}`);
    state.browse.path = data.path;
    state.browse.images = data.images;
    el("jumpPath").value = data.path;
    el("browseMeta").textContent = data.notice
      ? data.notice
      : data.images
        ? `${data.images} beelden in deze map.`
        : "Geen beelden in deze map.";
    const list = el("dirList");
    list.replaceChildren();
    for (const drive of data.drives || []) {
      list.append(dirButton(drive, drive));
    }
    if (data.parent) {
      list.append(dirButton("↑ Omhoog", data.parent));
    }
    for (const name of data.directories) {
      list.append(dirButton(name, childPath(data.path, name)));
    }
    if (state.browse.purpose.startsWith("insert")) {
      const note = data.files && data.files.length
        ? "Kies het beeld. Het wordt gekopieerd, het origineel blijft staan."
        : "Geen beelden in deze map. Open de map waarin het gecorrigeerde frame staat.";
      const more = data.files_truncated ? " Alleen de eerste 400 beelden staan in de lijst." : "";
      el("browseMeta").textContent = `${note}${more}`;
      for (const name of data.files || []) {
        list.append(fileButton(name, childPath(data.path, name)));
      }
    }
  } catch (error) {
    el("browseMeta").textContent = error.message;
    setStatus(error.message, true);
  }
}

function dirButton(label, path) {
  const button = document.createElement("button");
  button.type = "button";
  button.textContent = label;
  button.addEventListener("click", () => browse(path));
  return button;
}

function fileButton(label, path) {
  const button = document.createElement("button");
  button.type = "button";
  button.className = "file-pick";
  button.textContent = label;
  button.addEventListener("click", () => insertPicked(path));
  return button;
}

function useDirectory() {
  const path = state.browse.path;
  if (!path) return;
  if (state.browse.purpose === "input") {
    if (!state.browse.images) {
      el("browseMeta").textContent = "Deze map bevat geen beelden. Kies een onderliggende map of een andere map.";
      return;
    }
    openFolder(path);
    return;
  }
  el("outputPath").value = path;
  closeModal();
  refreshOutputCount();
  refreshParkedFrames();
}

const confirmTimers = new WeakMap();

function confirmAction(button, doneLabel, message, isError) {
  setStatus(message, isError);
  const panel = button && button.closest("section.panel");
  const note = panel && panel.querySelector(".action-result");
  if (note) {
    note.hidden = !message;
    note.textContent = message || "";
    note.classList.toggle("error", Boolean(isError));
  }
  if (!button) return;
  const pending = confirmTimers.get(button);
  if (pending) window.clearTimeout(pending);
  if (isError || !doneLabel) {
    if (button.dataset.restLabel) button.textContent = button.dataset.restLabel;
    button.classList.remove("confirmed");
    confirmTimers.delete(button);
    return;
  }
  if (!button.classList.contains("confirmed")) button.dataset.restLabel = button.textContent;
  button.textContent = doneLabel;
  button.classList.add("confirmed");
  confirmTimers.set(button, window.setTimeout(() => {
    if (button.dataset.restLabel) button.textContent = button.dataset.restLabel;
    button.classList.remove("confirmed");
    confirmTimers.delete(button);
  }, 2500));
}

function setStatus(message, isError) {
  const status = el("status");
  status.textContent = message || "";
  status.classList.toggle("error", Boolean(isError) && Boolean(message));
  status.classList.toggle("ok", Boolean(message) && !isError);
}

async function getJson(url, timeoutMs) {
  const options = timeoutMs ? { signal: AbortSignal.timeout(timeoutMs) } : {};
  const response = await fetch(url, options);
  const payload = await response.json();
  if (!response.ok) throw new Error(payload.error || "Verzoek mislukt.");
  return payload;
}

async function post(url, body) {
  const response = await fetch(url, {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(body),
  });
  const payload = await response.json();
  if (!response.ok) throw new Error(payload.error || "Verzoek mislukt.");
  return payload;
}

function clamp(value, min, max) {
  return Math.min(max, Math.max(min, value));
}

init();
