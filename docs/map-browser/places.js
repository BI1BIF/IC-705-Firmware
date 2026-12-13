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
  const search = section.querySelector('[name="map-city-search"]');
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

  function updateCities() {
    const query = clean(search.value);
    const matches = query ? group().filter(row => recordNames(row).some(name => clean(name).includes(query)) ||
      clean(label(row)).includes(query)) : group();
    const visible = matches.slice(0, 120);
    if (selected && !visible.includes(selected)) visible.unshift(selected);
    const initial = country.value ? (english() ? 'Automatic (up to Z15)' : '自动选择（最高 Z15）')
      : (english() ? 'Choose a country or region first' : '请先选择国家或地区');
    const options = visible.map(row => new Option(label(row), row[0]));
    if (query && !matches.length) {
      const empty = new Option(english() ? 'No matching cities' : '没有找到匹配的城市', '');
      empty.disabled = true;
      options.push(empty);
    }
    city.replaceChildren(new Option(initial, ''), ...options);
    city.value = selected ? String(selected[0]) : '';
    city.disabled = search.disabled = !country.value;
  }

  function resetCity() {
    selected = undefined;
    search.value = '';
  }

  function updateRegions(keep = false) {
    const prior = region.value;
    const available = Object.keys(data?.[country.value]?.[1] || {});
    available.sort((a,b) => regionName(country.value,a).localeCompare(regionName(country.value,b), english() ? 'en' : 'zh-CN'));
    region.replaceChildren(new Option(english() ? 'Any province or state' : '全部省／州', ''),
      ...available.map(code => new Option(regionName(country.value, code), code)));
    if (keep && available.includes(prior)) region.value = prior;
    region.disabled = !available.length;
    updateCities();
    changed();
  }

  function translate() {
    search.placeholder = english() ? 'Search city names' : '搜索城市名';
    search.setAttribute('aria-label', search.placeholder);
    if (!data) {
      city.options[0].text = english() ? 'Loading city directory…' : '正在加载城市目录…';
      return;
    }
    const display = international();
    const current = manualCountry ? country.value : english() ? '' : 'CN';
    const entries = Object.keys(data).filter(code => data[code][2].length && !Object.hasOwn(chinaSubregions, code));
    const title = code => countryName(code, display);
    entries.sort((a,b) => title(a).localeCompare(title(b), english() ? 'en' : 'zh-CN'));
    country.replaceChildren(new Option(english() ? 'Select country or region' : '选择国家或地区', ''),
      ...entries.map(code => new Option(title(code), code)));
    country.value = current;
    if (!current) resetCity();
    updateRegions(true);
  }

  country.addEventListener('change', () => { manualCountry = true; resetCity(); updateRegions(); });
  region.addEventListener('change', () => { manualCountry = true; resetCity(); updateCities(); changed(); });
  city.addEventListener('change', () => {
    manualCountry = true;
    selected = city.value ? group().find(row => String(row[0]) === city.value) : undefined;
    changed();
  });
  search.addEventListener('input', () => { manualCountry = true; updateCities(); });
  search.addEventListener('keydown', event => {
    if (event.key !== 'Enter' || event.isComposing) return;
    event.preventDefault();
    city.focus();
  });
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
  translate();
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
