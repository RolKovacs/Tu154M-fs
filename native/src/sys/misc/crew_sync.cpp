#include "../../core/t154.h"
#include "../../core/core_int.h"
#include <cmath>

namespace t154 {
namespace inst { namespace achs1 { double sync_mode(int n, int which); void sync_set_mode(int n, int which, double v); } }
namespace misc {
namespace crew_sync {

typedef double (*Get)(int);
typedef void (*Set)(int, double);
struct Ch { const char *lvar; Get get; Set set; int arg; double eps; int id; double pub; };

static double yoke_g(int a) { return sync_yoke_get(a); }
static void yoke_s(int a, double v) { sync_yoke_set(a, v); }
static double thr_g(int e) { return sync_thr_get(e); }
static void thr_s(int e, double v) { sync_thr_set(e, v < 0 ? 0 : (v > 1 ? 1 : v)); }
static double rev_g(int) { return sync_rev_get(); }
static void rev_s(int, double v) { sync_rev_set(v); }
static double brk_g(int s) { return sync_brake_get(s); }
static void brk_s(int s, double v) { sync_brake_set(s, v); }
static const D kTrim[3] = {D_trimmers_int_pitch_trim, D_trimmers_int_roll_trim, D_trimmers_int_yaw_trim};
static double trim_g(int a) { return get(kTrim[a]); }
static void trim_s(int a, double v) { set(kTrim[a], v); }
static const D kNvu[11] = {D_nvu_current_S1, D_nvu_current_Z1, D_nvu_next_S1, D_nvu_next_Z1,
                           D_nvu_current_S2, D_nvu_current_Z2, D_nvu_next_S2, D_nvu_next_Z2,
                           D_nvu_zpu1, D_nvu_zpu2, D_nvu_nvu_active};
static double nvu_g(int i) { return get(kNvu[i]); }
static void nvu_s(int i, double v) {
  if (i < 8) v = v > 9999 ? 9999 : (v < -9999 ? -9999 : v);
  else if (i < 10) { v = std::fmod(v, 360.0); if (v < 0) v += 360; }
  else v = v > 1.5 ? 2 : 1;
  set(kNvu[i], v);
}
static double wind_g(int i) { return get(i == 0 ? D_nvu_diss_wind_spd : D_nvu_diss_wind_course); }
static void wind_s(int i, double v) {
  if (i == 0) nvu_sync_wind(v, get(D_nvu_diss_wind_course));
  else nvu_sync_wind(get(D_nvu_diss_wind_spd), v);
}

static const D kVbe[6] = {D_gauges_alt_vbe_press_left, D_gauges_alt_vbe_flightlevel_left, D_gauges_alt_vbe_mode_left,
                          D_gauges_alt_vbe_press_right, D_gauges_alt_vbe_flightlevel_right, D_gauges_alt_vbe_mode_right};
static double vbe_g(int i) { return get(kVbe[i]); }
static void vbe_s(int i, double v) {
  const int k = i % 3;
  if (k == 0) v = v < 700 ? 700 : (v > 1080 ? 1080 : v);
  else if (k == 1) v = v < 0 ? 0 : (v > 13000 ? 13000 : v);
  else v = v > 0.5 ? 1 : 0;
  set(kVbe[i], v);
}
static double pkp_g(int) { return get(D_switchers_airbleed_ground_cond_on_cap); }
static void pkp_s(int, double v) { set(D_switchers_airbleed_ground_cond_on_cap, v < 0 ? 0 : (v > 10 ? 10 : v)); }
static double clk_g(int i) { return inst::achs1::sync_mode(i >> 1, i & 1); }
static void clk_s(int i, double v) { inst::achs1::sync_set_mode(i >> 1, i & 1, v); }
static const char *const kMix = "sim/cockpit2/engine/actuators/mixture_ratio";
static const char *const kMixLv[3] = {"T154W_sim_cockpit2_engine_actuators_mixture_ratio_0",
                                      "T154W_sim_cockpit2_engine_actuators_mixture_ratio_1",
                                      "T154W_sim_cockpit2_engine_actuators_mixture_ratio_2"};
static int mix_lv[3] = {-1, -1, -1};
static double stop_g(int e) { return sim(kMix, e); }
static void stop_s(int e, double v) {
  v = v < 0 ? 0 : (v > 1 ? 1 : v);
  sim_set(kMix, v, e);
  if (mix_lv[e] < 0) mix_lv[e] = lvar_id(kMixLv[e]);
  lvar_set(mix_lv[e], v);
}

static Ch C[] = {
  {"T154_SYNC_PITCH", yoke_g, yoke_s, 0, 0.002}, {"T154_SYNC_ROLL", yoke_g, yoke_s, 1, 0.002},
  {"T154_SYNC_YAW", yoke_g, yoke_s, 2, 0.002},
  {"T154_SYNC_THR_1", thr_g, thr_s, 0, 0.002}, {"T154_SYNC_THR_2", thr_g, thr_s, 1, 0.002},
  {"T154_SYNC_THR_3", thr_g, thr_s, 2, 0.002}, {"T154_SYNC_REVERSE", rev_g, rev_s, 0, 0.5},
  {"T154_SYNC_BRAKE_L", brk_g, brk_s, 0, 0.005}, {"T154_SYNC_BRAKE_R", brk_g, brk_s, 1, 0.005},
  {"T154_SYNC_TRIM_PITCH", trim_g, trim_s, 0, 0.0005}, {"T154_SYNC_TRIM_ROLL", trim_g, trim_s, 1, 0.0005},
  {"T154_SYNC_TRIM_YAW", trim_g, trim_s, 2, 0.0005},
  {"T154_SYNC_NVU_S1", nvu_g, nvu_s, 0, 0.05}, {"T154_SYNC_NVU_Z1", nvu_g, nvu_s, 1, 0.05},
  {"T154_SYNC_NVU_NEXT_S1", nvu_g, nvu_s, 2, 0.05}, {"T154_SYNC_NVU_NEXT_Z1", nvu_g, nvu_s, 3, 0.05},
  {"T154_SYNC_NVU_S2", nvu_g, nvu_s, 4, 0.05}, {"T154_SYNC_NVU_Z2", nvu_g, nvu_s, 5, 0.05},
  {"T154_SYNC_NVU_NEXT_S2", nvu_g, nvu_s, 6, 0.05}, {"T154_SYNC_NVU_NEXT_Z2", nvu_g, nvu_s, 7, 0.05},
  {"T154_SYNC_NVU_ZPU1", nvu_g, nvu_s, 8, 0.05}, {"T154_SYNC_NVU_ZPU2", nvu_g, nvu_s, 9, 0.05},
  {"T154_SYNC_NVU_ACTIVE", nvu_g, nvu_s, 10, 0.5},
  {"T154_SYNC_NVU_WIND_SPD", wind_g, wind_s, 0, 0.5}, {"T154_SYNC_NVU_WIND_DIR", wind_g, wind_s, 1, 0.5},
  {"T154_SYNC_VBE_L_PRESS", vbe_g, vbe_s, 0, 0.5}, {"T154_SYNC_VBE_L_ALT", vbe_g, vbe_s, 1, 1},
  {"T154_SYNC_VBE_L_FT", vbe_g, vbe_s, 2, 0.5},
  {"T154_SYNC_VBE_R_PRESS", vbe_g, vbe_s, 3, 0.5}, {"T154_SYNC_VBE_R_ALT", vbe_g, vbe_s, 4, 1},
  {"T154_SYNC_VBE_R_FT", vbe_g, vbe_s, 5, 0.5},
  {"T154_SYNC_PKP_LIGHT", pkp_g, pkp_s, 0, 0.05},
  {"T154_SYNC_CLOCK1_FLIGHT", clk_g, clk_s, 0, 0.5}, {"T154_SYNC_CLOCK1_CHRONO", clk_g, clk_s, 1, 0.5},
  {"T154_SYNC_CLOCK2_FLIGHT", clk_g, clk_s, 2, 0.5}, {"T154_SYNC_CLOCK2_CHRONO", clk_g, clk_s, 3, 0.5},
  {"T154_SYNC_CLOCK3_FLIGHT", clk_g, clk_s, 4, 0.5}, {"T154_SYNC_CLOCK3_CHRONO", clk_g, clk_s, 5, 0.5},
  {"T154_SYNC_STOP_1", stop_g, stop_s, 0, 0.01}, {"T154_SYNC_STOP_2", stop_g, stop_s, 1, 0.01},
  {"T154_SYNC_STOP_3", stop_g, stop_s, 2, 0.01},
};

static void init() {
  for (Ch &c : C) { c.id = lvar_id(c.lvar); c.pub = c.get(c.arg); lvar_set(c.id, c.pub); }
}

static void update() {
  for (Ch &c : C) {
    const double local = c.get(c.arg), ext = lvar_get(c.id);
    if (!std::isfinite(local)) continue;
    if (std::fabs(local - c.pub) >= c.eps) { c.pub = local; lvar_set(c.id, local); }
    else if (std::isfinite(ext) && std::fabs(ext - c.pub) >= c.eps * 0.5) {
      c.set(c.arg, ext);
      c.pub = c.get(c.arg);
      if (std::fabs(c.pub - ext) > c.eps) lvar_set(c.id, c.pub);
    }
  }
}

}
}
}

T154_SYSTEM(crew_sync, 90, ::t154::misc::crew_sync::init, ::t154::misc::crew_sync::update)
