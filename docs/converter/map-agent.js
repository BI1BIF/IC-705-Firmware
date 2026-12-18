import {setupPlacePicker} from '../map-browser/places.js?v=195b';

const byId = id => document.getElementById(id);
const form = byId('map-agent-form');
const area = setupPlacePicker(document.querySelector('[data-place-picker]'));
const language = byId('map-browser-map-language') ?? byId('map-language');
const zoomSelect = document.querySelector('select[name="levels"]');
const prompt = byId('map-agent-prompt');
const status = byId('map-agent-status');
// Copied prompts are used by other agents and must resolve without the preview host.
const publicSite = 'https://bi1bif.github.io/IC-705-Firmware/';
const sourceDirectory = new URL('#china-map-downloads', publicSite);

const isEnglish = () => document.documentElement.lang === 'en';

const vectorSpec = `M705 variant 3 · all integers little-endian
1. Use Web Mercator XYZ. Each tile is 256×256 px, stored as eight 256×32 strips. Convert longitude/latitude into world pixels at zoom z using x=(lon+180)/360*256*2^z and y=(1-asinh(tan(latRadians))/pi)/2*256*2^z. Clamp latitude to ±85.05112878 degrees. Use finite, positive-size non-wrapping rectangles in the world tile grid.
2. The file starts with eight uint32 values [0x3530374D,1,32+24*n,totalBytes,256,3,n,captionOffset]. Append n descriptors, each six uint32 [z,tileX,tileY,tileWidth,tileHeight,levelOffset], sorted by increasing z, 1≤n≤8. Pad the first level and each next level start to a 512-byte boundary.
3. At each level put a directory of tileWidth*tileHeight*8+1 uint32 absolute offsets. Strip index=(tileRow*8+stripInTile)*tileWidth+tileColumn. The first offset is just after the directory, each next offset is the previous strip's end, and the final offset is the end of command data before alignment padding. An empty strip repeats the offset. Keep every strip at or below 12,288 bytes. Clip geometry and text to every intersected strip and draw area fills first, then lines. At Z9–Z10 draw each label’s compact dark polygon (style 0) immediately before its text, after the roads.
4. Each line uses five bytes [style,x0,y0,x1,y1], with style 4 local, 5 minor, 6 major, 7 highway, 8 water, 9 rail, 10 border, x≤255 and y≤31. A polygon uses [0x80|style,count], count 3–64, followed by count [xLow,xHigh,y] triplets, x≤256 and y≤32, style 0 dark background, 1 green, 2 water, 3 built-up. Split complex shapes to enforce the vertex/buffer budgets. Text uses [0x42,x,y,width,height], then height rows of ceil(width/2) bytes. Store the left pixel in the high nibble. Zero-pad odd widths. 0 is transparent, 1 is dark outline, 2 through 15 are grayscale ink. Split a rendered label across tile and strip edges. If any fragment exceeds its strip budget, omit the whole label. Width and height are positive bytes; x+width≤256 and y+height≤32. Derive text bitmaps from an installed font covering the selected language.
5. At captionOffset append MPN2: seven uint32 [0x324E504D,shift,left,top,width,height,labelCount], shift=11 or 12, width and height 1–1024. The grid follows as width*height little-endian uint16 IDs, rows first. For normalized Mercator u,v the cell is (floor(u*2^(26−shift))-left,floor(v*2^(26−shift))-top). 0 means no nearby name, 1–labelCount select a name. Then store labelCount 720-byte masks, each 80×18 pixels at 4 bits per pixel with the same grayscale palette, 40 bytes per row, high nibble first. Center each label, shrinking 15 px to 13 px and then using an ellipsis to stay within 77 px. Prefer nearby settlements or districts over street names for the popup. Try shift 11 first, then 12 to fit the grid.
6. Retain the fixed name IC-705/MAPS/BJVEC.MAP in the ZIP alongside README.txt. Verify ZIP CRCs, offsets, strip sizes and opcode coordinates, caption grid and masks, actual road geometry and text samples. Report the ZIP, SHA-256, coverage, maximum zoom and any untranslated labels. The file must stay below 0x7fffffff bytes.`;

const overviewEn = 'At Z9 show only motorway and trunk roads, major rivers, and water areas at least 4 px wide or high. At Z10 add primary roads and canals. Leave ramps, streams and street labels for finer zooms. At Z9 label major cities and districts, and add towns at Z10, favoring capitals and populous places. Use 15 px regular-weight text, a 24 px collision grid with 7 px padding, and a compact dark background under each label.';
const overviewZh = 'Z9 仅绘高速与干线、主要河流及宽或高至少 4 像素的水面。Z10 增加主干道和运河。匝道、溪流和街道路名留到更细的档。Z9 优先主要城市和区县，Z10 增加城镇，同类优先首府和人口较多的地方。使用 15 像素常规字重、24 像素避让网格及 7 像素留白，并给地名加贴字深色底。';
const nameRuleEn = {
  zh: 'Use Chinese labels for the map and popup index (MPN2). Try name:zh-Hans, name:zh, name:zh-Hant, name, then name:en.',
  en: 'For English map and popup (MPN2) labels try name:en, int_name, name:latin, name:zh-Latn, name:zh_pinyin, name:zh-Latn-pinyin, name. Accept Latin-script names and route numbers only, including an explicitly separated Latin alternative in a bilingual name. If unavailable omit the label, preserving geometry and automatic centre selection.',
  local: 'Use local names on both map and popups (MPN2). Preserve the original OSM name including local scripts and bilingual names. Use name:en only if name is missing.',
};
const nameRuleZh = {
  zh: '地图和弹窗地名索引 MPN2 统一优先中文，依次取 name:zh-Hans、name:zh、name:zh-Hant、name、name:en。',
  en: '地图和弹窗地名索引 MPN2 统一使用英文，依次尝试 name:en、int_name、name:latin、name:zh-Latn、name:zh_pinyin、name:zh-Latn-pinyin、name，只取拉丁字母名称或线路编号，双语名可取明确分隔的拉丁字母部分。无合适名称时略去该标注，保留道路、地物和自动选中心逻辑。',
  local: '地图和弹窗地名索引 MPN2 均保留 OpenStreetMap 原始 name，包括当地文字和双语名称。仅在没有 name 时用 name:en。',
};


function vectorPrompt(region, code, city, point) {
  const count = Number(zoomSelect.value) || (point ? 8 : 7);
  const lead = isEnglish() ? `Map coverage: ${region}
Map language: ${code === 'zh' ? 'Chinese (zh)' : code === 'en' ? 'English (en)' : 'Local names'}
Detail city: ${city || 'automatic'}${point ? ` (${point[1]}, ${point[0]})` : ''}

Create a smooth APRS vector-map ZIP for IC-705 J140 v1.10.0 or E140 v1.10.0 firmware. Resolve the coverage and download the smallest OpenStreetMap .osm.pbf extracts that cover it. For China use https://osm.asia/ or the public province directory ${sourceDirectory}. Elsewhere use https://download.geofabrik.de/. Check the actual download, source date and coverage. Implement and run the conversion locally using ordinary PBF and imaging libraries, such as osmium and Pillow. Return the actual verified ZIP.

Generate exactly ${count} consecutive levels Z9–Z${8+count} in one file. Require a non-wrapping source union spanning at most 180° and an in-bounds city. Z9 and Z10 cover the union. For popup labels first try full MPN2 at shift 11, then 12. If both exceed 1024 cells on either axis, use shift 12, center a window of up to 1024×1024 cells on the city, clamp it within the extent, and state its bounds in the README. Keep the overview intact. For Z11–Z15 use full levels up to 500,000 tiles per level, reduced to 131,072 if Z10 exceeds 9,216 tiles or popup coverage is windowed. Otherwise use a city window of 25×25 tiles at Z11–Z12, 21×21 at Z13–Z14 or 17×17 at Z15. Z16 always uses 11×11. Clip each window to source bounds plus one tile. If no city is specified, use a main city in the first input. Apply the following detail rules only to requested levels. ${count===5?'Use compact mode. Across the region retain primary or higher roads and rivers. Add finer roads near the center.':''}

${overviewEn} ${nameRuleEn[code]} At Z11–Z12 retain tertiary or higher roads, at Z13–Z14 add local streets, and at Z15–Z16 retain service roads and paths where supported. Add street labels from Z13. Deduplicate matching geometry where neighboring extracts overlap. Use the same 4-bit grayscale text with a thin outline for map labels and MPN2 popup captions. When HeaderBBox is absent, derive the extent from node coordinates before checking the detail city. Preserve vector geometry for roads and fills.

Include OSM attribution, source URLs and dates, coverage by zoom, and the detail center in README. For each region and along province or state boundaries, sample rendered roads and labels at native 480×272 resolution. Validate ZIP CRCs and return the actual file, size and SHA-256.`
    : `地图覆盖范围：${region}
地图语言：${code === 'zh' ? '中文（zh）' : code === 'en' ? 'English（en）' : '当地名称'}
细节优先城市：${city || '自动选择'}${point ? `（纬度 ${point[1]}，经度 ${point[0]}）` : ''}

为 IC-705 日版 J140 v1.10.0 或欧／美版 E140 v1.10.0 固件生成流畅 APRS 矢量地图 ZIP。确认覆盖范围，下载能覆盖它的最小 OpenStreetMap .osm.pbf。中国地区可用 https://osm.asia/ 或项目省级目录 ${sourceDirectory}，其他地区用 https://download.geofabrik.de/。检查下载链接、数据日期和覆盖范围。用 osmium、Pillow 等通用库自行编写并运行转换，最后交付已校验的成品 ZIP。

生成一份合区矢量文件，连续 ${count} 档，Z9–Z${8+count}。选区不得跨日期变更线或宽于 180°，指定城市必须在源图内，未指定则选第一份源图主要城市。Z9、Z10 覆盖全区。弹窗 MPN2 索引依次尝试 shift 11、12，仍超范围时用 shift 12，以城市为中心截取最多 1024×1024 格，靠边时向内平移，README 写明范围，保留全区概览。Z11–Z15 单档全区不超过 500,000 瓦片时覆盖全区，Z10 超过 9,216 瓦片或弹窗索引截取时该阈值改为 131,072。超出后使用城市窗口，Z11–Z12 最多 25×25，Z13–Z14 最多 21×21，Z15 最多 17×17。Z16 固定最多 11×11。窗口裁到源图附近，可留一圈瓦片。下列细节规则仅应用到所选层级。${count===5?'精简路网，全区保留一级以上道路和主要河流，中心附近补充较细街道。':''}

${overviewZh} ${nameRuleZh[code]} Z11–Z12 保留三级及以上道路，Z13–Z14 加入普通街道，Z15–Z16 在数据可用处加入服务道路等细节。Z13 起可加路名。相邻 PBF 的重复几何只保留一份。全屏用 0x42 灰度文字，弹窗 MPN2 用 80×18 像素地名。均为 4 位灰度细描边，高半字节在左。PBF 缺少 HeaderBBox 时，先用节点坐标推算范围，再校验所选城市。道路和面保持矢量。

在 README 记录 OSM 署名、源网址与日期、每档覆盖和详情中心。抽查每个地区及接壤两侧 480×272 原尺寸出画，检查道路和地名。校验 ZIP CRC，并交付真实成品、大小及 SHA-256。`;
  return `${lead}\n\n${vectorSpec}`;
}

function buildPrompt() {
  const location = area.selection;
  const region = [location?.region,location?.country].filter(Boolean).join(', ');
  const code = language.value;
  return vectorPrompt(region || (isEnglish() ? '[enter the desired map area]' : '【填入要下载的地区】'),
    code, location?.city, location?.point);
}

function update() {
  prompt.value = buildPrompt();
  status.textContent = '';
}

zoomSelect.addEventListener('change', update);
language.addEventListener('map-language-change', update);
document.querySelector('.map-source-actions a[href="#china-map-downloads"]')?.addEventListener('click', () => {
  byId('china-map-downloads').open = true;
});
document.addEventListener('map-city-change', update);
new MutationObserver(update).observe(document.documentElement, {attributes: true, attributeFilter: ['lang']});
form.addEventListener('submit', async event => {
  event.preventDefault();
  if (!area.validate()) return;
  if (!area.selection?.country) {
    area.focus();
    status.textContent = isEnglish() ? 'Choose a country or region.' : '请先选择国家或地区。';
    return;
  }
  prompt.value = buildPrompt();
  try {
    await navigator.clipboard.writeText(prompt.value);
    status.textContent = isEnglish() ? 'Prompt copied.' : '提示词已复制。';
  } catch {
    byId('map-agent-preview').open = true;
    prompt.focus();
    prompt.select();
    status.textContent = isEnglish() ? 'Prompt selected for manual copy.' : '已选中提示词，可手动复制。';
  }
});
update();
