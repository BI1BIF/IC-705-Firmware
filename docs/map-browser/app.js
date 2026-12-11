import {conversionPaused, pausedMessage} from '../converter/maintenance.js?v=191';
import {setupPlacePicker} from './places.js?v=2';
import {setupReadyMaps} from './ready-maps.js?v=1';
const embedded = Boolean(document.getElementById('map-browser-form'));
const byId = id => document.getElementById(embedded ? `map-browser-${id}` : id);
const translated = embedded ? [] : Array.from(document.querySelectorAll('[data-en]'));
for (const element of translated) element.dataset.zh = element.textContent;
const ui = {
  empty: ['尚未选择文件', 'No file selected'],
  browser: ['当前浏览器缺少本地转图所需功能。', 'This browser is missing the APIs required for map conversion.'],
  pbf: ['请选择 1–32 个有效的 .osm.pbf 文件。', 'Choose 1–32 valid .osm.pbf files.'],
  garmin: ['请选择一个 Garmin .zip 或 .img 文件。', 'Choose one Garmin .zip or .img file.'],
  unpack: ['正在解压佳明地图', 'Unpacking Garmin map'],
  survey: ['正在查找选区和城市中心', 'Finding map areas and city centers'],
  nodes: ['正在读取地图节点', 'Reading map nodes'], roads: ['正在读取道路和水系', 'Reading roads and waterways'],
  draw: ['正在生成地图和地名', 'Building map tiles and place names'],
  zip: ['正在打包地图 ZIP', 'Packing map ZIP'], done: ['地图已生成', 'Map is ready'],
  density: ['地图数据量超出网页转换器的处理上限，请缩小区域或分批转换。', 'The map data exceeds this converter’s processing limit. Convert smaller areas or fewer files.'],
  error: ['转换未完成', 'Conversion failed'], cancelled: ['转换已取消', 'Conversion cancelled'],
  paused: [pausedMessage(false), pausedMessage(true)],
};
const params = new URLSearchParams(location.search);
let english = params.get('lang') === 'en';
let worker, url;
let cancelling = false;
let chosenLanguage = false;
let stage = '';
let fault = '';
let percent = 0;
let fileNumber = 0;
const form = byId('form');
const input = byId('pbf');
const pickers = [...document.querySelectorAll('[name="map-output"],[name="map-source"]')];
const source = () => pickers.find(control => control.checked)?.value ?? 'pbf';
const placeControls = document.querySelector('[data-place-picker]');
const city = setupPlacePicker(placeControls);
const mapLanguage = form.elements.language;
const labelFile = form.elements['garmin-labels'];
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
  const garmin = source() === 'garmin';
  const defaultLanguage = english ? 'en' : 'zh';
  if (!chosenLanguage && mapLanguage.value !== defaultLanguage) {
    mapLanguage.value = defaultLanguage;
    mapLanguage.dispatchEvent(new Event('map-language-change'));
  }
  for (const node of document.querySelectorAll('[data-map-format]')) node.hidden = node.dataset.mapFormat !== source();
  for (const control of pickers) control.disabled = running;
  mapLanguage.disabled = running;
  placeControls.inert = running;
  input.accept = garmin ? '.zip,.img' : '.pbf';
  input.multiple = !garmin;
  byId('pick').textContent = garmin ? (english ? 'Choose Garmin ZIP or IMG' : '选择佳明 ZIP 或 IMG')
    : (english ? 'Choose PBF files' : '选择 PBF 文件');
  byId('file-limit').textContent = garmin
    ? (english ? 'One Garmin file per conversion. A large ZIP may need several GB of temporary browser storage. You can extract the IMG first.' : '一次选择一个佳明文件。大型 ZIP 可能需要数 GB 的浏览器临时空间，也可先解压后选择 IMG。')
    : (english ? 'Choose one or more PBF extracts. The ZIP includes a report of the map coverage.' : '可选多个 PBF。转换后的 ZIP 会附上实际覆盖范围。');
  const summary = byId('file-summary');
  const count = input.files.length;
  summary.textContent = count > 1 ? (english ? `${count} files selected` : `已选 ${count} 个文件`)
    : input.files[0]?.name ?? ui.empty[Number(english)];
  summary.title = Array.from(input.files, file => file.name).join('\n');
  byId('options').disabled = running || conversionPaused;
  byId('start').hidden = running || Boolean(url);
  byId('start').disabled = conversionPaused || !input.files.length;
  byId('cancel').hidden = !running;
  byId('cancel').disabled = cancelling;
  byId('download').hidden = !url;
  byId('card-tip').hidden = !url;
  byId('result').hidden = !stage;
  byId('result').dataset.state = fault ? 'error' : stage;
  const batch = running && count > 1 && stage !== 'zip' && !(source()==='vector' && stage==='draw')
    ? ` · ${fileNumber}/${count}` : '';
  byId('status').textContent = stage ? ui[stage][Number(english)] + batch + (fault ? ` · ${fault === 'density' ? ui.density[Number(english)] : fault}` : '') : '';
  byId('percentage').textContent = running ? `${percent}%` : '';
  byId('progress').value = percent;
  byId('progress').hidden = !running;
}

function finish() {
  worker?.terminate();
  worker = undefined;
  cancelling = false;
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
  if (source() === 'garmin') {
    cancelling = true;
    worker.postMessage({cancel:true});
    render();
  } else finish();
};
function resetResult() {
  if (url) URL.revokeObjectURL(url);
  url = undefined;
  stage = fault = '';
  render();
}
byId('options').onchange = event => { if (event.target !== mapLanguage) resetResult(); };
mapLanguage.addEventListener('change', () => {
  chosenLanguage = true;
  resetResult();
  mapLanguage.dispatchEvent(new Event('map-language-change'));
});
for (const control of pickers) control.addEventListener('change', () => {
  if (control.name === 'map-source') {
    input.value = '';
    if (labelFile) labelFile.value = '';
  }
  resetResult();
});
document.addEventListener('map-city-change', () => { if (!worker) resetResult(); });

form.onsubmit = (event) => {
  event.preventDefault();
  if (conversionPaused) return render();
  if (worker) return;
  if (!city.validate()) return;
  const files = Array.from(input.files);
  const format = source();
  const isGarmin = format === 'garmin';
  stage = isGarmin ? (files.length === 1 && /\.(zip|img)$/i.test(files[0].name) ? '' : 'garmin')
    : (!files.length || files.length > 32 || files.some(file => !/\.pbf$/i.test(file.name)) ? 'pbf' : '');
  if (!(globalThis.Worker && globalThis.OffscreenCanvas && globalThis.DecompressionStream && globalThis.CompressionStream)) stage = 'browser';
  fault = '';
  if (stage) return render();
  percent = 0;
  fileNumber = 1;
  stage = isGarmin ? 'unpack' : 'survey';
  worker = new Worker(new URL('./worker.js?v=193-pbf', import.meta.url), {type: 'module'});
  worker.onmessage = ({data}) => {
    if (cancelling && !data.cancelled && !data.zip && !data.error) return;
    if (cancelling || data.cancelled) return finish();
    if (data.zip) {
      url = URL.createObjectURL(data.zip);
      byId('download').href = url;
      byId('download').download = format === 'vector' ? 'IC-705-APRS-Vector.zip'
        : isGarmin ? 'IC-705-Garmin-Map.zip' : 'IC-705-APRS-Maps.zip';
      stage = 'done';
      percent = 100;
      form.dispatchEvent(new CustomEvent('atlas-ready', {detail: data.evidence}));
      finish();
    } else if (data.error) {
      stage = 'error';
      const errors = {
        'Choose a city for this country or regional Garmin map':'此佳明源图范围较大，请选择一个城市。',
        'The selected city is outside this Garmin map':'所选城市不在这份佳明地图内。',
        'No supported Garmin road or water lines were found near the selected area':'这份源图在所选区域附近没有可用的道路或水系线条。',
        'The selected city is outside the uploaded PBF areas':'所选城市不在上传的地图范围内。',
        'Map center is outside the known bounds of the selected files':'所选城市不在上传的地图范围内。',
        'Map center is outside the source file':'所选城市不在上传的地图范围内。',
        'No supported roads or waterways were found in the uploaded PBF areas':'上传的地图范围内没有可用道路或水系。',
      };
      fault = data.code === 'density' ? 'density' : (!english && errors[data.error]) || data.error;
      finish();
    } else {
      ({stage, percent, fileNumber} = data);
      render();
    }
  };
  worker.onerror = ({message}) => { stage = 'error'; fault = message; finish(); };
  worker.postMessage({files,format,center:city.selection?.point ?? null,language:mapLanguage.value,
    labelFile:isGarmin ? labelFile?.files[0] : undefined});
  render();
};

const initialSource = pickers.find(control => control.value === params.get('map'));
if (initialSource) {
  initialSource.checked = true;
  initialSource.dispatchEvent(new Event('change'));
} else {
  render();
}
