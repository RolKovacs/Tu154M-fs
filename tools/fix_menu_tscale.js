"use strict";
const fs = require("fs"), path = require("path");
const MARK = "T154_TS163";

const SCALE_PROPS = /^(width|height|min-width|min-height|max-width|max-height|padding(-(top|right|bottom|left))?|margin(-(top|right|bottom|left))?|font-size|line-height|top|left|right|bottom|flex|flex-basis|border(-(top|right|bottom|left))?(-width)?)$/;
const NATIVE_SEL = /(^|[\s,>])(\.p2d(?![-\w])|\.p2d-x|\.p2d-scrp|\.p2d-kln|\.p2d-wrap|\.chk-card|\.chk-sl|\.chk-hit|\.chk-strip)|ingame-ui|^\s*(html|body)\b|:root|ingamepanel-t154m|@font-face/;

function convCss(css) {
  if (css.includes(MARK)) return { css, n: 0 };
  let n = 0;
  const out = css.replace(/([^{}]+)\{([^{}]*)\}/g, (all, sel, body) => {
    const s = sel.replace(/\/\*[\s\S]*?\*\//g, " ");
    if (NATIVE_SEL.test(s)) return all;
    const nb = body.replace(/([a-z-]+)(\s*:\s*)([^;]+)/g, (decl, prop, colon, val) => {
      if (!SCALE_PROPS.test(prop)) return decl;
      const isBorder = prop.startsWith("border");
      const nv = val.replace(/(^|[\s(,])(\d*\.?\d+)px\b/g, (m, pre, num) => {
        const v = parseFloat(num);
        if (v === 0 || (isBorder && v <= 1)) return m;
        n++;
        return pre + "calc(var(--tsh) * (" + num + "px / 1080))";
      });
      return prop + colon + nv;
    });
    return sel + "{" + nb + "}";
  });
  return { css: out + "\n/* " + MARK + " (tools/fix_menu_tscale.js): sizes scale with --tsh, set by T154M_TS.js */\n.t-app { --tsh: 1080; }\n", n };
}
const TABS_MARK = "T154_TS163_TABS3";
const U = (n) => "calc(var(--tsh) * (" + n + "px / 1080))";
const TABS_CSS = "\n/* " + TABS_MARK + ": tab row layout picked by T154M_TS.js from the measured width */\n" +
  ".t-app.tabs-full .t-tabs button span, .t-app.tabs-c1 .t-tabs button span, .t-app.tabs-c2 .t-tabs button span, .t-app.tabs-c3 .t-tabs button span { display: inline !important; margin-left: 0 !important; }\n" +
  ".t-app.tabs-full .t-tabs button i { margin-right: " + U(4) + " !important; }\n" +
  ".t-app.tabs-full .t-tabs button { padding-left: " + U(7) + " !important; padding-right: " + U(7) + " !important; }\n" +
  ".t-app.tabs-c1 .t-tabs, .t-app.tabs-c2 .t-tabs, .t-app.tabs-c3 .t-tabs { padding-left: " + U(3) + " !important; padding-right: " + U(3) + " !important; }\n" +
  ".t-app.tabs-c1 .t-tabs button i, .t-app.tabs-c2 .t-tabs button i, .t-app.tabs-c3 .t-tabs button i { margin-right: " + U(3) + " !important; }\n" +
  ".t-app.tabs-c1 .t-tabs button { padding-left: " + U(4) + " !important; padding-right: " + U(4) + " !important; }\n" +
  ".t-app.tabs-c2 .t-tabs button { padding-left: " + U(3) + " !important; padding-right: " + U(3) + " !important; font-size: " + U(10.5) + " !important; }\n" +
  ".t-app.tabs-c3 .t-tabs button { padding-left: " + U(2) + " !important; padding-right: " + U(2) + " !important; font-size: " + U(10) + " !important; }\n" +
  ".t-app.tabs-c3 .t-tabs button i, .t-app.tabs-c3 .t-tabs button svg { width: " + U(11) + " !important; height: " + U(11) + " !important; }\n";
function convCssAll(css) {
  const r = convCss(css);
  if (!r.css.includes(TABS_MARK)) r.css += TABS_CSS;
  return r;
}

const ROW = '<div class="row"><label>Text size</label><div class="seg small" id="tscale"><button data-t="85">85%</button>' +
  '<button data-t="100">100%</button><button data-t="115">115%</button><button data-t="130">130%</button>' +
  '<button data-t="150">150%</button></div></div>';
const INFO = '<div class="card" id="tsinfo">\n        <div class="card-h"><h3>Display</h3><span class="hint">menu text size</span></div>\n' +
  '        <div class="row"><label>Screen height</label><b id="tsi_scr">-</b></div>\n' +
  '        <div class="row"><label>MSFS UI size</label><b id="tsi_ui">-</b></div>\n' +
  '        <div class="row"><label>Text size (Settings &gt; Menu)</label><b id="tsi_set">-</b></div>\n' +
  '        <div class="row"><label>Menu scale</label><b id="tsi_res">-</b></div>\n' +
  '        <div class="row"><label>Menu window</label><b id="tsi_win">-</b></div>\n' +
  '        <div class="hint">Menu scale = MSFS UI size x Text size (75 to 300 %). At 100 % the menu looks the same on every screen.</div>\n      </div>\n      ';
function convHtml(html) {
  if (!html.includes("T154M_TS.js")) {
    const anchor = '<div class="row"><label>Weight units</label>';
    if (!html.includes(anchor)) throw new Error("html: Weight units row not found");
    html = html.replace(anchor, ROW + "\n        " + anchor);
    const js = '<script type="text/javascript" src="./T154M_Menu.js"></script>';
    if (!html.includes(js)) throw new Error("html: menu script tag not found");
    html = html.replace(js, '<script type="text/javascript" src="./T154M_TS.js"></script>\n  ' + js);
  }
  if (!html.includes('id="tsinfo"')) {
    const m = /(<section class="page" id="p_info">[\s\S]*?<div class="hint" id="inf_hint">[^<]*<\/div>\s*<\/div>\s*)/.exec(html);
    if (!m) throw new Error("html: Info page Version card not found");
    html = html.replace(m[1], m[1] + INFO);
  }
  return html;
}
function convJs(js) {
  if (js.includes("T154_TS ||")) return js;
  const a = "const w = a.clientWidth, h = a.clientHeight,";
  if (!js.includes(a)) throw new Error("js: layout() line not found");
  return js.replace(a, "const tf = (window.T154_TS || 1), w = a.clientWidth / tf, h = a.clientHeight / tf,");
}

const TS_JS = `// ${MARK} GitHub #163: menu scale = MSFS UI size (sim --screenHeight / --unscaledScreenHeight) x Text size setting.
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
  function baseH() {                               // 1080 x the MSFS UI size setting
    if (!probe && document.body) { probe = mkProbe("--screenHeight"); probeU = mkProbe("--unscaledScreenHeight"); }
    var h = probe ? probe.offsetHeight : 0, hu = probeU ? probeU.offsetHeight : 0;
    if (h > 100 && hu > 100) { info.scr = Math.round(hu * 1.08); info.ui = h / hu; info.src = "sim"; return 1080 * h / hu; }
    info.scr = h > 100 ? Math.round(h * 1.08) : (window.innerHeight || 0); info.ui = 0; info.src = h > 100 ? "simnoui" : "window";
    return 1080;                                   // UI size not reported: RC-40 size, Text size still applies
  }
  // tab row: icon + label if it fits, else labels only, else the old narrow mode (icons + the active label)
  var tabsKey = "";
  function fitTabs(force) {
    var app = document.getElementById("app"), row = app && app.querySelector(".t-tabs");
    if (!row || !row.offsetWidth) return;
    var key = row.clientWidth + "/" + last;
    if (!force && key === tabsKey) return;
    tabsKey = key;
    var modes = ["tabs-full", "tabs-c1", "tabs-c2", "tabs-c3"];   // icon + label, tighter steps
    for (var i = 0; i < modes.length; i++) {
      for (var j = 0; j < modes.length; j++) app.classList.toggle(modes[j], i === j);
      if (row.scrollWidth <= row.clientWidth + 1) return;
    }
    for (var k = 0; k < modes.length; k++) app.classList.remove(modes[k]);   // old narrow mode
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
    setInterval(function () { fitTabs(false); }, 250);            // window resized: re-pick the tab row layout
    window.addEventListener("resize", function () { fitTabs(false); });   // window moved to another screen / UI size changed
  }
  if (document.readyState === "loading") document.addEventListener("DOMContentLoaded", init); else init();
})();
`;

function rw(f, fn) {
  const raw = fs.readFileSync(f, "utf8"), crlf = raw.includes("\r\n");
  let s = fn(raw.replace(/\r\n/g, "\n"));
  if (crlf) s = s.replace(/\n/g, "\r\n");
  if (s !== raw) fs.writeFileSync(f, s);
  return s !== raw;
}
for (const d of process.argv.slice(2)) {
  let n = 0;
  rw(path.join(d, "T154M_Menu.css"), (s) => { const r = convCssAll(s); n = r.n; return r.css; });
  rw(path.join(d, "T154M_Menu.html"), convHtml);
  rw(path.join(d, "T154M_Menu.js"), convJs);
  fs.writeFileSync(path.join(d, "T154M_TS.js"), TS_JS);
  console.log(d + ": " + (n ? n + " sizes converted" : "css already done"));
}
