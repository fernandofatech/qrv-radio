// Screens gallery: a click shows the screen large; arrows move through the gallery, Escape closes.
(function () {
  var shots = Array.prototype.slice.call(document.querySelectorAll(".gshot")), box = null, idx = 0;
  function show(i) {
    idx = (i + shots.length) % shots.length;
    var a = shots[idx];
    if (!box) {
      box = document.createElement("div"); box.className = "lb"; box.setAttribute("role", "dialog");
      box.innerHTML = "<div><img alt=''><p></p></div>";
      box.addEventListener("click", function () { box.remove(); box = null; });
      document.body.appendChild(box);
    }
    box.querySelector("img").src = a.getAttribute("href");
    box.querySelector("img").alt = a.dataset.name;
    box.querySelector("p").textContent = a.dataset.name + "  (" + (idx + 1) + "/" + shots.length + ")";
  }
  shots.forEach(function (a, i) { a.addEventListener("click", function (e) { e.preventDefault(); show(i); }); });
  document.addEventListener("keydown", function (e) {
    if (!box) return;
    if (e.key === "Escape") { box.remove(); box = null; }
    else if (e.key === "ArrowRight") show(idx + 1);
    else if (e.key === "ArrowLeft") show(idx - 1);
  });
})();
