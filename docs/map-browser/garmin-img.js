// Classic Garmin TRE/RGN/LBL bit layout adapted from garmin_img.py (MIT, artterrm).
// https://github.com/artterrm/garmin-img-parser
import {sliceView} from './garmin-archive.js?v=1';

const kindNames = new Set(['TRE', 'RGN', 'LBL', 'NET']);
const unit = 360 / 2 ** 24;
const ascii = new TextDecoder();
const bytes = data => new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
const decode = (data, start, length) => ascii.decode(bytes(data).subarray(start, start + length)).replace(/[\0 ]+$/, '');
const u16 = (data, offset) => data.getUint16(offset, true);
const i16 = (data, offset) => data.getInt16(offset, true);
const u24 = (data, offset) => u16(data, offset) | (data.getUint8(offset + 2) << 16);
const i24 = (data, offset) => (u24(data, offset) << 8) >> 8;
const u32 = (data, offset) => data.getUint32(offset, true);
export const overlaps = (a, b) => a[0] <= b[2] && a[2] >= b[0] && a[1] <= b[3] && a[3] >= b[1];

export async function openGarminImg(file, signal) {
  const head = await sliceView(file, 0, 0x600);
  if (head.getUint8(0) || decode(head, 0x10, 7) !== 'DSKIMG') {
    throw new Error('Use the open OpenTopoMap Garmin IMG download');
  }
  const shift = head.getUint8(0x61) + head.getUint8(0x62);
  const directoryEnd = u32(head, 0x40c);
  if (shift < 9 || shift > 20 || directoryEnd < 0x800 || directoryEnd > 32 * 1024 * 1024) {
    throw new Error('Unsupported Garmin IMG directory');
  }
  const blockSize = 2 ** shift;
  const directory = await sliceView(file, 0x600, directoryEnd - 0x600);
  const maps = new Map();
  for (let offset = 0; offset + 512 <= directory.byteLength; offset += 512) {
    if (directory.getUint8(offset) !== 1) continue;
    const name = decode(directory, offset + 1, 8), kind = decode(directory, offset + 9, 3);
    if (!name || !kindNames.has(kind)) continue;
    const flags = directory.getUint8(offset + 17);
    const blocks = [];
    for (let at = offset + 32; at < offset + 512; at += 2) {
      const n = u16(directory, at);
      if (n === 65535) break;
      blocks.push(n);
    }
    if (!blocks.length) continue;
    if (!maps.has(name)) maps.set(name, {});
    (maps.get(name)[kind] ||= []).push({part:flags,size:u32(directory,offset+12),blocks});
  }

  async function read(parts, size = parts?.[0]?.size) {
    if (!parts) return null;
    signal?.throwIfAborted();
    if (!size || size > 180 * 1024 * 1024) throw new Error('A Garmin section exceeds the browser input budget');
    const blocks = parts.flatMap(part => part.blocks);
    const ranges = [];
    for (let i = 0, remaining = size; remaining > 0;) {
      if (i >= blocks.length) throw new Error('Garmin IMG sector table is incomplete');
      let count = 1;
      while (count * blockSize < remaining && blocks[i + count] === blocks[i] + count) count++;
      const from = blocks[i] * blockSize, length = Math.min(remaining,count * blockSize);
      if (from < directoryEnd || from + length > file.size) throw new Error('Garmin IMG sector is out of bounds');
      ranges.push(file.slice(from,from + length));
      remaining -= length;
      i += count;
    }
    return new DataView(await new Blob(ranges).arrayBuffer());
  }

  const sections = [];
  for (const [name, files] of maps) {
    if (!files.TRE || !files.RGN) continue;
    for (const entries of Object.values(files)) entries.sort((a,b) => a.part-b.part);
    const tre = await read(files.TRE, 49);
    if (decode(tre,2,10) !== 'GARMIN TRE' || (tre.getUint8(13) & 128)) continue;
    const bounds = [30,27,24,21].map(offset => i24(tre,offset) * unit);
    if (bounds[0] >= bounds[2] || bounds[1] >= bounds[3] || bounds[1] < -90 || bounds[3] > 90) continue;
    sections.push({name, files, bounds});
  }
  if (!sections.length) throw new Error('No supported classic TRE/RGN map found. Choose Garmin, without the separate contours file');
  return {sections, read};
}

const alphabet = [
  ' ABCDEFGHIJKLMNOPQRSTUVWXYZ~~~~~0123456789~~~~~~',
  '@!"#$%&\'()*+,-./' + '~'.repeat(10) + ':;<=>?' + '~'.repeat(11) + '[\\]^_',
  '`abcdefghijklmnopqrstuvwxyz' + '~'.repeat(5) + '0123456789' + '~'.repeat(6),
];

function names(lbl, net) {
  if (!lbl) return () => '';
  const src = bytes(lbl);
  const offset = u32(lbl,21), length = u32(lbl,25), shift = lbl.getUint8(29), encoding = lbl.getUint8(30);
  const stop = offset+length;
  if (shift>16 || stop>src.length) throw new Error('Invalid Garmin LBL name table');
  const cp = u16(lbl,0)>=0xac && src.length>=0xac ? u16(lbl,0xaa) : 1252;
  const decoder = new TextDecoder(cp===65001 ? 'utf-8' : cp>=1250 && cp<=1258 ? `windows-${cp}` : 'windows-1252');
  const cache = new Map();
  return (ref, road=false) => {
    if (road) {
      if (!net || net.byteLength<30 || net.getUint8(29)>16) return '';
      const at=u32(net,21)+ref*2**net.getUint8(29);
      if (at+3>net.byteLength) return '';
      ref=u24(net,at)&0x3fffff;
    }
    if (cache.has(ref)) return cache.get(ref);
    const start=offset+ref*2**shift;
    if (!ref || start>=stop) return '';
    let value='';
    if (encoding===6) {
      let bank=0;
      outer: for (let p=start; p+3<=stop && p<start+192; p+=3) {
        const [a,b,c]=[src[p],src[p+1],src[p+2]];
        for (const code of [a>>2, ((a&3)<<4)|(b>>4), ((b&15)<<2)|(c>>6), c&63]) {
          if (code>47 || (p===start && !value && !bank && !code)) break outer;
          if (!bank && (code===27 || code===28)) bank=code===27 ? 2 : 1;
          else {
            const letter=alphabet[bank][code];
            value+=letter && letter!=='~' ? letter : ' ';
            bank=0;
          }
        }
      }
    } else if (encoding===9 || encoding===10) {
      let p=start;
      while (p<stop && p<start+192 && src[p]) p++;
      value=decoder.decode(src.subarray(start,p));
    }
    value=value.replace(/[\u0000-\u001f]/g,' ').replace(/\s+/g,' ').trim().slice(0,64);
    cache.set(ref,value);
    return value;
  };
}

function points(data, start, stop, definition, extra, x, y, scale) {
  let position=0;
  const limit=(stop-start)*8;
  const bit=() => position<limit ? (data.getUint8(start+(position>>3))>>(position++&7))&1 : 0;
  function axis(n) {
    const sign=bit() ? (bit() ? -1 : 1) : 0;
    return [sign,(n>9 ? 2*n-9 : n)+2+Number(!sign)];
  }
  const result=[[x*unit,y*unit]];
  if (!limit) return result;
  const [sx,nx]=axis(definition&15), [sy,ny]=axis(definition>>4);
  function delta(sign, n) {
    const special=2**(n-1);
    let acc=0;
    while (position+n<=limit) {
      let value=0;
      for (let index=0; index<n; index++) value+=bit()*2**index;
      if (sign) return value*sign;
      if (value!==special) return value<special ? value+acc : value-2*special-acc;
      acc+=special-1;
    }
    position=limit;
    return 0;
  }
  while (position+nx+ny+Number(extra)<=limit) {
    if (extra) position++;
    x+=delta(sx,nx)*scale;
    y+=delta(sy,ny)*scale;
    result.push([x*unit,y*unit]);
  }
  return result;
}

export async function garminSection(source, section) {
  const [tre,rgn,lbl,net] = await Promise.all(['TRE','RGN','LBL','NET'].map(kind => source.read(section.files[kind])));
  if (decode(rgn,2,10)!=='GARMIN RGN') throw new Error('Invalid Garmin RGN header');
  const label=names(lbl,net);
  const base=u32(rgn,21), bodySize=u32(rgn,25);
  const levelsAt=u32(tre,33), levelsSize=u32(tre,37), subsAt=u32(tre,41), subsSize=u32(tre,45);
  if (levelsSize % 4 || levelsSize>64 || levelsAt+levelsSize>tre.byteLength || subsAt+subsSize>tre.byteLength ||
      base+bodySize>rgn.byteLength) throw new Error('Invalid Garmin map levels');
  const levels=[];
  for (let p=levelsAt; p<levelsAt+levelsSize; p+=4) levels.push([tre.getUint8(p)&15,tre.getUint8(p+1),u16(tre,p+2)]);
  const finest=Math.min(...levels.map(level => level[0]));
  const all=[];
  let at=subsAt;
  for (const [level,bits,count] of levels) {
    const size=level===finest ? 14 : 16;
    if (bits<1 || bits>24 || at+count*size>subsAt+subsSize) throw new Error('Invalid Garmin subdivision table');
    const scale=2**(24-bits);
    for (let i=0; i<count; i++,at+=size) {
      const type=tre.getUint8(at+3), start=base+u24(tre,at)+(type&15)*2**24;
      const x=i24(tre,at+4), y=i24(tre,at+7);
      const w=(u16(tre,at+10)&32767)*scale, h=u16(tre,at+12)*scale;
      all.push({level,bits,scale,type,start,x,y,bounds:[x-w,y-h,x+w,y+h].map(n=>n*unit)});
    }
  }
  for (let i=0; i<all.length; i++) all[i].end=all[i+1]?.start ?? base+bodySize;
  return function* features(zoom, bounds) {
    const subsets=all.filter(s=>s.type&240 && s.end>s.start && overlaps(s.bounds,bounds));
    const match=subsets.reduce((best,s) => {
      const distance=Math.abs(s.bits-(zoom+8));
      return !best || distance<best.distance || (distance===best.distance && s.bits>best.bits)
        ? {level:s.level,bits:s.bits,distance} : best;
    },null);
    if (!match) return;
    for (const s of subsets) {
      if (s.level!==match.level || s.start<base || s.end>base+bodySize) continue;
      const types=[16,32,64,128].filter(type=>s.type&type);
      const starts=types.map((_,i)=>i ? s.start+u16(rgn,s.start+2*(i-1)) : s.start+2*(types.length-1));
      starts.push(s.end);
      for (const [i,kind] of types.entries()) {
        const end=starts[i+1];
        for (let p=starts[i]; p>=s.start && p<end && end<=s.end;) {
          if (kind<64) {
            if (p+8>end) break;
            const info=u32(rgn,p), type=info&255;
            const x=(s.x+i16(rgn,p+4)*s.scale)*unit, y=(s.y+i16(rgn,p+6)*s.scale)*unit;
            p+=8+(info>>>31);
            if (type>=1 && type<=17 && !(info&0x40000000)) {
              const name=label((info>>>8)&0x3fffff);
              if (name) yield {type,name,point:[x,y],kind:'place'};
            }
          } else {
            if (p+9>end) break;
            const tag=rgn.getUint8(p), info=u24(rgn,p+1);
            const x=s.x+i16(rgn,p+4)*s.scale, y=s.y+i16(rgn,p+6)*s.scale;
            p+=8;
            if ((tag&128) && p+2>end) break;
            const length=tag&128 ? u16(rgn,p) : rgn.getUint8(p);
            p+=tag&128 ? 2 : 1;
            if (p+1+length>end) break;
            const definition=rgn.getUint8(p++);
            const polygon=kind===128;
            yield {type:tag&(polygon?127:63),kind:polygon?'polygon':'line',
              name:polygon?'':label(info&0x3fffff,Boolean(info&0x800000)),
              points:points(rgn,p,p+length,definition,Boolean(info&0x400000),x,y,s.scale)};
            p+=length;
          }
        }
      }
    }
  };
}
