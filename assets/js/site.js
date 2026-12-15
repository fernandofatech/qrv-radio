// QRV Radio site: theme, menu, language memory, client-side search. No tracking, no network but our own files.
(function () {
  var root = document.documentElement, prefix = root.dataset.prefix || "", lang = root.dataset.lang || "en";
  try { localStorage.setItem("qrv-lang", lang); } catch (e) {}
  var tb = document.querySelector(".theme-btn");
  if (tb) tb.addEventListener("click", function () {
    var dark = matchMedia("(prefers-color-scheme: dark)").matches;
    var cur = root.dataset.theme || (dark ? "dark" : "light");
    var next = cur === "dark" ? "light" : "dark";
    root.dataset.theme = next;
    try { localStorage.setItem("qrv-theme", next); } catch (e) {}
  });
  var mb = document.querySelector(".menu-btn"), nav = document.getElementById("mainnav");
  if (mb && nav) mb.addEventListener("click", function () {
    var o = nav.classList.toggle("open"); mb.setAttribute("aria-expanded", o);
  });
  // close dropdowns on outside click
  document.addEventListener("click", function (e) {
    document.querySelectorAll("details.dd[open]").forEach(function (d) { if (!d.contains(e.target)) d.removeAttribute("open"); });
  });
  // table of contents: highlight the section in view
  var tocLinks = document.querySelectorAll(".toc a");
  if (tocLinks.length && "IntersectionObserver" in window) {
    var map = {};
    tocLinks.forEach(function (a) { map[a.getAttribute("href").slice(1)] = a; });
    var io = new IntersectionObserver(function (es) {
      es.forEach(function (en) {
        if (en.isIntersecting) { tocLinks.forEach(function (a) { a.classList.remove("on"); }); var a = map[en.target.id]; if (a) a.classList.add("on"); }
      });
    }, { rootMargin: "-80px 0px -70% 0px" });
    Object.keys(map).forEach(function (id) { var el = document.getElementById(id); if (el) io.observe(el); });
  }
  // search
  var pop = document.querySelector(".search-pop"), input = pop && pop.querySelector("input"), res = pop && pop.querySelector(".search-res");
  var data = null, sel = -1;
  function norm(s) { return (s || "").toLowerCase().normalize("NFD").replace(/[̀-ͯ]/g, ""); }
  function load() {
    if (data) return Promise.resolve(data);
    return fetch(prefix + "assets/search-" + lang + ".json").then(function (r) { return r.json(); }).then(function (d) {
      data = d.map(function (e) { e.nt = norm(e.t); e.nh = norm(e.h); e.nx = norm(e.x); return e; }); return data;
    });
  }
  function esc(s) { return s.replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }
  function snippet(e, terms) {
    var x = e.x, nx = e.nx, at = -1;
    for (var i = 0; i < terms.length && at < 0; i++) at = nx.indexOf(terms[i]);
    var start = Math.max(0, at - 50), s = (start ? "..." : "") + x.slice(start, start + 170) + "...";
    var out = esc(s);
    terms.forEach(function (t) { if (t.length < 2) return; out = out.replace(new RegExp("(" + t.replace(/[.*+?^${}()|[\]\\]/g, "\\$&") + ")", "ig"), "<mark>$1</mark>"); });
    return out;
  }
  // 1 for a match at a word start (or any CJK match), 0.25 inside a word, 0 for none
  function m(f, t) {
    var at = f.indexOf(t);
    if (at < 0) return 0;
    if (/[\u3400-\u9fff]/.test(t)) return 1;
    var re = new RegExp("(^|[^a-z0-9])" + t.replace(/[.*+?^${}()|[\]\\]/g, "\\$&"));
    return re.test(f) ? 1 : 0.25;
  }
  function run() {
    var q = norm(input.value.trim());
    res.innerHTML = ""; sel = -1;
    if (!q) return;
    var terms = q.split(/\s+/).filter(Boolean);
    var scored = [];
    data.forEach(function (e) {
      var s = 0;
      for (var i = 0; i < terms.length; i++) {
        var t = terms[i], hit = 0;
        hit += 8 * m(e.nt, t) + 6 * m(e.nh, t);
        var c = m(e.nx, t);
        if (c) hit += c * (1 + Math.min(4, e.nx.split(" " + t).length - 1) * 0.5);
        if (!hit) return;
        s += hit;
      }
      if (e.u.indexOf("/reference/") >= 0) s *= 0.6;
      scored.push([s, e]);
    });
    scored.sort(function (a, b) { return b[0] - a[0]; });
    scored.slice(0, 30).forEach(function (p) {
      var e = p[1], li = document.createElement("li");
      li.innerHTML = '<a href="' + prefix + e.u + '"><b>' + esc(e.h || e.t) + "</b>" + (e.h ? ' <span class="small">' + esc(e.t) + "</span>" : "") + "<small>" + snippet(e, terms) + "</small></a>";
      res.appendChild(li);
    });
    if (!scored.length) res.innerHTML = '<li class="small" style="padding:12px">0</li>';
  }
  function open() { if (!pop) return; pop.hidden = false; input.focus(); input.select(); load().then(run); }
  function close() { if (pop) pop.hidden = true; }
  var sb = document.querySelector(".search-btn");
  if (sb) sb.addEventListener("click", open);
  if (pop) {
    pop.addEventListener("click", function (e) { if (e.target === pop) close(); });
    input.addEventListener("input", function () { load().then(run); });
    input.addEventListener("keydown", function (e) {
      var links = res.querySelectorAll("a");
      if (e.key === "ArrowDown" || e.key === "ArrowUp") {
        e.preventDefault(); if (!links.length) return;
        sel = (sel + (e.key === "ArrowDown" ? 1 : -1) + links.length) % links.length;
        links.forEach(function (a, i) { a.classList.toggle("sel", i === sel); });
        links[sel].scrollIntoView({ block: "nearest" });
      } else if (e.key === "Enter") { var a = links[sel >= 0 ? sel : 0]; if (a) location.href = a.href; }
    });
  }
  document.addEventListener("keydown", function (e) {
    if (e.key === "Escape") close();
    var tag = (e.target.tagName || "").toLowerCase();
    if ((e.key === "/" || ((e.ctrlKey || e.metaKey) && e.key === "k")) && tag !== "input" && tag !== "textarea" && tag !== "select" && !document.querySelector(".sim:focus-within")) {
      e.preventDefault(); open();
    }
  });
})();
