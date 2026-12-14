#include <cmath>
#include "../../core/core_int.h"
#include "../efb/efb.h"

namespace t154 {
namespace snd {
namespace iso {

enum { L_GPU, L_APU, L_RAIN, L_RAINWIN, L_N };
static const char *const kName[L_N] = {"T154SND_gpu_cut", "T154SND_apu_in_cut", "T154SND_rain_in_G", "T154SND_rainwin_G"};
static int id[L_N];
static double last[L_N];
static int av_rain = -1, u_mm = -1;
static D d_wl, d_wr, d_p1, d_p2, d_p3, d_cd;

static double lin(const double (*p)[2], int n, double x) {
  if (x <= p[0][0]) return p[0][1];
  for (int i = 1; i < n; i++)
    if (x <= p[i][0]) return p[i - 1][1] + (p[i][1] - p[i - 1][1]) * (x - p[i - 1][0]) / (p[i][0] - p[i - 1][0]);
  return p[n - 1][1];
}
static void put(int i, double v) {
  v = std::fmax(0, std::fmin(1, v));
  if (std::fabs(v - last[i]) > 0.002 || (v == 0 && last[i] != 0) || (v == 1 && last[i] != 1)) { last[i] = v; lvar_set(id[i], v); }
}

static void init() {
  for (int i = 0; i < L_N; i++) { id[i] = lvar_id(kName[i]); last[i] = -1; }
  av_rain = plat::avar_id("AMBIENT PRECIP RATE"); u_mm = plat::unit_id("millimeters of water");
  d_wl = (D)dyn("tu154b2/custom/anim/cockpit_window_left", 'f'); d_wr = (D)dyn("tu154b2/custom/anim/cockpit_window_right", 'f');
  d_p1 = (D)dyn("tu154b2/custom/anim/pax_door_1", 'f'); d_p2 = (D)dyn("tu154b2/custom/anim/pax_door_2", 'f');
  d_p3 = (D)dyn("tu154b2/custom/anim/pax_door_3", 'f'); d_cd = (D)dyn("tu154b2/custom/anim/cockpit_door", 'f');
}

static double openness() {
  const double win = std::fmax(get(d_wl), get(d_wr));
  const double door = std::fmax(std::fmax(get(d_p1), get(d_p2)), get(d_p3)) * (0.35 + 0.65 * std::fmin(1, std::fmax(0, get(d_cd))));
  return std::fmax(0, std::fmin(1, std::fmax(win, 0.6 * door)));
}

static void update() {
  const double m = std::fmax(0, std::fmin(1, get(D_sounds_voulme) / 1000));
  const double env = efb::env_vol(), eng = efb::eng_vol();
  const bool inside = sim("sim/graphics/view/view_is_external") == 0;
  const double op = openness();
  const double win = std::fmax(get(d_wl), get(d_wr));
  const double f_gpu = 0.30 + 0.70 * op, f_apu = 0.45 + 0.55 * op, f_rain = 0.50 + 0.50 * win;
  put(L_GPU, 1 - m * env * (inside ? f_gpu : 1));
  put(L_APU, 1 - m * eng * f_apu);
  const double mm = av_rain >= 0 ? plat::avar_get(av_rain, u_mm, 0) : 0;
  static const double RAIN[3][2] = {{0, 0}, {2, 0.40}, {10, 0.80}};
  static const double RWIN[3][2] = {{0, 0.70}, {60, 0.40}, {150, 0}};
  const double gs_kt = std::fabs(sim("sim/flightmodel/position/groundspeed")) * 1.943844;
  const double rain_on = mm > 0.05 ? 1 : 0;
  put(L_RAIN, rain_on * lin(RAIN, 3, mm) * m * env * f_rain);
  put(L_RAINWIN, rain_on * lin(RWIN, 3, gs_kt) * m * env * f_rain);
}

}
}
}

T154_SYSTEM(snd_iso, 251, ::t154::snd::iso::init, ::t154::snd::iso::update)
