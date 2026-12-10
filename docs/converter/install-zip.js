const crcTable = Uint32Array.from({length: 256}, (_, byte) => {
  let crc = byte;
  for (let bit = 0; bit < 8; bit++) crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
  return crc;
});

// Store the already compressed DAT and small BIN files without an extra compression pass.
export function installZip(files) {
  const records = [];
  const directory = [];
  let offset = 0, directorySize = 0;
  for (const {name, bytes} of files) {
    const filename = new TextEncoder().encode(name);
    let crc = 0xffffffff;
    for (const byte of bytes) crc = (crc >>> 8) ^ crcTable[(crc ^ byte) & 255];
    crc = (crc ^ 0xffffffff) >>> 0;

    const local = new Uint8Array(30);
    const a = new DataView(local.buffer);
    a.setUint32(0, 0x04034b50, true);
    a.setUint16(4, 20, true);
    a.setUint16(12, 33, true);
    a.setUint32(14, crc, true);
    a.setUint32(18, bytes.length, true);
    a.setUint32(22, bytes.length, true);
    a.setUint16(26, filename.length, true);

    const central = new Uint8Array(46);
    const b = new DataView(central.buffer);
    b.setUint32(0, 0x02014b50, true);
    b.setUint16(4, 20, true);
    central.set(local.subarray(4, 30), 6);
    b.setUint32(42, offset, true);
    records.push(local, filename, bytes);
    directory.push(central, filename);
    offset += local.length + filename.length + bytes.length;
    directorySize += central.length + filename.length;
  }
  const footer = new Uint8Array(22);
  const footerView = new DataView(footer.buffer);
  footerView.setUint32(0, 0x06054b50, true);
  footerView.setUint16(8, files.length, true);
  footerView.setUint16(10, files.length, true);
  footerView.setUint32(12, directorySize, true);
  footerView.setUint32(16, offset, true);
  return new Blob([...records, ...directory, footer], {type: "application/zip"});
}
