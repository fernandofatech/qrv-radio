// QRV Radio interactive simulator: the firmware's real UI code (core/ui) compiled to WebAssembly with the host
// simulator (tests/host/sim/ui_sim.c). See tools/build_wasm.sh and tools/sim/qrv_wasm.c.
(function () {
  var canvas = document.querySelector(".dm canvas"), status = document.querySelector(".simstatus");
  var langSel = document.querySelector(".sim-lang"), sceneSel = document.querySelector(".sim-scene");
  if (!canvas) return;
  var ctx = canvas.getContext("2d"), M = null, api = {}, img = null, LONG_MS = 600, held = {};
  // key -> [short token, long token, hold-down token, release token]
  var KEYS = {
    up: ["up", "long:up"], down: ["down", "long:down"], ok: ["ok", "long:ok"], back: ["back", "long:back"],
    star: ["quick", "long:quick"], hash: ["ctx", "long:ctx"], p1: ["user1", "long:user1"], p2: ["user4", "long:user4"],
    sk2: ["abkey", "long:user2"], sk3: ["user3", "long:emerg"],
    sk1: [null, null, "mondown", "monup"], ptt: [null, null, "pttdown", "pttup"]
  };
  for (var d = 0; d <= 9; d++) KEYS[String(d)] = [String(d), "long:" + d];
  var KB = { ArrowUp: "up", ArrowDown: "down", Enter: "ok", Escape: "back", Backspace: "back", "*": "star", "#": "hash",
    " ": "ptt", q: "p1", w: "p2", m: "sk1", a: "sk2", s: "sk3" };
  for (var d2 = 0; d2 <= 9; d2++) KB[String(d2)] = String(d2);

  function say(t) { if (status) status.textContent = t; }
  function draw() {
    var w = api.width(), h = api.height();
    if (canvas.width !== w || canvas.height !== h) { canvas.width = w; canvas.height = h; img = null; }
    if (!img) img = ctx.createImageData(w, h);
    var p = api.frame();
    img.data.set(M.HEAPU8.subarray(p, p + w * h * 4));
    ctx.putImageData(img, 0, 0);
  }
  function run(tok) {
    if (!M || !tok) return;
    if (!api.run(tok)) say("! " + api.error());
    draw();
  }
  function press(k) {
    var def = KEYS[k]; if (!def || held[k]) return;
    var btn = document.querySelector('.dm [data-k="' + k + '"]'); if (btn) btn.classList.add("down");
    if (def[2]) { run(def[2]); held[k] = { hold: true }; return; }
    held[k] = { t: setTimeout(function () { if (held[k]) { held[k].long = true; run(def[1]); } }, LONG_MS) };
  }
  function release(k) {
    var def = KEYS[k], h = held[k]; if (!def || !h) return;
    var btn = document.querySelector('.dm [data-k="' + k + '"]'); if (btn) btn.classList.remove("down");
    delete held[k];
    if (h.hold) { run(def[3]); return; }
    clearTimeout(h.t);
    if (!h.long) run(def[0]);
  }
  document.querySelectorAll(".dm [data-k]").forEach(function (b) {
    var k = b.dataset.k;
    b.addEventListener("pointerdown", function (e) { e.preventDefault(); b.setPointerCapture && b.setPointerCapture(e.pointerId); press(k); });
    b.addEventListener("pointerup", function () { release(k); });
    b.addEventListener("pointercancel", function () { release(k); });
    b.addEventListener("contextmenu", function (e) { e.preventDefault(); });
  });
  document.addEventListener("keydown", function (e) {
    var tag = (e.target.tagName || "").toLowerCase();
    if (tag === "input" || tag === "select" || tag === "textarea" || e.ctrlKey || e.metaKey || e.altKey) return;
    var k = KB[e.key] || KB[e.key.toLowerCase && e.key.toLowerCase()];
    if (!k) return;
    e.preventDefault();
    if (!e.repeat) press(k);
  });
  document.addEventListener("keyup", function (e) {
    var k = KB[e.key] || KB[e.key.toLowerCase && e.key.toLowerCase()];
    if (k) release(k);
  });
  function start(lang) {
    api.init(lang === "en" ? "" : lang);
    draw();
    say("QRV Radio sim · " + lang + " · " + api.width() + "x" + api.height());
  }
  function fillScenes() {
    var n = api.sceneCount();
    for (var i = 0; i < n; i++) {
      var o = document.createElement("option"); o.value = i; o.textContent = api.sceneName(i).replace(/_/g, " ");
      sceneSel.appendChild(o);
    }
  }
  if (typeof QrvSim !== "function") { say("WebAssembly module missing"); return; }
  QrvSim({ locateFile: function (f) { return document.documentElement.dataset.prefix + "assets/wasm/" + f; } }).then(function (mod) {
    M = mod;
    api = {
      init: M.cwrap("qrv_init", "number", ["string"]), run: M.cwrap("qrv_run", "number", ["string"]),
      error: M.cwrap("qrv_error", "string", []), tick: M.cwrap("qrv_tick", "number", ["number"]),
      width: M.cwrap("qrv_width", "number", []), height: M.cwrap("qrv_height", "number", []),
      frame: M.cwrap("qrv_frame", "number", []), sceneCount: M.cwrap("qrv_scene_count", "number", []),
      sceneName: M.cwrap("qrv_scene_name", "string", ["number"]), scene: M.cwrap("qrv_scene", "number", ["number"])
    };
    var lang = window.QRV_SIM_LANG || "en";
    langSel.value = lang;
    start(lang);
    fillScenes();
    langSel.addEventListener("change", function () { start(langSel.value); sceneSel.value = ""; });
    document.querySelector(".sim-reset").addEventListener("click", function () { start(langSel.value); sceneSel.value = ""; });
    sceneSel.addEventListener("change", function () {
      if (sceneSel.value === "") return;
      api.init(langSel.value === "en" ? "" : langSel.value);
      if (!api.scene(+sceneSel.value)) say("! " + api.error());
      draw();
      canvas.focus();
    });
    // time passes: 50 ms steps while the page is visible (timers, banners, the boot intro, scan)
    var last = performance.now();
    function loop(now) {
      var dt = Math.min(250, now - last);
      if (dt >= 50 && !document.hidden) { last = now; api.tick(Math.round(dt)); draw(); }
      requestAnimationFrame(loop);
    }
    requestAnimationFrame(loop);
  }).catch(function (e) { say("WebAssembly failed: " + e); });
})();
