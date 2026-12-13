import {conversionPaused, pausedMessage} from '../converter/maintenance.js?v=191';
import {setupPlacePicker} from './places.js?v=195b';
import {setupReadyMaps} from './ready-maps.js?v=1';
const embedded = Boolean(document.getElementById('map-browser-form'));
const byId = id => document.getElementById(embedded ? `map-browser-${id}` : id);
const translated = embedded ? [] : Array.from(document.querySelectorAll('[data-en]'));
for (const element of translated) element.dataset.zh = element.textContent;
const ui = {
  empty: ['尚未选择文件', 'No file selected'],
  browser: ['当前浏览器缺少本地转图所需功能。', 'This browser is missing the APIs required for map conversion.'],
  pbf: ['请选择 1–32 个有效的 .osm.pbf 文件。', 'Choose 1–32 valid .osm.pbf files.'],
  survey: ['正在查找选区和城市中心', 'Finding map areas and city centers'],
  nodes: ['正在读取地图节点', 'Reading map nodes'], roads: ['正在读取道路和水系', 'Reading roads and waterways'],
  draw: ['正在生成地图和地名', 'Building map tiles and place names'],
  zip: ['正在打包地图 ZIP', 'Packing map ZIP'], done: ['地图已生成', 'Map is ready'],
  retry: ['数据密集，正在精简道路重新读取', 'Dense map, retrying with fewer features'],
  fileLimit: ['单个地图文件须小于 2 GiB。请减少层级或缩小区域。','Each MAP must be under 2 GiB. Reduce zoom levels or area.'],
  span: ['请将跨日期变更线或横跨超过 180° 的地区分开转换。','Split areas crossing the date line or spanning more than 180°.'],
  density: ['地图节点或道路过多。可选 5 档精简，仍超限时请改用更小区域的 PBF。', 'Too many road or node records. Try 5 levels, or choose a smaller PBF if already using 5.'],
  error: ['转换未完成', 'Conversion failed'], cancelled: ['转换已取消', 'Conversion cancelled'],
  paused: [pausedMessage(false), pausedMessage(true)],
};
const params = new URLSearchParams(location.search);
let english = params.get('lang') === 'en';
let worker, url;
let stage = '';
let fault = '';
let percent = 0;
let fileNumber = 0;
const form = byId('form');
const input = byId('pbf');
const placeControls = document.querySelector('[data-place-picker]');
const city = setupPlacePicker(placeControls);
const levelPicker = form.elements.levels;
let outcome;
const mapLanguage = form.elements.language;
mapLanguage.value = (embedded ? document.documentElement.lang === 'en' : english) ? 'en' : 'zh';
mapLanguage.dispatchEvent(new Event('map-language-change'));
setupReadyMaps(document.querySelector('[data-ready-map]'));

function render() {
  if (conversionPaused) stage = 'paused';
  if (embedded) {
    english = document.documentElement.lang === 'en';
  } else {
    const locale = english ? 'en' : 'zh-CN';
    if (document.documentElement.lang !== locale) document.documentElement.lang = locale;
    for (const element of translated) element.textContent = element.dataset[english ? 'en' : 'zh'];
    byId('language').textContent = english ? '中文' : 'English';
  }
  const running = Boolean(worker);
  mapLanguage.disabled = running;
  placeControls.inert = running;
  const summary = byId('file-summary');
  const count = input.files.length;
  summary.textContent = count > 1 ? (english ? `${count} files selected` : `已选 ${count} 个文件`)
    : input.files[0]?.name ?? ui.empty[Number(english)];
  summary.title = Array.from(input.files, file => file.name).join('\n');
  byId('options').disabled = running || conversionPaused;
  byId('start').hidden = running || Boolean(url);
  byId('start').disabled = conversionPaused || !input.files.length;
  byId('cancel').hidden = !running;
  byId('download').hidden = !url;
  byId('card-tip').hidden = !url;
  byId('result').hidden = !stage;
  byId('result').dataset.state = fault ? 'error' : stage;
  const batch = running && count > 1 && stage !== 'zip' && stage !== 'draw'
    ? ` · ${fileNumber}/${count}` : '';
  byId('status').textContent = stage ? ui[stage][Number(english)] + batch + (fault ? ` · ${Object.hasOwn(ui,fault) ? ui[fault][Number(english)] : fault}` : '') : '';
  if (stage === 'done' && outcome?.levels) {
    const n = outcome.levels.length, size = (outcome.mapBytes/1048576).toFixed(1);
    const clipped = outcome.popup?.limited;
    const compact = outcome.inputs?.some(item=>item.compact);
    byId('status').textContent += (english ? ' · '+n+' levels' : ' · '+n+' 档') +
      ' (Z9–Z'+outcome.levels.at(-1).zoom+') · '+size+' MiB' +
      (compact ? (english ? ' · Compact roads' : ' · 精简路网') : '') +
      (clipped ? (english ? ' · Popup names near the center only. See README for bounds.' : ' · 弹窗地名仅覆盖中心周边，范围见 README。') : '');
  }
  byId('percentage').textContent = running ? `${percent}%` : '';
  byId('progress').value = percent;
  byId('progress').hidden = !running;
}

function finish() {
  worker?.terminate();
  worker = undefined;
  render();
}

if (embedded) {
  new MutationObserver(render).observe(document.documentElement, {attributes: true, attributeFilter: ['lang']});
} else {
  byId('language').onclick = () => { english = !english; render(); };
}
byId('pick').onclick = () => input.click();
byId('cancel').onclick = () => {
  stage = 'cancelled';
  finish();
};
function resetResult() {
  if (url) URL.revokeObjectURL(url);
  url = outcome = undefined;
  stage = fault = '';
  render();
}
input.addEventListener('change', resetResult);
levelPicker.addEventListener('change', resetResult);
mapLanguage.addEventListener('change', () => {
  resetResult();
  mapLanguage.dispatchEvent(new Event('map-language-change'));
});
let lastCenter = '';
document.addEventListener('map-city-change', () => {
  const center = city.selection?.point?.join(',') ?? '';
  if (!worker && center !== lastCenter) resetResult();
  lastCenter = center;
});

form.onsubmit = (event) => {
  event.preventDefault();
  if (conversionPaused) return render();
  if (worker) return;
  if (!city.validate()) return;
  const files = Array.from(input.files);
  stage = !files.length || files.length > 32 || files.some(file => !/\.pbf$/i.test(file.name)) ? 'pbf' : '';
  if (!(globalThis.Worker && globalThis.OffscreenCanvas && globalThis.DecompressionStream && globalThis.CompressionStream)) stage = 'browser';
  fault = '';
  if (stage) return render();
  percent = 0;
  fileNumber = 1;
  stage = 'survey';
  worker = new Worker(new URL('./worker.js?v=195b', import.meta.url), {type: 'module'});
  worker.onmessage = ({data}) => {
    if (data.zip) {
      outcome = data.evidence;
      url = URL.createObjectURL(data.zip);
      byId('download').href = url;
      stage = 'done';
      percent = 100;
      form.dispatchEvent(new CustomEvent('atlas-ready', {detail: data.evidence}));
      finish();
    } else if (data.error) {
      stage = 'error';
      const errors = {
        'The selected city is outside the uploaded PBF areas':'所选城市不在上传的地图范围内。',
        'Map center is outside the known bounds of the selected files':'所选城市不在上传的地图范围内。',
        'Map center is outside the source file':'所选城市不在上传的地图范围内。',
        'No supported roads or waterways were found in the uploaded PBF areas':'上传的地图范围内没有可用道路或水系。',
      };
      fault = ['fileLimit','density','span'].includes(data.code) ? data.code : (!english && errors[data.error]) || data.error;
      finish();
    } else {
      ({stage, percent, fileNumber} = data);
      render();
    }
  };
  worker.onerror = ({message}) => { stage = 'error'; fault = message; finish(); };
  worker.postMessage({files, levels:Number(levelPicker.value), format: 'vector', center: city.selection?.point ?? null, language: mapLanguage.value});
  render();
};

render();
