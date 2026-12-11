const text = new TextDecoder();
export const sliceView = async (file, start, size) => {
  if (!Number.isSafeInteger(start) || !Number.isSafeInteger(size) || start < 0 || size < 0 || start + size > file.size) {
    throw new Error('Garmin source file is truncated');
  }
  return new DataView(await file.slice(start, start + size).arrayBuffer());
};
const u16 = (data, offset) => data.getUint16(offset, true);
const u32 = (data, offset) => data.getUint32(offset, true);
const u64 = (data, offset) => Number(data.getBigUint64(offset, true));

async function imageEntry(file) {
  const size = Math.min(file.size, 65557);
  const tail = await sliceView(file, file.size - size, size);
  let footer = size - 22;
  while (footer >= 0 && (u32(tail, footer) !== 0x06054b50 || footer + 22 + u16(tail, footer + 20) !== size)) footer--;
  if (footer < 0 || u16(tail, footer + 4) || u16(tail, footer + 6)) throw new Error('Invalid or split Garmin ZIP');
  let count = u16(tail, footer + 10), length = u32(tail, footer + 12), offset = u32(tail, footer + 16);
  if (count === 65535 || length === 0xffffffff || offset === 0xffffffff) {
    const locator = await sliceView(file, file.size - size + footer - 20, 20);
    if (u32(locator, 0) !== 0x07064b50 || u32(locator, 4) || u32(locator, 16) !== 1) throw new Error('Invalid ZIP64 directory');
    const record = await sliceView(file, u64(locator, 8), 56);
    if (u32(record, 0) !== 0x06064b50 || u32(record, 16) || u32(record, 20)) throw new Error('Invalid ZIP64 directory');
    count = u64(record, 32); length = u64(record, 40); offset = u64(record, 48);
  }
  if (length > 16 * 1024 * 1024 || count > 100000) throw new Error('Garmin ZIP directory is too large');
  const directory = await sliceView(file, offset, length);
  const entries = [];
  for (let at = 0, i = 0; i < count; i++) {
    if (at + 46 > length || u32(directory, at) !== 0x02014b50) throw new Error('Invalid Garmin ZIP entry');
    const nameSize = u16(directory, at + 28), extraSize = u16(directory, at + 30);
    const end = at + 46 + nameSize + extraSize;
    if (end > length) throw new Error('Invalid Garmin ZIP entry length');
    const name = text.decode(new Uint8Array(directory.buffer, at + 46, nameSize));
    if (/\.img$/i.test(name) && !/(?:contour|dem|_mdr\.img)/i.test(name)) {
      const values = [u32(directory, at + 24), u32(directory, at + 20), u32(directory, at + 42)];
      if (values.includes(0xffffffff)) {
        for (let extra = at + 46 + nameSize; extra + 4 <= end;) {
          const id = u16(directory, extra), n = u16(directory, extra + 2);
          extra += 4;
          if (extra + n > end) break;
          if (id === 1) {
            let pos = extra;
            for (let index = 0; index < values.length; index++) {
              if (values[index] !== 0xffffffff) continue;
              if (pos + 8 > extra + n) throw new Error('Incomplete ZIP64 map entry');
              values[index] = u64(directory, pos);
              pos += 8;
            }
            break;
          }
          extra += n;
        }
      }
      const [raw, packed, start] = values;
      if (!raw || !packed || !values.every(Number.isSafeInteger)) throw new Error('Invalid Garmin image size');
      if (u16(directory, at + 8) & 1) throw new Error('Choose an unencrypted OpenTopoMap Garmin ZIP');
      entries.push({name, raw, packed, start, method: u16(directory, at + 10)});
    }
    at = end + u16(directory, at + 32);
  }
  if (entries.length !== 1) throw new Error('Choose the OpenTopoMap Garmin ZIP with one map IMG, or select that IMG directly');
  return entries[0];
}

export async function unpackGarmin(file, signal, onProgress, operation) {
  if (/\.img$/i.test(file.name)) return operation(file);
  const entry = await imageEntry(file);
  const header = await sliceView(file, entry.start, 30);
  if (u32(header, 0) !== 0x04034b50) throw new Error('Invalid Garmin ZIP local header');
  const start = entry.start + 30 + u16(header, 26) + u16(header, 28);
  if (start + entry.packed > file.size) throw new Error('Garmin ZIP data is incomplete');
  const data = file.slice(start, start + entry.packed);
  if (entry.method === 0 && entry.raw === entry.packed) return operation(data);
  if (entry.method !== 8) throw new Error('This Garmin ZIP compression is unsupported');
  let done = 0;
  const content = data.stream().pipeThrough(new DecompressionStream('deflate-raw'), {signal})
    .pipeThrough(new TransformStream({transform(chunk, controller) {
      done += chunk.length;
      if (done > entry.raw) throw new Error('Garmin ZIP expanded beyond its stated size');
      onProgress(done / entry.raw);
      controller.enqueue(chunk);
    }}), {signal});
  if (entry.raw <= 96 * 1024 * 1024) {
    const image = await new Response(content).blob();
    if (image.size !== entry.raw) throw new Error('Garmin ZIP data is incomplete');
    return operation(image);
  }
  const root = await navigator.storage?.getDirectory?.();
  if (!root) throw new Error('Extract the IMG first for large Garmin downloads on this browser');
  const name = `garmin-${crypto.randomUUID()}.tmp`;
  try {
    const handle = await root.getFileHandle(name, {create:true});
    await content.pipeTo(await handle.createWritable(), {signal});
    const image = await handle.getFile();
    if (image.size !== entry.raw) throw new Error('Garmin ZIP data is incomplete');
    return await operation(image);
  } finally {
    await root.removeEntry(name).catch(() => {});
  }
}
