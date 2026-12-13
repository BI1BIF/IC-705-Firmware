import {englishLabel, project, unproject, within} from './osm.js?v=195b';
import {garminSection, overlaps} from './garmin-img.js?v=1';
import {mapPlaces, placeName} from './places.js?v=195';

const tile = 256;
const strip = 32;
const stripLimit = 12288;
const align = size => Math.ceil(size / 512) * 512;

function words(values, length = values.length * 4) {
  const result = new Uint8Array(length);
  const view = new DataView(result.buffer);
  values.forEach((value, i) => view.setUint32(i * 4, value, true));
  return result;
}

function boundsOf(points) {
  const bounds = [Infinity, Infinity, -Infinity, -Infinity];
  for (const [x, y] of points) {
    bounds[0] = Math.min(bounds[0], x);
    bounds[1] = Math.min(bounds[1], y);
    bounds[2] = Math.max(bounds[2], x);
    bounds[3] = Math.max(bounds[3], y);
  }
  return bounds;
}

function levelBox(zoom, extent, center) {
  const scale = 2 ** zoom;
  const [west, north] = project(extent[0], extent[3]);
  const [east, south] = project(extent[2], extent[1]);
  const [x, y] = center.map(value => Math.floor(value * scale));
  // Keep the full selected extent at the low levels when it fits, and cap
  // the working set for dense countries at each successively finer level.
  const radius = zoom <= 12 ? 12 : zoom <= 14 ? 10 : zoom === 15 ? 8 : 5;
  const left = Math.max(0, x - radius, Math.floor(west * scale) - 1);
  const top = Math.max(0, y - radius, Math.floor(north * scale) - 1);
  const right = Math.min(scale, x + radius + 1, Math.floor(east * scale) + 2);
  const bottom = Math.min(scale, y + radius + 1, Math.floor(south * scale) + 2);
  const nw = unproject([left / scale, top / scale]);
  const se = unproject([right / scale, bottom / scale]);
  return {zoom, left, top, width: right - left, height: bottom - top,
    bounds: [nw[0], se[1], se[0], nw[1]]};
}

function styleFor({type, kind}, zoom) {
  if (kind === 'polygon') {
    if ([0x28,0x29,0x32,0x3b,0x3c,0x3d,0x3e,0x3f,0x40,0x41,0x42,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4c,0x51,0x53].includes(type)) return 2;
    if ([0x14,0x15,0x16,0x17,0x18,0x1e,0x1f,0x50,0x53].includes(type)) return 1;
    if ([1,2,3,8,14].includes(type)) return 0;
  }
  if (kind === 'line') {
    if ([1,2,11].includes(type)) return 7;
    if ([3,4,5,12].includes(type)) return 6;
    if ([6,7,8,9].includes(type)) return 5;
    if ((type === 10 || type === 22) && zoom >= 15) return 4;
    if ([21,24,31,38].includes(type)) return 8;
    if (type === 20) return 9;
    if ([28,29,30].includes(type) && zoom <= 13) return 10;
  }
}

function clipLine(a, b, left, top) {
  const [x, y] = a;
  const dx = b[0] - x, dy = b[1] - y;
  let start = 0, end = 1;
  for (const [d, distance] of [[-dx,x-left],[dx,left+255-x],[-dy,y-top],[dy,top+31-y]]) {
    if (d < 0) start = Math.max(start, distance / d);
    else if (d > 0) end = Math.min(end, distance / d);
    else if (distance < 0) return;
    if (start > end) return;
  }
  const pixel = (x, y) => [Math.round(x - left), Math.round(y - top)];
  return [...pixel(x + dx * start, y + dy * start), ...pixel(x + dx * end, y + dy * end)];
}

function clipPolygon(points, left, top, right, bottom) {
  for (const [axis, value, sign] of [[0,left,1],[0,right,-1],[1,top,1],[1,bottom,-1]]) {
    if (!points.length) return points;
    const clipped = [];
    let prior = points.at(-1);
    for (const point of points) {
      const a = sign * (prior[axis] - value), b = sign * (point[axis] - value);
      if ((a < 0) !== (b < 0)) {
        const other = 1 - axis;
        const intersection = [];
        intersection[axis] = value;
        intersection[other] = prior[other] + (point[other] - prior[other]) * a / (a - b);
        clipped.push(intersection);
      }
      if (b >= 0) clipped.push(point);
      prior = point;
    }
    points = clipped;
  }
  return points;
}

const shade=Uint8Array.from({length:256},(_,a)=>1+Math.max(1,Math.round((a/255)**.84*14)));
function labelMask(rgba,w,labelHeight) {
    const mask = new Uint8Array(w*labelHeight);
    for (let k=0;k<mask.length;k++) {
      const alpha=rgba[4*k+3];
      if (alpha>=40) mask[k]=shade[alpha];
      if (alpha<88) continue;
      const x0=k%w;
      if (x0 && !mask[k-1]) mask[k-1]=1;
      if (x0+1<w && !mask[k+1]) mask[k+1]=1;
      if (k>=w && !mask[k-w]) mask[k-w]=1;
      if (k+w<mask.length && !mask[k+w]) mask[k+w]=1;
    }
    return mask;
}

function rasterLabels(labels, width, height, visit, append, overview, fits, skip) {
  const labelWidth = 112;
  const labelHeight = 18;
  const ctx = new OffscreenCanvas(labelWidth, labelHeight).getContext('2d', {willReadFrequently:true});
  Object.assign(ctx, {font:'400 15px "Microsoft YaHei", "Noto Sans CJK SC", sans-serif',
    textBaseline:'middle', fillStyle:'#fff'});
  const occupied = new Set();
  const names = new Map();
  const cellSize = overview ? 24 : 16;
  const padding = overview ? 7 : 2;
  for (const {name, point} of labels.sort((a,b) => b.rank - a.rank)) {
    let [x,y] = point.map(Math.round);
    if (x < 0 || y < 0 || x >= width || y >= height) continue;
    if (names.get(name)?.some(p => Math.hypot(p[0]-x,p[1]-y) < 250)) continue;
    const characters = [...name];
    let text = name;
    while (ctx.measureText(text).width > labelWidth - 2) {
      characters.pop();
      text = characters.join('') + '…';
    }
    const w = Math.ceil(ctx.measureText(text).width + 2);
    x = Math.max(0, Math.min(width - w, x - (w >> 1)));
    y = Math.max(0, Math.min(height - labelHeight, y - (labelHeight >> 1)));
    const cells = [];
    for (let row = Math.floor((y-padding)/cellSize); row <= Math.floor((y+labelHeight+padding-1)/cellSize); row++) {
      const left = overview ? x-padding : x;
      for (let col = Math.floor(left/cellSize); col <= Math.floor((x+w+padding-1)/cellSize); col++) {
        cells.push(row * width + col);
      }
    }
    if (cells.some(cell => occupied.has(cell))) continue;
    cells.forEach(cell => occupied.add(cell));
    if (!names.has(name)) names.set(name, []);
    names.get(name).push([x,y]);
    ctx.clearRect(0,0,labelWidth,labelHeight);
    ctx.fillText(text,1,labelHeight >> 1);
    const rgba = ctx.getImageData(0,0,w,labelHeight).data;
    // Compose one 15px caption once, then cut it on tile/strip boundaries.
    // 0 transparent, 1 dark outline, 2..15 pre-mixed ink with four bits per pixel.
    const mask = labelMask(rgba,w,labelHeight);
    const fragments=[];
    visit([x,y,x+w-1,y+labelHeight-1], (index,left,top) => {
      const sx=Math.max(x,left), sy=Math.max(y,top);
      const ex=Math.min(x+w,left+tile), ey=Math.min(y+labelHeight,top+strip);
      let ax=ex,ay=ey,bx=sx,by=sy;
      for(let j=sy;j<ey;j++)for(let i=sx;i<ex;i++) {
        if(!mask[(j-y)*w+i-x]) continue;
        ax=Math.min(ax,i);ay=Math.min(ay,j);bx=Math.max(bx,i+1);by=Math.max(by,j+1);
      }
      if(ax>=bx || ay>=by)return;
      const tw=bx-ax,th=by-ay,stride=(tw+1)>>1;
      const record=new Uint8Array(5+stride*th);
      record.set([0x42,ax-left,ay-top,tw,th]);
      for(let j=0;j<th;++j){
        const pos=(ay+j-y)*w+ax-x;
        for(let i=0;i<tw;i+=2)
          record[5+j*stride+(i>>1)]=(mask[pos+i]<<4)|(i+1<tw?mask[pos+i+1]:0);
      }
      fragments.push([index,record]);
    });
    // A name either fits all touched strips or is dropped in full.
    if(fragments.every(([index,bytes])=>fits(index,bytes.length))){
      for(const [index,bytes] of fragments)append(index,11,bytes);
    } else skip();

  }
}

function encodeLevel(level, sources, geoNames, osmNames, language, signal) {
  const {zoom,left,top,width,height,bounds} = level;
  const scale = 2 ** zoom * tile;
  const local = ([x,y]) => [x * scale - left * tile,y * scale - top * tile];
  const pixel = point => local(project(...point));
  const commands = new Map();
  const labels = [];
  const roadNames = new Set();
  const overview = zoom <= 10 && sources.some(source => source.fromPbf);
  const mergeExtracts = sources.filter(source => source.fromPbf).length > 1;
  let roads = 0;
  let omitted = 0;
  let duplicates = 0;
  let sourceNumber = 0;
  const geometryKey = (bytes) => {
    if (bytes[0] < 11 && (bytes[1]*strip+bytes[2] > bytes[3]*strip+bytes[4])) {
      return String.fromCharCode(bytes[0],bytes[3],bytes[4],bytes[1],bytes[2]);
    }
    return String.fromCharCode(...bytes);
  };
  const append = (index, style, bytes) => {
    let entry = commands.get(index);
    if (!entry) commands.set(index, entry = {size:0, layers:new Map(), sourceNumber});
    let key;
    if (mergeExtracts && style < 11 && entry.sourceNumber !== sourceNumber) {
      // Overlapping PBF extracts can carry the same roads on both sides of a border.
      entry.seen ??= new Set([...entry.layers.values()].flatMap(layer => layer.map(geometryKey)));
      key = geometryKey(bytes);
      if (entry.seen.has(key)) { duplicates++; return; }
    }
    const budget = style === 4 ? 4096 : style === 5 ? 8192 : style < 4 ? 4096 : style === 11 ? stripLimit : 11000;
    if (entry.size + bytes.length > budget) { omitted++; return; }
    if (key !== undefined) entry.seen.add(key);
    if (!entry.layers.has(style)) entry.layers.set(style, []);
    entry.layers.get(style).push(bytes);
    entry.size += bytes.length;
    if (style >= 4 && style <= 10) roads++;
  };
  const visit = ([x0,y0,x1,y1], fn) => {
    for (let row=Math.max(0,Math.floor(y0/strip)); row<Math.min(height*8,Math.floor(y1/strip)+1); row++) {
      for (let col=Math.max(0,Math.floor(x0/tile)); col<Math.min(width,Math.floor(x1/tile)+1); col++) {
        fn(row*width+col,col*tile,row*strip);
      }
    }
  };
  const area = (points, style, index, x, y) => {
    const write = (poly, l,t,r,b,depth = 0) => {
      poly = clipPolygon(poly,l,t,r,b);
      const rounded = poly.map(([px,py]) => [Math.round(px-x),Math.round(py-y)])
        .filter(([px,py], i, all) => !i || px!==all[i-1][0] || py!==all[i-1][1]);
      if (rounded.length < 3) return;
      if (rounded.length <= 64) {
        append(index,style,[0x80|style,rounded.length,...rounded.flatMap(([px,py]) => [px&255,px>>8,py])]);
      } else if (depth < 5 && r-l > 4) {
        const mid = (l+r)>>1;
        write(poly,l,t,mid,b,depth+1);
        write(poly,mid,t,r,b,depth+1);
      } else {
        omitted++;
      }
    };
    write(points,x,y,x+tile,y+strip);
  };
  for (const {getFeatures} of sources.filter(source => overlaps(source.bounds,bounds))) {
    signal.throwIfAborted();
    sourceNumber++;
    for (const feature of getFeatures(zoom,bounds)) {
      if (feature.kind === 'place') {
        if (language === 'zh' && geoNames.some(({name,point}) => /[\u3400-\u9fff]/u.test(name) &&
            Math.abs(point[0]-feature.point[0]) < .004 && Math.abs(point[1]-feature.point[1]) < .004)) continue;
        if (zoom >= 13 || feature.type <= (zoom <= 10 ? 4 : 8)) {
          labels.push({name:feature.name,point:pixel(feature.point),rank:200-feature.type});
        }
        continue;
      }
      const style = styleFor(feature,zoom);
      if (style === undefined || feature.points.length < (style < 4 ? 3 : 2)) continue;
      if (Math.abs(feature.points[0][0]-feature.points.at(-1)[0]) > (feature.projected ? .5 : 180)) continue;
      const points = feature.points.map(feature.projected ? local : pixel);
      if (style < 4) {
        visit(boundsOf(points),(index,x,y) => area(points,style,index,x,y));
        continue;
      }
      for (let i=1; i<points.length; i++) {
        const pair = points.slice(i-1,i+1);
        if (Math.abs(pair[0][0]-pair[1][0]) > scale/2) continue;
        visit(boundsOf(pair),(index,x,y) => {
          const p = clipLine(...pair,x,y);
          if (p && (p[0] !== p[2] || p[1] !== p[3])) append(index,style,[style,...p]);
        });
      }
      if (zoom < 13 || !feature.name || style < (zoom < 15 ? 6 : 5) || style > 7) continue;
      const mid = points[points.length >> 1];
      const key = `${feature.name}:${Math.floor(mid[0]/128)}:${Math.floor(mid[1]/128)}`;
      if (roadNames.has(key)) continue;
      roadNames.add(key);
      labels.push({name:feature.name,point:mid,rank:style});
    }
  }
  for (const {point,name,rank,minZoom,overviewPriority} of geoNames) {
    if (zoom >= minZoom && within(point,bounds)) {
      labels.push({point:pixel(point),name,rank:rank+(overview ? overviewPriority ?? 0 : 0)});
    }
  }
  if (zoom >= 13) for (const {point,name,rank} of osmNames) {
    labels.push({point:local(point),name,rank});
  }
  if (language === 'en') for (const item of labels) item.name = englishLabel(item);
  rasterLabels(language === 'en' ? labels.filter(item => item.name) : labels,width*tile,height*tile,visit,append,overview,(index,n)=>(commands.get(index)?.size??0)+n<=stripLimit,()=>omitted++);
  return {commands, roads, omitted, duplicates};
}

// MPN2 stores a ready-to-paint 80x18 caption. No font work on the radio.
function popupGlyph(ctx,name) {
  const chars=Array.from(name);
  const face=' "Microsoft YaHei", "Noto Sans CJK SC", sans-serif';
  let text=name, size=15;
  ctx.font='400 '+size+'px'+face;
  while(size>13 && ctx.measureText(text).width>77) ctx.font='400 '+(--size)+'px'+face;
  while(chars.length && ctx.measureText(text).width>77) {
    chars.pop();
    text=chars.join('')+'…';
  }
  const m=ctx.measureText(text);
  const x=Math.round((80+m.actualBoundingBoxLeft-m.actualBoundingBoxRight)/2);
  const y=Math.round((18+m.actualBoundingBoxAscent-m.actualBoundingBoxDescent)/2);
  ctx.clearRect(0,0,80,18);
  ctx.fillText(text,x,y,77);
  const mask=labelMask(ctx.getImageData(0,0,80,18).data,80,18);
  const bytes=new Uint8Array(720);
  for(let i=0;i<720;i++) bytes[i]=(mask[2*i]<<4)|mask[2*i+1];
  return bytes;
}

function captionBlock(extent, places, shift = 11, focus = null) {
  const captionGrid = 2 ** (26-shift);
  const [west,north] = project(extent[0],extent[3]);
  const [east,south] = project(extent[2],extent[1]);
  let left = Math.floor(west*captionGrid), top = Math.floor(north*captionGrid);
  let width = Math.ceil(east*captionGrid)-left, height = Math.ceil(south*captionGrid)-top;
  // G41 can read only one MPN2 rectangle, at most 1024 cells per axis.
  // Clip only the caption lookup, never the Z9/Z10 geometry.
  if (focus) {
    const [x,y] = project(...focus).map(v => Math.floor(v*captionGrid));
    if (width > 1024) left = Math.max(left, Math.min(left+width-1024,x-512));
    if (height > 1024) top = Math.max(top, Math.min(top+height-1024,y-512));
    width = Math.min(width,1024);
    height = Math.min(height,1024);
  }
  if (width < 1 || height < 1 || width > 1024 || height > 1024) return null;
  const ctx = new OffscreenCanvas(80,18).getContext('2d',{willReadFrequently:true});
  ctx.fillStyle='#fff';
  const grid = new DataView(new ArrayBuffer(width*height*2));
  const distances = new Uint8Array(width*height).fill(255);
  const glyphs = new Map();
  for (const {name,point,rank} of places) {
    const [x,y] = project(...point).map((p,i) => Math.floor(p*captionGrid)-(i ? top : left));
    const radius = rank >= 225 ? 12 : 7;
    for (let dy=Math.max(-radius,-y);dy<=Math.min(radius,height-1-y);dy++) {
      for (let dx=Math.max(-radius,-x);dx<=Math.min(radius,width-1-x);dx++) {
        const distance = dx*dx+dy*dy, index = (y+dy)*width+x+dx;
        if (distance > radius*radius || distance >= distances[index]) continue;
        if (!glyphs.has(name)) {
          if (glyphs.size===65535) continue;
          glyphs.set(name,{id:glyphs.size+1,mask:popupGlyph(ctx,name)});
        }
        distances[index] = distance;
        grid.setUint16(index*2,glyphs.get(name).id,true);
      }
    }
  }
  return new Blob([words([0x324e504d,shift,left,top,width,height,glyphs.size]),grid.buffer,...[...glyphs.values()].map(value=>value.mask)]);
}

export async function buildGarminVector(source, center, language, osm, notify, signal) {
  let extent = boundsOf(source.sections.flatMap(({bounds:[w,s,e,n]}) => [[w,s],[e,n]]));
  if (!center && (extent[2]-extent[0]>1.25 || extent[3]-extent[1]>1)) {
    throw new Error('Choose a city for this country or regional Garmin map');
  }
  const seed = center ?? [(extent[0]+extent[2])/2,(extent[1]+extent[3])/2];
  if (!source.sections.some(section => within(seed,section.bounds))) throw new Error('The selected city is outside this Garmin map');
  if (center) {
    const [x,y] = center;
    extent = [Math.max(extent[0],x-.55),Math.max(extent[1],y-.4),Math.min(extent[2],x+.55),Math.min(extent[3],y+.4)];
  }
  const levels = Array.from({length:center ? 8 : 7},(_,i)=>levelBox(i+9,extent,project(...seed)));
  const coverage = levels[0].bounds;
  const sources = [], geoNames = [];
  const visible = source.sections.filter(section => overlaps(section.bounds,extent));
  if (visible.length > 32) throw new Error('This city intersects too many Garmin sections. Use a smaller extract.');
  for (const [i,section] of visible.entries()) {
    sources.push({bounds:section.bounds,getFeatures:await garminSection(source,section)});
    notify('survey',(i+1)/visible.length);
  }
  const catalog = await mapPlaces();
  for (const [, , places] of Object.values(catalog)) for (const record of places) {
    const point = record.slice(5,7);
    if (!within(point,coverage) || !visible.some(section=>within(point,section.bounds))) continue;
    const population = record[7], kind = record[8];
    geoNames.push({point,name:placeName(record,language),rank:230+Math.log10(population+1),
      minZoom:kind==='PPLC' || population>=250000 ? 9 : population>=50000 ? 11 : population>=10000 ? 12 : 14});
  }
  const osmNames = (osm?.places ?? []).map(({name,point}) => ({name,point,rank:239}));
  for (const {name,rank,points} of osm?.paths ?? []) {
    if (name && rank >= 3) osmNames.push({name,point:points[points.length>>1],rank:20+rank});
  }
  const names = [
    ...geoNames,
    ...osmNames.filter(({rank})=>rank>=200).map(({name,point})=>({name,point:unproject(point),rank:239})),
  ];
  for (const {getFeatures,bounds} of sources) for (const feature of getFeatures(15,bounds)) {
    if (feature.kind === 'place' && within(feature.point,coverage) && (language !== 'zh' ||
        !geoNames.some(({point})=>Math.abs(point[0]-feature.point[0])<.004 && Math.abs(point[1]-feature.point[1])<.004))) {
      names.push({name:feature.name,point:feature.point,rank:150-feature.type});
    }
  }
  const captions = language === 'en'
    ? names.map(item => ({...item, name:englishLabel(item)})).filter(item => item.name) : names;
  const result = await packVector(levels,sources,geoNames,osmNames,language,notify,signal,
    captionBlock(coverage,captions.sort((a,b)=>b.rank-a.rank)));
  if (!result.details.slice(-3).some(level => level.roads)) throw new Error('No supported Garmin road or water lines were found near the selected area');
  return {...result,center:seed,coverage};
}

export async function packVector(levels, sources, geoNames, osmNames, language, notify, signal, captions) {
  const blocks = [], descriptors = [], details = [];
  let offset = 512;
  for (const [i,level] of levels.entries()) {
    signal.throwIfAborted();
    const {commands,roads,omitted,duplicates} = encodeLevel(level,sources,geoNames,osmNames,language,signal);
    const {zoom,left,top,width,height} = level;
    const count = width * height * 8;
    const indexes = new DataView(new ArrayBuffer((count+1)*4));
    const chunks = [];
    let cursor = offset+indexes.byteLength;
    for (let index=0; index<count; index++) {
      indexes.setUint32(index*4,cursor,true);
      const entry = commands.get(index);
      if (!entry) continue;
      const bytes = new Uint8Array(entry.size);
      let position = 0;
      for (const style of [...entry.layers.keys()].sort((a,b)=>a-b)) for (const command of entry.layers.get(style)) {
        bytes.set(command,position);
        position += command.length;
      }
      chunks.push(bytes);
      cursor += bytes.length;
    }
    indexes.setUint32(count*4,cursor,true);
    blocks.push(new Blob([indexes.buffer,...chunks,new Uint8Array(align(cursor)-cursor)]));
    descriptors.push(zoom,left,top,width,height,offset);
    details.push({zoom,bounds:level.bounds,roads,omitted,duplicates});
    offset = align(cursor);
    notify('draw',(i+1)/levels.length);
    await new Promise(resolve=>setTimeout(resolve,0));
  }
  const end = offset+(captions?.size ?? 0);
  if (end > 0x7fffffff) throw Object.assign(new Error('A vector MAP exceeds the radio file size limit'),{code:'fileLimit'});
  return {map:new Blob([words([0x3530374d,1,32+24*levels.length,end,256,3,levels.length,captions ? offset : 0,...descriptors],512),
    ...blocks,...(captions ? [captions] : [])]), details};
}

export {captionBlock, levelBox};
