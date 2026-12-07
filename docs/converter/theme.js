try {
  const saved = localStorage.getItem("ic705-theme");
  if (saved === "light" || saved === "dark") document.documentElement.dataset.theme = saved;
} catch {}
