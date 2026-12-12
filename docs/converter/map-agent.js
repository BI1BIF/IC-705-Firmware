import {setupPlacePicker} from '../map-browser/places.js?v=2';

const byId = id => document.getElementById(id);
const form = byId('map-agent-form');
const area = setupPlacePicker(document.querySelector('[data-place-picker]'));
const language = byId('map-browser-map-language') ?? byId('map-language');
const prompt = byId('map-agent-prompt');
const status = byId('map-agent-status');
// Copied prompts are used by other agents and must resolve without the preview host.
const publicSite = 'https://bi1bif.github.io/IC-705-Firmware/';
const sourceDirectory = new URL('#china-map-downloads', publicSite);

const isEnglish = () => document.documentElement.lang === 'en';

const vectorSpec = `M705 variant 2 · all integers little-endian
1. Use Web Mercator XYZ. Each tile is 256×256 px, stored as eight 256×32 strips. Convert longitude/latitude into world pixels at zoom z using x=(lon+180)/360*256*2^z and y=(1-asinh(tan(latRadians))/pi)/2*256*2^z. Clamp latitude to ±85.05112878 degrees. Use finite, positive-size non-wrapping rectangles in the world tile grid.
2. The file starts with eight uint32 values [0x3530374D,1,32+24*n,totalBytes,256,2,n,captionOffset]. Append n descriptors, each six uint32 [z,tileX,tileY,tileWidth,tileHeight,levelOffset], sorted by increasing z, 1≤n≤8. Pad the first level and each next level start to a 512-byte boundary.
3. At each level put a directory of tileWidth*tileHeight*8+1 uint32 absolute offsets. Strip index=(tileRow*8+stripInTile)*tileWidth+tileColumn. The first offset is just after the directory, each next offset is the previous strip's end, and the final offset is the end of command data before alignment padding. An empty strip repeats the offset. Keep every strip at or below 12,288 bytes. Clip geometry and text to every intersected strip and draw area fills first, then lines. At Z9–Z10 draw each label’s compact dark polygon (style 0) immediately before its text, after the roads.
4. Each line uses five bytes [style,x0,y0,x1,y1], with style 4 local, 5 minor, 6 major, 7 highway, 8 water, 9 rail, 10 border, x≤255 and y≤31. A polygon uses [0x80|style,count], count 3–64, followed by count [xLow,xHigh,y] triplets, x≤256 and y≤32, style 0 dark background, 1 green, 2 water, 3 built-up. Split complex shapes to enforce the vertex/buffer budgets. Text uses [0x40,x,y,width,height], then height rows of ceil(width/8) bytes (MSB left). Width and height are positive bytes; x+width≤256 and y+height≤32. Derive text bitmaps from an installed font covering the selected language.
5. At captionOffset append MPN1: seven uint32 [0x314E504D,shift,left,top,width,height,labelCount], shift=11 or 12, width and height 1–1024. The grid follows as width*height little-endian uint16 IDs, rows first. For normalized Mercator u,v the cell is (floor(u*2^(26−shift))-left,floor(v*2^(26−shift))-top). 0 means no nearby name, 1–labelCount select a name. Then store labelCount 280-byte masks, first 140 bytes outline+fill and last 140 fill, each 80×14 bits, 10 bytes per row, MSB left. Prefer nearby settlements or districts over street names for the popup. Try shift 11 first, then 12 to fit the grid.
6. Retain the fixed name IC-705/MAPS/BJVEC.MAP in the ZIP alongside README.txt. Verify ZIP CRCs, offsets, strip sizes and opcode coordinates, caption grid and masks, actual road geometry and text samples. Report the ZIP, SHA-256, coverage, maximum zoom and any untranslated labels. The file must stay below 0x7fffffff bytes.`;

const overviewEn = 'At Z9 show only motorway and trunk roads, major rivers, and water areas at least 4 px wide or high. At Z10 add primary roads and canals. Leave ramps, streams and street labels for finer zooms. At Z9 label major cities and districts, and add towns at Z10, favoring capitals and populous places. Use 15 px regular-weight text, a 24 px collision grid with 7 px padding, and a compact dark background under each label.';
const overviewZh = 'Z9 仅绘高速与干线、主要河流及宽或高至少 4 像素的水面。Z10 增加主干道和运河。匝道、溪流和街道路名留到更细的档。Z9 优先主要城市和区县，Z10 增加城镇，同类优先首府和人口较多的地方。使用 15 像素常规字重、24 像素避让网格及 7 像素留白，并给地名加贴字深色底。';
const nameRuleEn = 'Use name:zh-Hans, name:zh, name:zh-Hant, name, name:en for Chinese, name:en, int_name, name:latin, name for English, and name then name:en for local names.';
const nameRuleZh = '中文地名按 name:zh-Hans、name:zh、name:zh-Hant、name、name:en 取值。英文按 name:en、int_name、name:latin、name 取值。当地名称依次取 name、name:en。';

function vectorPrompt(region, code, city, point) {
  const lead = isEnglish() ? `Map coverage: ${region}
Map language: ${code === 'zh' ? 'Chinese (zh)' : code === 'en' ? 'English (en)' : 'Local names'}
Detail city: ${city || 'automatic'}${point ? ` (${point[1]}, ${point[0]})` : ''}

Create a smooth APRS vector-map ZIP for IC-705 J140 v1.9.4 or E140 v1.9.4 firmware. Resolve the coverage and download the smallest OpenStreetMap .osm.pbf extracts that cover it. For China use https://osm.asia/ or the public province directory ${sourceDirectory}. Elsewhere use https://download.geofabrik.de/. Check the actual download, source date and coverage. Implement and run the conversion locally using ordinary PBF and imaging libraries, such as osmium and Pillow. Return the actual verified ZIP.

Keep one combined vector file. Use the union of the uploaded regions for full Z9 and Z10, up to 9,216 tiles at Z10. Use full coverage at Z11–Z15 if the level fits in at most 500,000 tiles. Otherwise use a window of up to 25×25 tiles at Z11–Z12, 21×21 at Z13–Z14 and 17×17 at Z15, centered on the detail city or a main city from the first extract. Keep regional roads and the finer local roads near the extract cities. An explicitly chosen detail city must be inside an uploaded area. With such a city add Z16 within a window of up to 11×11 tiles; otherwise stop at Z15. Ask for fewer or closer regions if the coverage exceeds the budgets or crosses the date line. Clip to the source extent, allowing one tile of padding at detail levels.

${overviewEn} ${nameRuleEn} At Z11–Z12 retain tertiary or higher roads, at Z13–Z14 add local streets, and at Z15–Z16 retain service roads and paths where supported. Add street labels from Z13. Deduplicate matching geometry where neighboring extracts overlap. Draw text labels using 1-bit masks at alpha >=128 with native-sized glyphs. Preserve vector geometry for roads and fills.

Include OSM attribution, source URLs and dates, coverage by zoom, and the detail center in README. For each region and along province or state boundaries, sample rendered roads and labels at native 480×272 resolution. Validate ZIP CRCs and return the actual file, size and SHA-256.`
    : `地图覆盖范围：${region}
地图语言：${code === 'zh' ? '中文（zh）' : code === 'en' ? 'English（en）' : '当地名称'}
细节优先城市：${city || '自动选择'}${point ? `（纬度 ${point[1]}，经度 ${point[0]}）` : ''}

为 IC-705 日版 J140 v1.9.4 或欧／美版 E140 v1.9.4 固件生成流畅 APRS 矢量地图 ZIP。确认覆盖范围，下载能覆盖它的最小 OpenStreetMap .osm.pbf。中国地区可用 https://osm.asia/ 或项目省级目录 ${sourceDirectory}，其他地区用 https://download.geofabrik.de/。检查下载链接、数据日期和覆盖范围。用 osmium、Pillow 等通用库自行编写并运行转换，最后交付已校验的成品 ZIP。

输出一份合区矢量文件。Z9、Z10 覆盖所选地区的并集，Z10 上限 9,216 瓦片。Z11–Z15 若全区不超过 500,000 瓦片则覆盖全区，否则以指定细节城市或第一份源图自动选中的主要城市为中心，Z11–Z12 最多 25×25 瓦片，Z13–Z14 最多 21×21，Z15 最多 17×17。保留全区主要道路和各源图城市附近的细路。细节城市必须位于源图范围，明确选城市才补该市附近最多 11×11 瓦片的 Z16，留空最高 Z15。详情窗口裁到源图附近，可留一圈瓦片。范围跨日期变更线或超过上限时，请分为更小且相近的选区。

${overviewZh} ${nameRuleZh} Z11–Z12 保留三级及以上道路，Z13–Z14 加入普通街道，Z15–Z16 在数据可用处加入服务道路等细节。Z13 起可加路名。相邻 PBF 的重复几何只保留一份。以原尺寸字体生成 1 位文字掩码，alpha 大于等于 128 置位。道路和面保持矢量。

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
