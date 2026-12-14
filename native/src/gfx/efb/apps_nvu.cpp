#include <cmath>
#include <cstring>
#include "apps.h"
#include "../../sys/avx/nvu_auto.h"

namespace t154 {
namespace efbg {
using namespace efb;
namespace na = avx::nvu_auto;

enum {
  N_TITLE, N_SRC, N_FMS, N_SB, N_TYPED, N_TYPED_HINT, N_CALC, N_LOAD, N_NEXT, N_CREW, N_CREW_HINT, N_TABLE, N_EMPTY,
  N_NO, N_LEG, N_ZPU, N_TC, N_S, N_TURN, N_LEAD, N_BCN, N_SM, N_ZM, N_UK, N_LIVE, N_SET, N_CUR, N_NEXTREG, N_MODE,
  N_E1, N_E2, N_E3, N_E4, N_E5, N_OK, N_LOADED, N_NOTLOADED, N_TOTAL, N_TAB, N_ACTIVE, N_FOOT, N_N
};
static const char *const NT[N_N][3] = {
  {"Программа НВУ", "NVU programme", "Program NVU"},
  {"Маршрут из", "Route from", "Trasa z"},
  {"ФМС", "FMS", "FMS"},
  {"SimBrief", "SimBrief", "SimBrief"},
  {"Ввод", "Typed", "Wpisana"},
  {"Точки через пробел: ICAO, пункты, N5210.5E02058.0", "Points separated by spaces: ICAO, fixes, N5210.5E02058.0",
   "Punkty oddzielone spacją: ICAO, punkty, N5210.5E02058.0"},
  {"Рассчитать", "Calculate", "Oblicz"},
  {"Загрузить в НВУ", "Load into NVU", "Załaduj do NVU"},
  {"След. участок", "Next leg now", "Następny odcinek"},
  {"Штурман переключает участки", "Crew manages leg switching", "Nawigator przełącza odcinki"},
  {"После каждой смены ЗПУ штурман вводит следующий участок, РСБН-коррекцию и широту ТКС",
   "After every change-over the navigator sets up the next leg, the RSBN correction and the TKS latitude",
   "Po każdej zmianie odcinka nawigator wpisuje następny odcinek, korekcję RSBN i szerokość TKS"},
  {"Участки маршрута", "Route legs", "Odcinki trasy"},
  {"Нет расчёта: выберите источник и нажмите «Рассчитать»", "No legs yet: pick a source and press Calculate",
   "Brak odcinków: wybierz źródło i naciśnij Oblicz"},
  {"№", "No", "Nr"},
  {"Участок", "Leg", "Odcinek"},
  {"ЗПУ", "ZPU", "ZPU"},
  {"ИПУ", "True", "Geogr."},
  {"S, км", "S km", "S km"},
  {"УР", "Turn", "Zakręt"},
  {"ЛУР", "Lead", "Wyprz."},
  {"РСБН", "RSBN", "RSBN"},
  {"Sм", "Sm", "Sm"},
  {"Zм", "Zm", "Zm"},
  {"УК", "MA", "KM"},
  {"НВУ сейчас", "NVU now", "NVU teraz"},
  {"Комплект", "Set", "Komplet"},
  {"Текущие S / Z", "Current S / Z", "Bieżące S / Z"},
  {"Запасные S / Z", "Spare S / Z", "Zapasowe S / Z"},
  {"Режим", "Mode", "Tryb"},
  {"Нет маршрута в выбранном источнике", "No route in the selected source", "Brak trasy w wybranym źródle"},
  {"Мало точек маршрута", "Too few route points", "Za mało punktów trasy"},
  {"НВУ выключен (питание / вычислитель)", "NVU is off (power / computer)", "NVU wyłączone (zasilanie / kalkulator)"},
  {"ТКС не готова", "TKS not ready", "TKS nie gotowe"},
  {"Неизвестные точки пропущены", "Unknown points skipped", "Nieznane punkty pominięte"},
  {"Участков: %d", "%d legs", "Odcinków: %d"},
  {"Загружен участок %d из %d", "Leg %d of %d loaded", "Załadowany odcinek %d z %d"},
  {"Не загружено", "Not loaded", "Nie załadowano"},
  {"Всего %.0f км", "Total %.0f km", "Razem %.0f km"},
  {"НВУ", "NVU", "NVU"},
  {"активный", "active", "aktywny"},
  {"ЗПУ — ортодромический, в системе курса (ГПК + поправка); УР — угол разворота; ЛУР — упреждение смены участка, км; Sм / Zм / УК — маяк РСБН для коррекции",
   "ZPU = orthodromic course in the course-system frame (GPK + corrector); Turn = course change; Lead = change-over lead, km; Sm / Zm / MA = RSBN correction beacon",
   "ZPU = kurs ortodromiczny w układzie kursu (GPK + poprawka); Zakręt = zmiana kursu; Wyprz. = wyprzedzenie zmiany odcinka, km; Sm / Zm / KM = radiolatarnia RSBN do korekcji"},
};
static const char *N(int k) { int l = lang(); return NT[k][l < 0 || l > 2 ? 1 : l]; }

static char typed_buf[200];
static Field FT = {"nvu_route", 190, true, false, false, []() -> const char * { return typed_buf; },
                   [](const char *s) { snprintf(typed_buf, sizeof typed_buf, "%s", s); na::set_typed(typed_buf); }, nullptr, nullptr, nullptr};
static D d_src() { static D d = (D)dyn("tu154b2/custom/nvu/auto/source", 'f'); return d; }

static void src_pick(const Hit &h, float, float) { set(d_src(), h.b - 1); na::set_source(h.b - 1); }
static void do_calc(const Hit &, float, float) {
  if (na::state().source == 2) na::set_typed(typed_buf);
  cmd_once("tu154b2/custom/nvu/auto/calc");
}

struct ColDef { int tx; float w; int align; };
static const ColDef CD[] = {{N_NO, 44, TL},  {N_LEG, 250, TL}, {N_ZPU, 74, TR}, {N_TC, 74, TR}, {N_S, 74, TR},  {N_TURN, 70, TR},
                            {N_LEAD, 66, TR}, {N_BCN, 160, TL}, {N_SM, 74, TR}, {N_ZM, 74, TR}, {N_UK, 70, TR}};

float calc_nvu(float w) {
  const na::State &st = na::state();
  float cw = w - 40, x = 20, y = 16;
  card(x, y, cw, 236, N(N_TITLE));
  text(x + 18, y + 72, N(N_SRC), 20, false, TL, C.text2);
  const char *srcs[3] = {N(N_FMS), N(N_SB), N(N_TYPED)};
  tabs_strip(x + 150, y + 48, fminf(cw - 168, 520), srcs, 3, st.source + 1, src_pick, 0);
  float yy = y + 108;
  if (st.source == 2) {
    if (!typed_buf[0] && st.typed[0]) snprintf(typed_buf, sizeof typed_buf, "%s", st.typed);
    FT.label = N(N_TYPED);
    field(x + 18, yy, cw - 36, &FT, N(N_TYPED_HINT));
  } else {
    const char *src = st.source == 0 ? "FMS 1" : (SB_ok ? fmt("%s \xE2\x86\x92 %s", SB.orig, SB.dest) : "SimBrief: -");
    text(x + 18, yy + 22, src, 20, true, TL, C.text);
  }
  yy += 60;
  float bw = (cw - 36 - 24) / 3;
  BtnOpt o; o.id = hid("nvc");
  button(x + 18, yy, bw, 48, N(N_CALC), do_calc, 0, 0, o);
  BtnOpt o2; o2.primary = true; o2.id = hid("nvl"); o2.disabled = !st.calc_ok || st.nl < 1;
  button(x + 30 + bw, yy, bw, 48, N(N_LOAD), [](const Hit &, float, float) { cmd_once("tu154b2/custom/nvu/auto/load"); }, 0, 0, o2);
  BtnOpt o3; o3.id = hid("nvn"); o3.disabled = !st.loaded || st.leg + 1 >= st.nl;
  button(x + 42 + 2 * bw, yy, bw, 48, N(N_NEXT), [](const Hit &, float, float) { cmd_once("tu154b2/custom/nvu/auto/next"); }, 0, 0, o3);
  y += 252;

  float hw = w >= 980 ? (cw - 20) / 2 : cw;
  card(x, y, hw, 176, N(N_CREW));
  toggle(x + hw - 90, y + 8, st.crew, [](const Hit &, float, float) { cmd_once("tu154b2/custom/nvu/auto/crew_toggle"); });
  static Lines LL;
  wrap(N(N_CREW_HINT), 17, false, hw - 36, LL);
  for (int n = 0; n < LL.n && n < 3; n++) text(x + 18, y + 64 + n * 24, LL.s[n], 17, false, TL, C.text2);
  const char *status;
  Col sc = C.text;
  if (st.msg_code >= 1 && st.msg_code <= 4) { status = N(N_E1 + st.msg_code - 1); sc = C.amber; }
  else if (st.loaded && st.leg >= 0) { status = fmt(N(N_LOADED), st.leg + 1, st.nl); sc = C.green; }
  else if (st.calc_ok) status = fmt(N(N_OK), st.nl);
  else status = N(N_NOTLOADED);
  if (st.msg_code == 5) status = fmt("%s \xC2\xB7 %s", status, N(N_E5));
  text(x + 18, y + 150, fit(status, 19, true, hw - 36), 19, true, TL, sc);
  float lx = w >= 980 ? x + hw + 20 : x, ly = w >= 980 ? y : y + 192;
  card(lx, ly, hw, 176, N(N_LIVE));
  int act = (int)get(D_nvu_nvu_active);
  if (act != 2) act = 1;
  row(lx + 18, ly + 44, hw - 36, N(N_SET), fmt("%d (%s)", act, N(N_ACTIVE)), "");
  row(lx + 18, ly + 84, hw - 36, N(N_CUR), fmt("%.1f / %.1f", get(act == 1 ? D_nvu_current_S1 : D_nvu_current_S2), get(act == 1 ? D_nvu_current_Z1 : D_nvu_current_Z2)), "km");
  row(lx + 18, ly + 124, hw - 36, N(N_ZPU), fmt("%.1f\xC2\xB0 / %.1f\xC2\xB0", get(D_nvu_zpu1), get(D_nvu_zpu2)), "1 / 2", nullptr, true);
  y = ly + 192;

  int ncol = w >= 1000 ? 11 : 7;
  float tw = 0;
  for (int c = 0; c < ncol; c++) tw += CD[c].w;
  float k = fminf(1.6f, (cw - 36) / tw);
  int nl = st.nl;
  float th = 60 + 34 + (nl > 0 ? nl : 1) * 34 + 72;
  double total = 0;
  for (int i = 0; i < nl; i++) total += st.legs[i].S;
  card(x, y, cw, th, nl > 0 ? fmt("%s \xC2\xB7 %s", N(N_TABLE), fmt(N(N_TOTAL), total)) : N(N_TABLE));
  float ty = y + 52, cx = x + 18;
  rect(x + 1, ty - 4, cw - 2, 34, C.panel);
  for (int c = 0; c < ncol; c++) {
    float cwid = CD[c].w * k;
    text(CD[c].align == TR ? cx + cwid - 8 : cx + (c ? 12 : 0), ty + 13, fit(N(CD[c].tx), 17, true, cwid - 14), 17, true, CD[c].align, C.text2);
    cx += cwid;
  }
  ty += 34;
  if (nl == 0) { text(x + 18, ty + 17, fit(N(N_EMPTY), 18, false, cw - 36), 18, false, TL, C.text3); ty += 34; }
  for (int i = 0; i < nl; i++) {
    const na::Leg &L = st.legs[i];
    bool cur = st.loaded && i == st.leg;
    if (cur) rect(x + 1, ty, cw - 2, 34, alpha(C.accent, 0.16f));
    const char *v[11];
    v[0] = fmt("%d", i + 1);
    v[1] = fmt("%s \xE2\x80\x93 %s", L.from, L.to);
    v[2] = fmt("%.1f", na::live_zpu(i));
    v[3] = fmt("%.1f", L.tc0);
    v[4] = fmt("%.0f", L.S);
    v[5] = i + 1 < nl ? fmt("%+.0f", L.turn_deg) : "-";
    v[6] = L.turn_sel > 0 ? fmt("%d", L.turn_sel * 5) : "-";
    v[7] = L.bcn >= 0 ? fmt("%s (%d)", L.bname, L.chan) : "-";
    v[8] = L.bcn >= 0 ? fmt("%.0f", L.Sm) : "";
    v[9] = L.bcn >= 0 ? fmt("%.0f", L.Zm) : "";
    v[10] = L.bcn >= 0 ? fmt("%.1f", L.uk) : "";
    cx = x + 18;
    for (int c = 0; c < ncol; c++) {
      float cwid = CD[c].w * k;
      Col col = c == 2 ? C.accent : C.text;
      const char *s = fit(v[c], 18, c == 2 || cur, cwid - 20);
      text(CD[c].align == TR ? cx + cwid - 8 : cx + (c ? 12 : 0), ty + 17, s, 18, c == 2 || cur, CD[c].align, col);
      cx += cwid;
    }
    rect(x + 18, ty + 33, cw - 36, 1, C.line2);
    ty += 34;
  }
  static Lines LF;
  wrap(N(N_FOOT), 15, false, cw - 36, LF);
  ty += 6;
  for (int n = 0; n < LF.n && n < 3; n++) text(x + 18, ty + 18 + n * 20, LF.s[n], 15, false, TL, C.text3);
  return y + th + 20;
}

void app_nvu(float w, float h, int) { body(55, w, h, 0, calc_nvu); }

}
}
