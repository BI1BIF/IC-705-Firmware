// Keep IDs compact while scanning ways; node coordinates are retained only for drawn features.
export class MapDensityError extends Error {}

export class NodeReferences {
  constructor() {
    this.chunks = [];
    this.count = 0;
    this.values = null;
  }
  add(id) {
    if (this.count >= 16_000_000) {
      throw new MapDensityError('This extract contains too many map references for one browser conversion. Choose a smaller region.');
    }
    const offset = this.count % 65536;
    if (!offset) this.chunks.push(new Float64Array(65536));
    this.chunks.at(-1)[offset] = id;
    this.count++;
  }
  finish() {
    const values = new Float64Array(this.count);
    for (let i = 0; i < this.chunks.length; i++) {
      const offset = i * 65536;
      values.set(this.chunks[i].subarray(0, Math.min(65536, this.count - offset)), offset);
    }
    this.chunks.length = 0;
    values.sort();
    let used = 0;
    for (const value of values) {
      if (!used || value !== values[used - 1]) values[used++] = value;
    }
    this.values = values.subarray(0, used);
  }
  has(id) {
    const values = this.values;
    let left = 0, right = values.length;
    while (left < right) {
      const middle = Math.floor((left + right) / 2);
      if (values[middle] < id) left = middle + 1;
      else right = middle;
    }
    return left < values.length && values[left] === id;
  }
  clear() {
    this.chunks.length = 0;
    this.values = null;
    this.count = 0;
  }
}
