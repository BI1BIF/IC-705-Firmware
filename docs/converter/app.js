import { installZip } from "./install-zip.js";
import { conversionPaused, pausedMessage } from "./maintenance.js?v=191";
import { initNativeDemos } from "./native-demos.js?v=1100d";
const el = id => document.getElementById(id);
let lang = "zh", release, downloadUrl, state = "", failed = false;
try { if (localStorage.getItem("ic705-language") === "en") lang = "en"; } catch {}
let received = 0, notes;
const releases = [];
const messages = {
  fetching:["正在下载转换补丁","Downloading the patch"],
  network:["补丁下载中断或服务器未响应。请检查网络，再点“转换并下载”重试。","The patch download stalled or failed. Check your connection, then select Build and download to retry."],
  unsupported:["请使用支持本地解压的新版浏览器。","Use a current browser with gzip support."],
  loadError:["无法加载版本信息，请刷新页面。","Could not load the release. Refresh to retry."],
  wrongBase:["底包不匹配。请选择 IC-705 原厂 1.40 的 705J140.dat 或 705E140.dat。","Choose the original IC-705 1.40 file, 705J140.dat or 705E140.dat."],
  badOutput:["补丁或输出校验失败，请刷新重试。","Verification failed. Refresh and retry."],
  packaging:["正在校验卡件 并生成安装 ZIP…","Verifying card files and building the installer ZIP…"],
  checking:["正在校验原厂文件…","Checking the original firmware…"],
  readError:["无法读取文件，请重新选择原厂 DAT。","Could not read the file. Select the original DAT again."],
  building:["正在生成并校验固件…","Building and verifying firmware…"],
  ready:["安装 ZIP 已生成。如果下载未开始，请点下方按钮手动保存。若在微信内仍无法保存，请用系统浏览器打开此页并重新选择原厂 DAT。","The installer ZIP is ready. If the download did not start, use the save button below. If saving fails in an in-app browser, reopen this page in your system browser and select the original DAT again."],
  retry:["转换失败，请检查网络后重试。","Build failed. Check your connection and retry."]
};
const translated = document.querySelectorAll("[data-en]");
for (const node of translated) node.dataset.zh = node.textContent;
function setState(key) {
  if (conversionPaused) { el("status").textContent = pausedMessage(lang === "en"); return; }
  state = key;
  el("status").textContent = key ? messages[key][lang === "en" ? 1 : 0] : "";
  if (key === "fetching") el("status").textContent += " · " + (received / 1048576).toFixed(2) + " MiB";
}
function node(tag, text) {
  const item = document.createElement(tag);
  item.textContent = text;
  return item;
}
function filename() {
  el("filename").textContent = el("source").files[0]?.name || (lang === "en" ? "No file selected" : "尚未选择文件");
  el("file-drop").classList.toggle("has-file", Boolean(el("source").files.length));
}
function render() {
  if (conversionPaused) { el("source").disabled = true; el("build").disabled = true; el("save").hidden = true; }
  document.documentElement.lang = lang === "en" ? lang : "zh-CN";
  for (const item of translated) item.textContent = item.dataset[lang];
  document.title = document.querySelector("h1").textContent;
  for (const code of ["zh","en"]) el(code).setAttribute("aria-pressed", String(code === lang));
  filename();
  setState(state);
  const target = release ? release.version + " · " + release.region :
    releases.map(item => item.region + " " + item.version).join(" / ");
  const pack = releases.find(item => item.region === el("sd-region").value);
  if (pack) {
    const files = [pack.filename, ...pack.bins.map(file => file.name)];
    const tree = ["IC-705/"];
    const folders = [...new Set(files.filter(name => name.includes("/")).map(name => name.split("/")[0]))];
    const top = [...files.filter(name => !name.includes("/")), ...folders.map(folder => folder + "/")];
    top.forEach((name, index) => {
      const last = index === top.length - 1;
      tree.push((last ? "└── " : "├── ") + name);
      if (name.endsWith("/")) {
        const children = files.filter(path => path.startsWith(name));
        children.forEach((path, i) => tree.push((last ? "    " : "│   ") +
          (i === children.length - 1 ? "└── " : "├── ") + path.slice(name.length)));
      }
    });
    el("sd-tree").textContent = tree.join("\n");
  }
  el("version").textContent = failed ? (lang === "en" ? "Unavailable" : "不可用") :
    target || (lang === "en" ? "Select a file" : "请选择底包");
  document.dispatchEvent(new CustomEvent("ic705-release",{detail:{version:release?.version||releases[0]?.version,region:release?.region}}));
  const name = release?.archive;
  el("sd-path").hidden = !name;
  if (name) {
    el("save").download = name;
    el("save").textContent = lang === "en" ? "Save " + name + " ↓" : "手动保存 " + name + " ↓";
    el("output-path").textContent = "IC-705/";
  }
  if (!notes) return;
  el("features").replaceChildren(...notes.features[lang].map(line => node("li", line)));
  const entries = notes.history.map((row, index) => {
    const entry = document.createElement("article");
    entry.className = "entry";
    const title = node("h3", row.version + " · " + row.regions.join(" / ") + (index ? "" : lang === "en" ? " · Latest" : " · 最新版"));
    if (row.date) {
      const date = node("time", row.date);
      date.dateTime = row.date;
      title.prepend(date);
    }
    entry.append(title, ...row[lang].split("\n\n").map(paragraph => node("p", paragraph)));
    return entry;
  });
  const visibleCount = 3;
  el("recent-history").replaceChildren(...entries.slice(0, visibleCount));
  el("older-history").replaceChildren(...entries.slice(visibleCount));
  el("older-releases").hidden = entries.length <= visibleCount;
}
for (const code of ["zh","en"]) el(code).onclick = () => {
  lang = code;
  try { localStorage.setItem("ic705-language", code); } catch {}
  render();
};
render();
el("sd-region").addEventListener("change", render);

initNativeDemos();

el("theme-toggle").onclick = () => {
  const theme = document.documentElement.dataset.theme === "dark" ? "light" : "dark";
  document.documentElement.dataset.theme = theme;
  try { localStorage.setItem("ic705-theme", theme); } catch {}
};
function openLinkedDetails() {
  const target = document.getElementById(location.hash.slice(1));
  if (target instanceof HTMLDetailsElement) target.open = true;
}
window.addEventListener("hashchange", openLinkedDetails);
openLinkedDetails();

const source = el("source"), build = el("build"), save = el("save");
const drop = el("file-drop");
for (const event of ["dragenter", "dragover"]) drop.addEventListener(event, e => {
  e.preventDefault();
  if (!source.disabled) drop.classList.add("dragging");
});
for (const event of ["dragleave", "drop"]) drop.addEventListener(event, e => {
  e.preventDefault();
  drop.classList.remove("dragging");
});
drop.addEventListener("drop", e => {
  if (source.disabled || e.dataTransfer.files.length !== 1) return;
  source.files = e.dataTransfer.files;
  source.dispatchEvent(new Event("change"));
});

async function get(path) {
  const response = await fetch(path, {cache: "no-store", credentials: "omit"});
  if (!response.ok) throw new Error("loadError");
  return response;
}

async function downloadPatch(path) {
  const controller = new AbortController();
  let timer;
  function watch() {
    clearTimeout(timer);
    timer = setTimeout(() => controller.abort(), 45000);
  }
  received = 0;
  setState("fetching");
  watch();
  try {
    // The patch filename is its content hash, so a cached copy is reusable.
    const response = await fetch(path, {signal: controller.signal, credentials: "omit"});
    if (!response.ok) throw new Error("network");
    const reader = response.body.getReader();
    const chunks = [];
    let lastUpdate = 0;
    for (;;) {
      const {value, done} = await reader.read();
      if (done) break;
      chunks.push(value);
      received += value.byteLength;
      watch();
      if (performance.now() - lastUpdate >= 150) {
        setState("fetching");
        lastUpdate = performance.now();
      }
    }
    return await new Blob(chunks).arrayBuffer();
  } catch {
    throw new Error("network");
  } finally {
    clearTimeout(timer);
  }
}

async function sha256(bytes) {
  const hash = await crypto.subtle.digest("SHA-256", bytes);
  return Array.from(new Uint8Array(hash), b => b.toString(16).padStart(2, "0")).join("");
}

function clearDownload() {
  if (downloadUrl) URL.revokeObjectURL(downloadUrl);
  downloadUrl = null;
  save.hidden = true;
  save.removeAttribute("href");
}

source.onchange = async () => {
  if (conversionPaused) return render();
  clearDownload();
  release = null;
  build.disabled = true;
  setState("");
  render();
  const file = source.files[0];
  if (!file) return;
  if (!releases.some(r => r.size === file.size)) return setState("wrongBase");
  setState("checking");
  try {
    const hash = await sha256(await file.arrayBuffer());
    if (file !== source.files[0]) return;
    release = releases.find(r => r.stock === hash && r.size === file.size);
    if (release) el("sd-region").value = release.region;
    build.disabled = !release;
    setState(release ? "" : "wrongBase");
    render();
  } catch {
    if (file === source.files[0]) setState("readError");
  }
};

build.onclick = async () => {
  if (conversionPaused) return render();
  const file = source.files[0];
  if (!file || !release) return;
  clearDownload();
  source.disabled = build.disabled = true;
  try {
    setState("checking");
    if (file.size !== release.size) throw new Error("wrongBase");
    const bytes = new Uint8Array(await file.arrayBuffer());
    if (await sha256(bytes) !== release.stock) throw new Error("wrongBase");
    const packed = await downloadPatch("converter/" + release.patch);
    setState("building");
    if (await sha256(packed) !== release.patchHash) throw new Error("badOutput");
    const stream = new Blob([packed]).stream().pipeThrough(new DecompressionStream("gzip"));
    const delta = new Uint8Array(await new Response(stream).arrayBuffer());
    if (delta.length !== bytes.length) throw new Error("badOutput");
    for (let i = 0; i < bytes.length; i++) bytes[i] ^= delta[i];
    if (await sha256(bytes) !== release.target) throw new Error("badOutput");
    setState("packaging");
    const bins = await Promise.all(release.bins.map(async file => {
      const response = await get("converter/" + file.asset);
      const content = new Uint8Array(await response.arrayBuffer());
      if (await sha256(content) !== file.sha256) throw new Error("badOutput");
      return {name: "IC-705/" + file.name, bytes: content};
    }));
    downloadUrl = URL.createObjectURL(installZip([{name: "IC-705/" + release.filename, bytes}, ...bins]));
    save.href = downloadUrl;
    save.hidden = false;
    setState("ready");
    save.click();
  } catch (error) {
    setState(["wrongBase","badOutput","loadError","network"].includes(error.message) ? error.message : "retry");
  } finally {
    source.disabled = build.disabled = conversionPaused;
  }
};

try {
  if (!globalThis.DecompressionStream || !globalThis.crypto?.subtle) throw new Error("unsupported");
  const manifest = await (await get("converter/install-bundles.json")).json();
  const bundles = Array.isArray(manifest) ? manifest : manifest.bundles;
  const hash = /^[a-f0-9]{64}$/;
  if (!Array.isArray(bundles) || bundles.length !== 2 ||
      new Set(bundles.map(item => item.region)).size !== 2) throw new Error("loadError");
  for (const item of bundles) {
    if (!["J140","E140"].includes(item.region) ||
        ![item.stock, item.target, item.patchHash].every(value => hash.test(value)) ||
        item.patch !== item.patchHash + ".xor.bin" || !Number.isSafeInteger(item.size) || item.size <= 0 ||
        !/^v[0-9]+\.[0-9]+\.[0-9]+$/.test(item.version) ||
        item.filename !== "705" + item.region + "V" + item.version.slice(1).replaceAll(".", "-") + ".dat" ||
        item.filename.length > 27 ||
        item.archive !== "IC-705-" + item.region + "-" + item.version + "-Install.zip" ||
        !Array.isArray(item.bins) || item.bins.length !== (item.version === "v1.10.0" ? 11 : 4) ||
        new Set(item.bins.map(file => file.name)).size !== item.bins.length ||
        !item.bins.every(file => /^(?:[A-Z0-9]{1,8}\.BIN|APP\/[A-Z0-9]{1,8}\.(?:APP|DER|BIN|TXT)|LANG\/[A-Z0-9]{1,8}\.(?:FNT|TXT))$/.test(file.name) && hash.test(file.sha256) &&
          file.asset === file.sha256.slice(0, 16) + "-" + file.name.split("/").pop())) throw new Error("loadError");
    releases.push(item);
  }
  notes = await (await get("converter/release-notes.json")).json();
  render();
  source.disabled = conversionPaused;
} catch (error) {
  release = null;
  failed = true;
  setState(error.message === "unsupported" ? "unsupported" : "loadError");
  render();
}
