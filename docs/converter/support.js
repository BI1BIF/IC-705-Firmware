const buttons = document.querySelectorAll(".support-button");
const tooltip = document.getElementById("support-tooltip");
const wechat = document.getElementById("support-wechat");
const dialog = document.getElementById("support-dialog");
const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)");
let lastHeart = -Infinity;

function positionTooltip(x, y) {
  tooltip.hidden = false;
  const left = Math.max(12, Math.min(x + 14, innerWidth - tooltip.offsetWidth - 12));
  const top = y + 20 + tooltip.offsetHeight < innerHeight - 12 ? y + 20 : y - tooltip.offsetHeight - 16;
  tooltip.style.left = left + "px";
  tooltip.style.top = Math.max(12, top) + "px";
}

function emitHeart(event, surface = document.body) {
  const now = performance.now();
  if (reducedMotion.matches || now - lastHeart < 75 || document.querySelectorAll(".support-particle").length >= 12) return;
  lastHeart = now;
  const heart = document.createElement("span");
  heart.className = "support-particle";
  heart.setAttribute("aria-hidden", "true");
  heart.textContent = "💗";
  heart.style.left = event.clientX - 8 + "px";
  heart.style.top = event.clientY - 8 + "px";
  surface.append(heart);
  const x = (Math.random() - .5) * 110;
  const y = -40 - Math.random() * 60;
  const rotation = (Math.random() - .5) * 50;
  heart.animate([
    {transform: "translate(0, 0) scale(.55)", opacity: 0},
    {transform: `translate(${x * .2}px, ${y * .2}px) scale(1)`, opacity: .95, offset: .2},
    {transform: `translate(${x}px, ${y}px) rotate(${rotation}deg) scale(.7)`, opacity: 0}
  ], {duration: 850, easing: "cubic-bezier(.2, .6, .3, 1)"}).finished.then(() => heart.remove());
}

for (const button of buttons) {
  button.addEventListener("pointerenter", event => {
    if (event.pointerType !== "mouse") return;
    positionTooltip(event.clientX, event.clientY);
    emitHeart(event);
  });
  button.addEventListener("pointermove", event => {
    if (event.pointerType !== "mouse" || tooltip.hidden) return;
    positionTooltip(event.clientX, event.clientY);
    emitHeart(event);
  });
  button.addEventListener("pointerdown", event => {
    if (event.pointerType !== "mouse" && button !== wechat) emitHeart(event);
  });
  button.addEventListener("pointerleave", () => { tooltip.hidden = true; });
  button.addEventListener("focus", () => {
    if (!button.matches(":focus-visible")) return;
    const box = button.getBoundingClientRect();
    positionTooltip(box.x, box.bottom);
  });
  button.addEventListener("blur", () => { tooltip.hidden = true; });
}
document.addEventListener("keydown", event => {
  if (event.key === "Escape") tooltip.hidden = true;
});
document.addEventListener("scroll", () => { tooltip.hidden = true; }, {passive: true});
document.addEventListener("visibilitychange", () => { if (document.hidden) tooltip.hidden = true; });

wechat.addEventListener("click", event => {
  tooltip.hidden = true;
  dialog.showModal();
  if (event.pointerType !== "mouse" || event.detail === 0) {
    const box = dialog.getBoundingClientRect();
    emitHeart({clientX: box.right - 65, clientY: box.top + 65}, dialog);
  }
});
document.getElementById("support-close").addEventListener("click", () => dialog.close());
