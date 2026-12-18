import {MapDensityError} from './node-references.js?v=1';
import {readMap} from './osm.js?v=195b';
import {atlasEntry, atlasZip} from './zip.js?v=4';
import {unpackGarmin} from './garmin-archive.js?v=1';
import {openGarminImg} from './garmin-img.js?v=1';
import {buildGarminVector} from './garmin-vector.js?v=195b';
import {buildPbfVector} from './pbf-vector.js?v=195b';

const tfPath = 'IC-705/MAPS/';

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
      '\n\nExtract to the TF card root. Keep BJVEC.MAP in IC-705/MAPS/.\n' +
      'Map geometry: OpenTopoMap (CC BY-NC-SA 4.0), based on © OpenStreetMap contributors (ODbL) and SRTM.\nCity names: GeoNames (CC BY 4.0), https://www.geonames.org/\nOSM attribution: https://www.openstreetmap.org/copyright\n']);
    const entries = await Promise.all([atlasEntry(tfPath+'BJVEC.MAP',map),atlasEntry('README.txt',readme)]);
    signal.throwIfAborted();
    const zip = atlasZip(entries);
    self.postMessage({zip,percent:100,evidence:{language,format:'garmin',source:file.name,inputBytes:file.size,
      outputBytes:zip.size, mapBytes:map.size,center:resolvedCenter,coverage,levels:details,seconds:(performance.now()-start)/1000}});
  } catch (error) {
    if (signal.aborted) self.postMessage({cancelled:true});
    else self.postMessage({error:error.message,code:error instanceof MapDensityError ? 'density' : error.code});
  } finally {
    activeGarmin = undefined;
  }
}

self.onmessage = ({data}) => {
  if (data.cancel) return activeGarmin?.abort();
  return data.format === 'garmin' ? convertGarmin(data) : convertVector(data);
};

async function convertVector({files,center,language,levels}) {
  const start = performance.now();
  const signal = new AbortController().signal;
  let lastPercent = -1;
  const notify = (stage,fraction,index=0) => {
    if (stage === 'retry') {
      self.postMessage({stage,percent:Math.max(0,lastPercent),fileNumber:index+1});
      return;
    }
    const ranges = {survey:[0,20],nodes:[20,43],roads:[43,100],draw:[60,96],zip:[96,99]};
    const [min,max] = ranges[stage];
    const value = min+(max-min)*fraction;
    const percentage = Math.floor(stage==='draw' || stage==='zip' ? value : (100*index+value)*.6/files.length);
    if (percentage <= lastPercent) return;
    lastPercent = percentage;
    self.postMessage({stage,percent:percentage,fileNumber:index+1});
  };
  try {
    const {map,details,extent,inputs,center:resolved,popup} = await buildPbfVector(files,center,language,notify,signal,levels);
    notify('zip',.3);
    const readme = new Blob([`IC-705 APRS PBF vector map\nLanguage: ${language}\nSource files: ${files.map(file=>file.name).join(', ')}\n` +
      `Detail center (longitude, latitude): ${resolved.join(', ')}\n` +
      'Popup names '+(popup.limited?'(regional window)':'(full index)')+' W,S,E,N: '+popup.bounds.map(v=>v.toFixed(5)).join(', ')+'\n' +
      (inputs.some(i=>i.compact)?'Compact mode: primary roads and rivers across the region, finer streets near the center.\n':'') +
      details.map(({zoom,bounds})=>`Z${zoom}: ${bounds.map(v=>v.toFixed(5)).join(', ')}`).join('\n') +
      '\n\nZ9–Z10 cover the selected extracts. The finest local roads are clustered near the source cities and selected detail center.\n' +
      'Extract to the TF card root. Use IC-705 J140 or E140 v1.9.5 or later with its matching BIN files for this map (M705 variant 3, MPN2). Back up and replace any existing BJVEC.MAP.\n' +
      'Map data © OpenStreetMap contributors, ODbL 1.0: https://www.openstreetmap.org/copyright\n']);
    const entries = await Promise.all([atlasEntry(tfPath+'BJVEC.MAP',map),atlasEntry('README.txt',readme)]);
    const zip = atlasZip(entries);
    self.postMessage({zip,percent:100,evidence:{language,format:'vector',inputs,popup,extent,center:resolved,levels:details,
      mapBytes:map.size,outputBytes:zip.size,seconds:(performance.now()-start)/1000}});
  } catch (error) {
    self.postMessage({error:error.message,code:error instanceof MapDensityError ? 'density' : error.code});
  }
}
