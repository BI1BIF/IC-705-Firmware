const release = 'https://github.com/BI1BIF/IC-705-Firmware/releases/download/aprs-maps-20261211/';
const packages = [
  null,
  ['Beijing', 38489528],
  ['Tianjin', 17076472],
  ['Beijing-Tianjin', 55681179],
  ['Hebei', 119714014],
  ['Beijing-Hebei', 157618214],
  ['Tianjin-Hebei', 136738250],
  ['JingJinJi', 235194211],
];

export function setupReadyMaps(section) {
  const download = section?.querySelector('[data-ready-download], [data-download-url]');
  if (!download) return;
  const size = download.querySelector('[data-ready-size]');
  // Bits 1, 2 and 4 represent Beijing, Tianjin and Hebei.
  const checkboxes = [...section.querySelectorAll('input[type="checkbox"]')];
  const update = () => {
    if (!size) {
      download.disabled = !checkboxes.some(box => box.checked);
      return;
    }
    const key = checkboxes.reduce((sum, box) => sum + (box.checked ? Number(box.value) : 0), 0);
    const asset = packages[key];
    download.disabled = !asset;
    download.dataset.downloadUrl = asset ? `${release}IC-705-${asset[0]}-Vector-CN.zip` : '';
    size.textContent = asset ? ` · ${Math.round(asset[1] / 1e6)} MB` : '';
  };
  section.addEventListener('change', update);
  download.addEventListener('click', () => location.assign(download.dataset.downloadUrl));
  window.addEventListener('pageshow', update);
  update();
}
