#include "avx.h"
#include "avx_screens.h"
#include "../efb/efb.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace t154 {
namespace avx {

static SrpbzCe gS;
const SrpbzCe &srpbz_ce() { return gS; }

namespace srpbz {

static const SimRef s_lat{"sim/flightmodel/position/latitude", -1};
static const SimRef s_lon{"sim/flightmodel/position/longitude", -1};
static const SimRef s_elev{"sim/flightmodel/position/elevation", -1};
static const SimRef s_gs{"sim/flightmodel/position/groundspeed", -1};
static const SimRef s_psi{"sim/flightmodel/position/psi", -1};
static const SimRef s_hpath{"sim/flightmodel/position/hpath", -1};
static const SimRef s_zulu{"sim/time/zulu_time_sec", -1};
static D d_gpws_lang;

bool active() { return efb::panel_layout() == 2; }
void idle() { gS.active = false; }
static int mode() { return (int)get(D_taws_mode_set); }
static bool english() { return get(d_gpws_lang) == 2; }
static double hpath360() { double h = s_hpath.get(); return lua_mod(h, 360); }

static double but_view_last, but_empt_last, but_rng_up_last, but_rng_dn_last;

void logic(double) {
  if (get(D_tu154b2_crew_ismaster) == 1) return;
  bool power = get(D_elec_bus115_1_volt) > 110 && get(D_elec_bus27_volt_left) > 13 && get(D_switchers_ovhd_rv5_2_on) == 1;
  if (!power) {
    set(D_taws_mode_set, 0); set(D_taws_distance_set, 1); set(D_taws_taws_cc, 0);
    but_view_last = but_empt_last = but_rng_up_last = but_rng_dn_last = 0;
  } else {
    int cm = mode();
    if (cm == 0) set(D_taws_mode_set, 4);
    double view = get(D_buttons_srpbz_but_view), empty = get(D_buttons_srpbz_but_empty);
    double down = get(D_buttons_srpbz_but_down), up = get(D_buttons_srpbz_but_up);
    if ((cm > 0 && cm < 4) || cm == 10) {
      if (get(D_buttons_ovhd_egpws_control) == 1) set(D_taws_mode_set, 5);
      if (view == 1 && view != but_view_last) set(D_taws_mode_set, cm != 1 ? 1 : 2);
      if (empty == 1 && empty != but_empt_last) set(D_taws_mode_set, cm != 3 ? 3 : 1);
      if (up == 1 && up != but_rng_up_last) set(D_taws_distance_set, std::fmin(4, get(D_taws_distance_set) + 1));
      if (down == 1 && down != but_rng_dn_last) set(D_taws_distance_set, std::fmax(0, get(D_taws_distance_set) - 1));
      if (get(D_failures_taws_fail) == 1) set(D_taws_mode_set, 10);
      else if (cm == 10 && get(D_failures_taws_fail) == 0) set(D_taws_mode_set, 1);
    }
    but_view_last = view; but_empt_last = empty; but_rng_up_last = up; but_rng_dn_last = down;
    set(D_taws_taws_cc, 1.5);
  }
  int m = mode();
  set(D_taws_disp_rdy, b2i(power && (m == 1 || m == 5)));
  set(D_taws_sppz_fail, b2i(!power));
  set(D_taws_rppz_fail, b2i(!power));
}

namespace welcome {
static double time_counter;
static void update(double passed) {
  int cm = mode();
  gS.wel_work = cm == 4;
  time_counter += passed;
  if (!gS.wel_work) { gS.wel_brt = 0; time_counter = 0; return; }
  gS.wel_brt = get(D_rotary_srpbz_brightness);
  double t = time_counter;
  if (t < 1) gS.wel_phase = 0;
  else if (t < 23) gS.wel_phase = 1;
  else if (t < 34) gS.wel_phase = 2;
  else if (t < 39) gS.wel_phase = 3;
  else if (t < 48) gS.wel_phase = 4;
  else if (t < 61) gS.wel_phase = 5;
  else if (t < 62) { gS.wel_phase = 6; set(D_taws_mode_set, 1); set(D_taws_distance_set, 1); }
  double count = std::floor(std::fmax(0, 5 - (t - 24)));
  snprintf(gS.counter_text, sizeof gS.counter_text, "0  1  %.14g", count);
}
}

static double range_km(int dist, const char **txt) {
  static const double KM[7] = {10, 20, 40, 80, 160, 320, 640};
  static const char *const T[7] = {" 10", " 20", " 40", " 80", "160", "320", "640"};
  if (dist < 0 || dist > 6) { *txt = " 20"; return 20; }
  *txt = T[dist];
  return KM[dist];
}

namespace top {
static const int rows = 60, cols = 80;
static unsigned char temp[80][60];
static int frame_counter = 1;
static double dir_x, dir_z, right_x, right_z, height = 20000, width = 25000, plat, plon, palt;
static unsigned char give_color(double acf_alt, bool ok, double terr_alt) {
  if (!ok) return 8;
  double alt = terr_alt - acf_alt;
  if (alt >= 600) return 7;
  if (alt >= 300) return 6;
  if (alt >= 0) return 5;
  if (alt >= -150) return 4;
  if (alt >= -300) return 3;
  if (alt >= -600) return 2;
  return 1;
}
static void reset() { for (int i = 0; i < cols; i++) for (int j = 0; j < rows; j++) gS.top[i][j] = temp[i][j] = 1; }
static void update() {
  gS.top_work = mode() == 1;
  if (!gS.top_work) frame_counter = 1;
  const char *rt;
  double distance = range_km((int)get(D_taws_distance_set), &rt);
  snprintf(gS.top_range, sizeof gS.top_range, "%s", rt);
  if (frame_counter > rows / 2) frame_counter = 1;
  if (frame_counter == 1 && gS.top_work) {
    double dir = s_psi.get() * M_PI / 180;
    if (s_gs.get() > 11) dir = s_hpath.get() * M_PI / 180;
    dir_x = std::sin(dir); dir_z = -std::cos(dir); right_x = -dir_z; right_z = dir_x;
    plat = s_lat.get(); plon = s_lon.get(); palt = s_elev.get();
    height = distance * 1000; width = distance * 1250;
    for (int i = 0; i < cols; i++) for (int j = 0; j < rows; j++) { gS.top[i][j] = temp[i][j]; temp[i][j] = 1; }
  }
  if (gS.top_work) {
    for (int row = frame_counter * 2 - 1; row <= frame_counter * 2; row++)
      for (int col = 1; col <= cols; col++) {
        double dx = dir_x * height * row / rows - right_x * width / 2 + right_x * width * col / cols;
        double dz = dir_z * height * row / rows - right_z * width / 2 + right_z * width * col / cols;
        double la, lo, alt = 0;
        local_offset_to_latlon(plat, plon, dx, dz, &la, &lo);
        bool ok = terrain_msl(la, lo, &alt);
        temp[col - 1][row - 1] = give_color(palt, ok, alt);
      }
  } else { reset(); frame_counter = 0; }
  frame_counter++;
}
}

namespace side {
static const int rows = 60;
static double time_counter, elev_last;
static void update(double passed) {
  gS.side_work = mode() == 2;
  if (!gS.side_work) { time_counter = 0; for (int i = 0; i < rows; i++) gS.side_h[i] = -5000; }
  int dist = (int)get(D_taws_distance_set);
  static const double KM[7] = {10, 20, 40, 80, 160, 320, 640};
  static const char *const T[7] = {"10км", "20км", "40км", "80км", "160км", "320км", "640км"};
  if (dist >= 0 && dist <= 6) { gS.side_dist = KM[dist]; snprintf(gS.side_range, sizeof gS.side_range, "%s", T[dist]); }
  else snprintf(gS.side_range, sizeof gS.side_range, "20км");
  if (gS.side_work && time_counter > 1) {
    double dir = s_psi.get() * M_PI / 180;
    double GS = s_gs.get();
    if (GS > 11) dir = s_hpath.get() * M_PI / 180;
    if (GS < 1) GS = 0;
    gS.side_gs = GS;
    double dir_x = std::sin(dir), dir_z = -std::cos(dir), lat = s_lat.get(), lon = s_lon.get(), acf_alt = s_elev.get();
    double height = gS.side_dist * 1000;
    for (int row = 1; row <= rows; row++) {
      double la, lo, alt;
      local_offset_to_latlon(lat, lon, dir_x * height * row / rows, dir_z * height * row / rows, &la, &lo);
      gS.side_h[row - 1] = terrain_msl(la, lo, &alt) ? alt - acf_alt : -5000;
    }
    double elev_now = s_elev.get();
    gS.side_vvi = elev_now - elev_last;
    elev_last = elev_now;
    time_counter = 0;
  }
  time_counter += passed;
}
}

namespace clock {
static double time_counter;
static void update(double passed) {
  gS.clk_work = mode() == 3;
  if (!gS.clk_work) time_counter = 0;
  else {
    if (time_counter > 0.2) {
      double course = hpath360();
      double spd = s_gs.get() * 3.6;
      if (std::fabs(spd) < 10) course = 0;
      gS.course = course;
      int c = (int)std::floor(course);
      snprintf(gS.course_text, sizeof gS.course_text, c < 10 ? "  %d" : c < 100 ? " %d" : "%d", c);
      for (int k = 0; k < 2; k++) {
        double v = k == 0 ? s_lat.get() : s_lon.get();
        const char *sg = sgn(v) >= 0 ? (k == 0 ? "N" : "E") : (k == 0 ? "S" : "W");
        v = std::fabs(v);
        int deg = (int)std::floor(v);
        double minsec = (v - deg) * 3600;
        int mn = (int)std::floor(minsec / 60);
        int sc = (int)std::floor((minsec / 60 - mn) * 60);
        const char *pad = deg < 10 ? "    " : (k == 0 || deg < 100) ? "  " : "";
        snprintf(k == 0 ? gS.lat_text : gS.lon_text, sizeof gS.lat_text, "%s%d°%02d'%02d\" %s", pad, deg, mn, sc, sg);
      }
      snprintf(gS.speed_text, sizeof gS.speed_text, "%d", (int)std::floor(std::fabs(spd)));
      gS.speed_scale = spd;
      time_counter = 0;
    }
    int utc = (int)std::floor(s_zulu.get());
    int hours = utc / 3600, minutes = (utc - hours * 3600) / 60;
    gS.seconds = utc - hours * 3600 - minutes * 60;
    snprintf(gS.time_text, sizeof gS.time_text, "%02d:%02d", hours, minutes);
  }
  time_counter += passed;
}
}

namespace test {
static double gs_msg_counter = 1, sound_counter = 1, time_counter;
static void phrase(double n, double eng) { set(D_sounds_taws_rus_phrase, n * (1 - eng)); set(D_sounds_taws_eng_phrase, n * eng); }
static void update(double passed) {
  gS.test_work = mode() == 5;
  double eng = b2i(english());
  gS.test_msg = eng == 1 ? "SYSTEM  -  TEST" : "ТЕСТ - КОНТРОЛЬ";
  if (!gS.test_work) time_counter = 0;
  else {
    double t = time_counter;
    if (t >= 0 && t < 4) { set(D_taws_taws_message, 0); phrase(0, eng); }
    else if (t < 17) {
      set(D_taws_taws_message, 12);
      if (gs_msg_counter < 0) { phrase(12, eng); gs_msg_counter = 2; } else phrase(0, eng);
      sound_counter = 0.2;
    } else if (t < 20) { set(D_taws_taws_message, 0); phrase(0, eng); }
    else if (t < 32) {
      set(D_taws_taws_message, 13);
      if (sound_counter <= 0) {
        if (gs_msg_counter < 0) { phrase(13, eng); gs_msg_counter = 1.5; } else phrase(0, eng);
        sound_counter = 0.2;
      }
    } else { set(D_taws_taws_message, 0); phrase(0, eng); set(D_taws_mode_set, 1); }
  }
  gs_msg_counter -= passed; sound_counter -= passed; time_counter += passed;
}
}

void init() {
  d_gpws_lang = (D)dyn("tu154b2/custom/lang/gpws_lang", 'i');
  memset(&gS, 0, sizeof gS);
  but_view_last = but_empt_last = but_rng_up_last = but_rng_dn_last = 0;
  top::reset(); top::frame_counter = 1;
  for (int i = 0; i < 60; i++) gS.side_h[i] = -5000;
  gS.side_dist = 10; side::elev_last = s_elev.get();
  strcpy(gS.counter_text, "0  0  0"); strcpy(gS.top_range, " 20"); strcpy(gS.side_range, "20км"); strcpy(gS.time_text, "00:00");
  gS.test_msg = "ТЕСТ - КОНТРОЛЬ";
}

void screens(double passed) {
  gS.active = true;
  welcome::update(passed);
  top::update();
  side::update(passed);
  clock::update(passed);
  test::update(passed);
  gS.eng = english();
  gS.msg = (int)get(D_taws_taws_message);
  gS.mode = mode();
  gS.brt = gS.mode == 0 ? 0 : get(D_rotary_srpbz_brightness);
}

}
}
}
