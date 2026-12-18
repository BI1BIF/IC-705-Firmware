const names = {weather:"Weather / 天气",propagation:"HF propagation / 短波传播",ftx:"FT8",ft4:"FT4",aprs:"APRS",aprsmap:"APRS Map / APRS-IS",sstv:"SSTV",radio:"CW",digital:"DMR / YSF / P25"};

export async function initNativeDemos() {
  const screen = document.getElementById("demo-screen");
  const toggle = document.getElementById("demo-toggle");
  const lamp = document.querySelector(".native-radio-lamp");
  const reduced = matchMedia("(prefers-reduced-motion: reduce)");
  let playing = !reduced.matches, visible = true, compatible = true, unavailable = false, manifest, releaseVersion, timer, revision = 0;
  const tabs = [...document.querySelectorAll("[data-demo]")];
  const keys = tabs.map(tab => tab.dataset.demo);
  let current = {key:keys[0],index:0}, fade;
  const cache = new Map();
  const active = () => playing && visible && !document.hidden && compatible;
  function load(src) {
    if (!cache.has(src)) {
      const image = new Image(); image.src = src;
      const ready = image.decode().then(() => image).catch(error => {cache.delete(src); throw error;});
      cache.set(src,ready);
      if (cache.size > 8) cache.delete(cache.keys().next().value);
    }
    return cache.get(src);
  }
  function controls() {
    const source=manifest?.capture_sources?.[current.key];
    const badge=document.getElementById("demo-version-note");
    if(badge) badge.textContent=document.documentElement.lang==="en"
      ?"Native-screen replay"+(source?" · "+source.version:"")+(current.key==="aprsmap"?" · APRS maps and APRS-IS connectivity are experimental":"")
      :"原生界面演示"+(source?" · "+source.version:"")+(current.key==="aprsmap"?" · APRS 地图和 APRS-IS 联网为试验功能":"");
    toggle.dataset.playing = String(playing);
    toggle.ariaLabel = playing ? "暂停演示 / Pause demo" : "播放演示 / Play demo";
    document.getElementById("demo-play").hidden = playing;
    document.getElementById("demo-stop").hidden = !playing;
    for (const button of document.querySelectorAll("[data-demo]")) {
      button.setAttribute("aria-pressed",String(button.dataset.demo === current.key));
    }
  }
  function checkVersion() {
    compatible=!manifest || !releaseVersion || (manifest.compatible_versions||[manifest.version]).includes(releaseVersion);
    toggle.disabled=unavailable || !compatible;screen.hidden=!compatible;
    if (unavailable) {
      document.querySelector(".demo-note").textContent=document.documentElement.lang==="en"
        ?"Could not load the demo. Reload to retry.":"演示画面未能载入，请刷新重试。";
    } else if (!compatible) {
      playing=false;
      document.querySelector(".demo-note").textContent=document.documentElement.lang==="en"
        ?"Demos for this version are being updated.":"此版本的演示画面正在更新。";
    }
    controls();schedule();
  }
  function framesFor(key) {
    const lang=document.documentElement.lang==="en"?"en":"zh";
    return manifest.locales?.[lang]?.[key] || manifest.features[key];
  }
  function schedule() {
    clearTimeout(timer);
    if (!manifest || !active()) return;
    const frames = framesFor(current.key);
    const nextIndex = current.index + 1;
    timer = setTimeout(() => {
      if (nextIndex < frames.length) show(current.key,nextIndex,true);
      else {
        show(keys[(keys.indexOf(current.key)+1)%keys.length],0,true);
      }
    },frames[current.index].duration);
    if (nextIndex < frames.length) load(frames[nextIndex].src).catch(() => {});
  }
  async function show(key,index,automatic=false) {
    clearTimeout(timer);
    const ticket = ++revision;
    const frame = framesFor(key)[index];
    try {
      const incoming = await load(frame.src);
      if (ticket !== revision || automatic && !active()) return;
      const transition = key !== current.key && !reduced.matches && visible && !document.hidden && screen.complete;
      fade?.cancel(); document.querySelector(".demo-outgoing")?.remove();
      const previous = transition ? screen.cloneNode() : null;
      if (previous) {
        previous.removeAttribute("id"); previous.className="demo-outgoing";
        previous.alt=""; previous.setAttribute("aria-hidden","true"); screen.before(previous);
      }
      screen.src=incoming.src; screen.alt=names[key]+" · IC-705";
      current={key,index}; lamp.dataset.state=frame.tx?"tx":"rx";
      if (previous) {
        fade=screen.animate([{opacity:0},{opacity:1}],{duration:500,easing:"cubic-bezier(.25,1,.5,1)"});
        fade.finished.then(()=>previous.remove(),()=>previous.remove());
      }
      controls(); schedule();
    } catch {
      playing=false; controls();
      document.querySelector(".demo-note").textContent=document.documentElement.lang==="en"
        ?"Could not load the demo. Select Play to retry.":"演示画面载入失败，请点播放重试。";
    }
  }
  toggle.onclick=()=>{playing=!playing;controls();schedule();};
  document.addEventListener("visibilitychange",schedule);
  reduced.addEventListener("change",()=>{playing=!reduced.matches;controls();schedule();});
  new IntersectionObserver(([entry])=>{visible=entry.isIntersecting;schedule();},{threshold:.1}).observe(screen);
  document.addEventListener("ic705-release",event=>{
    if (event.detail.version) releaseVersion=event.detail.version;
    checkVersion();
  });
  new MutationObserver(() => {
    if (manifest && !unavailable && compatible) show(current.key,0);
  }).observe(document.documentElement,{attributes:true,attributeFilter:["lang"]});
  try {
    const response=await fetch(new URL("native-demos.json?v=1100d",import.meta.url));
    if (!response.ok) throw Error("demo manifest");
    manifest=await response.json();
    checkVersion();
    for (const key of Object.keys(names)) {
      if (!manifest.features[key]?.length) throw Error("missing demo");
    }
    for (const button of document.querySelectorAll("[data-demo]")) {
      button.onclick=()=>show(button.dataset.demo,0);
    }
    if (!compatible) return;
    const requested=new URLSearchParams(location.search).get("feature");
    await show(keys.includes(requested)?requested:keys[0],0);
  } catch {
    unavailable=true;playing=false;controls();toggle.disabled=true;
    document.querySelector(".demo-note").textContent=document.documentElement.lang==="en"
      ?"Could not load the demo. Reload to retry.":"演示画面未能载入，请刷新重试。";
  }
}
