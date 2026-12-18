#include "../../core/t154.h"
#include "../../core/core_int.h"
#include <cmath>

namespace t154 {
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
