(function () {
  var KEY = "T154M_MENU_TS", mult = 100, last = 0, probe = null;
  function getP() {
    var v = null;
    try { if (typeof GetStoredData === "function") v = GetStoredData(KEY); } catch (e) { }
    try { if (!v && window.localStorage) v = localStorage.getItem(KEY); } catch (e) { }
    return v;
  }
  function setP(v) {
    try { if (typeof SetStoredData === "function") SetStoredData(KEY, v); } catch (e) { }
    try { if (window.localStorage) localStorage.setItem(KEY, v); } catch (e) { }
  }
  var probeU = null, info = { scr: 0, ui: 0, src: "" };
  function mkProbe(v) {
    var p = document.createElement("div");
    p.style.cssText = "position:absolute;left:-10px;top:0;width:1px;visibility:hidden;pointer-events:none;height:calc(var(" + v + ") * (1000px / 1080))";
    document.body.appendChild(p); return p;
  }
  function baseH() {
    if (!probe && document.body) { probe = mkProbe("--screenHeight"); probeU = mkProbe("--unscaledScreenHeight"); }
    var h = probe ? probe.offsetHeight : 0, hu = probeU ? probeU.offsetHeight : 0;
    if (h > 100 && hu > 100) { info.scr = Math.round(hu * 1.08); info.ui = h / hu; info.src = "sim"; return 1080 * h / hu; }
    info.scr = h > 100 ? Math.round(h * 1.08) : (window.innerHeight || 0); info.ui = 0; info.src = h > 100 ? "simnoui" : "window";
    return 1080;
  }
  var tabsKey = "";
  function fitTabs(force) {
    var app = document.getElementById("app"), row = app && app.querySelector(".t-tabs");
    if (!row || !row.offsetWidth) return;
    var key = row.clientWidth + "/" + last;
    if (!force && key === tabsKey) return;
    tabsKey = key;
    var modes = ["tabs-full", "tabs-c1", "tabs-c2", "tabs-c3"];
    for (var i = 0; i < modes.length; i++) {
      for (var j = 0; j < modes.length; j++) app.classList.toggle(modes[j], i === j);
      if (row.scrollWidth <= row.clientWidth + 1) return;
    }
    for (var k = 0; k < modes.length; k++) app.classList.remove(modes[k]);
  }
  function txt(id, s) { var e = document.getElementById(id); if (e && e.textContent !== s) e.textContent = s; }
  function showInfo() {
    if (!document.getElementById("tsinfo")) return;
    txt("tsi_scr", info.scr ? info.scr + " px" : "-");
    txt("tsi_ui", info.src === "sim" ? Math.round(info.ui * 100) + " %" : "not reported by the sim (100 % used)");
    txt("tsi_set", mult + " %");
    txt("tsi_res", last ? Math.round(last / 10.8) + " %" + (last <= 810 || last >= 3240 ? " (limit)" : "") : "-");
    var app = document.getElementById("app");
    txt("tsi_win", app ? app.clientWidth + " x " + app.clientHeight + " px" : "-");
  }
  function showSeg() {
    var seg = document.getElementById("tscale"); if (!seg) return;
    var b = seg.getElementsByTagName("button");
    for (var i = 0; i < b.length; i++) b[i].classList.toggle("on", +b[i].getAttribute("data-t") === mult);
  }
  function apply(force) {
    var app = document.getElementById("app"); if (!app) return;
    var t = Math.round(Math.max(810, Math.min(3240, baseH() * mult / 100)));
    if (!force && t === last) { fitTabs(false); showInfo(); return; }
    last = t;
    app.style.setProperty("--tsh", String(t));
    window.T154_TS = t / 1080;
    try { window.dispatchEvent(new Event("resize")); } catch (e) { }
    fitTabs(true); showInfo();
  }
  function init() {
    var v = parseInt(getP(), 10); if (v >= 50 && v <= 300) mult = v;
    var seg = document.getElementById("tscale");
    if (seg) seg.addEventListener("click", function (ev) {
      var b = ev.target; while (b && b !== seg && b.tagName !== "BUTTON") b = b.parentNode;
      if (!b || b === seg) return;
      var m = +b.getAttribute("data-t"); if (!(m > 0)) return;
      mult = m; setP(String(m)); showSeg(); apply(true);
    });
    showSeg(); apply(true);
    setInterval(function () { apply(false); showSeg(); }, 1000);
    setInterval(function () { fitTabs(false); }, 250);
    window.addEventListener("resize", function () { fitTabs(false); });
  }
  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", init); else init();
})();
