import {ROAD_COLORS} from '../map-browser/road-palette.js?v=1';
import {setupPlacePicker} from '../map-browser/places.js?v=2';

const byId = id => document.getElementById(id);
const form = byId('map-agent-form');
const area = setupPlacePicker(document.querySelector('[data-place-picker]'));
const language = byId('map-browser-map-language');
const prompt = byId('map-agent-prompt');
const status = byId('map-agent-status');
// Copied prompts are used by other agents and must resolve without the preview host.
const publicSite = 'https://bi1bif.github.io/IC-705-Firmware/';
const sourceDirectory = new URL('#china-map-downloads', publicSite);
const naturalEarth = 'https://naturalearth.s3.amazonaws.com/110m_physical/ne_110m_land.zip';

const isEnglish = () => document.documentElement.lang === 'en';

const garminSpec = `M705 variant 2 · all integers little-endian
1. Use Web Mercator XYZ. Each tile is 256×256 px, stored as eight 256×32 strips. Convert longitude/latitude into world pixels at zoom z using x=(lon+180)/360*256*2^z and y=(1-asinh(tan(latRadians))/pi)/2*256*2^z. Clamp latitude to ±85.05112878 degrees. Use finite, positive-size non-wrapping rectangles in the world tile grid.
2. The file starts with eight uint32 values [0x3530374D,1,32+24*n,totalBytes,256,2,n,captionOffset]. Append n descriptors, each six uint32 [z,tileX,tileY,tileWidth,tileHeight,levelOffset], sorted by increasing z, 1≤n≤8. Pad the first level and each next level start to a 512-byte boundary.
3. At each level put a directory of tileWidth*tileHeight*8+1 uint32 absolute offsets. Strip index=(tileRow*8+stripInTile)*tileWidth+tileColumn. The first offset is just after the directory, each next offset is the previous strip's end, and the final offset is the end of command data before alignment padding. An empty strip repeats the offset. Keep every strip at or below 12,288 bytes. Clip geometry and text to every intersected strip and draw area fills first, then lines and text.
4. Each line uses five bytes [style,x0,y0,x1,y1], with style 4 local, 5 minor, 6 major, 7 highway, 8 water, 9 rail, 10 border, x≤255 and y≤31. A polygon uses [0x80|style,count], count 3–64, followed by count [xLow,xHigh,y] triplets, x≤256 and y≤32, style 0 built-up, 1 green, 2 water, 3 optional terrain. Split complex shapes to enforce the vertex/buffer budgets. Text uses [0x40,x,y,width,height], then height rows of ceil(width/8) bytes (MSB left). Width and height are positive bytes; x+width≤256 and y+height≤32. Derive text bitmaps from an installed font covering the selected language.
5. At captionOffset append MPN1: seven uint32 [0x314E504D,11,left,top,width,height,labelCount], width and height 1–1024. The grid follows as width*height little-endian uint16 IDs, rows first. For normalized Mercator u,v the cell is (floor(u*2^15)-left,floor(v*2^15)-top). 0 means no nearby name, 1–labelCount select a name. Then store labelCount 280-byte masks, first 140 bytes outline+fill and last 140 fill, each 80×14 bits, 10 bytes per row, MSB left. Prefer nearby settlements or districts over street names for the popup.
6. Retain the fixed name IC-705/MAPS/BJVEC.MAP in the ZIP alongside README.txt. Leave existing ATLAS.IDX, OVERVIEW.MAP and MAPxx.MAP in place on the card. Verify ZIP CRCs, offsets, strip sizes and opcode coordinates, caption grid and masks, actual road geometry and text samples. Report the ZIP, SHA-256, coverage, maximum zoom and any untranslated labels. The file must stay below 0x7fffffff bytes.`;

function garminPrompt(region, code, point) {
  const center = point ? `${point[1]}, ${point[0]}` : '';
  const lead = isEnglish() ? `Map area: ${region}
Map language: ${code === 'zh' ? 'Chinese (zh)' : code === 'en' ? 'English (en)' : 'Local names'}
${center ? `City center (latitude, longitude): ${center}\n` : ''}Create and return a Garmin-derived vector map ZIP for APRS on the BI1BIF IC-705 Japanese beta v1.9.26. The public v1.9.2 reads the classic raster maps. Use the instructions below to implement and run the conversion yourself. Download the Garmin archive for the requested region from https://garmin.opentopomap.org/ (choose Garmin, skip the contours and BaseCamp variants). Verify that the archive contains an open classic IMG with DSKIMG/GARMIN markers and TRE/RGN/LBL sections. Read the FAT blocks, use TRE boundaries and levels to choose covering submaps, decode RGN geometry with LBL and NET road names. You may use a general-purpose classic IMG parser, for example https://github.com/artterrm/garmin-img-parser. Keep the source geometry as vector commands throughout.

Resolve the named city and use the surrounding area inside the source extent. For a large national map without a city, ask which city to cover. Start with Z9–Z10 and progressively crop detail around the selected center. Use up to Z15 without an explicit center and add a nearby Z16 when an explicit city is selected and the source actually covers it. Suppress secondary roads and dense street labels at wide zooms. For Chinese, prefer native or Chinese GeoNames settlement names from https://www.geonames.org/export/ (CC BY 4.0). When the IMG lacks Chinese street names, optionally download a matching OSM PBF and use its name:zh-Hans, name:zh, name:zh-Hant or name as supplementary labels at matching geometry/locations. For English use available English or romanized names. Preserve the source spelling when no selected-language name is available. Include source date and URLs, OpenTopoMap (CC BY-NC-SA 4.0), © OpenStreetMap contributors (ODbL), SRTM and GeoNames attribution in README.`
    : `地图地区：${region}
地图语言：${code === 'zh' ? '中文（zh）' : code === 'en' ? 'English（en）' : '当地名称'}
${center ? `所选城市中心（纬度、经度）：${center}\n` : ''}请为 BI1BIF IC-705 日版 beta v1.9.26 生成佳明来源的 APRS 矢量地图 ZIP。公开版 v1.9.2 使用旧版栅格地图。请按下方规格自行编写并运行程序，直接交付成品。从 https://garmin.opentopomap.org/ 找到对应地区，选 Garmin 地图下载，跳过等高线和 BaseCamp 版本。确认原始 IMG 为可读的经典格式，检查 DSKIMG/GARMIN 标记和 TRE/RGN/LBL 分区。从 FAT 块读取所需分区，用 TRE 找到覆盖选区的细分图和级别，从 RGN、LBL 及 NET 解出线面与路名。可复用通用经典 IMG 解析库，例如 https://github.com/artterrm/garmin-img-parser 。输出保留矢量线面指令。

先确认城市所在位置，在数据范围内截取城市及周边。大范围国家图未指定城市时向用户询问。先生成 Z9–Z10 底图，越细的档位越集中在城市附近。未指定城市中心最高 Z15，明确选择城市且源数据覆盖时才补附近 Z16。远景减少次要道路和街道字样。中文优先用源数据原名或 https://www.geonames.org/export/ 的中文地名。IMG 缺少中文路名时，可用同区域 OSM PBF 的 name:zh-Hans、name:zh、name:zh-Hant 或 name 补文字坐标。英文优先已有英文或罗马字，缺译名则保留源字样。在 README 标注数据网址和日期、OpenTopoMap（CC BY-NC-SA 4.0）、© OpenStreetMap contributors（ODbL）、SRTM 和 GeoNames（CC BY 4.0）。`;
  return `${lead}\n\n${garminSpec}`;
}

function buildPrompt() {
  const location = area.selection;
  const region = [location?.city,location?.region,location?.country].filter(Boolean).join(', ');
  const code = language.value;
  if (document.querySelector('[name="map-source"]:checked')?.value === 'garmin') {
    return garminPrompt(region || (isEnglish() ? '[choose a country and city]' : '【选择国家和城市】'),code,location?.point);
  }
  if (isEnglish()) return `Map area: ${region || '[choose a country, province or city]'}
Map language: ${code === 'en' ? 'English (en)' : code === 'zh' ? 'Chinese (zh)' : 'Local names'}
${location?.point ? `Selected city center (latitude, longitude): ${location.point[1]}, ${location.point[0]}\n` : ''}

Generate an offline APRS map ZIP for the BI1BIF IC-705 v1.9.2 J140 and E140 firmware. Check that you can download data, execute code and return the output file. Write and run your own conversion script using general-purpose libraries such as Python osmium and Pillow, or equivalent tools. Perform the work and return the finished ZIP.

1. Resolve each named city or region separately. Coordinates are latitude, longitude unless explicitly labeled. If the user gives only a point and no extent, use about 5 km around it and state this assumption. Download the smallest actual OpenStreetMap .osm.pbf extract that covers the requested area. For China use https://osm.asia/ or the optional directory ${sourceDirectory}, with https://download.geofabrik.de/ as a fallback and as the main source elsewhere. Resolve the actual download on the source site. Check that it parses as OSM PBF and covers the request. Record the exact URL and data date. If needed, crop a larger extract with osmium extract --strategy complete_ways. Ask only if the location is ambiguous or a requested extent cannot fit without narrowing it. Use source vectors for offline rendering.
2. Render roads, water and settlements on a dark basemap from the PBF. Use the IC-705 muted gray-blue road strokes ${ROAD_COLORS.join(", ")} for ranks 1 through 6, from service and pedestrian streets through local streets, tertiary, secondary, primary, and motorways or trunk roads. Prioritize settlements and major roads in the label layout, suppress nearby duplicates and overlapping labels, and draw local streets at finer zooms. English name priority is name:en, int_name, name:latin, name. Chinese priority is name:zh-Hans, name:zh, name:zh-Hant, name, name:en. For local names prefer name. Use the selected priority for on-map and popup labels. Use Web Mercator XYZ with Y increasing south. For longitude λ in degrees and latitude φ in radians clamped to ±85.05112878°, u=(λ+180)/360 and v=(1-asinh(tan(φ))/π)/2. At zoom z a tile is 256×256 pixels and its X/Y indices are floor(u·2^z), floor(v·2^z). For indexes use X=floor(u·2^26) with wrap at 2^26, and Y=clamp(floor(v·2^26),0,2^26−1).
3. Build regional maps in layers. Cover every selected city or region with Z9 and Z10, and index the entire base coverage. Keep Z11 and Z12 region-wide where the tile budget permits. Use progressively smaller areas around the main city at finer levels. For a small city, retain its full extent at finer levels where it fits. With no coordinates, use the requested city or choose a named place in the extract, preferring cities, then towns and smaller settlements. Within a category use capital status, population, then distance to the regional midpoint. Cap automatic detail at Z15. Generate Z16 only around an explicit user-supplied center with enough source coverage. Use a validated administrative or extract boundary when available, otherwise use the source extent. Split large areas into adjoining parts, each carrying its own Z9–Z10 base and at least one tile of padding for the 480×272 viewport. For overlaps use the actual boundary if known, otherwise prefer the smaller source area. Keep a real global Z3–Z5 overview based on Natural Earth land polygons from ${naturalEarth}, one index for all areas and one ZIP. State the base coverage, local detail coverage and actual zoom range for each file. Test off-center points within each region and both sides of adjoining boundaries: those points must select a regional file with complete Z9 and Z10 viewports, including outside its Z15 detail. If more than 32 parts are needed, report the actual limit and propose dividing the conversion into smaller packages.
4. Write the following binary formats. All multi-byte integers and RGB565 pixels are little-endian. In Python, <8I means eight unsigned 32-bit integers.
   • OVERVIEW.MAP and each detail .MAP use header <8I [0x3530374D,1,32+24*n,totalFileBytes,256,1,n,0]. Follow with n descriptors <6I [z,tileX,tileY,tileWidth,tileHeight,tileOffset] in increasing z order, 1≤n≤8. Tile rectangles have positive dimensions and must fit inside the 2^z by 2^z world grid. Split wrapped detail coverage at the date line into separate rectangles. Zero-pad to byte 512 for the first level. Append consecutive level blocks. Within a level write tiles by Y row then X column, and pixels in each tile top-to-bottom, left-to-right. Each tile is exactly 131072 bytes. RGB565 is ((R>>3)<<11)|((G>>2)<<5)|(B>>3). Each next offset is the current offset plus 131072×tileWidth×tileHeight. totalFileBytes equals the final tile end plus the popup block length. Each .MAP must be at most 0x7fffffff bytes.
   • Immediately after the last detail tile append MPN1. Header <7I [0x314E504D,9,left,top,width,height,labelCount], then width×height uint16 label IDs by rows. Grid coordinates are X>>9 and Y>>9 with header origins subtracted. Width/height each 1–1024, labelCount≤65535. Use 0 where no useful name is nearby and otherwise the 1-based ID of a nearby named street or settlement. Then write one 280-byte record per label, made of two 80×14 1-bit masks, 10 bytes per row, MSB first. The first 140 bytes contain the outline plus fill and the last 140 contain the fill. Fit the text to the mask. Split a region if its required label grid exceeds 1024 in either dimension. The overview may omit MPN1.
   • ATLAS.IDX uses header <7I [0x31585441,shift,left,top,width,height,n], with 8≤shift≤18 and 1≤n≤32. Follow with n null-padded 12-byte ASCII detail filenames, then width×height single-byte IDs row by row. Total length is 28+12*n+width*height and at most 0x7fffffff. Use names such as MAP01.MAP, a 1–7 character stem with uppercase letters, digits or hyphens. Grid coordinates are X>>shift and Y>>shift with header origins subtracted. Keep the rectangle inside the 2^(26−shift) square grid. Use 0 outside all requested regional coverage and 1–n for the corresponding regional file. Start at shift 9. For distant regions you can increase shift to keep the table small. Check that every assigned cell is within the file's Z9 and Z10 base coverage. For overlapping inputs choose each automatic center from places assigned to its own region whenever possible. OVERVIEW.MAP stays out of the filename table.
   • Byte-count check: a one-level, one-tile test block has its tile start at 512 and end at 131584. A 1×1 MPN1 grid with one label takes 310 bytes, making totalFileBytes 131894 when appended. This is a size example only.
5. Package README.txt and IC-705/MAPS/{ATLAS.IDX,OVERVIEW.MAP,all indexed .MAP files} at the ZIP root without an enclosing folder. Include OSM attribution (https://www.openstreetmap.org/copyright), Natural Earth attribution and source dates. Read the ZIP back independently. Verify CRCs, filenames, exact byte lengths, offsets, each label ID and bitmap bounds. For sample coordinates in every requested region and near adjoining boundaries, check that the catalog selects the intended .MAP and that the represented level has every tile in a 480×272 viewport. The viewport center pixel at z is (X>>(18−z),Y>>(18−z)). Confirm a real road and nearby label render wherever those features exist. Return the actual ZIP or download link, coverage, language, size and SHA-256. Report a concrete blocker if you cannot execute, produce or verify the file. The user installs the ZIP at the microSD root and opens QUICK → APRS MAP.`;
  return `地图地区：${region || '【选择国家、省份或城市】'}
地图语言：${code === 'en' ? 'English（en）' : code === 'zh' ? '中文（zh）' : '当地名称'}
${location?.point ? `所选城市中心（纬度、经度）：${location.point[1]}, ${location.point[0]}\n` : ''}

请为 BI1BIF IC-705 v1.9.2 日版 J140 和欧／美版 E140 固件生成 APRS 离线地图 ZIP。先确认能下载数据、执行代码和返回成品文件。用 Python 的 osmium、Pillow 等通用库自行编写并运行转换程序，完成下载、渲染、写文件、校验和打包，最后直接交付 ZIP。

1. 逐一识别填写的城市或地区。坐标默认纬度在前、经度在后，一律以用户明写的字段为准。只给一个点且没写范围时，取该点周边约 5 公里并说明假设。下载能覆盖实际选区的最小 OpenStreetMap .osm.pbf。中国优先用 https://osm.asia/ 或项目中国目录 ${sourceDirectory}，也可用 https://download.geofabrik.de/，其他地区优先用 Geofabrik。从源站核对真实链接，验证 PBF 可解析并覆盖所选地区，记录准确下载网址和数据日期。必要时用 osmium extract --strategy complete_ways 裁剪。只有地名有歧义或无法保证所选范围时才向用户确认。离线地图从源矢量数据绘制。
2. 将 PBF 中的道路、水系、居民地绘到深色底图。道路采用 IC-705 的灰蓝配色 ${ROAD_COLORS.join("、")}，依次用于服务和步行道路、普通街道、三级道路、二级道路、主干道、高速和干线。优先标注居民地和主路，避免地名局部重复及相互遮挡，次要街道在更细档绘制。英文地名按 name:en、int_name、name:latin、name 取值。中文按 name:zh-Hans、name:zh、name:zh-Hant、name、name:en 取值。当地名称优先 name。地图文字和弹窗共用对应选项的顺序。采用 Web Mercator XYZ，Y 向南递增。经度 λ 用度，纬度 φ 限于 ±85.05112878° 后转弧度，u=(λ+180)/360，v=(1-asinh(tan(φ))/π)/2。z 级瓦片为 256×256，坐标为 floor(u·2^z)、floor(v·2^z)。索引世界坐标 X=floor(u·2^26)，达到 2^26 时回卷，Y=clamp(floor(v·2^26),0,2^26−1)。
3. 区域图按层生成。先给每个所选城市、省份或其他地区铺满 Z9、Z10，并为完整底图登记索引。瓦片预算允许时，Z11、Z12 也覆盖全区。更细档围绕主要城市逐级缩小范围，小城市在预算允许时可全域保留更细档。坐标留空时，以用户指定的城市或源数据中的居民地作中心，优先城市，再选城镇和较小居民地。同类按首府、人口和离选区中心的距离择优。自动详情最高 Z15，只有用户明确填写中心且源图覆盖完整视窗时，才在该点附近补 Z16。能取得有效行政区或数据提取边界时使用该边界，其他情况用源数据范围。大区域拆成相接分块，每块都有自己的 Z9–Z10，为 480×272 视窗至少预留一圈瓦片。重叠区优先按实际边界归属，缺边界时优先较小的源地图范围。用 Natural Earth 陆地矢量 ${naturalEarth} 单独生成 Z3–Z5 世界概览。所有选区共用一个索引和一个 ZIP，逐文件说明底图范围、详情范围和实际档位。验收必须包括选区内但在 Z15 详情圈外的点，以及相接边界的两侧。这些点都应选到区域图，且 Z9 和 Z10 能画满视窗。超过 32 块时说明限制，建议分批转换。
4. 按以下规格写机身文件。多字节整数和 RGB565 像素均为小端序。Python 的 <8I 表示 8 个无符号 32 位整数。
   • OVERVIEW.MAP 和各详情 .MAP 的头为 <8I [0x3530374D,1,32+24*n,总文件字节数,256,1,n,0]。随后按 z 升序写 n 个 <6I [z,左侧瓦片X,顶部瓦片Y,宽瓦片数,高瓦片数,本级瓦片起始偏移]，1≤n≤8。宽高为正，瓦片矩形不得超过 2^z×2^z 的全球瓦片范围。跨日期变更线的详情分成两侧矩形。补零至偏移 512，从此连续写各级瓦片。级内按 Y 行再 X 列，瓦片内像素从上到下、从左到右。每块 131072 字节，RGB565 为 ((R>>3)<<11)|((G>>2)<<5)|(B>>3)。下一档偏移为本档偏移加 131072×宽×高。总大小为最后一档末尾加地名尾块长度，每个 .MAP 最大 0x7fffffff 字节。
   • 详情图最后一块瓦片后紧接 MPN1。按 <7I [0x314E504D,9,left,top,width,height,labelCount] 写头，再按行写 width×height 个 uint16 地名 ID。网格坐标为 X>>9、Y>>9 分别减 left、top。宽、高均为 1–1024，labelCount≤65535。无合适地名用 0，其余为从 1 起算的附近街道或居民地 ID。随后每个地名写 280 字节，包含两个 80×14 单色位图，每行 10 字节，高位在左。前 140 字节为描边并包含文字，后 140 字节为文字本身。字形应放得下，网格超限则拆分详情区。概览图可省略 MPN1。
   • ATLAS.IDX 的头为 <7I [0x31585441,shift,left,top,width,height,n]，8≤shift≤18，1≤n≤32。随后写 n 个补零至 12 字节的 ASCII 文件名，再按行写 width×height 个单字节区域 ID。总长为 28+12*n+width*height，最大 0x7fffffff。文件名用 MAP01.MAP 这样的形式，主名 1–7 位，只用大写字母、数字和连字符。网格坐标为 X>>shift、Y>>shift 分别减 left、top，矩形不得超出边长为 2^(26−shift) 的全球网格。所有选区外用 0，1–n 对应实际区域文件。从 shift 9 起步，远距离多区可提高 shift 缩小索引。校验每个非零单元都在所指文件的 Z9 和 Z10 底图内。源地图有重叠时，自动中心尽量选在本区索引实际分配的位置。OVERVIEW.MAP 不进文件表。
   • 字节数算例：一级一瓦片的测试文件，瓦片从 512 开始，到 131584 结束。如果再接一个 1×1、含一个地名的 MPN1，尾块长 310 字节，总长为 131894。这个例子仅用于核算长度。
5. ZIP 根目录直接放 README.txt 和 IC-705/MAPS/，里面含 ATLAS.IDX、OVERVIEW.MAP 和索引引用的所有 .MAP。README 记录数据来源、日期、覆盖范围、档位、语言及 © OpenStreetMap contributors（https://www.openstreetmap.org/copyright）和 Natural Earth 署名。用独立读回步骤校验 ZIP CRC、文件名、精确字节数、偏移、地名 ID 与位图范围。为每个区域及相接边缘取样，确认索引选到对应 .MAP，承诺档位可覆盖 480×272 视窗。z 级视窗中心像素为 (X>>(18−z),Y>>(18−z))。源地图有道路和地名的地方，要抽查绘出。交付实际 ZIP 文件或下载链接、覆盖、语言、大小和 SHA-256。无法执行或校验时说明具体原因。成品解压到 TF 卡根目录，在电台打开 QUICK → APRS MAP。`;
}

function update() {
  prompt.value = buildPrompt();
  status.textContent = '';
}

language.addEventListener('map-language-change', update);
document.querySelector('.map-source-actions a[href="#china-map-downloads"]').addEventListener('click', () => {
  byId('china-map-downloads').open = true;
});
document.addEventListener('map-city-change', update);
for (const control of document.querySelectorAll('[name="map-source"]')) control.addEventListener('change',update);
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
