export const overviewRoadRank = zoom => zoom <= 9 ? 6 : 5;

export function overviewRoad(path, zoom) {
  if (path.highway?.endsWith('_link')) return false;
  return path.rank >= overviewRoadRank(zoom) ||
    (!path.rank && (path.waterway === 'river' || (zoom === 10 && path.waterway === 'canal')));
}

export function overviewArea({area,minX,maxX,minY,maxY}, zoom) {
  return area === '#355665' && Math.max(maxX-minX,maxY-minY) * 256 * 2**zoom >= 4;
}

export const overviewPlace = ({kind},zoom) => kind === 'city' || (zoom === 10 && kind === 'town');
export const overviewPriority = ({capital,population}) => (capital <= 4 ? 25 : 0) + (population >= 250000 ? 10 : 0);
