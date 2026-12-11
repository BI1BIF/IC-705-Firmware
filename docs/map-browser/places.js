const chineseRegions = {
  1:'安徽', 2:'浙江', 3:'江西', 4:'江苏', 5:'吉林', 6:'青海', 7:'福建', 8:'黑龙江',
  9:'河南', 10:'河北', 11:'湖南', 12:'湖北', 13:'新疆', 14:'西藏', 15:'甘肃', 16:'广西',
  18:'贵州', 19:'辽宁', 20:'内蒙古', 21:'宁夏', 22:'北京', 23:'上海', 24:'山西',
  25:'山东', 26:'陕西', 28:'天津', 29:'云南', 30:'广东', 31:'海南', 32:'四川', 33:'重庆',
  HK:'香港', MO:'澳门', TW:'台湾',
};
const chinaSubregions = {HK:'Hong Kong', MO:'Macao', TW:'Taiwan'};

let catalog;
const pickers = new WeakMap();
export function mapPlaces() {
  if (!catalog) catalog = (async () => {
    const response = await fetch(new URL('./places.json.gz?v=1', import.meta.url));
    if (!response.ok || !response.body) throw new Error('City directory unavailable');
    return new Response(response.body.pipeThrough(new DecompressionStream('gzip'))).json();
  })().catch(error => { catalog = undefined; throw error; });
  return catalog;
}

export const placeName = (record, language) =>
  (language === 'zh' ? record[3] : language === 'en' ? record[2] : '') || record[1];

export function setupPlacePicker(section) {
  if (!section) return;
  if (pickers.has(section)) return pickers.get(section);
  const country = section.querySelector('[name="map-country"]');
  const region = section.querySelector('[name="map-region"]');
  const city = section.querySelector('[name="map-city"]');
  const cities = section.querySelector('datalist');
  const status = section.querySelector('[data-place-status]');
  let data, selected, manualCountry = false;
  const english = () => document.documentElement.lang === 'en';
  const regionName = (code, admin) => (!english() && code === 'CN' && chineseRegions[admin.replace(/^0/, '')])
    || data[code]?.[1][admin] || admin;
  const international = () => new Intl.DisplayNames([english() ? 'en' : 'zh-CN'], {type: 'region'});
  const countryName = (code, display = international()) =>
    code === 'CN' ? (english() ? 'China' : '中国') : display.of(code) || data[code][0];
  const changed = () => section.dispatchEvent(new CustomEvent('map-city-change', {bubbles:true}));
  const clean = value => value.trim().normalize('NFKC').toLowerCase();
  const recordNames = row => [...row.slice(1,4), row[3]?.replace(/市$/u,'')].filter(Boolean);
  const label = row => {
    const name = placeName(row, english() ? 'en' : 'zh');
    return row[4] && !region.value ? `${name} · ${regionName(country.value, row[4])}` : name;
  };
  const group = () => (data?.[country.value]?.[2] || []).filter(row => !region.value || row[4] === region.value);

  function updateCity() {
    const query = clean(city.value);
    const matches = query ? group().filter(row => recordNames(row).some(name => clean(name).includes(query)) ||
      clean(label(row)) === query) : group();
    const exact = matches.filter(row => clean(label(row)) === query);
    const byName = matches.filter(row => recordNames(row).some(name => clean(name) === query));
    selected = exact.length === 1 ? exact[0] : byName.length === 1 ? byName[0] : undefined;
    cities.replaceChildren(...[...new Set(matches.slice(0, 120).map(label))].map(name => new Option(name, name)));
    city.setCustomValidity(query && !selected ? (english() ? 'Choose a city from the list.' : '请选择列表里的城市。') : '');
    changed();
  }

  function updateRegions(keep = false) {
    const prior = region.value;
    const available = Object.keys(data?.[country.value]?.[1] || {});
    available.sort((a,b) => regionName(country.value,a).localeCompare(regionName(country.value,b), english() ? 'en' : 'zh-CN'));
    region.replaceChildren(new Option(english() ? 'Any province or state' : '全部省／州', ''),
      ...available.map(code => new Option(regionName(country.value, code), code)));
    if (keep && available.includes(prior)) region.value = prior;
    region.disabled = !available.length;
    city.disabled = !country.value;
    updateCity();
  }

  function translate() {
    if (!data) return;
    const display = international();
    const current = manualCountry ? country.value : english() ? '' : 'CN';
    const previousCity = selected;
    const entries = Object.keys(data).filter(code => data[code][2].length && !Object.hasOwn(chinaSubregions, code));
    const title = code => countryName(code, display);
    entries.sort((a,b) => title(a).localeCompare(title(b), english() ? 'en' : 'zh-CN'));
    country.replaceChildren(new Option(english() ? 'Select country or region' : '选择国家或地区', ''),
      ...entries.map(code => new Option(title(code), code)));
    country.value = current;
    if (!manualCountry && current !== 'CN') city.value = '';
    if (previousCity && current) city.value = label(previousCity);
    updateRegions(true);
  }

  country.addEventListener('change', () => { manualCountry = true; city.value = ''; updateRegions(); });
  region.addEventListener('change', () => { manualCountry = true; city.value = ''; updateCity(); });
  city.addEventListener('input', () => { manualCountry = true; updateCity(); });
  new MutationObserver(translate).observe(document.documentElement, {attributes:true, attributeFilter:['lang']});
  const visibility = new IntersectionObserver(entries => {
    if (!entries.some(entry => entry.isIntersecting)) return;
    visibility.disconnect();
    mapPlaces().then(value => {
      const [name, regions, cityRows] = value.CN;
      const extraCities = Object.keys(chinaSubregions).flatMap(code =>
        value[code][2].map(row => [...row.slice(0, 4), code, ...row.slice(5)]));
      data = {...value, CN:[name, {...regions, ...chinaSubregions}, [...cityRows, ...extraCities]]};
      country.disabled = false;
      translate();
    }).catch(() => {
      status.textContent = english() ? 'City directory unavailable. Refresh the page to retry.' : '城市目录加载失败，刷新后可重试。';
    });
  }, {rootMargin:'700px'});
  visibility.observe(section);
  const picker = {
    get selection() {
      const code = country.value;
      if (!code) return null;
      const title = countryName(code);
      const subdivision = selected?.[4] || region.value;
      return {region: subdivision ? regionName(code, subdivision) : '', country:title, code,
        city:selected ? placeName(selected, english() ? 'en' : 'zh') : '',
        point:selected ? selected.slice(5,7) : null};
    },
    focus: () => (country.value ? city : country).focus(),
    validate: () => city.reportValidity(),
  };
  pickers.set(section,picker);
  return picker;
}
