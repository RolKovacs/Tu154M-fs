#include "avx.h"
#include "navdb.h"
#include "nvu.h"
#include "nvu_auto.h"
#include "uns.h"
#include "../efb/efb.h"
#include "../inst/rsbn_data.gen.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cctype>

namespace t154 {
namespace avx {
namespace nvu_auto {

static const double PI = 3.14159265358979323846, DR = PI / 180, RK = 6371.0;
static State S;
const State &state() { return S; }

static const SimRef s_lat{"sim/flightmodel/position/latitude", -1}, s_lon{"sim/flightmodel/position/longitude", -1},
    s_psi{"sim/flightmodel/position/psi", -1}, s_gs{"sim/flightmodel/position/groundspeed", -1};
static D d_source = (D)-1, d_crew, d_legs, d_leg, d_loaded;

static double n360(double a) { a = std::fmod(a, 360); return a < 0 ? a + 360 : a; }
static double n180(double a) { a = n360(a); return a > 180 ? a - 360 : a; }
static double dist(double la1, double lo1, double la2, double lo2) {
  double p1 = la1 * DR, p2 = la2 * DR, dp = p2 - p1, dl = (lo2 - lo1) * DR;
  double a = std::sin(dp / 2) * std::sin(dp / 2) + std::cos(p1) * std::cos(p2) * std::sin(dl / 2) * std::sin(dl / 2);
  return 2 * RK * std::asin(std::fmin(1, std::sqrt(a)));
}
static double brg(double la1, double lo1, double la2, double lo2) {
  double p1 = la1 * DR, p2 = la2 * DR, dl = (lo2 - lo1) * DR;
  return n360(std::atan2(std::sin(dl) * std::cos(p2), std::cos(p1) * std::sin(p2) - std::sin(p1) * std::cos(p2) * std::cos(dl)) / DR);
}
static double final_crs(double la1, double lo1, double la2, double lo2) { return n360(brg(la2, lo2, la1, lo1) + 180); }
static void dest(double la, double lo, double b, double d, double *ola, double *olo) {
  double p1 = la * DR, l1 = lo * DR, br = b * DR, a = d / RK;
  double p2 = std::asin(std::sin(p1) * std::cos(a) + std::cos(p1) * std::sin(a) * std::cos(br));
  double l2 = l1 + std::atan2(std::sin(br) * std::sin(a) * std::cos(p1), std::cos(a) - std::sin(p1) * std::sin(p2));
  *ola = p2 / DR; *olo = n180(l2 / DR);
}
static void track(double la, double loa, double lb, double lob, double lp, double lop, double *at, double *xt) {
  double d13 = dist(la, loa, lp, lop) / RK, t13 = brg(la, loa, lp, lop) * DR, t12 = brg(la, loa, lb, lob) * DR;
  double x = std::asin(std::fmax(-1, std::fmin(1, std::sin(d13) * std::sin(t13 - t12))));
  double c = std::cos(x), a = 0;
  if (std::fabs(c) > 1e-12) a = std::acos(std::fmax(-1, std::fmin(1, std::cos(d13) / c)));
  if (std::cos(t13 - t12) < 0) a = -a;
  *at = a * RK; *xt = x * RK;
}

static void say(int code, const char *m) { S.msg_code = code; snprintf(S.msg, sizeof S.msg, "%s", m); }

static void add_pt(const char *id, double la, double lo) {
  if (S.np >= MAXP || !(la == la) || !(lo == lo) || (la == 0 && lo == 0)) return;
  if (S.np > 0 && dist(S.pts[S.np - 1].lat, S.pts[S.np - 1].lon, la, lo) < 0.5) return;
  Pt &p = S.pts[S.np++];
  snprintf(p.id, sizeof p.id, "%s", id && *id ? id : "WPT");
  p.lat = la; p.lon = lo;
}
static void from_fms() {
  uns::Fms &f = uns::fms_inst(1);
  for (int k = 0; k < f.fpl.n; k++) {
    const uns::Item &it = f.fpl.items[k];
    if (it.t != uns::IT_WPT || !it.w.valid()) continue;
    add_pt(it.w.id.s, it.w.lat, it.w.lon);
  }
}
static void from_simbrief() {
  const efb::SbOfp &o = efb::SB;
  if (!efb::SB_ok) return;
  add_pt(o.orig, o.org_lat, o.org_lon);
  for (int k = 0; k < o.nfix; k++) add_pt(o.fix[k].id, o.fix[k].lat, o.fix[k].lon);
  add_pt(o.dest, o.dst_lat, o.dst_lon);
}
static int unknown;
static void from_typed() {
  char buf[200]; snprintf(buf, sizeof buf, "%s", S.typed);
  unknown = 0;
  for (char *t = std::strtok(buf, " ,;/\t"); t; t = std::strtok(nullptr, " ,;/\t")) {
    for (char *c = t; *c; c++) *c = (char)std::toupper((unsigned char)*c);
    double la, lo;
    if (uns::parse_latlon(t, &la, &lo)) {
      char id[12];
      snprintf(id, sizeof id, "%02d%02d%c%03d%02d%c", (int)std::fabs(la), (int)(std::fmod(std::fabs(la), 1.0) * 60 + 1e-6), la < 0 ? 'S' : 'N',
               (int)std::fabs(lo), (int)(std::fmod(std::fabs(lo), 1.0) * 60 + 1e-6), lo < 0 ? 'W' : 'E');
      add_pt(t[0] == 'N' || t[0] == 'S' ? id : t, la, lo);
      continue;
    }
    const navdb::Rec *R[16];
    int n = navdb::lookup(t, R, 16), best = -1;
    double bd = 1e18, rla = S.np ? S.pts[S.np - 1].lat : s_lat.get(), rlo = S.np ? S.pts[S.np - 1].lon : s_lon.get();
    for (int k = 0; k < n; k++) { double d = dist(rla, rlo, R[k]->lat, R[k]->lon); if (d < bd) { bd = d; best = k; } }
    if (best >= 0) { add_pt(t, R[best]->lat, R[best]->lon); continue; }
    if (std::strlen(t) == 4) {
      int ref = navdb::find(nullptr, t, nullptr, nullptr, nullptr, navdb::T_AIRPORT);
      const navdb::Rec *a = ref >= 0 ? navdb::rec(ref) : nullptr;
      if (a) { add_pt(t, a->lat, a->lon); continue; }
    }
    unknown++;
  }
}
static void simplify() {
  for (bool again = true; again;) {
    again = false;
    for (int k = 1; k + 1 < S.np; k++) {
      const Pt &a = S.pts[k - 1], &p = S.pts[k], &b = S.pts[k + 1];
      double at, xt;
      track(a.lat, a.lon, b.lat, b.lon, p.lat, p.lon, &at, &xt);
      double L = dist(a.lat, a.lon, b.lat, b.lon);
      bool straight = std::fabs(xt) < 2 && at > 0 && at < L && L < 900;
      bool shortleg = dist(a.lat, a.lon, p.lat, p.lon) < 15;
      if (straight || shortleg) {
        for (int m = k; m + 1 < S.np; m++) S.pts[m] = S.pts[m + 1];
        S.np--; again = true; break;
      }
    }
  }
}
static const SimRef s_roll{"sim/flightmodel/position/phi", -1};
static double off_est = NAN, corr_seen = NAN;
static double offset_raw() { return n180(get(D_tks_course_gpk) + get(D_gauges_misc_compas_knob) - s_psi.get()); }
static void offset_track(double dt) {
  double raw = offset_raw(), corr = get(D_gauges_misc_compas_knob);
  if (!(off_est == off_est)) { off_est = raw; corr_seen = corr; return; }
  off_est = n180(off_est + n180(corr - corr_seen)); corr_seen = corr;
  if (std::fabs(s_roll.get()) < 3) off_est = n180(off_est + n180(raw - off_est) * std::fmin(1, dt / 2));
}
static double offset_now() { return off_est == off_est ? off_est : offset_raw(); }

static void beacon(Leg &L) {
  L.bcn = -1; L.bname[0] = 0; L.chan = 0; L.Sm = L.Zm = L.uk = 0;
  double best = 250;
  for (int i = 0; i < kRsbnN; i++) {
    const RsbnBeacon *b = &kRsbn[i];
    double at, xt;
    track(L.lat0, L.lon0, L.lat1, L.lon1, b->lat, b->lon, &at, &xt);
    double along = at < 0 ? -at : at > L.S ? at - L.S : 0;
    double score = std::fabs(xt) + along * 1.5;
    if (score < best) {
      best = score; L.bcn = i;
      snprintf(L.bname, sizeof L.bname, "%s", b->name);
      L.chan = b->chan;
      L.Sm = at - L.S; L.Zm = xt;
      double pa, po, a2 = std::fmax(0, std::fmin(L.S, at));
      dest(L.lat0, L.lon0, L.tc0, 0, &pa, &po);
      double plat, plon; dest(L.lat0, L.lon0, L.tc0, a2, &plat, &plon);
      double crs = a2 < L.S - 0.1 ? brg(plat, plon, L.lat1, L.lon1) : L.tc1;
      L.uk = n360(crs + n180(b->lon - plon) * std::sin(0.5 * (b->lat + plat) * DR));
      (void)pa; (void)po;
    }
  }
}

bool calc() {
  S.np = 0; S.nl = 0; S.calc_ok = false; unknown = 0;
  if (S.source == 0) from_fms(); else if (S.source == 1) from_simbrief(); else from_typed();
  if (S.np == 0) { say(1, S.source == 1 ? "No SimBrief flight plan" : S.source == 0 ? "No FMS flight plan" : "No route"); return false; }
  simplify();
  if (S.np < 2) { say(2, "Route needs at least two points"); return false; }
  S.off = offset_now();
  double tas = std::fmax(get(D_svs_true_airspeed), 500) / 3.6;
  double off = S.off;
  for (int k = 0; k + 1 < S.np && S.nl < MAXL; k++) {
    Leg &L = S.legs[S.nl++];
    const Pt &a = S.pts[k], &b = S.pts[k + 1];
    snprintf(L.from, sizeof L.from, "%s", a.id); snprintf(L.to, sizeof L.to, "%s", b.id);
    L.lat0 = a.lat; L.lon0 = a.lon; L.lat1 = b.lat; L.lon1 = b.lon;
    L.S = dist(a.lat, a.lon, b.lat, b.lon);
    L.tc0 = brg(a.lat, a.lon, b.lat, b.lon); L.tc1 = final_crs(a.lat, a.lon, b.lat, b.lon);
    L.zpu = n360(L.tc0 + off);
    off += n180(L.tc0 - L.tc1);
    beacon(L);
  }
  for (int k = 0; k < S.nl; k++) {
    Leg &L = S.legs[k];
    if (k + 1 < S.nl) {
      L.turn_deg = n180(S.legs[k + 1].zpu - L.zpu);
      double R = tas * tas / (9.81 * std::tan(15 * DR)) / 1000;
      double lur = R * std::tan(std::fabs(L.turn_deg) * 0.5 * DR);
      L.turn_sel = (int)std::fmax(1, std::fmin(5, std::floor(lur / 5 + 0.5)));
    } else { L.turn_deg = 0; L.turn_sel = 0; }
  }
  S.calc_ok = true;
  log("nvu_auto: %d points -> %d legs, %d RSBN beacons", S.np, S.nl, kRsbnN);
  char m[96];
  snprintf(m, sizeof m, unknown ? "%d legs, %d unknown idents skipped" : "%d legs computed", S.nl, unknown);
  say(unknown ? 5 : 0, m);
  return true;
}

double live_zpu(int i) {
  if (i < 0 || i >= S.nl) return 0;
  if (!S.loaded || S.leg < 0) return S.legs[i].zpu;
  return n360(S.legs[i].zpu + n180(offset_now() - S.off));
}

static D zpu_of(int k) { return k == 1 ? D_nvu_zpu1 : D_nvu_zpu2; }
static void put_set(int k, double cS, double cZ, double nS, double nZ) {
  if (k == 1) { set(D_nvu_current_S1, cS); set(D_nvu_current_Z1, cZ); set(D_nvu_next_S1, nS); set(D_nvu_next_Z1, nZ); }
  else { set(D_nvu_current_S2, cS); set(D_nvu_current_Z2, cZ); set(D_nvu_next_S2, nS); set(D_nvu_next_Z2, nZ); }
}
static double zpu_pred(int i, int j, double lat, double lon) {
  double off = offset_now();
  const Leg &L = S.legs[i];
  if (j == i) return n360(brg(lat, lon, L.lat1, L.lon1) + off);
  if (dist(lat, lon, L.lat0, L.lon0) < 0.3 * L.S) off += n180(L.tc0 - L.tc1);
  else off += n180(brg(lat, lon, L.lat1, L.lon1) - final_crs(lat, lon, L.lat1, L.lon1));
  for (int k = i + 1; k < j; k++) off += n180(S.legs[k].tc0 - S.legs[k].tc1);
  return n360(S.legs[j].tc0 + off);
}
static void prep_free(int i, int act) {
  int fr = 3 - act;
  double lat = s_lat.get(), lon = s_lon.get();
  if (i + 1 >= S.nl) return;
  const Leg &N = S.legs[i + 1];
  double z = zpu_pred(i, i + 1, lat, lon);
  set(zpu_of(fr), z);
  double za = get(zpu_of(act));
  double cS = get(act == 1 ? D_nvu_current_S1 : D_nvu_current_S2), cZ = get(act == 1 ? D_nvu_current_Z1 : D_nvu_current_Z2);
  double dz = (za - z) * DR;
  double nS = -N.S, nZ = 0;
  put_set(fr, nS + cS * std::cos(dz) - cZ * std::sin(dz), nZ + cS * std::sin(dz) + cZ * std::cos(dz), nS, nZ);
  set(D_switchers_console_nvu_turn_sel, S.legs[i].turn_sel > 0 ? S.legs[i].turn_sel : 1);
}
static void prep_corr(int i, int act) {
  const Leg &L = S.legs[i];
  double cS = get(act == 1 ? D_nvu_current_S1 : D_nvu_current_S2), cZ = get(act == 1 ? D_nvu_current_Z1 : D_nvu_current_Z2);
  if (L.bcn < 0) return;
  put_set(act, cS, cZ, L.Sm, L.Zm);
  set(D_gauges_console_map_angle, L.uk);
  set(D_buttons_ovhd_rsbn_ch_ten, (double)(L.chan / 10));
  set(D_buttons_ovhd_rsbn_ch_one, (double)(L.chan % 10));
}
static void fill_pa3(int from) {
  NvuScreen &M = nvu_plan_edit();
  M.n_legs = 0;
  for (int k = from; k < S.nl && M.n_legs < 10; k++) {
    NvuLeg &l = M.legs[M.n_legs++];
    snprintf(l.name, sizeof l.name, "%s-%s", S.legs[k].from, S.legs[k].to);
    l.S = std::floor(S.legs[k].S + 0.5); l.Z = 0; l.DTK = std::floor(live_zpu(k) + 0.5);
  }
  snprintf(M.plan_name, sizeof M.plan_name, "%s-%s", S.legs[0].from, S.legs[S.nl - 1].to);
  nvu_plan_changed();
}
static void activate(int i, int act) {
  const Leg &L = S.legs[i];
  double lat = s_lat.get(), lon = s_lon.get(), at, xt;
  track(L.lat0, L.lon0, L.lat1, L.lon1, lat, lon, &at, &xt);
  set(zpu_of(act), zpu_pred(i, i, lat, lon));
  put_set(act, at - L.S, xt, L.Sm, L.Zm);
  set(D_nvu_nvu_active, act);
  S.leg = i; S.active_set = act;
  prep_corr(i, act);
  prep_free(i, act);
}

bool load() {
  if (!S.calc_ok && !calc()) return false;
  if (S.nl == 0) return false;
  if (get(D_switchers_console_nvu_power_on) != 1) say(3, "NVU power is off - legs loaded, switch the NVU on");
  double lat = s_lat.get(), lon = s_lon.get();
  int i = 0;
  for (int k = 0; k < S.nl; k++) {
    double at, xt;
    track(S.legs[k].lat0, S.legs[k].lon0, S.legs[k].lat1, S.legs[k].lon1, lat, lon, &at, &xt);
    if (at < S.legs[k].S - 1 && std::fabs(xt) < 60) { i = k; break; }
    i = k;
  }
  activate(i, 1);
  fill_pa3(i);
  S.loaded = true;
  if (S.msg_code == 0 || S.msg_code == 5) { char m[96]; snprintf(m, sizeof m, "Leg %d of %d loaded (%s-%s)", i + 1, S.nl, S.legs[i].from, S.legs[i].to); say(S.msg_code, m); }
  log("nvu_auto: loaded leg %d/%d S %.0f km ZPU %.1f, offset %.1f", i + 1, S.nl, S.legs[i].S, get(D_nvu_zpu1), offset_now());
  return true;
}
void load_next() {
  if (!S.loaded || S.leg < 0) return;
  prep_free(S.leg, S.active_set);
}
void set_source(int s) { S.source = s < 0 ? 0 : s > 2 ? 2 : s; S.calc_ok = false; }
void set_crew(bool on) { S.crew = on; }
void set_typed(const char *s) { snprintf(S.typed, sizeof S.typed, "%s", s ? s : ""); S.calc_ok = false; }

static void cmd_calc(Phase ph, void *) { if (ph == END) calc(); }
static void cmd_load(Phase ph, void *) { if (ph == END) load(); }
static void cmd_crew(Phase ph, void *) { if (ph == END) S.crew = !S.crew; }
static void cmd_next(Phase ph, void *) { if (ph == END) load_next(); }

static void init() {
  S = State{}; S.leg = -1; S.active_set = 1; S.source = 0;
  d_source = (D)dyn("tu154b2/custom/nvu/auto/source", 'f'); d_crew = (D)dyn("tu154b2/custom/nvu/auto/crew", 'f');
  d_legs = (D)dyn("tu154b2/custom/nvu/auto/legs", 'f'); d_leg = (D)dyn("tu154b2/custom/nvu/auto/leg", 'f');
  d_loaded = (D)dyn("tu154b2/custom/nvu/auto/loaded", 'f');
  on_command_name("tu154b2/custom/nvu/auto/calc", cmd_calc);
  on_command_name("tu154b2/custom/nvu/auto/load", cmd_load);
  on_command_name("tu154b2/custom/nvu/auto/crew_toggle", cmd_crew);
  on_command_name("tu154b2/custom/nvu/auto/next", cmd_next);
}
static int last_src = -1, last_crew = -1;
static void update() {
  offset_track(get(D_time_frame_time));
  int src = (int)get(d_source), crew = (int)get(d_crew);
  if (src != last_src) { if (last_src >= 0) set_source(src); last_src = src; }
  if (crew != last_crew) { if (last_crew >= 0) S.crew = crew != 0; last_crew = crew; }
  set(d_source, S.source); last_src = S.source;
  set(d_crew, S.crew ? 1 : 0); last_crew = S.crew ? 1 : 0;
  set(d_legs, S.nl); set(d_leg, S.leg); set(d_loaded, S.loaded ? 1 : 0);
  if (!S.loaded || S.leg < 0) return;
  int act = (int)get(D_nvu_nvu_active);
  if (act != S.active_set && (act == 1 || act == 2)) {
    S.active_set = act;
    if (S.leg + 1 < S.nl) S.leg++;
    if (S.crew) {
      prep_corr(S.leg, act);
      prep_free(S.leg, act);
      set(D_rotary_ovhd_tks_lat_set, std::floor(s_lat.get() + 0.5));
      if (S.leg + 1 >= S.nl) set(D_switchers_console_nvu_turn_sel, 0);
    }
    fill_pa3(S.leg);
    log("nvu_auto: change-over -> leg %d/%d (%s-%s) set %d ZPU %.1f%s", S.leg + 1, S.nl, S.legs[S.leg].from, S.legs[S.leg].to, act,
        get(zpu_of(act)), S.crew ? " (crew loaded the next leg)" : "");
  }
}

}
}
}

T154_SYSTEM(nvu_auto, ::t154::avx::ORD_NVU + 1, ::t154::avx::nvu_auto::init, ::t154::avx::nvu_auto::update)
