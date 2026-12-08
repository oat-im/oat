// The oat guides: copy buttons, search, the menu on small screens, the
// "on this page" marker, a tick on the chapters this browser has opened, and
// the menu that switches between releases.
(() => {
  const root = document.body.dataset.root || "./";
  const page = document.body.dataset.page || "";
  const $ = (sel, el = document) => el.querySelector(sel);
  const $$ = (sel, el = document) => [...el.querySelectorAll(sel)];

  // Copy. A terminal block copies its commands, not their output.
  for (const button of $$(".copy")) {
    button.addEventListener("click", () => {
      const block = button.closest(".code");
      let text = $("pre", block).innerText;
      if (block.classList.contains("term")) {
        const commands = text.split("\n").filter((l) => l.startsWith("$ ")).map((l) => l.slice(2));
        if (commands.length) text = commands.join("\n");
      }
      navigator.clipboard.writeText(text.replace(/\n$/, "")).then(() => {
        button.textContent = "copied";
        button.classList.add("done");
        setTimeout(() => { button.textContent = "copy"; button.classList.remove("done"); }, 1400);
      });
    });
  }

  // Chapters read, kept in this browser only.
  let read = [];
  try { read = JSON.parse(localStorage.getItem("oat-read") || "[]"); } catch {}
  if (document.body.classList.contains("chapter") && page && !read.includes(page)) {
    read.push(page);
    try { localStorage.setItem("oat-read", JSON.stringify(read)); } catch {}
  }
  for (const el of $$("[data-page]:not(body)")) if (read.includes(el.dataset.page)) el.classList.add("read");

  // Menu.
  const menu = $(".menu");
  menu?.addEventListener("click", () => {
    const open = document.body.classList.toggle("open");
    menu.setAttribute("aria-expanded", String(open));
  });
  $(".side a[aria-current]")?.scrollIntoView({ block: "center" });

  // On this page.
  const links = $$(".toc a");
  if (links.length && "IntersectionObserver" in window) {
    const byId = new Map(links.map((a) => [a.getAttribute("href").slice(1), a]));
    const seen = new Set();
    const mark = () => {
      const first = [...byId.keys()].find((id) => seen.has(id));
      for (const [id, a] of byId) a.classList.toggle("on", id === first);
    };
    const observer = new IntersectionObserver((entries) => {
      for (const e of entries) e.isIntersecting ? seen.add(e.target.id) : seen.delete(e.target.id);
      if (seen.size) mark();
    }, { rootMargin: "-70px 0px -60% 0px" });
    for (const id of byId.keys()) { const h = document.getElementById(id); if (h) observer.observe(h); }
  }

  // Search: every word must be found; a hit in the title counts most.
  const input = $("#q"), hits = $("#hits");
  let index = null, selected = -1;
  const load = () => index ? Promise.resolve(index) : fetch(root + "search.json").then((r) => r.json()).then((j) => (index = j));
  const esc = (s) => s.replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]));
  const search = (query) => {
    const words = query.toLowerCase().split(/\s+/).filter(Boolean);
    if (!words.length) return [];
    const found = [];
    for (const p of index) {
      const title = p.t.toLowerCase(), heads = p.h.join(" \n ").toLowerCase(), text = p.x.toLowerCase();
      let score = 0, where = -1;
      for (const w of words) {
        const inTitle = title.includes(w), inHead = heads.includes(w), at = text.indexOf(w);
        if (!inTitle && !inHead && at < 0) { score = 0; break; }
        score += (inTitle ? 12 : 0) + (inHead ? 5 : 0) + (at >= 0 ? 1 : 0);
        if (where < 0 && at >= 0) where = at;
      }
      if (score) found.push({ p, score, where });
    }
    return found.sort((a, b) => b.score - a.score).slice(0, 8);
  };
  const show = (query) => {
    const found = search(query);
    selected = -1;
    if (!query.trim()) { hits.hidden = true; return; }
    const pattern = new RegExp("(" + query.trim().split(/\s+/).map((w) => w.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")).join("|") + ")", "gi");
    hits.innerHTML = found.length ? found.map(({ p, where }) => {
      const from = Math.max(0, where - 50);
      const snippet = where >= 0 ? (from ? "…" : "") + p.x.slice(from, from + 130) + "…" : p.h.slice(0, 4).join(" · ");
      return `<a href="${root}${p.u}"><strong>${esc(p.t).replace(pattern, "<mark>$1</mark>")}</strong><small>${esc(p.g)} — ${esc(snippet).replace(pattern, "<mark>$1</mark>")}</small></a>`;
    }).join("") : `<div class="none">Nothing found for “${esc(query)}”.</div>`;
    hits.hidden = false;
  };
  input?.addEventListener("focus", () => load().then(() => show(input.value)));
  input?.addEventListener("input", () => load().then(() => show(input.value)));
  input?.addEventListener("keydown", (e) => {
    const items = $$("a", hits);
    if (e.key === "ArrowDown" || e.key === "ArrowUp") {
      e.preventDefault();
      selected = (selected + (e.key === "ArrowDown" ? 1 : -1) + items.length) % (items.length || 1);
      items.forEach((a, i) => a.classList.toggle("sel", i === selected));
      items[selected]?.scrollIntoView({ block: "nearest" });
    } else if (e.key === "Enter" && items.length) {
      location.href = items[Math.max(selected, 0)].href;
    } else if (e.key === "Escape") {
      hits.hidden = true;
      input.blur();
    }
  });
  document.addEventListener("click", (e) => { if (!e.target.closest(".search")) hits.hidden = true; });
  document.addEventListener("keydown", (e) => {
    if (e.key === "/" && !/^(INPUT|TEXTAREA)$/.test(document.activeElement.tagName)) { e.preventDefault(); input.focus(); }
  });

  // Versions. Every release keeps its own copy of the guides in a folder beside
  // this one, and versions.json, one level up, lists them. Switching keeps you
  // on the same page when that release has it.
  const version = document.body.dataset.version, picker = $(".ver");
  const top = new URL(root + "../", location.href);
  const lost = page === "404.html";
  const exists = (url) => fetch(url, { method: "HEAD" }).then((r) => r.ok, () => false);
  if (picker) fetch(new URL("versions.json", top)).then((r) => r.json()).then(({ versions }) => {
    if (versions.length < 2 || !versions.includes(version)) return;
    picker.innerHTML = versions.map((v) => `<option${v === version ? " selected" : ""}>${esc(v)}</option>`).join("");
    picker.disabled = false;
    picker.addEventListener("change", () => {
      const front = new URL(picker.value + "/", top), same = new URL(lost ? "" : page, front);
      exists(same).then((ok) => { location.href = ok ? same : front; });
    });
  }).catch(() => {});
  const latest = $(".archived a");
  if (latest && !lost) {
    const same = new URL("latest/" + page, top);
    exists(same).then((ok) => { if (ok) latest.href = same; });
  }
  // An address with no version in it, from before there were versions or typed
  // by hand: the page is in latest/ if it is anywhere.
  if (lost) {
    const rest = location.pathname.slice(top.pathname.length);
    if (!/^(latest|v\d[^/]*)(\/|$)/.test(rest)) location.replace(new URL("latest/" + rest + location.search + location.hash, top));
  }
})();
