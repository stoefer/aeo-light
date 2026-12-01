const state = {
  frames: [],
  index: 0,
  width: 0,
  height: 0,
  lineY: 0,
  topLineY: null,
  referenceName: "",
  decisions: new Map(),
  destAuto: true,
  browseTarget: "source",
  browsePath: "",
  browseParent: null,
  dragging: false,
  dragTarget: "frame",
  previewToken: 0,
  lineTouched: false,
  topTouched: false,
  settingsReady: false,
  ranges: [],
  editingId: null,
  perforationMode: "donker",
  presets: {},
  perforationRegion: null,
  armRegion: false,
  regionDrag: null,
  regionPresets: [],
  editingPresetId: null,
  projectPath: "",
  projectName: "",
  projectDirty: false,
  applying: false,
  panelRatio: null,
};

const MODE_PRESETS = {
  donker: {
    tolerance: 50,
    sensitivity: 55,
    hint: "Zwarte film. De gaten zijn helder in een donkere rand.",
  },
  grijs: {
    tolerance: 60,
    sensitivity: 40,
    hint: "Grijze film. De gaten liggen boven een gemiddelde grijswaarde.",
  },
  transparant: {
    tolerance: 80,
    sensitivity: 30,
    hint: "Heldere rand. De gaten liggen in het transparante deel.",
  },
};

const frame = document.querySelector("#frame");
const viewer = document.querySelector("#viewer");
const band = document.querySelector("#band");
const line = document.querySelector("#line");
const lineLabel = document.querySelector("#lineLabel");
const topLine = document.querySelector("#topLine");
const topLabel = document.querySelector("#topLabel");
const empty = document.querySelector("#empty");
const frameSlider = document.querySelector("#frameSlider");
const frameMeta = document.querySelector("#frameMeta");
const frameVerdict = document.querySelector("#frameVerdict");
const sourcePath = document.querySelector("#sourcePath");
const destPath = document.querySelector("#destPath");
const lineInput = document.querySelector("#lineY");
const topInput = document.querySelector("#topLineY");
const placeTop = document.querySelector("#placeTop");
const toleranceInput = document.querySelector("#tolerance");
const cutoff = document.querySelector("#cutoff");
const sensitivityInput = document.querySelector("#sensitivity");
const sensitivityValue = document.querySelector("#sensitivityValue");
const modeHint = document.querySelector("#modeHint");
const perfRegion = document.querySelector("#perfRegion");
const regionLeft = document.querySelector("#regionLeft");
const regionRight = document.querySelector("#regionRight");
const regionTop = document.querySelector("#regionTop");
const regionBottom = document.querySelector("#regionBottom");
const drawRegion = document.querySelector("#drawRegion");
const presetName = document.querySelector("#presetName");
const savePresetButton = document.querySelector("#savePreset");
const referenceLabel = document.querySelector("#referenceLabel");
const startCount = document.querySelector("#startCount");
const movedCount = document.querySelector("#movedCount");
const keptCount = document.querySelector("#keptCount");
const outsideCount = document.querySelector("#outsideCount");
const extraCounts = document.querySelector("#extraCounts");
const statusLine = document.querySelector("#status");
const movedList = document.querySelector("#movedList");
const progressWrap = document.querySelector("#progressWrap");
const progressBar = document.querySelector("#progressBar");
const progressText = document.querySelector("#progressText");
const scanButton = document.querySelector("#scan");
const cancelButton = document.querySelector("#cancel");
const restoreButton = document.querySelector("#restore");
const doMove = document.querySelector("#doMove");
const frameNumber = document.querySelector("#frameNumber");
const frameUp = document.querySelector("#frameUp");
const frameDown = document.querySelector("#frameDown");
const fixedFolder = document.querySelector("#fixedFolder");
const projectNameInput = document.querySelector("#projectName");
const projectFile = document.querySelector("#projectFile");
let saveTimer = 0;

function setStatus(message, isError) {
  statusLine.textContent = message || "";
  statusLine.style.color = isError ? "var(--bad)" : "var(--muted)";
}

async function api(path, options) {
  const response = await fetch(path, options);
  const text = await response.text();
  let data = null;
  if (text) {
    try {
      data = JSON.parse(text);
    } catch (_error) {
      data = { error: text };
    }
  }
  if (!response.ok) {
    throw new Error((data && data.error) || response.statusText);
  }
  return data;
}

function currentFrame() {
  return state.frames[state.index] || null;
}

function updateReferenceLabel() {
  const button = document.querySelector("#useReference");
  const here = Boolean(currentFrame() && state.referenceName && currentFrame().name === state.referenceName);
  button.className = here ? "tone-red" : "tone-green";
  if (!state.referenceName) {
    referenceLabel.textContent = "Referentieframe: nog niet gekozen.";
    return;
  }
  referenceLabel.textContent = here
    ? `Referentieframe: ${state.referenceName} (dit beeld)`
    : `Referentieframe: ${state.referenceName}`;
}

function visibleLine() {
  if (!state.height) return state.lineY;
  return Math.min(Math.max(state.lineY, 0), state.height - 1);
}

function placeGuides() {
  updateCutoff();
  if (!state.height || frame.hidden || !frame.clientHeight) {
    band.hidden = true;
    line.hidden = true;
    topLine.hidden = true;
    placeRegion();
    return;
  }
  const scale = frame.clientHeight / state.height;
  const shown = visibleLine();
  const y = shown * scale;
  const tolerance = Math.max(0, Number(toleranceInput.value) || 0) * scale;
  line.hidden = false;
  line.style.top = `${y}px`;
  lineLabel.textContent = `referentie ${shown} px  ±${toleranceInput.value || 0}`;
  band.hidden = false;
  band.style.top = `${y - tolerance}px`;
  band.style.height = `${tolerance * 2}px`;
  if (state.topLineY == null) {
    topLine.hidden = true;
    placeRegion();
    return;
  }
  const top = Math.min(Math.max(state.topLineY, 0), state.height - 1);
  topLine.hidden = false;
  topLine.style.top = `${top * scale}px`;
  topLabel.textContent = `bovenrand ${top} px`;
  placeRegion();
}

function allowancePixels() {
  return Math.max(0, Math.round(Number(toleranceInput.value) || 0));
}

function updateCutoff() {
  refreshSummaries();
  const allowance = allowancePixels();
  if (state.perforationRegion) {
    cutoff.textContent = "Een perforatie binnen het groene vak blijft. Daarbuiten gaat het frame weg.";
    return;
  }
  if (state.topLineY == null) {
    cutoff.textContent = `Wegfilteren boven ${allowance} px. De gouden band rond de lijn is diezelfde afwijking.`;
    return;
  }
  const top = state.height ? Math.min(Math.max(state.topLineY, 0), state.height - 1) : state.topLineY;
  const frameHeight = Math.abs(visibleLine() - top);
  cutoff.textContent = `Wegfilteren boven ${allowance} px. Framehoogte ${frameHeight} px. Bij twijfel beslist de bovenrand.`;
}

function settingsPayload() {
  return {
    lineY: state.lineTouched ? state.lineY : null,
    topLineY: state.topTouched ? state.topLineY : undefined,
    fixedFolder: fixedFolder.checked,
    fixedDestination: destPath.value.trim(),
    destination: destPath.value.trim(),
    sourcePath: sourcePath.value.trim(),
    sensitivity: Number(sensitivityInput.value),
    tolerance: allowancePixels(),
    referenceName: state.referenceName,
    moveFiles: doMove.checked,
    frameIndex: state.index,
    perforationMode: state.perforationMode,
    perforationRegion: state.perforationRegion,
    regionPresets: state.regionPresets,
    panels: panelState(),
    ranges: state.ranges,
    projectPath: state.projectPath || "",
    projectName: projectNameInput.value.trim(),
    panelRatio: state.panelRatio,
    renamePrefix: document.querySelector("#renamePrefix").value.trim() || "Frame",
  };
}

const SD_PREVIEW = 720;
const STAGE_CHROME = 24;
const PREFERRED_CONTROLS = 680;
const MIN_CONTROLS = 400;
const SPLIT_WIDTH = 14;

function workspaceWidth() {
  const main = document.querySelector("main");
  const styles = getComputedStyle(main);
  return main.clientWidth - parseFloat(styles.paddingLeft) - parseFloat(styles.paddingRight);
}

function clampControls(width, inner) {
  const roomForSd = inner - (SD_PREVIEW + STAGE_CHROME) - SPLIT_WIDTH;
  const maxControls = roomForSd >= 280 ? roomForSd : Math.max(280, inner - 280 - SPLIT_WIDTH);
  const minControls = Math.min(MIN_CONTROLS, maxControls);
  return Math.round(Math.min(maxControls, Math.max(minControls, width)));
}

function applyControlsWidth(width) {
  const main = document.querySelector("main");
  const controls = document.querySelector(".controls");
  main.style.gridTemplateColumns = `minmax(0, 1fr) ${SPLIT_WIDTH}px ${Math.round(width)}px`;
  controls.classList.toggle("roomy", width >= 560);
}

function fitImage() {
  if (frame.hidden || !state.width || !state.height) {
    frame.style.width = "";
    frame.style.height = "";
    return;
  }
  const maxW = viewer.clientWidth;
  const maxH = viewer.clientHeight;
  if (maxW < 2 || maxH < 2) return;
  const aspect = state.width / state.height;
  let width = maxW;
  let height = width / aspect;
  if (height > maxH) {
    height = maxH;
    width = height * aspect;
  }
  frame.style.width = `${Math.floor(width)}px`;
  frame.style.height = `${Math.floor(height)}px`;
}

function fitLayout() {
  const main = document.querySelector("main");
  const controls = document.querySelector(".controls");
  if (window.innerWidth <= 900) {
    main.style.gridTemplateColumns = "";
    controls.classList.remove("roomy");
    frame.style.width = "";
    frame.style.height = "";
    placeGuides();
    return;
  }
  const inner = workspaceWidth();
  let controlsWidth = state.panelRatio == null
    ? PREFERRED_CONTROLS
    : inner * state.panelRatio;
  controlsWidth = clampControls(controlsWidth, inner);
  applyControlsWidth(controlsWidth);
  fitImage();
  placeGuides();
}

function refreshProjectLabel() {
  const name = projectNameInput.value.trim();
  document.querySelector("#projectLabel").textContent = name || "Geen project";
  projectFile.textContent = state.projectPath || "Nog niet bewaard";
  projectFile.title = state.projectPath || "";
}

function parentPath(filePath) {
  const trimmed = String(filePath).replace(/[\\/]+$/, "");
  const index = Math.max(trimmed.lastIndexOf("/"), trimmed.lastIndexOf("\\"));
  if (index < 0) return trimmed;
  const parent = trimmed.slice(0, index);
  if (/^[A-Za-z]:$/.test(parent)) return `${parent}\\`;
  return parent || "/";
}

function joinPath(dir, name) {
  const sep = String(dir).includes("\\") ? "\\" : "/";
  return `${String(dir).replace(/[\\/]+$/, "")}${sep}${name}`;
}

async function applyStoredSettings(data) {
  state.applying = true;
  state.lineTouched = typeof data.lineY === "number";
  state.lineY = state.lineTouched ? data.lineY : 0;
  lineInput.value = String(state.lineY);
  lineInput.disabled = !state.lineTouched;
  state.topTouched = typeof data.topLineY === "number";
  state.topLineY = state.topTouched ? data.topLineY : null;
  refreshTopControls();
  toleranceInput.value = String(typeof data.tolerance === "number" ? data.tolerance : 8);
  sensitivityInput.value = String(typeof data.sensitivity === "number" ? data.sensitivity : 50);
  updateSensitivityLabel();
  state.referenceName = typeof data.referenceName === "string" ? data.referenceName : "";
  state.index = typeof data.frameIndex === "number" ? data.frameIndex : 0;
  doMove.checked = data.moveFiles !== false;
  scanButton.textContent = doMove.checked ? "Detecteer en verplaats" : "Alleen detecteren";
  const destination = data.destination || (data.fixedFolder ? data.fixedDestination : "");
  destPath.value = destination || "";
  state.destAuto = !destination;
  fixedFolder.checked = Boolean(data.fixedFolder);
  sourcePath.value = typeof data.sourcePath === "string" ? data.sourcePath : "";
  state.ranges = Array.isArray(data.ranges) ? data.ranges : [];
  if (data.presets && typeof data.presets === "object") state.presets = data.presets;
  showMode(data.perforationMode || "donker");
  setRegion(data.perforationRegion || null, false);
  state.regionPresets = Array.isArray(data.regionPresets) ? data.regionPresets : [];
  state.editingPresetId = null;
  savePresetButton.textContent = "Preset bewaren";
  presetName.value = "";
  state.editingId = null;
  document.querySelector("#saveRange").textContent = "Range toevoegen";
  applyPanels(data.panels);
  renderPresets();
  renderRanges();
  updateCutoff();
  updateReferenceLabel();
  state.projectPath = typeof data.projectPath === "string" ? data.projectPath : "";
  state.projectName = typeof data.projectName === "string" ? data.projectName : "";
  state.panelRatio = typeof data.panelRatio === "number" ? data.panelRatio : null;
  projectNameInput.value = state.projectName;
  document.querySelector("#renamePrefix").value = typeof data.renamePrefix === "string" && data.renamePrefix.trim()
    ? data.renamePrefix
    : "Frame";
  refreshProjectLabel();
  state.projectDirty = false;
  state.applying = false;
}

function regionLabel(region) {
  return `${region.left}–${region.right} × ${region.top}–${region.bottom}`;
}

function refreshSummaries() {
  const folder = sourcePath.value.trim();
  const folderName = folder ? folder.split(/[\\/]/).filter(Boolean).pop() : "nog geen map";
  document.querySelector("#foldersSummary").textContent = folderName;
  const lineText = state.lineTouched ? `${visibleLine()} px` : "lijn nog niet gezet";
  const topText = state.topLineY == null ? "" : ` · boven ${state.topLineY} px`;
  document.querySelector("#linesSummary").textContent = `${lineText}${topText}`;
  const regionText = state.perforationRegion ? regionLabel(state.perforationRegion) : "geen vak";
  document.querySelector("#perforationsSummary").textContent = `${state.perforationMode} · ${regionText}`;
  document.querySelector("#measureSummary").textContent = `${allowancePixels()} px · gevoeligheid ${sensitivityInput.value}`;
  document.querySelector("#rangesSummary").textContent = state.ranges.length ? `${state.ranges.length} bewaard` : "geen";
}

function panelState() {
  return {
    folders: document.querySelector("#panelFolders").open,
    lines: document.querySelector("#panelLines").open,
    perforations: document.querySelector("#panelPerforations").open,
    measure: document.querySelector("#panelMeasure").open,
    ranges: document.querySelector("#panelRanges").open,
  };
}

function applyPanels(saved) {
  const defaults = {
    folders: !sourcePath.value.trim(),
    lines: !state.lineTouched,
    perforations: !state.perforationRegion,
    measure: false,
    ranges: false,
  };
  for (const [key, selector] of [
    ["folders", "#panelFolders"],
    ["lines", "#panelLines"],
    ["perforations", "#panelPerforations"],
    ["measure", "#panelMeasure"],
    ["ranges", "#panelRanges"],
  ]) {
    const open = saved && typeof saved[key] === "boolean" ? saved[key] : defaults[key];
    document.querySelector(selector).open = open;
  }
}

function normalizeRegion(region) {
  if (!region) return null;
  const left = Math.round(Number(region.left));
  const right = Math.round(Number(region.right));
  const top = Math.round(Number(region.top));
  const bottom = Math.round(Number(region.bottom));
  if (![left, right, top, bottom].every((value) => Number.isFinite(value) && value >= 0)) return null;
  const x0 = Math.min(left, right);
  const x1 = Math.max(left, right);
  const y0 = Math.min(top, bottom);
  const y1 = Math.max(top, bottom);
  if (x1 - x0 < 4 || y1 - y0 < 4) return null;
  return { left: x0, right: x1, top: y0, bottom: y1 };
}

function writeRegionInputs(region) {
  regionLeft.value = region ? String(region.left) : "";
  regionRight.value = region ? String(region.right) : "";
  regionTop.value = region ? String(region.top) : "";
  regionBottom.value = region ? String(region.bottom) : "";
}

function setRegion(region, persist = true) {
  state.perforationRegion = normalizeRegion(region);
  writeRegionInputs(state.perforationRegion);
  placeGuides();
  if (persist) scheduleSave();
}

function regionFromInputs() {
  if ([regionLeft, regionRight, regionTop, regionBottom].some((input) => input.value.trim() === "")) return null;
  return normalizeRegion({
    left: regionLeft.value,
    right: regionRight.value,
    top: regionTop.value,
    bottom: regionBottom.value,
  });
}

function placeRegion() {
  const region = state.regionDrag || state.perforationRegion;
  if (!region || !state.width || !state.height || frame.hidden || !frame.clientWidth) {
    perfRegion.hidden = true;
    return;
  }
  const scaleX = frame.clientWidth / state.width;
  const scaleY = frame.clientHeight / state.height;
  const left = Math.min(region.left, region.right);
  const right = Math.max(region.left, region.right);
  const top = Math.min(region.top, region.bottom);
  const bottom = Math.max(region.top, region.bottom);
  perfRegion.hidden = false;
  perfRegion.style.left = `${left * scaleX}px`;
  perfRegion.style.top = `${top * scaleY}px`;
  perfRegion.style.width = `${Math.max(2, (right - left) * scaleX)}px`;
  perfRegion.style.height = `${Math.max(2, (bottom - top) * scaleY)}px`;
}

function modePreset(mode) {
  const known = MODE_PRESETS[mode] ? mode : "donker";
  return state.presets[known] || MODE_PRESETS[known];
}

function showMode(mode) {
  const next = MODE_PRESETS[mode] ? mode : "donker";
  state.perforationMode = next;
  document.querySelectorAll("#perforationModes button").forEach((button) => {
    button.setAttribute("aria-pressed", button.dataset.mode === next ? "true" : "false");
  });
  modeHint.textContent = modePreset(next).hint;
}

function applyMode(mode) {
  showMode(mode);
  const preset = modePreset(state.perforationMode);
  toleranceInput.value = String(preset.tolerance);
  sensitivityInput.value = String(preset.sensitivity);
  updateSensitivityLabel();
  updateCutoff();
  placeGuides();
  saveSettings();
  const label = state.perforationMode.charAt(0).toUpperCase() + state.perforationMode.slice(1);
  setStatus(`${label}: pixelafwijking ${preset.tolerance} px, gevoeligheid ${preset.sensitivity}.`);
}

function saveSettings() {
  if (!state.settingsReady || state.applying) return;
  state.projectDirty = true;
  window.clearTimeout(saveTimer);
  saveTimer = 0;
  api("/api/settings", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify(settingsPayload()),
  }).catch((error) => setStatus(error.message, true));
}

function scheduleSave(markDirty = true) {
  if (!state.settingsReady || state.applying) return;
  if (markDirty) state.projectDirty = true;
  window.clearTimeout(saveTimer);
  saveTimer = window.setTimeout(saveSettings, 150);
}

function setLine(y, persist = true) {
  state.lineTouched = true;
  const value = Math.max(0, Math.round(Number(y) || 0));
  state.lineY = state.height ? Math.min(state.height - 1, value) : value;
  lineInput.value = String(visibleLine());
  placeGuides();
  if (persist) scheduleSave();
}

function refreshTopControls() {
  const placed = state.topLineY != null;
  topInput.disabled = !placed;
  placeTop.disabled = !state.height;
  placeTop.textContent = placed ? "Wissen" : "Plaatsen";
  if (placed) topInput.value = String(state.topLineY);
  else topInput.value = "";
}

function setTopLine(y, persist = true) {
  state.topTouched = true;
  const value = Math.max(0, Math.round(Number(y) || 0));
  state.topLineY = state.height ? Math.min(state.height - 1, value) : value;
  refreshTopControls();
  placeGuides();
  if (persist) scheduleSave();
}

function clearTopLine(persist = true) {
  state.topTouched = true;
  state.topLineY = null;
  refreshTopControls();
  placeGuides();
  if (persist) scheduleSave();
}

function showVerdict() {
  const item = currentFrame();
  if (!item || !state.decisions.size) {
    frameVerdict.textContent = "";
    return;
  }
  const decision = state.decisions.get(item.name);
  if (!decision) {
    frameVerdict.textContent = "Dit frame zat niet in de laatste meting.";
    return;
  }
  const shift = decision.shift == null ? "—" : `${decision.shift > 0 ? "+" : ""}${decision.shift} px`;
  const action = {
    keep: "blijft",
    move: "verplaatst",
    move_failed: "verplaatsen mislukt",
    unreadable: "niet leesbaar",
  }[decision.action] || decision.action;
  frameVerdict.textContent = `${decision.detail} · ${shift} · ${action}`;
}

async function showFrame(index) {
  if (!state.frames.length) return;
  state.index = Math.min(state.frames.length - 1, Math.max(0, index));
  frameSlider.value = String(state.index);
  const item = currentFrame();
  frameMeta.textContent = `${state.index + 1} / ${state.frames.length}  ·  ${item.name}`;
  frameNumber.value = String(state.index + 1);
  updateReferenceLabel();
  showVerdict();
  const token = ++state.previewToken;
  const response = await fetch(`/api/preview?index=${state.index}`);
  if (token !== state.previewToken) return;
  if (!response.ok) {
    const data = await response.json().catch(() => ({}));
    setStatus(data.error || "Preview mislukt.", true);
    return;
  }
  state.width = Number(response.headers.get("X-Width")) || 0;
  state.height = Number(response.headers.get("X-Height")) || 0;
  lineInput.max = String(Math.max(0, state.height - 1));
  lineInput.disabled = false;
  topInput.max = String(Math.max(0, state.height - 1));
  refreshTopControls();
  if (!state.lineTouched && state.lineY == null) state.lineY = Math.round(state.height * 0.4);
  lineInput.value = String(visibleLine());
  const blob = await response.blob();
  if (token !== state.previewToken) return;
  if (frame.dataset.url) URL.revokeObjectURL(frame.dataset.url);
  const url = URL.createObjectURL(blob);
  frame.dataset.url = url;
  frame.src = url;
  frame.hidden = false;
  empty.hidden = true;
  frame.onload = () => fitLayout();
  fitLayout();
  scheduleSave(false);
}

function setFrames(frames, startFrames) {
  state.frames = frames || [];
  state.decisions = new Map();
  frameSlider.max = String(Math.max(0, state.frames.length - 1));
  frameSlider.disabled = state.frames.length === 0;
  const noFrames = state.frames.length === 0;
  document.querySelector("#prevFrame").disabled = noFrames;
  document.querySelector("#nextFrame").disabled = noFrames;
  frameUp.disabled = noFrames;
  frameDown.disabled = noFrames;
  frameNumber.disabled = noFrames;
  frameNumber.max = String(Math.max(1, state.frames.length));
  document.querySelector("#useReference").disabled = state.frames.length === 0;
  scanButton.disabled = state.frames.length === 0;
  startCount.textContent = String(startFrames);
  movedCount.textContent = "—";
  keptCount.textContent = "—";
  outsideCount.textContent = "—";
  extraCounts.textContent = "";
  movedList.replaceChildren();
  if (!state.frames.length) {
    frame.hidden = true;
    empty.hidden = false;
    frame.style.width = "";
    frame.style.height = "";
    frameMeta.textContent = "Geen filmframes in deze map.";
    fitLayout();
    state.referenceName = "";
    updateReferenceLabel();
    return;
  }
  const known = state.frames.some((item) => item.name === state.referenceName);
  if (!known) state.referenceName = state.frames[0].name;
  updateReferenceLabel();
  const index = state.index >= 0 && state.index < state.frames.length ? state.index : 0;
  showFrame(index);
}

function defaultDestination(folder) {
  return `${String(folder).replace(/[\\/]+$/, "")}/fout-gepositioneerd`;
}

function applyFolder(data, keepLine) {
  sourcePath.value = data.folder;
  if (!fixedFolder.checked && state.destAuto) destPath.value = defaultDestination(data.folder);
  if (keepLine) state.lineTouched = state.lineTouched || state.lineY != null;
  setFrames(data.frames, data.startFrames);
  setStatus(`${data.startFrames} startframes gevonden. De referentielijn blijft op ${visibleLine()} px.`);
  saveSettings();
  const count = String(Math.max(1, state.frames.length));
  document.querySelector("#rangeFrom").max = count;
  document.querySelector("#rangeTo").max = count;
  renderRanges();
}

async function openFolder(path, keepLine) {
  const data = await api("/api/open", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ path }),
  });
  applyFolder(data, keepLine);
}

function renderMoved(files, moved) {
  movedList.replaceChildren();
  const shown = (files || []).slice(0, 100);
  for (const item of shown) {
    const li = document.createElement("li");
    const shift = item.shift == null ? "" : ` ${item.shift > 0 ? "+" : ""}${item.shift} px`;
    li.textContent = `${item.name}${shift} — ${item.detail}`;
    movedList.appendChild(li);
  }
  if ((files || []).length > shown.length) {
    const li = document.createElement("li");
    li.textContent = `En nog ${files.length - shown.length} frames. Het rapport in de bestemmingsmap bevat de volledige lijst.`;
    movedList.appendChild(li);
  }
  if (moved === 0) {
    const li = document.createElement("li");
    li.textContent = "Geen frames verplaatst.";
    movedList.appendChild(li);
  }
}

function applyJob(data) {
  if (typeof data.startFrames === "number") startCount.textContent = String(data.startFrames);
  if (typeof data.moved === "number") movedCount.textContent = String(data.moved);
  if (typeof data.kept === "number") keptCount.textContent = String(data.kept);
  if (typeof data.outside === "number") outsideCount.textContent = String(data.outside);
  const bits = [];
  if (typeof data.unreadable === "number" && data.unreadable) bits.push(`niet leesbaar ${data.unreadable}`);
  if (typeof data.moveFailed === "number" && data.moveFailed) bits.push(`mislukt ${data.moveFailed}`);
  if (data.cancelled) bits.push("afgebroken");
  extraCounts.textContent = bits.join(" · ");
  if (data.total) {
    progressWrap.hidden = false;
    const ratio = data.total ? (data.processed / data.total) * 100 : 0;
    progressBar.style.width = `${ratio}%`;
    progressText.textContent = `${data.processed} / ${data.total}`;
  }
  if (data.decisions) {
    state.decisions = new Map(data.decisions.map((item) => [item.name, item]));
    showVerdict();
  }
  if (data.frames) {
    state.frames = data.frames;
    frameSlider.max = String(Math.max(0, state.frames.length - 1));
    if (state.index >= state.frames.length) state.index = Math.max(0, state.frames.length - 1);
    if (state.frames.length) showFrame(state.index);
    else {
      frame.hidden = true;
      empty.hidden = false;
      frameMeta.textContent = "Alle getoonde frames zijn verplaatst of de map is leeg.";
    }
  }
  if (data.movedFiles) renderMoved(data.movedFiles, data.moved);
}

async function pollJob() {
  const data = await api("/api/job");
  applyJob(data);
  if (data.error) {
    setStatus(data.error, true);
    finishRun();
    return;
  }
  if (data.running) {
    window.setTimeout(pollJob, 250);
    return;
  }
  if (data.done) {
    const moved = data.moved == null ? 0 : data.moved;
    const found = data.startFrames == null ? 0 : data.startFrames;
    setStatus(`Klaar. ${found} startframes gevonden, ${moved} verplaatst.`);
    finishRun();
  }
}

function finishRun() {
  scanButton.disabled = state.frames.length === 0;
  restoreButton.disabled = false;
  document.querySelector("#renameFrames").disabled = false;
  cancelButton.hidden = true;
  document.querySelector("#openFolder").disabled = false;
  updateBatchButton();
}

async function startScan(skipConfirm) {
  const item = state.frames.find((frameInfo) => frameInfo.name === state.referenceName) || currentFrame();
  if (!item) {
    setStatus("Kies eerst een referentieframe.", true);
    return;
  }
  const move = doMove.checked;
  const destination = destPath.value.trim();
  if (move && !destination) {
    setStatus("Kies een bestemmingsmap.", true);
    return;
  }
  if (move && destination === sourcePath.value.trim()) {
    setStatus("De bestemmingsmap mag niet dezelfde map zijn als de bronmap.", true);
    return;
  }
  if (move && !skipConfirm) {
    const allowance = allowancePixels();
    const agreed = window.confirm(
      `Pixelafwijking: ${allowance} px.\nFrames met een grotere afwijking gaan naar\n${destination}\n\nZe verdwijnen uit de bronmap.`
    );
    if (!agreed) return;
  }
  scanButton.disabled = true;
  restoreButton.disabled = true;
  document.querySelector("#renameFrames").disabled = true;
  cancelButton.hidden = false;
  document.querySelector("#openFolder").disabled = true;
  progressWrap.hidden = false;
  progressBar.style.width = "0%";
  setStatus(move ? "Bezig met meten en verplaatsen…" : "Bezig met meten…");
  try {
    await api("/api/scan", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        referenceName: item.name,
        lineY: state.lineY,
        topLineY: state.topLineY,
        tolerance: Number(toleranceInput.value),
        sensitivity: Number(sensitivityInput.value),
        destination,
        move,
        perforationMode: state.perforationMode,
        perforationRegion: state.perforationRegion,
      }),
    });
    pollJob();
  } catch (error) {
    setStatus(error.message, true);
    finishRun();
  }
}

async function restoreFrames() {
  const source = sourcePath.value.trim();
  const destination = destPath.value.trim();
  if (!source || !destination) {
    setStatus("Kies de bronmap en de bestemmingsmap.", true);
    return;
  }
  if (source === destination) {
    setStatus("De bestemmingsmap mag niet dezelfde map zijn als de bronmap.", true);
    return;
  }
  const agreed = window.confirm(
    `Frames uit\n${destination}\nterugzetten naar\n${source}\n\nHet rapport in de bestemmingsmap wordt verwijderd.`
  );
  if (!agreed) return;
  restoreButton.disabled = true;
  setStatus("Frames terugzetten…");
  try {
    const data = await api("/api/restore", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ source, destination }),
    });
    state.decisions = new Map();
    renderMoved([], 0);
    progressWrap.hidden = true;
    progressBar.style.width = "0%";
    progressText.textContent = "";
    await openFolder(source, true);
    movedCount.textContent = "0";
    const blocked = data.blocked ? ` ${data.blocked} stonden al in de bronmap.` : "";
    const report = data.reportRemoved ? " Het rapport is verwijderd." : "";
    setStatus(`${data.restored} frames teruggezet.${blocked}${report}`);
  } finally {
    restoreButton.disabled = false;
  }
}

async function renameFrames() {
  const source = sourcePath.value.trim();
  if (!source) {
    setStatus("Kies eerst de bronmap.", true);
    return;
  }
  const prefix = document.querySelector("#renamePrefix").value.trim() || "Frame";
  const agreed = window.confirm(
    `De frames die in de bronmap blijven, worden hernoemd naar ${prefix} en opnieuw genummerd.\n\n${source}\n\nFrames in de bestemmingsmap houden hun oude naam. Dit gebeurt niet vanzelf en kan niet ongedaan worden gemaakt.`
  );
  if (!agreed) return;
  const button = document.querySelector("#renameFrames");
  button.disabled = true;
  setStatus("Frames hernoemen…");
  try {
    const data = await api("/api/rename", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        source,
        prefix,
        referenceName: state.referenceName,
      }),
    });
    const pairs = new Map((data.names || []).map((item) => [item.from, item.to]));
    if (pairs.has(state.referenceName)) state.referenceName = pairs.get(state.referenceName);
    for (const range of state.ranges) {
      if (pairs.has(range.referenceName)) range.referenceName = pairs.get(range.referenceName);
    }
    await openFolder(source, true);
    saveSettings();
    setStatus(data.renamed
      ? `${data.renamed} frames hernoemd naar ${data.prefix}.`
      : "De frames hadden die namen al.");
  } finally {
    button.disabled = false;
  }
}

async function loadDemo(thenScan) {
  setStatus("Voorbeeldreeks maken…");
  const data = await api("/api/demo", { method: "POST" });
  state.destAuto = true;
  state.lineTouched = true;
  state.lineY = data.lineY;
  state.topLineY = null;
  state.topTouched = false;
  refreshTopControls();
  applyFolder(data, true);
  toleranceInput.value = String(data.tolerance);
  state.referenceName = data.referenceName;
  updateReferenceLabel();
  setLine(data.lineY);
  setStatus(`Voorbeeld staat in ${data.folder}. Drie frames horen buiten de tolerantie te vallen.`);
  if (thenScan) {
    await new Promise((resolve) => window.setTimeout(resolve, 400));
    await startScan(true);
  }
}

function imageRow(event) {
  const rect = frame.getBoundingClientRect();
  if (!rect.height || !state.height) return null;
  const ratio = (event.clientY - rect.top) / rect.height;
  return Math.round(ratio * state.height);
}

function imagePoint(event) {
  const rect = frame.getBoundingClientRect();
  if (!rect.width || !rect.height || !state.width || !state.height) return null;
  const x = Math.round(((event.clientX - rect.left) / rect.width) * state.width);
  const y = Math.round(((event.clientY - rect.top) / rect.height) * state.height);
  return {
    x: Math.min(state.width, Math.max(0, x)),
    y: Math.min(state.height, Math.max(0, y)),
  };
}

function eventLine(event) {
  const row = imageRow(event);
  if (row == null) return;
  if (state.dragTarget === "top") setTopLine(row);
  else setLine(row);
}

viewer.addEventListener("pointerdown", (event) => {
  if (frame.hidden || event.button > 0) return;
  event.preventDefault();
  if (state.armRegion) {
    const point = imagePoint(event);
    if (!point) return;
    state.dragTarget = "region";
    state.regionDrag = { left: point.x, right: point.x, top: point.y, bottom: point.y };
    state.dragging = true;
    viewer.setPointerCapture(event.pointerId);
    placeRegion();
    return;
  }
  const row = imageRow(event);
  state.dragTarget = "frame";
  if (state.topLineY != null && row != null && Math.abs(row - state.topLineY) < Math.abs(row - state.lineY)) {
    state.dragTarget = "top";
  }
  state.dragging = true;
  viewer.setPointerCapture(event.pointerId);
  eventLine(event);
});
frame.addEventListener("dragstart", (event) => event.preventDefault());
viewer.addEventListener("pointermove", (event) => {
  if (!state.dragging) return;
  if (state.dragTarget === "region" && state.regionDrag) {
    const point = imagePoint(event);
    if (!point) return;
    state.regionDrag.right = point.x;
    state.regionDrag.bottom = point.y;
    placeRegion();
    return;
  }
  eventLine(event);
});
viewer.addEventListener("pointerup", () => {
  if (!state.dragging) return;
  state.dragging = false;
  if (state.dragTarget === "region") {
    const drawn = normalizeRegion(state.regionDrag);
    state.regionDrag = null;
    state.armRegion = false;
    viewer.classList.remove("arm-region");
    drawRegion.textContent = "Gebied tekenen";
    if (!drawn) {
      placeRegion();
      setStatus("Het vak is te klein. Sleep een vak rond de perforatie.", true);
      return;
    }
    setRegion(drawn);
    setStatus("Perforatiegebied gezet. Een gat daarbinnen blijft, een gat daarbuiten gaat weg.");
    return;
  }
  saveSettings();
});
viewer.addEventListener("pointercancel", () => {
  state.dragging = false;
  state.regionDrag = null;
  placeRegion();
});

function updateSensitivityLabel() {
  sensitivityValue.textContent = String(sensitivityInput.value);
}

lineInput.addEventListener("input", () => setLine(Number(lineInput.value)));
topInput.addEventListener("input", () => setTopLine(Number(topInput.value)));
placeTop.addEventListener("click", () => {
  if (state.topLineY != null) {
    clearTopLine();
    return;
  }
  setTopLine(Math.round((state.height || 200) * 0.05));
});
toleranceInput.addEventListener("input", () => {
  placeGuides();
  scheduleSave();
});
updateCutoff();
sensitivityInput.addEventListener("input", () => {
  updateSensitivityLabel();
  refreshSummaries();
  scheduleSave();
});
document.querySelectorAll("#perforationModes button").forEach((button) => {
  button.addEventListener("click", () => applyMode(button.dataset.mode));
});
drawRegion.addEventListener("click", () => {
  state.armRegion = !state.armRegion;
  viewer.classList.toggle("arm-region", state.armRegion);
  drawRegion.textContent = state.armRegion ? "Tekenen…" : "Gebied tekenen";
  setStatus(state.armRegion ? "Sleep een vak rond de perforatie op een goed frame." : "");
});
function renderPresets() {
  const list = document.querySelector("#presetList");
  list.replaceChildren();
  for (const preset of state.regionPresets) {
    const li = document.createElement("li");
    if (preset.id === state.editingPresetId) li.className = "editing";
    const text = document.createElement("span");
    const pixels = regionLabel(preset.region);
    text.textContent = preset.name === pixels ? preset.name : `${preset.name} · ${pixels}`;
    const loadButton = document.createElement("button");
    loadButton.type = "button";
    loadButton.className = "tone-green";
    loadButton.textContent = "Laden";
    loadButton.addEventListener("click", () => loadPreset(preset.id, false));
    const editButton = document.createElement("button");
    editButton.type = "button";
    editButton.className = "tone-yellow";
    editButton.textContent = "Bewerken";
    editButton.addEventListener("click", () => loadPreset(preset.id, true));
    const removeButton = document.createElement("button");
    removeButton.type = "button";
    removeButton.className = "tone-red";
    removeButton.textContent = "Wissen";
    removeButton.addEventListener("click", () => {
      state.regionPresets = state.regionPresets.filter((item) => item.id !== preset.id);
      if (state.editingPresetId === preset.id) {
        state.editingPresetId = null;
        savePresetButton.textContent = "Preset bewaren";
      }
      renderPresets();
      saveSettings();
    });
    li.append(text, loadButton, editButton, removeButton);
    list.appendChild(li);
  }
  const picker = document.querySelector("#presetPicker");
  const selected = picker.value;
  picker.replaceChildren();
  const empty = document.createElement("option");
  empty.value = "";
  empty.textContent = state.regionPresets.length ? "Kies een preset" : "Nog geen presets";
  picker.appendChild(empty);
  for (const preset of state.regionPresets) {
    const option = document.createElement("option");
    option.value = preset.id;
    const pixels = regionLabel(preset.region);
    option.textContent = preset.name === pixels ? preset.name : `${preset.name} · ${pixels}`;
    picker.appendChild(option);
  }
  if ([...picker.options].some((option) => option.value === selected)) picker.value = selected;
}

function loadPreset(id, edit) {
  const preset = state.regionPresets.find((item) => item.id === id);
  if (!preset) return;
  setRegion(preset.region);
  state.editingPresetId = edit ? id : null;
  const pixels = regionLabel(preset.region);
  presetName.value = edit && preset.name !== pixels ? preset.name : "";
  savePresetButton.textContent = edit ? "Preset bijwerken" : "Preset bewaren";
  renderPresets();
  document.querySelector("#presetPicker").value = id;
  document.querySelector("#panelPerforations").open = true;
  setStatus(edit
    ? `Preset ${preset.name} geladen om bij te stellen.`
    : `Preset ${preset.name} geladen als begin. Pas het vak aan en bewaar het als een nieuwe preset.`);
}

function savePreset() {
  const region = regionFromInputs() || state.perforationRegion;
  if (!region) {
    setStatus("Teken eerst een vak rond de perforatie.", true);
    return;
  }
  const name = presetName.value.trim() || regionLabel(region);
  const current = state.regionPresets.find((item) => item.id === state.editingPresetId);
  if (current) {
    current.name = name;
    current.region = region;
    setRegion(region);
    renderPresets();
    saveSettings();
    setStatus(`Preset ${name} bijgewerkt.`);
    return;
  }
  const preset = { id: String(Date.now()), name, region };
  state.regionPresets.push(preset);
  state.editingPresetId = preset.id;
  savePresetButton.textContent = "Preset bijwerken";
  renderPresets();
  saveSettings();
  setStatus(`Preset ${name} bewaard.`);
}

savePresetButton.addEventListener("click", savePreset);
document.querySelector("#loadPresetButton").addEventListener("click", () => {
  const id = document.querySelector("#presetPicker").value;
  if (!id) {
    setStatus("Kies eerst een bewaard perforatievak.", true);
    return;
  }
  loadPreset(id, false);
});
document.querySelector("#newPreset").addEventListener("click", () => {
  state.editingPresetId = null;
  presetName.value = "";
  savePresetButton.textContent = "Preset bewaren";
  renderPresets();
  setStatus("Nieuw vak. De huidige pixels blijven staan als beginwaarde.");
});
document.querySelectorAll("details.panel").forEach((panel) => {
  panel.addEventListener("toggle", () => {
    refreshSummaries();
    fitLayout();
    scheduleSave();
  });
});
const splitHandle = document.querySelector("#split");
splitHandle.addEventListener("pointerdown", (event) => {
  if (event.button > 0) return;
  try { splitHandle.setPointerCapture(event.pointerId); } catch (_error) { /* synthetic events have no capture */ }
  const move = (ev) => {
    const main = document.querySelector("main");
    const rect = main.getBoundingClientRect();
    const styles = getComputedStyle(main);
    const inner = rect.width - parseFloat(styles.paddingLeft) - parseFloat(styles.paddingRight);
    const fromRight = rect.right - parseFloat(styles.paddingRight) - ev.clientX;
    const width = clampControls(fromRight, inner);
    state.panelRatio = width / inner;
    fitLayout();
  };
  const stop = () => {
    splitHandle.removeEventListener("pointermove", move);
    splitHandle.removeEventListener("pointerup", stop);
    scheduleSave();
  };
  splitHandle.addEventListener("pointermove", move);
  splitHandle.addEventListener("pointerup", stop);
});
splitHandle.addEventListener("dblclick", () => {
  state.panelRatio = null;
  fitLayout();
  scheduleSave();
});
splitHandle.addEventListener("keydown", (event) => {
  if (event.key !== "ArrowLeft" && event.key !== "ArrowRight") return;
  const inner = workspaceWidth();
  const currentWidth = document.querySelector(".controls").getBoundingClientRect().width;
  const delta = event.key === "ArrowLeft" ? 48 : -48;
  state.panelRatio = clampControls(currentWidth + delta, inner) / inner;
  fitLayout();
  scheduleSave();
});
sourcePath.addEventListener("input", refreshSummaries);

document.querySelector("#clearRegion").addEventListener("click", () => {
  state.armRegion = false;
  state.regionDrag = null;
  viewer.classList.remove("arm-region");
  drawRegion.textContent = "Gebied tekenen";
  setRegion(null);
  setStatus("Perforatiegebied gewist. De pixelafwijking is weer de grens.");
});
[regionLeft, regionRight, regionTop, regionBottom].forEach((input) => {
  input.addEventListener("change", () => {
    const next = regionFromInputs();
    if (!next && [regionLeft, regionRight, regionTop, regionBottom].some((field) => field.value.trim() !== "")) {
      setStatus("Vul links, rechts, boven en onder in. Het vak moet minstens 4 px breed en hoog zijn.", true);
      return;
    }
    setRegion(next);
    if (next) setStatus("Perforatiegebied gezet. Een gat daarbinnen blijft, een gat daarbuiten gaat weg.");
  });
});
window.addEventListener("resize", fitLayout);

frameSlider.addEventListener("input", () => showFrame(Number(frameSlider.value)));
document.querySelector("#prevFrame").addEventListener("click", () => showFrame(state.index - 1));
document.querySelector("#nextFrame").addEventListener("click", () => showFrame(state.index + 1));
frameUp.addEventListener("click", () => showFrame(state.index - 1));
frameDown.addEventListener("click", () => showFrame(state.index + 1));
frameNumber.addEventListener("change", () => {
  const number = Number(frameNumber.value);
  if (!Number.isFinite(number)) return;
  showFrame(number - 1);
});
document.addEventListener("keydown", (event) => {
  if (event.target.matches("input") || document.querySelector("#modal").hidden === false) return;
  if (event.key === "ArrowLeft") showFrame(state.index - 1);
  if (event.key === "ArrowRight") showFrame(state.index + 1);
});

document.querySelector("#useReference").addEventListener("click", () => {
  const item = currentFrame();
  if (!item) return;
  state.referenceName = item.name;
  updateReferenceLabel();
  saveSettings();
  setStatus(`Referentie is ${item.name}. De lijn op ${visibleLine()} px geldt voor de hele map.`);
});

destPath.addEventListener("input", () => {
  state.destAuto = false;
  scheduleSave();
});
fixedFolder.addEventListener("change", () => {
  if (fixedFolder.checked) {
    state.destAuto = false;
  } else if (sourcePath.value.trim()) {
    state.destAuto = true;
    destPath.value = defaultDestination(sourcePath.value.trim());
  }
  saveSettings();
});

document.querySelector("#openFolder").addEventListener("click", async () => {
  try {
    await openFolder(sourcePath.value.trim(), true);
  } catch (error) {
    setStatus(error.message, true);
  }
});

doMove.addEventListener("change", () => {
  scanButton.textContent = doMove.checked ? "Detecteer en verplaats" : "Alleen detecteren";
  saveSettings();
});

scanButton.addEventListener("click", () => startScan(false));
cancelButton.addEventListener("click", async () => {
  await api("/api/cancel", { method: "POST" });
  setStatus("Stoppen na het huidige frame…");
});
restoreButton.addEventListener("click", () => restoreFrames().catch((error) => setStatus(error.message, true)));
document.querySelector("#renameFrames").addEventListener("click", () => renameFrames().catch((error) => setStatus(error.message, true)));
document.querySelector("#renamePrefix").addEventListener("change", scheduleSave);
document.querySelector("#demo").addEventListener("click", () => loadDemo(false).catch((error) => setStatus(error.message, true)));
function openToolWindow(page, windowName) {
  const source = sourcePath.value.trim();
  if (!source) {
    setStatus("Kies eerst de map met juiste frames.", true);
    return;
  }
  const destination = destPath.value.trim() || defaultDestination(source);
  const url = `/${page}?source=${encodeURIComponent(source)}&destination=${encodeURIComponent(destination)}`;
  const opened = window.open(url, windowName, "popup,width=1280,height=860");
  if (!opened) setStatus("De browser blokkeerde het venster.", true);
  else setStatus("");
}
document.querySelector("#openOverview").addEventListener("click", () => {
  openToolWindow("overzicht.html", "framepositie-overzicht");
});
document.querySelector("#openLog").addEventListener("click", () => {
  openToolWindow("log.html", "framepositie-log");
});
window.addEventListener("message", (event) => {
  if (event.origin !== window.location.origin) return;
  if (!event.data || event.data.type !== "framepositie-transfer") return;
  const source = sourcePath.value.trim();
  if (!source) return;
  openFolder(source, true).catch((error) => setStatus(error.message, true));
});

const rangeFrom = document.querySelector("#rangeFrom");
const rangeTo = document.querySelector("#rangeTo");
const saveRangeButton = document.querySelector("#saveRange");
const runBatchButton = document.querySelector("#runBatch");

function rangesForFolder() {
  const folder = sourcePath.value.trim();
  return state.ranges.filter((range) => range.folder === folder);
}

function updateBatchButton() {
  runBatchButton.disabled = !rangesForFolder().some((range) => range.selected !== false) || state.frames.length === 0;
}

function clearRangeEdit() {
  state.editingId = null;
  saveRangeButton.textContent = "Range toevoegen";
}

function renderRanges() {
  const list = document.querySelector("#rangeList");
  list.replaceChildren();
  for (const range of rangesForFolder()) {
    const li = document.createElement("li");
    if (range.id === state.editingId) li.classList.add("editing");
    const label = document.createElement("label");
    const box = document.createElement("input");
    box.type = "checkbox";
    box.checked = range.selected !== false;
    box.addEventListener("change", () => {
      range.selected = box.checked;
      updateBatchButton();
      scheduleSave();
    });
    const text = document.createElement("span");
    const modeLabel = MODE_PRESETS[range.perforationMode] ? range.perforationMode : "";
    text.textContent = `${range.fromFrame}–${range.toFrame}${modeLabel ? ` · ${modeLabel}` : ""} · gevoeligheid ${range.sensitivity} · afwijking ${range.tolerance} px`;
    label.append(box, text);
    const loadButton = document.createElement("button");
    loadButton.type = "button";
    loadButton.className = "tone-green";
    loadButton.textContent = "Laden";
    loadButton.addEventListener("click", () => loadRange(range.id));
    const removeButton = document.createElement("button");
    removeButton.type = "button";
    removeButton.className = "tone-red";
    removeButton.textContent = "Wissen";
    removeButton.addEventListener("click", () => {
      state.ranges = state.ranges.filter((item) => item.id !== range.id);
      if (state.editingId === range.id) clearRangeEdit();
      renderRanges();
      saveSettings();
    });
    li.append(label, loadButton, removeButton);
    list.appendChild(li);
  }
  updateBatchButton();
  refreshSummaries();
}

function currentRangeSettings() {
  const fromFrame = Math.round(Number(rangeFrom.value));
  const toFrame = Math.round(Number(rangeTo.value));
  if (!state.frames.length) throw new Error("Open eerst een map.");
  if (!Number.isFinite(fromFrame) || !Number.isFinite(toFrame) || fromFrame < 1 || toFrame < fromFrame || toFrame > state.frames.length) {
    throw new Error(`Kies een range van 1 tot ${state.frames.length}.`);
  }
  if (!state.referenceName) throw new Error("Kies eerst een referentieframe.");
  return {
    id: state.editingId || String(Date.now()),
    folder: sourcePath.value.trim(),
    fromFrame,
    toFrame,
    referenceName: state.referenceName,
    lineY: state.lineY,
    topLineY: state.topLineY,
    tolerance: allowancePixels(),
    searchRadius: 0,
    sensitivity: Math.max(0, Math.min(100, Math.round(Number(sensitivityInput.value) || 0))),
    perforationMode: state.perforationMode,
    perforationRegion: state.perforationRegion,
    selected: true,
  };
}

function loadRange(id) {
  const range = state.ranges.find((item) => item.id === id);
  if (!range) return;
  state.editingId = id;
  rangeFrom.value = String(range.fromFrame);
  rangeTo.value = String(range.toFrame);
  toleranceInput.value = String(range.tolerance);
  sensitivityInput.value = String(range.sensitivity);
  updateSensitivityLabel();
  state.referenceName = range.referenceName;
  updateReferenceLabel();
  setLine(range.lineY);
  if (typeof range.topLineY === "number") setTopLine(range.topLineY);
  else clearTopLine();
  if (MODE_PRESETS[range.perforationMode]) showMode(range.perforationMode);
  setRegion(range.perforationRegion || null, false);
  saveRangeButton.textContent = "Range bijwerken";
  renderRanges();
  showFrame(range.fromFrame - 1);
  setStatus(`Range ${range.fromFrame}–${range.toFrame} geladen. Pas de instellingen aan en kies Range bijwerken.`);
}

saveRangeButton.addEventListener("click", () => {
  try {
    const next = currentRangeSettings();
    const index = state.ranges.findIndex((item) => item.id === next.id);
    if (index >= 0) {
      next.selected = state.ranges[index].selected !== false;
      state.ranges[index] = next;
    } else {
      state.ranges.push(next);
      state.editingId = next.id;
      saveRangeButton.textContent = "Range bijwerken";
    }
    renderRanges();
    saveSettings();
    setStatus(`Range ${next.fromFrame}–${next.toFrame} bewaard met gevoeligheid ${next.sensitivity}.`);
  } catch (error) {
    setStatus(error.message, true);
  }
});

document.querySelector("#newRange").addEventListener("click", () => {
  clearRangeEdit();
  renderRanges();
  setStatus("Nieuwe range. Kies van en tot, en daarna Range toevoegen.");
});

async function runBatch(skipConfirm) {
  const chosen = rangesForFolder().filter((range) => range.selected !== false);
  if (!chosen.length) {
    setStatus("Selecteer minstens één range.", true);
    return;
  }
  const move = doMove.checked;
  const destination = destPath.value.trim();
  if (move && !destination) {
    setStatus("Kies een bestemmingsmap.", true);
    return;
  }
  if (move && destination === sourcePath.value.trim()) {
    setStatus("De bestemmingsmap mag niet dezelfde map zijn als de bronmap.", true);
    return;
  }
  if (move && !skipConfirm) {
    const lines = chosen.map((range) => `${range.fromFrame}–${range.toFrame} · gevoeligheid ${range.sensitivity} · afwijking ${range.tolerance} px`);
    const agreed = window.confirm(
      `Batch van ${chosen.length} ${chosen.length === 1 ? "range" : "ranges"}:\n${lines.join("\n")}\n\nElke range houdt zijn eigen instellingen.\nFrames boven de afwijking van hun range gaan naar\n${destination}`
    );
    if (!agreed) return;
  }
  scanButton.disabled = true;
  restoreButton.disabled = true;
  document.querySelector("#renameFrames").disabled = true;
  runBatchButton.disabled = true;
  cancelButton.hidden = false;
  document.querySelector("#openFolder").disabled = true;
  progressWrap.hidden = false;
  progressBar.style.width = "0%";
  setStatus(move ? "Batch is bezig…" : "Batch meet zonder te verplaatsen…");
  try {
    await api("/api/batch", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({
        destination,
        move,
        perforationMode: state.perforationMode,
        perforationRegion: state.perforationRegion,
        ranges: chosen,
      }),
    });
    pollJob();
  } catch (error) {
    setStatus(error.message, true);
    finishRun();
  }
}

runBatchButton.addEventListener("click", () => runBatch(false));

const modal = document.querySelector("#modal");
const browseList = document.querySelector("#browseList");

async function browse(path) {
  const opening = state.browseTarget === "project-open";
  const saving = state.browseTarget === "project-save";
  const fileQuery = opening ? "&files=project" : "";
  const data = await api(`/api/browse?path=${encodeURIComponent(path)}${fileQuery}`);
  state.browsePath = data.path;
  state.browseParent = data.parent;
  document.querySelector("#browsePath").textContent = data.path;
  document.querySelector("#browseCount").textContent = opening
    ? "Kies een projectbestand"
    : saving
      ? "Kies de map waarin het project bewaard wordt"
      : `${data.imageCount} filmframes in deze map`;
  document.querySelector("#projectSaveName").hidden = !saving;
  document.querySelector("#browseUse").hidden = opening;
  document.querySelector("#browseUse").textContent = saving ? "Hier bewaren" : "Deze map gebruiken";
  const driveRow = document.querySelector("#driveRow");
  driveRow.replaceChildren();
  for (const drive of data.drives || []) {
    const button = document.createElement("button");
    button.type = "button";
    button.textContent = driveLabel(drive);
    button.className = drive === data.drive ? "active" : "";
    button.addEventListener("click", () => browse(drive).catch((error) => setStatus(error.message, true)));
    driveRow.appendChild(button);
  }
  document.querySelector("#driveLabel").hidden = !(data.drives || []).length;
  browseList.replaceChildren();
  for (const name of data.dirs) {
    const li = document.createElement("li");
    const button = document.createElement("button");
    button.type = "button";
    button.textContent = name;
    button.addEventListener("click", () => browse(joinPath(data.path, name)));
    li.appendChild(button);
    browseList.appendChild(li);
  }
  for (const name of data.files || []) {
    const li = document.createElement("li");
    const button = document.createElement("button");
    button.type = "button";
    button.className = "project-file";
    button.textContent = name;
    button.addEventListener("click", () => {
      openProjectFile(joinPath(data.path, name)).catch((error) => setStatus(error.message, true));
    });
    li.appendChild(button);
    browseList.appendChild(li);
  }
}

function driveLabel(drive) {
  const text = String(drive).replace(/[\\/]+$/, "");
  return text || "/";
}

function openBrowse(target) {
  state.browseTarget = target;
  modal.hidden = false;
  const titles = {
    dest: "Bestemmingsmap kiezen",
    source: "Frames-map kiezen",
    "project-open": "Project laden",
    "project-save": "Project bewaren",
  };
  document.querySelector("#browseTitle").textContent = titles[target] || "Map kiezen";
  if (target === "project-save") {
    document.querySelector("#projectSaveInput").value = projectNameInput.value.trim();
  }
  const start = target === "dest"
    ? destPath.value
    : target === "project-save" && state.projectPath
      ? parentPath(state.projectPath)
      : target === "project-open" && state.projectPath
        ? parentPath(state.projectPath)
        : sourcePath.value;
  browse(start || ".").catch((error) => setStatus(error.message, true));
}

document.querySelector("#browseSource").addEventListener("click", () => openBrowse("source"));
document.querySelector("#browseDest").addEventListener("click", () => openBrowse("dest"));
document.querySelector("#browseClose").addEventListener("click", () => {
  modal.hidden = true;
});
document.querySelector("#browseUp").addEventListener("click", () => {
  if (state.browseParent) browse(state.browseParent).catch((error) => setStatus(error.message, true));
});
document.querySelector("#browseUse").addEventListener("click", async () => {
  if (state.browseTarget === "project-save") {
    const name = document.querySelector("#projectSaveInput").value.trim() || projectNameInput.value.trim();
    if (!name) {
      setStatus("Geef het project een naam.", true);
      return;
    }
    projectNameInput.value = name;
    try {
      await writeProject(state.browsePath, name);
      modal.hidden = true;
    } catch (error) {
      setStatus(error.message, true);
    }
    return;
  }
  modal.hidden = true;
  if (state.browseTarget === "dest") {
    state.destAuto = false;
    destPath.value = state.browsePath;
    if (fixedFolder.checked) saveSettings();
    return;
  }
  sourcePath.value = state.browsePath;
  try {
    await openFolder(state.browsePath, true);
  } catch (error) {
    setStatus(error.message, true);
  }
});

window.addEventListener("beforeunload", () => {
  if (!state.settingsReady) return;
  const body = JSON.stringify(settingsPayload());
  if (navigator.sendBeacon) {
    navigator.sendBeacon("/api/settings", new Blob([body], { type: "application/json" }));
  }
});

fitLayout();

const query = new URLSearchParams(window.location.search);
api("/api/health").then((data) => {
  if (data.version) document.querySelector("#version").textContent = data.version;
}).catch(() => {});

function confirmDiscard() {
  if (!state.projectDirty) return true;
  return window.confirm("Dit project is nog niet bewaard. Doorgaan zonder te bewaren? Het laatst bewaarde bestand blijft staan.");
}

async function writeProject(directory, name) {
  const data = await api("/api/project/save", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ directory, name, settings: settingsPayload() }),
  });
  state.projectPath = data.path;
  state.projectName = data.name;
  projectNameInput.value = data.name;
  state.projectDirty = false;
  refreshProjectLabel();
  setStatus(`Project ${data.name} bewaard.`);
  return data;
}

async function saveProject() {
  const name = projectNameInput.value.trim();
  if (!name) {
    setStatus("Geef het project een naam.", true);
    projectNameInput.focus();
    return;
  }
  if (state.projectPath && name === state.projectName) {
    await writeProject(parentPath(state.projectPath), name);
    return;
  }
  openBrowse("project-save");
}

async function resetProject(message) {
  const data = await api("/api/project/close", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: "{}",
  });
  await applyStoredSettings(data);
  setFrames([], 0);
  startCount.textContent = "—";
  frameMeta.textContent = "Geen frames geladen.";
  empty.textContent = "Open een map om het eerste frame te zien.";
  state.projectDirty = false;
  setStatus(message);
}

async function openProjectFile(path) {
  if (!confirmDiscard()) return;
  const data = await api("/api/project/open", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ path }),
  });
  await applyStoredSettings(data.settings);
  state.settingsReady = true;
  modal.hidden = true;
  if (data.settings.sourcePath) await openFolder(data.settings.sourcePath, true);
  else setFrames([], 0);
  state.projectDirty = false;
  setStatus(`Project ${data.name} geopend. Alle instellingen zijn teruggezet.`);
}

projectNameInput.addEventListener("input", () => {
  refreshProjectLabel();
  scheduleSave();
});
document.querySelector("#projectSave").addEventListener("click", () => {
  saveProject().catch((error) => setStatus(error.message, true));
});
document.querySelector("#projectOpen").addEventListener("click", () => openBrowse("project-open"));
document.querySelector("#projectNew").addEventListener("click", () => {
  if (!confirmDiscard()) return;
  resetProject("Nieuw project. Geef een naam en kies Bewaren.").catch((error) => setStatus(error.message, true));
});
document.querySelector("#projectClose").addEventListener("click", () => {
  if (!state.projectPath && !sourcePath.value.trim() && !state.projectDirty) {
    setStatus("Er is geen project geopend.");
    return;
  }
  if (!confirmDiscard()) return;
  resetProject("Project gesloten.").catch((error) => setStatus(error.message, true));
});

api("/api/settings").then(async (data) => {
  await applyStoredSettings(data);
  state.settingsReady = true;
  state.projectDirty = false;
  if (query.has("demo")) {
    return loadDemo(query.get("demo") === "scan");
  }
  if (data.sourcePath) {
    await openFolder(data.sourcePath, true);
    state.projectDirty = false;
  }
  fitLayout();
  return null;
}).catch((error) => setStatus(error.message, true));
