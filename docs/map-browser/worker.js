import {MapDensityError} from './node-references.js?v=1';
import {readBounds, readMap, unproject, within} from './osm.js?v=193-pbf';
import {buildAtlas, buildIndex, mapParts, preparePaths} from './atlas.js?v=193-pbf';
import {atlasEntry, atlasZip} from './zip.js?v=4';
import {unpackGarmin} from './garmin-archive.js?v=1';
import {openGarminImg} from './garmin-img.js?v=1';
import {buildGarminVector} from './garmin-vector.js?v=193-pbf';
import {buildPbfVector} from './pbf-vector.js?v=193-pbf';

const tfPath = 'IC-705/MAPS/';
const coordinates = (x, y) => unproject([x, y]).map(number => number.toFixed(5)).join(', ');
const area = ([w, s, e, n]) => (e - w) * (n - s);

let activeGarmin;

async function convertGarmin({files:[file], center, language, labelFile}) {
  const controller = new AbortController();
  const {signal} = controller;
  activeGarmin = controller;
  const start = performance.now();
  let lastPercent = -1;
  const notify = (stage, value) => {
    const [min,max] = {unpack:[0,24],survey:[24,40],nodes:[40,49],roads:[49,59],draw:[60,96],zip:[96,99]}[stage];
    const percent = Math.floor(min+(max-min)*value);
    if (percent <= lastPercent) return;
    lastPercent = percent;
    self.postMessage({stage,percent,fileNumber:1});
  };
  try {
    const result = await unpackGarmin(file,signal,value=>notify('unpack',value), async image => {
      notify('survey',0);
      const source = await openGarminImg(image,signal);
      let labels;
      if (labelFile) {
        let highWater = 0;
        labels = await readMap(labelFile, center, language, (stage,value)=>{
          highWater = Math.max(highWater,value*.12);
          notify('survey',highWater);
          signal.throwIfAborted();
        }, []);
      }
      return buildGarminVector(source,center,language,labels,notify,signal);
    });
    signal.throwIfAborted();
    notify('zip',.3);
    const {map, details, coverage, center: resolvedCenter} = result;
    const readme = new Blob([`IC-705 APRS Garmin vector map\nSource: ${file.name} · https://garmin.opentopomap.org/\nLanguage: ${language}\nCenter (longitude, latitude): ${resolvedCenter.join(', ')}\n` +
      details.map(({zoom,bounds,roads,omitted})=>`Z${zoom}: ${bounds.map(v=>v.toFixed(5)).join(', ')} · ${roads} line commands · ${omitted} commands omitted for strip limits`).join('\n') +
      '\n\nExtract to the TF card root. Firmware must support BJVEC.MAP (tested with Japanese beta v1.9.26). Keep the legacy ATLAS.IDX and its map files for use outside vector coverage.\n' +
      'Map geometry: OpenTopoMap (CC BY-NC-SA 4.0), based on © OpenStreetMap contributors (ODbL) and SRTM.\nCity names: GeoNames (CC BY 4.0), https://www.geonames.org/\nOSM attribution: https://www.openstreetmap.org/copyright\n']);
    const entries = await Promise.all([atlasEntry(tfPath+'BJVEC.MAP',map),atlasEntry('README.txt',readme)]);
    signal.throwIfAborted();
    const zip = atlasZip(entries);
    self.postMessage({zip,percent:100,evidence:{format:'garmin',source:file.name,inputBytes:file.size,
      outputBytes:zip.size, mapBytes:map.size,center:resolvedCenter,coverage,levels:details,seconds:(performance.now()-start)/1000}});
  } catch (error) {
    if (signal.aborted) self.postMessage({cancelled:true});
    else self.postMessage({error:error.message,code:error instanceof MapDensityError ? 'density' : undefined});
  } finally {
    activeGarmin = undefined;
  }
}

self.onmessage = ({data}) => {
  if (data.cancel) return activeGarmin?.abort();
  if (data.format === 'vector') return convertVector(data);
  return data.format === 'garmin' ? convertGarmin(data) : convertPbf(data);
};

async function convertVector({files,center,language}) {
  const start = performance.now();
  const signal = new AbortController().signal;
  let lastPercent = -1;
  const notify = (stage,fraction,index=0) => {
    const ranges = {survey:[0,20],nodes:[20,43],roads:[43,100],draw:[60,96],zip:[96,99]};
    const [min,max] = ranges[stage];
    const value = min+(max-min)*fraction;
    const percentage = Math.floor(stage==='draw' || stage==='zip' ? value : (100*index+value)*.6/files.length);
    if (percentage <= lastPercent) return;
    lastPercent = percentage;
    self.postMessage({stage,percent:percentage,fileNumber:index+1});
  };
  try {
    const {map,details,extent,inputs,center:resolved} = await buildPbfVector(files,center,language,notify,signal);
    notify('zip',.3);
    const readme = new Blob([`IC-705 APRS PBF vector map\nLanguage: ${language}\nSource files: ${files.map(file=>file.name).join(', ')}\n` +
      `Detail center (longitude, latitude): ${resolved.join(', ')}\n` +
      details.map(({zoom,bounds})=>`Z${zoom}: ${bounds.map(v=>v.toFixed(5)).join(', ')}`).join('\n') +
      '\n\nZ9–Z10 cover the selected extracts. The finest local roads are clustered near the source cities and selected detail center.\n' +
      'Extract to the TF card root. IC-705 J140 v1.9.3 supports BJVEC.MAP. Back up and replace any existing BJVEC.MAP.\n' +
      'Map data © OpenStreetMap contributors, ODbL 1.0: https://www.openstreetmap.org/copyright\n']);
    const entries = await Promise.all([atlasEntry(tfPath+'BJVEC.MAP',map),atlasEntry('README.txt',readme)]);
    const zip = atlasZip(entries);
    self.postMessage({zip,percent:100,evidence:{format:'vector',inputs,extent,center:resolved,levels:details,
      mapBytes:map.size,outputBytes:zip.size,seconds:(performance.now()-start)/1000}});
  } catch (error) {
    self.postMessage({error:error.message,code:error instanceof MapDensityError ? 'density' : undefined});
  }
}

async function convertPbf({files, center, language}) {
  const start = performance.now();
  const stages = {parsed: 0, drawn: 0, compressed: 0};
  const regions = [];
  const stats = {nodes: 0, paths: 0, places: 0};
  let lastPercent = -1;
  let fileIndex = 0;
  const notify = (stage, fraction) => {
    const [min, max] = {survey: [0, 18], nodes: [18, 38], roads: [38, 61], draw: [61, 96], zip: [96, 99]}[stage];
    const within = min + (max - min) * fraction;
    const percent = Math.floor(stage === 'zip' ? within : (fileIndex * 96 + within) / files.length);
    if (percent > lastPercent) {
      self.postMessage({stage, percent, fileNumber: Math.min(fileIndex + 1, files.length)});
      lastPercent = percent;
    }
  };
  try {
    const extents = await Promise.all(files.map(readBounds));
    const planned = extents.map(bounds => bounds ? mapParts(bounds) : []);
    if (planned.reduce((sum, parts) => sum + Math.max(1, parts.length), 0) > 32) {
      throw new Error('The selection needs more than 32 map parts. Convert fewer regions per package.');
    }
    let focusedFile = 0;
    if (center && files.length > 1) {
      const candidates = [];
      for (const [i, bounds] of extents.entries()) {
        if (bounds && within(center, bounds)) {
          candidates.push({i, area: area(bounds)});
        }
      }
      candidates.sort((a, b) => a.area - b.area);
      if (!candidates.length) throw new Error('Map center is outside the known bounds of the selected files');
      focusedFile = candidates[0].i;
    }
    for (const [i, file] of files.entries()) {
      fileIndex = i;
      const focus = i === focusedFile ? center : null;
      const maxZoom = focus ? 16 : 15;
      const parseStart = performance.now();
      const extent = extents[i];
      const smallerRegions = extent ? extents.filter(bounds => bounds && area(bounds) < area(extent)) : [];
      const features = await readMap(file, focus, language, notify, smallerRegions);
      preparePaths(features);
      stages.parsed += performance.now() - parseStart;
      stats.nodes += features.nodeCount;
      stats.paths += features.paths.length;
      stats.places += features.places.length;
      const parts = planned[i].length ? planned[i] : mapParts(features.bounds);
      if (regions.length + parts.length + files.length - i - 1 > 32) {
        throw new Error('The selection needs more than 32 map parts. Convert fewer regions per package.');
      }
      for (const [partIndex, part] of parts.entries()) {
        const drawStart = performance.now();
        const {bounds, coverage, levels, map} = buildAtlas(features, part, maxZoom,
          (stage, fraction) => notify(stage, (partIndex + 0.9 * fraction) / parts.length));
        const compressionStart = performance.now();
        stages.drawn += compressionStart - drawStart;
        const filename = `MAP${String(regions.length + 1).padStart(2, '0')}.MAP`;
        const entry = await atlasEntry(tfPath + filename, map);
        stages.compressed += performance.now() - compressionStart;
        regions.push({filename, entry, source: file.name, bounds, coverage, levels, sourceArea: area(features.bounds),
          maxZoom: levels.at(-1).zoom, center: features.origin, lighterProvince: features.lighterProvince});
        notify('draw', (partIndex + 1) / parts.length);
      }
    }
    const index = buildIndex(regions);
    notify('zip', .5);
    const region = language === 'zh' ? 'zh' : 'en';
    const response = await fetch(`overview-${region}.map.gz`);
    if (!response.ok || !response.body) throw new Error('The world overview asset is unavailable');
    const overview = await new Response(response.body.pipeThrough(new DecompressionStream('gzip'))).blob();
    const details = regions.map(({filename, source, coverage: [w, n, e, s], levels, maxZoom}) => {
      const {left, top, width, height} = levels.at(-1);
      const side = 2 ** maxZoom;
      return `${filename}: ${source}, Z9–Z${maxZoom}\n  Base selection (lon, lat): NW ${coordinates(w, n)}; SE ${coordinates(e, s)}\n` +
        `  Z${maxZoom} tiles: NW ${coordinates(left / side, top / side)}; SE ${coordinates((left + width) / side, (top + height) / side)}`;
    }).join('\n');
    const readme = new Blob([`IC-705 APRS offline maps\n${details}\n\nZ9–Z10 cover the source area. The higher levels cover progressively smaller areas.\nExtract the ZIP to the TF card root. Back up the current IC-705/MAPS folder before replacing it.\nMap data © OpenStreetMap contributors, ODbL 1.0: https://www.openstreetmap.org/copyright\nWorld overview: Natural Earth, public domain\n`]);
    const header = await Promise.all([atlasEntry('README.txt', readme), atlasEntry(tfPath + 'ATLAS.IDX', index),
      atlasEntry(tfPath + 'OVERVIEW.MAP', overview)]);
    const zip = atlasZip([...header, ...regions.map(region => region.entry)]);
    self.postMessage({zip, percent: 100, evidence: {inputBytes: files.reduce((total, file) => total + file.size, 0),
      outputBytes: zip.size, seconds: (performance.now() - start) / 1000, ...stats, stages,
      maps: regions.map(({filename, source, maxZoom, center, coverage, lighterProvince}) =>
        ({filename, source, maxZoom, center, coverage, lighterProvince}))}});
  } catch (error) {
    self.postMessage({error: error.message, code: error instanceof MapDensityError ? 'density' : undefined});
  }
}
