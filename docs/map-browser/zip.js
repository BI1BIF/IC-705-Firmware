// The ZIP records use the same layout as the firmware site's install-zip.js,
// with browser-native deflate for the much larger, uncompressed map tiles.
const crcTable = Uint32Array.from({length: 256}, (_, byte) => {
  let crc = byte;
  for (let bit = 0; bit < 8; bit++) crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
  return crc;
});

export async function atlasEntry(name, blob) {
  let crc = 0xffffffff;
  const chunks = blob.stream().pipeThrough(new TransformStream({
    transform(chunk, controller) {
      for (const byte of chunk) crc = (crc >>> 8) ^ crcTable[(crc ^ byte) & 255];
      controller.enqueue(chunk);
    },
  })).pipeThrough(new CompressionStream('deflate-raw'));
  const payload = await new Response(chunks).blob();
  return {filename: new TextEncoder().encode(name), payload, size: blob.size, crc: (crc ^ 0xffffffff) >>> 0};
}

export function atlasZip(files) {
  const records = [];
  const directory = [];
  let offset = 0, directorySize = 0;
  for (const {filename, payload, size, crc} of files) {
    const local = new Uint8Array(30);
    const a = new DataView(local.buffer);
    a.setUint32(0, 0x04034b50, true);
    a.setUint16(4, 20, true);
    a.setUint16(8, 8, true);
    a.setUint16(12, 33, true);
    a.setUint32(14, crc, true);
    a.setUint32(18, payload.size, true);
    a.setUint32(22, size, true);
    a.setUint16(26, filename.length, true);
    const central = new Uint8Array(46);
    const b = new DataView(central.buffer);
    b.setUint32(0, 0x02014b50, true);
    b.setUint16(4, 20, true);
    central.set(local.subarray(4, 30), 6);
    b.setUint32(42, offset, true);
    records.push(local, filename, payload);
    directory.push(central, filename);
    offset += local.length + filename.length + payload.size;
    directorySize += central.length + filename.length;
  }
  if (offset + directorySize + 22 >= 0xffffffff) throw new Error('The ZIP exceeds the 4 GB limit. Convert fewer regions per package.');
  const footer = new Uint8Array(22);
  const view = new DataView(footer.buffer);
  view.setUint32(0, 0x06054b50, true);
  view.setUint16(8, files.length, true);
  view.setUint16(10, files.length, true);
  view.setUint32(12, directorySize, true);
  view.setUint32(16, offset, true);
  return new Blob([...records, ...directory, footer], {type: 'application/zip'});
}
