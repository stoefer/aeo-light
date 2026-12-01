const params = new URLSearchParams(window.location.search);
const folders = {
  kept: params.get("source") || "",
  rejected: params.get("destination") || "",
};
const selected = { kept: new Set(), rejected: new Set() };
const thumbSize = document.querySelector("#thumbSize");
const thumbSizeLabel = document.querySelector("#thumbSizeLabel");
const status = document.querySelector("#status");
let thumbWidth = Number(localStorage.getItem("framepositie-thumb-size")) || 128;
if (thumbWidth < 64 || thumbWidth > 512 || thumbWidth % 32 !== 0) thumbWidth = 128;
thumbSize.value = String(thumbWidth);

function setStatus(message, isError) {
  status.textContent = message || "";
  status.classList.toggle("error", Boolean(isError));
}

function sizeLabel() {
  thumbSizeLabel.textContent = `${thumbWidth} px breed`;
  document.documentElement.style.setProperty("--thumb", `${thumbWidth}px`);
}

async function readJson(url, options) {
  const response = await fetch(url, options);
  const data = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(data.error || "Het overzicht kon niet geladen worden.");
  return data;
}

function thumbUrl(folder, name) {
  const query = new URLSearchParams({ path: folder, name, size: String(thumbWidth) });
  return `/api/thumb?${query}`;
}

function renderPane(kind, names) {
  const grid = document.querySelector(kind === "kept" ? "#keptGrid" : "#rejectedGrid");
  const count = document.querySelector(kind === "kept" ? "#keptCount" : "#rejectedCount");
  const folder = folders[kind];
  count.textContent = folder ? `(${names.length})` : "";
  grid.replaceChildren();
  if (!folder) {
    const note = document.createElement("p");
    note.className = "empty-note";
    note.textContent = "Geen map gekozen.";
    grid.append(note);
    return;
  }
  if (!names.length) {
    const note = document.createElement("p");
    note.className = "empty-note";
    note.textContent = "Geen frames in deze map.";
    grid.append(note);
    return;
  }
  const known = new Set(names);
  selected[kind].forEach((name) => {
    if (!known.has(name)) selected[kind].delete(name);
  });
  for (const name of names) {
    const button = document.createElement("button");
    button.type = "button";
    button.className = "card";
    button.dataset.name = name;
    button.dataset.kind = kind;
    if (selected[kind].has(name)) button.classList.add("selected");
    button.title = name;
    const image = document.createElement("img");
    image.alt = "";
    image.dataset.src = thumbUrl(folder, name);
    const caption = document.createElement("span");
    caption.textContent = name;
    button.append(image, caption);
    button.addEventListener("click", (event) => toggle(kind, name, button, event.shiftKey));
    grid.append(button);
  }
  observe(grid);
  refreshButtons();
}

function toggle(kind, name, button, shift) {
  const grid = button.parentElement;
  const cards = [...grid.querySelectorAll(".card")];
  if (shift && grid.dataset.anchor) {
    const names = cards.map((card) => card.dataset.name);
    const start = names.indexOf(grid.dataset.anchor);
    const end = names.indexOf(name);
    if (start >= 0 && end >= 0) {
      const [from, to] = start < end ? [start, end] : [end, start];
      for (let index = from; index <= to; index += 1) selected[kind].add(names[index]);
    }
  } else if (selected[kind].has(name)) {
    selected[kind].delete(name);
  } else {
    selected[kind].add(name);
  }
  grid.dataset.anchor = name;
  for (const card of cards) card.classList.toggle("selected", selected[kind].has(card.dataset.name));
  refreshButtons();
}

function refreshButtons() {
  document.querySelector("#toRejected").disabled = selected.kept.size === 0;
  document.querySelector("#toKept").disabled = selected.rejected.size === 0;
}

function observe(grid) {
  const images = [...grid.querySelectorAll("img")];
  if (!("IntersectionObserver" in window)) {
    images.forEach((image) => { image.src = image.dataset.src; });
    return;
  }
  const watcher = new IntersectionObserver((entries) => {
    for (const entry of entries) {
      if (!entry.isIntersecting) continue;
      const image = entry.target;
      if (!image.src) image.src = image.dataset.src;
      watcher.unobserve(image);
    }
  }, { root: grid, rootMargin: "400px" });
  images.forEach((image) => watcher.observe(image));
}

async function loadPane(kind) {
  const path = document.querySelector(kind === "kept" ? "#keptPath" : "#rejectedPath");
  path.textContent = folders[kind] || "Nog niet gekozen";
  path.title = folders[kind] || "";
  if (!folders[kind]) {
    renderPane(kind, []);
    return;
  }
  const data = await readJson(`/api/frames?path=${encodeURIComponent(folders[kind])}`);
  renderPane(kind, data.frames || []);
}

async function reload() {
  await Promise.all([loadPane("kept"), loadPane("rejected")]);
}

async function move(fromKind, toKind) {
  const names = [...selected[fromKind]];
  if (!names.length) return;
  const from = folders[fromKind];
  const to = folders[toKind];
  if (!from || !to) {
    setStatus("Beide mappen moeten gekozen zijn.", true);
    return;
  }
  document.querySelector("#toRejected").disabled = true;
  document.querySelector("#toKept").disabled = true;
  try {
    const data = await readJson("/api/transfer", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify({ from, to, names }),
    });
    selected[fromKind].clear();
    const where = toKind === "kept" ? "juiste frames" : "foute frames";
    setStatus(`${data.count} ${data.count === 1 ? "frame" : "frames"} naar ${where}.`);
    if (window.opener) {
      window.opener.postMessage({ type: "framepositie-transfer" }, window.location.origin);
    }
    await reload();
  } catch (error) {
    setStatus(error.message, true);
    refreshButtons();
  }
}

thumbSize.addEventListener("input", () => {
  thumbWidth = Number(thumbSize.value);
  localStorage.setItem("framepositie-thumb-size", String(thumbWidth));
  sizeLabel();
  document.querySelectorAll(".card img").forEach((image) => {
    const card = image.closest(".card");
    const kind = card.dataset.kind;
    image.removeAttribute("src");
    image.dataset.src = thumbUrl(folders[kind], card.dataset.name);
  });
  document.querySelectorAll(".grid").forEach(observe);
});

document.querySelector("#openLog").addEventListener("click", () => {
  const url = `/log.html?source=${encodeURIComponent(folders.kept)}&destination=${encodeURIComponent(folders.rejected)}`;
  const opened = window.open(url, "framepositie-log", "popup,width=1280,height=860");
  if (!opened) setStatus("De browser blokkeerde het logvenster.", true);
});
document.querySelector("#toRejected").addEventListener("click", () => move("kept", "rejected"));
document.querySelector("#toKept").addEventListener("click", () => move("rejected", "kept"));
sizeLabel();
reload().catch((error) => setStatus(error.message, true));
