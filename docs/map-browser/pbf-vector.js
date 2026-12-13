import {project, unproject, readBounds, inferBounds, readMap, within} from './osm.js?v=195b';
import {preparePaths} from './atlas.js?v=193-pbf';
import {captionBlock, levelBox, packVector} from './garmin-vector.js?v=195b';
import {MapDensityError} from './node-references.js?v=1';
import {overviewRoad, overviewArea, overviewPriority} from './overview-policy.js?v=1';

const roadTypes = [24, 10, 7, 6, 4, 3, 1];
const placePriority = {city: 40, town: 30, suburb: 20, quarter: 15, village: 10, hamlet: 5, neighbourhood: 3};

export function pbfVectorSource({paths, bounds}) {
  return {
    bounds,
    fromPbf:true,
    *getFeatures(zoom, [west, south, east, north]) {
      const [left, top] = project(west, north);
      const [right, bottom] = project(east, south);
      const overview = zoom <= 10;
      const minimumRoadRank = zoom <= 12 ? 3 : zoom <= 14 ? 2 : 1;
      for (const path of paths) {
        const {rank, points, area, minX, maxX, minY, maxY} = path;
        if (minX > right || maxX < left || minY > bottom || maxY < top) continue;
        if (area) {
          if (!overview || overviewArea(path,zoom)) {
            yield {kind:'polygon', type:area === '#355665' ? 0x32 : 0x14, points, projected:true};
          }
        } else if (overview ? overviewRoad(path, zoom) : !rank || rank >= minimumRoadRank) {
          yield {kind:'line', type:roadTypes[rank], points, projected:true};
        }
      }
    },
  };
}

export function pbfVectorLabels({places, paths}) {
  const namedPlaces = places.map(({point, name, kind, population, capital}) => ({
    point:unproject(point), name, rank:200+(placePriority[kind] ?? 0)+Math.log10(population+1),
    minZoom:kind === 'city' ? 8 : kind === 'town' ? 10 : 13,
    overviewPriority:overviewPriority({capital,population}),
  }));
  const roadNames = paths.filter(({rank,name})=>rank>=3 && name).map(({rank,name,points})=>({
    point:points[points.length>>1], name, rank:10+rank,
  }));
  return {namedPlaces,roadNames};
}

const area = ([west,south,east,north]) => (east-west)*(north-south);

function fullLevel(zoom, [west,south,east,north]) {
  const side = 2**zoom;
  const [x0,y0] = project(west,north);
  const [x1,y1] = project(east,south);
  const left = Math.floor(x0*side), top = Math.floor(y0*side);
  const right = Math.ceil(x1*side), bottom = Math.ceil(y1*side);
  const [w,n] = unproject([left/side,top/side]);
  const [e,s] = unproject([right/side,bottom/side]);
  return {zoom,left,top,width:right-left,height:bottom-top,bounds:[w,s,e,n]};
}

const density = () => new MapDensityError('The selected PBF area is too large for one vector map.');

export async function buildPbfVector(files, center, language, notify, signal, requested = 0) {
  if (![0,5,6,7,8].includes(requested)) throw new Error('Invalid number of levels');
  const maxZoom = 8 + (requested || (center ? 8 : 7));
  const headers = await Promise.all(files.map(readBounds));
  // Resolve missing extents sequentially before choosing the smallest matching file.
  if (center) {
    for (let i=0; i<headers.length; ++i) {
      if (!headers[i]) headers[i] = await inferBounds(files[i], (phase,fraction)=>notify(phase,fraction,i));
    }
  }
  const focusIndex = center ? headers.map((bounds,i)=>({bounds,i}))
    .filter(({bounds})=>bounds && within(center,bounds)).sort((a,b)=>area(a.bounds)-area(b.bounds))[0]?.i : -1;
  if (center && focusIndex === undefined) throw new Error('The selected city is outside the uploaded PBF areas');
  const sources = [], geoNames = [], roadNames = [], inputs = [];
  let points = 0, paths = 0;
  for (const [index,file] of files.entries()) {
    const smaller = headers[index] ? headers.filter(bounds=>bounds && area(bounds)<area(headers[index])) : [];
    const focus = index === focusIndex ? center : null;
    const source = await readMap(file,focus,language,(phase,fraction)=>notify(phase,fraction,index),smaller,false,maxZoom);
    preparePaths(source);
    points += source.nodeCount;
    paths += source.paths.length;
    if (points > 9_000_000 || paths > 900_000) throw density();
    sources.push(pbfVectorSource(source));
    const labels = pbfVectorLabels(source);
    for (const label of labels.namedPlaces) geoNames.push(label);
    for (const label of labels.roadNames) roadNames.push(label);
    inputs.push({source:file.name, bounds:source.bounds, center:source.origin, compact:source.compact});
  }
  const extent = [Math.min(...inputs.map(input=>input.bounds[0])), Math.min(...inputs.map(input=>input.bounds[1])),
    Math.max(...inputs.map(input=>input.bounds[2])), Math.max(...inputs.map(input=>input.bounds[3]))];
  if (extent[0]<-180 || extent[2]>180 || extent[2]-extent[0]>180) throw Object.assign(new Error('Split maps at the date line.'),{code:'span'});
  const levels = [fullLevel(9,extent), fullLevel(10,extent)];
  const wide = levels[1].width * levels[1].height > 9216;
  const seed = center ?? inputs[0].center;
  let limited = false;
  let captions = captionBlock(extent,geoNames,11) ?? captionBlock(extent,geoNames,12);
  if (!captions) {
    limited = true;
    captions = captionBlock(extent,geoNames,12,seed);
  }
  if (!captions) throw new Error('Invalid map bounds');
  // For wide regions keep detail close to the actual city, instead of
  // building hundreds of thousands of mostly empty high-zoom cells.
  const tileLimit = wide || limited ? 131072 : 500000;
  for (let z=11; z<=maxZoom; z++) {
    const whole = fullLevel(z,extent);
    levels.push(z < 16 && whole.width*whole.height <= tileLimit
      ? whole : levelBox(z,extent,project(...seed)));
  }
  notify("draw",0);
  const data = await packVector(levels,sources,geoNames,roadNames,language,notify,signal,captions);
  if (!data.details.some(level=>level.roads)) throw new Error('No supported roads or waterways were found in the uploaded PBF areas');
  const [shift,left,top,width,height] = new Uint32Array(await captions.slice(4,24).arrayBuffer());
  const n = 2**(26-shift);
  const [west,north] = unproject([left/n,top/n]);
  const [east,south] = unproject([(left+width)/n,(top+height)/n]);
  return {...data, extent, inputs, center:seed, popup:{limited,bounds:[west,south,east,north]}};
}
