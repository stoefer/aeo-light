const params = new URLSearchParams(window.location.search);
const folders = {
  source: params.get("source") || "",
  destination: params.get("destination") || "",
};
const roles = { source: "Juiste frames", destination: "Foute frames" };
const fileList = document.querySelector("#fileList");
const fileText = document.querySelector("#fileText");
const fileMeta = document.querySelector("#fileMeta");
const query = document.querySelector("#query");
const status = document.querySelector("#status");
let current = null;
let fullText = "";

function setStatus(message, isError) {
  status.textContent = message || "";
  status.classList.toggle("error", Boolean(isError));
}

async function readJson(url) {
  const response = await fetch(url);
  const data = await response.json().catch(() => ({}));
  if (!response.ok) throw new Error(data.error || "Het logbestand kon niet geladen worden.");
  return data;
}

function formatSize(size) {
  if (size < 1024) return `${size} B`;
  if (size < 1024 * 1024) return `${Math.round(size / 1024)} kB`;
  return `${(size / (1024 * 1024)).toFixed(1)} MB`;
}

function renderFiles(groups) {
  fileList.replaceChildren();
  let count = 0;
  for (const group of groups) {
    const title = document.createElement("h2");
    title.textContent = roles[group.role] || group.role;
    fileList.append(title);
    if (!group.files.length) {
      const empty = document.createElement("p");
      empty.className = "empty";
      empty.textContent = group.path ? "Geen txt- of logbestanden." : "Geen map gekozen.";
      fileList.append(empty);
      continue;
    }
    for (const file of group.files) {
      count += 1;
      const button = document.createElement("button");
      button.type = "button";
      button.dataset.path = group.path;
      button.dataset.name = file.name;
      button.append(file.name);
      const detail = document.createElement("small");
      detail.textContent = formatSize(file.size);
      button.append(detail);
      button.addEventListener("click", () => openFile(group.path, file.name, button));
      fileList.append(button);
    }
  }
  if (!count) {
    setStatus("Nog geen logbestand. Na een scan staat framepositie-rapport.txt bij de foute frames.");
  }
}

function showText() {
  const needle = query.value.trim().toLowerCase();
  if (!needle) {
    fileText.textContent = fullText;
    if (current) fileMeta.textContent = current.label;
    return;
  }
  const lines = fullText.split("\n");
  const matched = lines.filter((line) => line.toLowerCase().includes(needle));
  fileText.textContent = matched.join("\n");
  fileMeta.textContent = `${current ? current.label : ""} · ${matched.length} van ${lines.length} regels`;
}

async function openFile(folder, name, button) {
  fileList.querySelectorAll("button").forEach((item) => item.setAttribute("aria-pressed", "false"));
  button.setAttribute("aria-pressed", "true");
  const data = await readJson(`/api/text?path=${encodeURIComponent(folder)}&name=${encodeURIComponent(name)}`);
  fullText = data.text || "";
  const note = data.truncated ? " · het bestand is ingekort" : "";
  current = { label: `${name} · ${formatSize(data.size)}${note}` };
  showText();
  setStatus("");
}

async function reload() {
  const data = await readJson(
    `/api/logs?source=${encodeURIComponent(folders.source)}&destination=${encodeURIComponent(folders.destination)}`,
  );
  renderFiles(data.folders || []);
  const report = fileList.querySelector('button[data-name="framepositie-rapport.txt"]');
  if (report && !current) report.click();
}

query.addEventListener("input", showText);
document.querySelector("#reload").addEventListener("click", () => {
  current = null;
  fullText = "";
  fileText.textContent = "";
  fileMeta.textContent = "Kies een logbestand.";
  reload().catch((error) => setStatus(error.message, true));
});
reload().catch((error) => setStatus(error.message, true));
