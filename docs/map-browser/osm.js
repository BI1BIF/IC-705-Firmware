import {NodeReferences, MapDensityError} from './node-references.js?v=1';
// OSM file and primitive field numbers follow the OSM-binary protobuf schemas.
const decoder = new TextDecoder();
const MAX_BLOCK = 32 * 1024 * 1024;
const signed = (n) => n % 2 ? -(n + 1) / 2 : n / 2;

class Proto {
  constructor(bytes) {
    this.bytes = bytes;
    this.pos = 0;
  }

  get more() { return this.pos < this.bytes.length; }

  number() {
    let n = 0;
    for (let factor = 1; factor < 2 ** 56 && this.more; factor *= 128) {
      const byte = this.bytes[this.pos++];
      n += (byte & 127) * factor;
      if (byte < 128 && Number.isSafeInteger(n)) return n;
    }
    throw new Error('Invalid PBF number');
  }

  skipNumber() {
    for (let i = 0; i < 10 && this.more; i++) if (this.bytes[this.pos++] < 128) return;
    throw new Error('Invalid PBF number');
  }

  field() { return this.number(); }

  data() {
    const size = this.number();
    const end = this.pos + size;
    if (end > this.bytes.length) throw new Error('Truncated PBF field');
    const bytes = this.bytes.subarray(this.pos, end);
    this.pos = end;
    return bytes;
  }

  skip(wire) {
    if (wire === 0) this.skipNumber();
    else if (wire === 2) this.data();
    else if (wire === 1 || wire === 5) this.pos += wire === 1 ? 8 : 4;
    else throw new Error('Unsupported PBF field');
    if (this.pos > this.bytes.length) throw new Error('Truncated PBF field');
  }
}

function select(bytes, fields) {
  const reader = new Proto(bytes);
  while (reader.more) {
    const tag = reader.field();
    const handle = fields[tag >>> 3];
    if (handle) handle(reader, tag & 7);
    else reader.skip(tag & 7);
  }
}

async function unpack(bytes) {
  let raw, zipped, size;
  select(bytes, {1: p => raw = p.data(), 2: p => size = p.number(), 3: p => zipped = p.data()});
  if (raw) return raw;
  if (!zipped || !(size > 0 && size <= MAX_BLOCK)) throw new Error('Unsupported PBF block compression');
  const stream = new Blob([zipped]).stream().pipeThrough(new DecompressionStream('deflate')).getReader();
  const output = new Uint8Array(size);
  let offset = 0;
  try {
    for (;;) {
      const {value, done} = await stream.read();
      if (done) break;
      if (offset + value.length > size) throw new Error('Incorrect PBF block size');
      output.set(value, offset);
      offset += value.length;
    }
  } finally {
    await stream.cancel();
  }
  if (offset !== size) throw new Error('Truncated PBF block');
  return output;
}

async function* blocks(file) {
  let offset = 0;
  const read = async (size) => {
    if (size < 1 || offset + size > file.size) throw new Error('Truncated PBF file');
    const data = await file.slice(offset, offset + size).arrayBuffer();
    offset += size;
    return data;
  };
  while (offset < file.size) {
    const headerSize = new DataView(await read(4)).getUint32(0);
    if (headerSize > 64 * 1024) throw new Error('Invalid PBF header');
    let name, length;
    select(new Uint8Array(await read(headerSize)), {1: p => name = decoder.decode(p.data()), 3: p => length = p.number()});
    if (!(length > 0 && length <= MAX_BLOCK + 1024)) throw new Error('Invalid PBF block length');
    const data = await read(length);
    yield {name, bytes: await unpack(new Uint8Array(data)), fraction: offset / file.size};
  }
}

function headerBounds(bytes) {
  let bounds;
  const supported = new Set(['OsmSchema-V0.6', 'DenseNodes']);
  select(bytes, {
    1: p => {
      const values = [];
      const record = (i) => r => values[i] = signed(r.number()) / 1e9;
      select(p.data(), {1: record(0), 4: record(1), 2: record(2), 3: record(3)});
      if (values.length === 4 && values.every(Number.isFinite)) bounds = values;
    },
    4: p => {
      const feature = decoder.decode(p.data());
      if (!supported.has(feature)) throw new Error(`Unsupported PBF feature: ${feature}`);
    },
  });
  return bounds;
}

export async function readBounds(file) {
  for await (const {name, bytes} of blocks(file)) {
    if (name === 'OSMHeader') return headerBounds(bytes);
    break;
  }
  throw new Error('Missing OSMHeader');
}

const nameKeys = {
  local: ['name', 'name:en'], en: ['name:en', 'int_name', 'name:latin', 'name:zh-Latn', 'name:zh_pinyin', 'name:zh-Latn-pinyin', 'name'],
  zh: ['name:zh-Hans', 'name:zh', 'name:zh-Hant', 'name', 'name:en'],
};
// A language tag alone is not a guarantee, even name:en may be bilingual.
const latinText = /^[\p{Script=Latin}\p{M}0-9 .,'’ʻʼ&+#:/()–—-]+$/u;
const usable = value => latinText.test(value) && /[\p{Script=Latin}0-9]/u.test(value);
export function englishLabel(tags) {
  for (const key of nameKeys.en) {
    if (!tags[key]) continue;
    const value = tags[key].normalize('NFKC').trim();
    if (usable(value)) return value;
    // Only separate explicitly delimited alternatives, never splice partial names.
    for (const field of value.split(/[;|/]/u)) {
      const parts = /^([^()]*)\(([^()]*)\)$/u.exec(field.trim());
      for (const part of parts ? parts.slice(1) : [field]) {
        const candidate = part.trim();
        if (usable(candidate) && /\p{Script=Latin}/u.test(candidate)) return candidate;
      }
    }
  }
  return '';
}

const ranks = {motorway: 6, trunk: 6, primary: 5, secondary: 4, tertiary: 3,
  unclassified: 2, residential: 2, living_street: 2, service: 1, pedestrian: 1};
const places = new Set(['city', 'town', 'suburb', 'quarter', 'village', 'hamlet', 'neighbourhood']);
export const project = (lon, lat) => {
  const clipped = Math.max(-85.0511287798066, Math.min(85.0511287798066, lat));
  return [(lon + 180) / 360, Math.max(0, Math.min(1, (1 - Math.asinh(Math.tan(clipped * Math.PI / 180)) / Math.PI) / 2))];
};
export const unproject = ([x, y]) => [x * 360 - 180, Math.atan(Math.sinh(Math.PI * (1 - 2 * y))) * 180 / Math.PI];

function tags(keys, values, strings) {
  const result = Object.create(null);
  while (keys.more && values.more) result[strings[keys.number()]] = strings[values.number()];
  return result;
}


export async function readMap(file, center, language, notify, smallerRegions, countryOverview = false, maxZoom = 16) {
  if (countryOverview) return readFeatures(file, center, language, notify, smallerRegions, true, true);
  // Catch asynchronous scan failures as well as synchronous validation errors.
  // The lightest scan retains local nodes by location without keeping national
  // reference lists for every service road or forest boundary.
  for (let pass = maxZoom === 13 ? 2 : 0; pass <= 2; ++pass) {
    try {
      return await readFeatures(file, center, language, notify, smallerRegions,
        pass > 0, false, false, pass === 2, maxZoom);
    } catch (error) {
      if (!(error instanceof MapDensityError) || pass === 2) throw error;
      notify('retry', pass + 1);
    }
  }
}

// PBF permits an absent HeaderBBox. Only scan node coordinates in that case.
export function inferBounds(file, notify) {
  return readFeatures(file, null, 'local', notify, [], false, false, true);
}

async function readFeatures(file, center, language, notify, smallerRegions, lighterProvince, countryOverview = false, boundsOnly = false, compact = false, maxZoom = 16) {
  const nodes = new Map();
  const regionalRefs = new Set();
  // A collision retains an extra coordinate only. Way lookup still uses full OSM IDs.
  // This bounds compact reference storage even for extracts with >16M references.
  const detailRefs = compact ? {
    bits:new Uint8Array(1<<23),
    add(id) { this.bits[(id>>>3)&0x7fffff] |= 1<<(id&7); },
    has(id) { return this.bits[(id>>>3)&0x7fffff] & (1<<(id&7)); },
    finish() {},
    clear() { this.bits = null; },
  } : new NodeReferences();
  const localNames = [];
  const paths = [];
  const label = language === 'en' ? englishLabel : t => nameKeys[language].map(key => t[key]).find(Boolean) || '';
  let detailCenter;
  let observed;
  let bounds;
  let headerSeen = false;

  for (const phase of ['survey', 'nodes', 'roads']) {
    for await (const {name, bytes, fraction} of blocks(file)) {
      notify(phase, fraction);
      if (name === 'OSMHeader') {
        headerSeen = true;
        if (phase === 'survey') {
          bounds = headerBounds(bytes);
        }
        continue;
      }
      if (name !== 'OSMData') continue;
      if (!headerSeen) throw new Error('Missing OSMHeader');
      let strings;
      const groups = [];
      let granularity = 100, latOffset = 0, lonOffset = 0;
      const offset = (p) => {
        const start = p.pos;
        let n = 0n, shift = 0n;
        for (let i = 0; i < 10 && p.more; i++, shift += 7n) {
          const byte = p.bytes[p.pos++];
          n |= BigInt(byte & 127) << shift;
          if (byte < 128) return Number(BigInt.asIntN(64, n));
        }
        throw new Error(`Invalid PBF offset at ${start}`);
      };
      select(bytes, {
        1: p => {
          const table = [];
          select(p.data(), {1: q => table.push(decoder.decode(q.data()))});
          strings = table;
        },
        2: p => groups.push(p.data()), 17: p => granularity = p.number(),
        19: p => latOffset = offset(p), 20: p => lonOffset = offset(p),
      });
      if (!strings) throw new Error('Missing PBF string table');
      const addNode = (id, lat, lon) => {
        const x = (lonOffset + lon * granularity) / 1e9;
        const y = (latOffset + lat * granularity) / 1e9;
        if (phase === 'survey') {
          if (!bounds) {
            observed ??= [x, y, x, y];
            observed[0] = Math.min(observed[0], x);
            observed[1] = Math.min(observed[1], y);
            observed[2] = Math.max(observed[2], x);
            observed[3] = Math.max(observed[3], y);
          }
          return [x, y];
        }
        const normalizedX = (x + 180) / 360;
        if (regionalRefs.has(id) || Math.abs(normalizedX - detailCenter[0]) <= 12 / 8192) {
          const point = project(x, y);
          if (regionalRefs.has(id) || (Math.abs(point[1] - detailCenter[1]) <= 12 / 8192 && detailRefs.has(id))) nodes.set(id, point);
        }
      };
      const addPlace = (t, point) => {
        if (countryOverview && !['city','town'].includes(t.place)) return;
        if (!boundsOnly && places.has(t.place) && (!bounds || within(point, bounds))) {
          const name = label(t);
          // Retain untranslated places for automatic centre selection only.
          if (name || (language === 'en' && t.name)) localNames.push({name, point: project(...point), kind: t.place,
            population: Number(t.population?.replace(/[,. ]/g, '')) || 0,
            capital: t.capital === 'yes' ? 1 : Number(t.capital) || Infinity,
            overlaps: smallerRegions.some(region => within(point, region))});
        }
      };
      for (const group of groups) {
        select(group, {
          ...(phase !== 'roads' ? {
          1: p => {
            let id, lat, lon;
            let keys = new Proto([]), values = new Proto([]);
            select(p.data(), {1: q => id = signed(q.number()), 2: q => keys = new Proto(q.data()),
              3: q => values = new Proto(q.data()), 8: q => lat = signed(q.number()), 9: q => lon = signed(q.number())});
            const point = addNode(id, lat, lon);
            if (point && keys.more) addPlace(tags(keys, values, strings), point);
          },
          2: p => {
            let ids, lats, lons, labels = new Proto([]);
            select(p.data(), {1: q => ids = new Proto(q.data()), 8: q => lats = new Proto(q.data()),
              9: q => lons = new Proto(q.data()), 10: q => labels = new Proto(q.data())});
            if (!ids || !lats || !lons) throw new Error('Incomplete PBF node columns');
            let id = 0, lat = 0, lon = 0;
            while (ids.more) {
              id += signed(ids.number()); lat += signed(lats.number()); lon += signed(lons.number());
              const point = addNode(id, lat, lon);
              let t;
              while (labels.more) {
                const key = labels.number();
                if (!key) break;
                const value = labels.number();
                if (point) (t ??= Object.create(null))[strings[key]] = strings[value];
              }
              if (t) addPlace(t, point);
            }
            if (lats.more || lons.more || labels.more) throw new Error('Mismatched PBF node columns');
          },
          } : {}),
          ...(!boundsOnly && phase !== 'nodes' ? {
          3: p => {
            let keys = new Proto([]), values = new Proto([]), refs;
            select(p.data(), {2: q => keys = new Proto(q.data()), 3: q => values = new Proto(q.data()), 8: q => refs = new Proto(q.data())});
            const t = tags(keys, values, strings);
            const rank = ranks[t.highway?.replace(/_link$/, '')];
            const water = ['river', 'canal', 'stream'].includes(t.waterway);
            const area = t.natural === 'water' ? '#355665' : t.leisure === 'park' || t.landuse === 'forest' ? '#304137' : '';
            if (!(refs && (rank || water || area))) return;
            if (maxZoom < 15 && rank === 1) return;
            if (countryOverview && rank !== 6 && t.waterway !== 'river') return;
            let id = 0;
            if (phase === 'survey') {
              if (compact ? (rank >= 5 || t.waterway === 'river') : rank >= 4 || t.waterway === 'river' ||
                  t.waterway === 'canal' || (!lighterProvince && t.natural === 'water')) {
                while (refs.more) regionalRefs.add(id += signed(refs.number()));
              } else {
                while (refs.more) detailRefs.add(id += signed(refs.number()));
              }
              return;
            }
            const points = [];
            while (refs.more) points.push(nodes.get(id += signed(refs.number())));
            const name = t.highway?.endsWith('_link') ? '' : label(t);
            if (area) {
              if (points.length > 3 && points.every(Boolean) && points[0] === points.at(-1)) paths.push({points, area});
            } else {
              let segment = [];
              for (const point of [...points, undefined]) {
                if (point) segment.push(point);
                else {
                if (segment.length > 1) paths.push({points: segment, rank: rank || 0, name, highway:t.highway, waterway:t.waterway});
                  segment = [];
                }
              }
            }
          },
          } : {}),
        });
      }
      if (nodes.size > 6_000_000 || regionalRefs.size > 3_000_000 || paths.length > 900_000) {
        throw new MapDensityError('This extract is too dense for one browser conversion. Choose a smaller region.');
      }
    }
    if (phase === 'survey') {
      detailRefs.finish();
      bounds ??= observed;
      if (!bounds || bounds[2] <= bounds[0] || bounds[3] <= bounds[1]) throw new Error('The PBF has no usable area');
      if (bounds[2] - bounds[0] > 180) throw new Error('Choose separate extracts on each side of the date line or smaller regions.');
      if (boundsOnly) return bounds;
      if (center && !within(center, bounds)) throw new Error('Map center is outside the source file');
      const midpoint = project((bounds[0] + bounds[2]) / 2, (bounds[1] + bounds[3]) / 2);
      const candidates = localNames.filter(({kind}) => ['city', 'town', 'village', 'suburb'].includes(kind));
      const placeRank = {city: 0, town: 1, village: 2, suburb: 3};
      const distance = ([x, y]) => (x - midpoint[0]) ** 2 + (y - midpoint[1]) ** 2;
      candidates.sort((a, b) => Number(a.overlaps) - Number(b.overlaps) || placeRank[a.kind] - placeRank[b.kind] || a.capital - b.capital ||
        b.population - a.population || distance(a.point) - distance(b.point));
      detailCenter = center ? project(...center) : candidates[0]?.point ?? midpoint;
    }
    if (phase === 'nodes') {regionalRefs.clear(); detailRefs.clear();}
  }
  if (!headerSeen || !nodes.size) throw new Error('The selected area has no usable map data');
  return {origin: unproject(detailCenter), bounds, paths, places: language === 'en' ? localNames.filter(p => p.name) : localNames, nodeCount: nodes.size, lighterProvince, compact};
}

export const within = ([x, y], [w, s, e, n]) => x >= w && x <= e && y >= s && y <= n;
