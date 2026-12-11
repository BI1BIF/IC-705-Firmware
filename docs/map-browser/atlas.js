import {project} from './osm.js?v=193-pbf';
import {ROAD_COLORS} from './road-palette.js?v=1';
import {overviewArea, overviewRoad, overviewPlace, overviewPriority} from './overview-policy.js?v=1';

const TILE = 256;
const TILE_BYTES = TILE * TILE * 2;
const GRID = 1 << 17;
const FONT = '12px "Microsoft YaHei", "PingFang SC", "Yu Gothic", sans-serif';
const WATER_COLOR = '#436677';
const encoder = new TextEncoder();

function words(values, size = values.length * 4) {
  const bytes = new Uint8Array(size);
  const view = new DataView(bytes.buffer);
  values.forEach((value, i) => view.setUint32(i * 4, value, true));
  return bytes;
}

function tileBox(zoom, [west, north, east, south], padding = 1) {
  const size = 2 ** zoom;
  const left = Math.max(0, Math.floor(west * size) - padding);
  const top = Math.max(0, Math.floor(north * size) - padding);
  const right = Math.min(size, Math.ceil(east * size) + padding);
  const bottom = Math.min(size, Math.ceil(south * size) + padding);
  return {zoom, left, top, width: right - left, height: bottom - top};
}

export function mapParts([west, south, east, north]) {
  const [a, b] = project(west, north);
  const [c, d] = project(east, south);
  if (a < 0 || c > 1 || c <= a || d <= b) throw new Error('This extract is outside the usable map area');
  const {left, top, width, height} = tileBox(10, [a, b, c, d], 0);
  const side = 26;
  if (Math.ceil(width / side) * Math.ceil(height / side) > 32) {
    throw new Error('The region needs more than 32 map parts. Convert smaller city or province extracts.');
  }
  const parts = [];
  for (let y = top; y < top + height; y += side) {
    for (let x = left; x < left + width; x += side) {
      parts.push([Math.max(a, x / 1024), Math.max(b, y / 1024), Math.min(c, (x + side) / 1024), Math.min(d, (y + side) / 1024)]);
    }
  }
  return parts;
}

function mapLevels(part, center, maxZoom) {
  const [west, north, east, south] = part;
  const [x, y] = center;
  const hasCenter = x >= west && x < east && y >= north && y < south;
  const levels = [tileBox(9, part), tileBox(10, part)];
  const detailRadius = {11: 11, 12: 13, 13: 10, 14: 12, 15: 13, 16: 9};
  for (let z = 11; z <= maxZoom; z++) {
    const full = tileBox(z, part);
    if (z <= 12 && Math.max(full.width, full.height) <= 28 && full.width * full.height <= 550) {
      levels.push(full);
    } else if (hasCenter) {
      const radius = detailRadius[z] / 2 ** z;
      levels.push(tileBox(z, [Math.max(west, x - radius), Math.max(north, y - radius),
        Math.min(east, x + radius), Math.min(south, y + radius)]));
    } else {
      break;
    }
  }
  return levels;
}

function gridBounds([west, north, east, south]) {
  const left = Math.floor(west * GRID), top = Math.floor(north * GRID);
  return {left, top, width: Math.ceil(east * GRID) - left, height: Math.ceil(south * GRID) - top};
}

function paintLevel(features, level) {
  const {zoom, left, top, width, height} = level;
  const overview = zoom <= 10;
  const scale = (2 ** zoom) * TILE;
  const canvas = new OffscreenCanvas(width * TILE, height * TILE);
  const ctx = canvas.getContext('2d', {willReadFrequently: true});
  ctx.fillStyle = '#232e31';
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  ctx.font = overview ? FONT.replace('12px','15px') : FONT;
  ctx.textAlign = 'center';
  ctx.textBaseline = 'middle';
  ctx.lineJoin = ctx.lineCap = 'round';
  const side = 2 ** zoom;
  const visible = ({minX, minY, maxX, maxY}) => maxX * side >= left && maxY * side >= top &&
    minX * side <= left + width && minY * side <= top + height;
  const pixels = ([x, y]) => [x * scale - left * TILE, y * scale - top * TILE];
  const trace = (points) => {
    ctx.beginPath();
    ctx.moveTo(...pixels(points[0]));
    for (let i = 1; i < points.length; i++) ctx.lineTo(...pixels(points[i]));
  };
  const labels = [];
  const visiblePaths = features.paths.filter(visible);
  for (const path of visiblePaths) {
    const {points, area} = path;
    if (!area || (overview && !overviewArea(path,zoom))) continue;
    trace(points);
    ctx.fillStyle = area;
    ctx.fill();
  }
  const minRank = zoom < 13 ? 4 : zoom < 14 ? 3 : zoom < 15 ? 2 : 1;
  for (const path of visiblePaths) {
    const {points, rank, name} = path;
    if (rank === undefined || (overview ? !overviewRoad(path,zoom) : rank && rank < minRank)) continue;
    trace(points);
    ctx.strokeStyle = rank ? ROAD_COLORS[rank - 1] : WATER_COLOR;
    ctx.lineWidth = rank ? Math.max(1, rank - (zoom < 15 ? 3 : 1)) : 2;
    ctx.stroke();
    if (name && zoom >= 13 && rank >= Math.max(minRank, 2)) {
      const index = Math.floor((points.length - 1) / 2);
      const a = pixels(points[index]);
      const b = pixels(points[index + 1]);
      if (Math.hypot(a[0] - b[0], a[1] - b[1]) >= 17) {
        labels.push([name, (a[0] + b[0]) / 2, (a[1] + b[1]) / 2 - 7, rank]);
      }
    }
  }
  const occupied = new Set();
  const recent = new Set();
  const label = (name, x, y, color) => {
    if (x < 8 || y < 9 || x > canvas.width - 8 || y > canvas.height - 9 || recent.has(name)) return;
    const half = Math.ceil(ctx.measureText(name).width / 2);
    if (x - half < 3 || x + half >= canvas.width - 3) return;
    const cells = [];
    const yPad = overview ? 15 : 0;
    const xPad = overview ? 7 : 3;
    const cell = overview ? 24 : 16;
    for (let row=Math.floor((y-yPad)/cell); row<=Math.floor((y+yPad)/cell); row++) {
      for (let col=Math.floor((x-half-xPad)/cell); col<=Math.floor((x+half+xPad)/cell); col++) cells.push(`${row},${col}`);
    }
    if (cells.some(cell => occupied.has(cell))) return;
    cells.forEach(cell => occupied.add(cell));
    recent.add(name);
    if (overview) {
      ctx.fillStyle = '#202a30';
      ctx.fillRect(x-half-2,y-9,(half+2)*2,18);
    }
    ctx.lineWidth = 2;
    ctx.strokeStyle = '#151d20';
    ctx.fillStyle = color;
    ctx.strokeText(name, x, y);
    ctx.fillText(name, x, y);
  };
  const places = overview ? features.places.filter(place=>overviewPlace(place,zoom))
    .sort((a,b)=>Number(b.kind==='city')*10-Number(a.kind==='city')*10+overviewPriority(b)-overviewPriority(a)) : features.places;
  for (const {name, point, kind} of places) {
    if (overview || zoom >= 14 || ['city', 'town', 'suburb'].includes(kind)) label(name, ...pixels(point), '#e1ecd3');
  }
  labels.sort((a, b) => b[3] - a[3]);
  for (const [name, x, y] of labels) label(name, x, y, '#e4dac6');
  return canvas;
}

function mapTiles(canvas, width, height) {
  const ctx = canvas.getContext('2d');
  const output = new Uint8Array(width * height * TILE_BYTES);
  const view = new DataView(output.buffer);
  let offset = 0;
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const data = ctx.getImageData(x * TILE, y * TILE, TILE, TILE).data;
      for (let i = 0; i < data.length; i += 4, offset += 2) {
        view.setUint16(offset, (data[i] >> 3) << 11 | (data[i + 1] >> 2) << 5 | data[i + 2] >> 3, true);
      }
    }
  }
  return output;
}

export function bitmap(ctx, name) {
  while (name.length > 1 && ctx.measureText(name).width > 75) name = name.replace(/.\u2026?$/u, '…');
  const masks = new Uint8Array(280);
  for (const stroke of [true, false]) {
    ctx.clearRect(0, 0, 80, 14);
    if (stroke) ctx.strokeText(name, 40, 7);
    ctx.fillText(name, 40, 7);
    const rgba = ctx.getImageData(0, 0, 80, 14).data;
    for (let i = 0; i < 1120; i++) {
      if (rgba[i * 4 + 3] >= 96) masks[(stroke ? 0 : 140) + (i >> 3)] |= 128 >> (i & 7);
    }
  }
  return masks;
}

function captionGrid(features, bounds) {
  const {left, top, width, height} = bounds;
  const ids = new Map();
  const pixels = new Uint8Array(width * height * 2);
  const grid = new DataView(pixels.buffer);
  const distances = new Uint8Array(width * height).fill(255);
  const context = new OffscreenCanvas(80, 14).getContext('2d', {willReadFrequently: true});
  Object.assign(context, {font: FONT, textAlign: 'center', textBaseline: 'middle', lineWidth: 2, fillStyle: '#fff', strokeStyle: '#fff'});
  const names = [];
  const mark = (name, x, y, radius) => {
    if (x < -radius || x >= width + radius || y < -radius || y >= height + radius) return;
    for (let dy = Math.max(-radius, -y); dy <= Math.min(radius, height - 1 - y); dy++) {
      for (let dx = Math.max(-radius, -x); dx <= Math.min(radius, width - 1 - x); dx++) {
        const distance = dx * dx + dy * dy;
        const index = (y + dy) * width + x + dx;
        if (distance > radius * radius || distance >= distances[index]) continue;
        if (!ids.has(name) && names.length < 65535) {
          names.push(bitmap(context, name));
          ids.set(name, names.length);
        }
        if (!ids.has(name)) continue;
        distances[index] = distance;
        grid.setUint16(index * 2, ids.get(name), true);
      }
    }
  };
  for (const {name, point} of features.places) mark(name, Math.floor(point[0] * GRID) - left, Math.floor(point[1] * GRID) - top, 12);
  // Streets get priority over a nearby settlement name.
  distances.fill(255);
  for (const {name, rank, points} of features.paths) {
    if (!name || rank < 2) continue;
    for (let index = 1; index < points.length; index++) {
      const a = points[index - 1], b = points[index];
      const ax = a[0] * GRID - left, ay = a[1] * GRID - top;
      const bx = b[0] * GRID - left, by = b[1] * GRID - top;
      if (Math.max(ax, bx) < -3 || Math.min(ax, bx) > width + 3 || Math.max(ay, by) < -3 || Math.min(ay, by) > height + 3) continue;
      const steps = Math.max(1, Math.ceil(Math.max(Math.abs(bx - ax), Math.abs(by - ay))));
      for (let k = 0; k <= steps; k++) mark(name, Math.floor(ax + (bx - ax) * k / steps), Math.floor(ay + (by - ay) * k / steps), 3);
    }
  }
  return new Blob([words([0x314e504d, 9, left, top, width, height, names.length]), pixels, ...names]);
}

export function buildIndex(regions) {
  // A shift up to 17 keeps every index cell inside a single Z9 tile.
  const limit = 16 * 1024 * 1024;
  for (let shift = 9; shift <= 17; shift++) {
    const scale = 2 ** (shift - 9);
    const boxes = regions.map(({bounds, sourceArea}, i) => {
      const {left, top, width, height} = bounds;
      return {x1: Math.floor(left / scale), y1: Math.floor(top / scale), x2: Math.ceil((left + width) / scale),
        y2: Math.ceil((top + height) / scale), area: sourceArea, id: i + 1};
    });
    const left = Math.min(...boxes.map(box => box.x1));
    const top = Math.min(...boxes.map(box => box.y1));
    const width = Math.max(...boxes.map(box => box.x2)) - left;
    const height = Math.max(...boxes.map(box => box.y2)) - top;
    if (width * height > limit) continue;
    const ids = new Uint8Array(width * height);
    for (const {x1, y1, x2, y2, id} of boxes.sort((a, b) => b.area - a.area || b.id - a.id)) {
      for (let y = y1; y < y2; y++) ids.fill(id, (y - top) * width + x1 - left, (y - top) * width + x2 - left);
    }
    const names = new Uint8Array(regions.length * 12);
    for (const [i, region] of regions.entries()) names.set(encoder.encode(region.filename), i * 12);
    return new Blob([words([0x31585441, shift, left, top, width, height, regions.length]), names, ids]);
  }
  throw new Error('The atlas index exceeds the browser size limit');
}

export function preparePaths(features) {
  for (const path of features.paths) {
    path.minX = path.minY = 1;
    path.maxX = path.maxY = 0;
    for (const [x, y] of path.points) {
      path.minX = Math.min(path.minX, x); path.maxX = Math.max(path.maxX, x);
      path.minY = Math.min(path.minY, y); path.maxY = Math.max(path.maxY, y);
    }
  }
}

export function buildAtlas(features, part, maxZoom, notify) {
  const levels = mapLevels(part, project(...features.origin), maxZoom);
  const descriptors = [];
  const maps = [];
  let offset = 512;
  for (const [i, level] of levels.entries()) {
    const {zoom, left, top, width, height} = level;
    descriptors.push(zoom, left, top, width, height, offset);
    const canvas = paintLevel(features, level);
    maps.push(mapTiles(canvas, width, height));
    canvas.width = 1;
    offset += width * height * TILE_BYTES;
    notify('draw', (i + 1) / levels.length);
  }
  const detail = levels.find(level => level.zoom === 14);
  const scale = detail ? 2 ** detail.zoom : 1;
  const caption = detail ? captionGrid(features, gridBounds([
    Math.max(part[0], detail.left / scale), Math.max(part[1], detail.top / scale),
    Math.min(part[2], (detail.left + detail.width) / scale), Math.min(part[3], (detail.top + detail.height) / scale),
  ])) : new Blob();
  if (offset + caption.size > 0x7fffffff) throw new Error('A .MAP file exceeds the radio size limit');
  const header = words([0x3530374d, 1, 32 + 24 * levels.length, offset + caption.size, TILE, 1,
    levels.length, 0, ...descriptors], 512);
  return {bounds: gridBounds(part), coverage: part, levels, map: new Blob([header, ...maps, caption])};
}
