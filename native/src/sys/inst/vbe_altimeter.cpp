#include "inst.h"
#include "inst_display.h"
namespace t154 { namespace inst { namespace vbe {

struct Ids {
  int num; SimRef static_fail; D alt_mtr, pressure, brt_knob, press_knob, fl_knob, vbe_mode, flightlevel, mode_button,
    bus27, vbe_on, vbe_std; SimRef fail;
  D h_push, p_push, cm_border, cm_test, cm_test2, cm_needle, cm_brt, cm_fl, cm_btn_mode;
};
static const Ids kIds[2] = {
  {0, "sim/operation/failures/rel_static", D_gauges_alt_vbe_alt_left, D_gauges_alt_vbe_press_left, D_gauges_alt_vbe_brt_left,
   D_gauges_alt_vbe_press_knob_left, D_gauges_alt_vbe_fl_knob_left, D_gauges_alt_vbe_mode_left, D_gauges_alt_vbe_flightlevel_left,
   D_gauges_alt_vbe_mode_but_left, D_elec_bus27_volt_left, D_switchers_ovhd_vbe_1_on, D_gauges_alt_vbe_std_left,
   "sim/operation/failures/rel_ss_alt", D_simc_gauges_alt_vbe_left_h_push, D_simc_gauges_alt_vbe_left_p_push,
   D_simc_gauges_alt_vbe_cm_l_border, D_simc_gauges_alt_vbe_cm_l_test, D_simc_gauges_alt_vbe_cm_l_test2,
   D_simc_gauges_alt_vbe_cm_l_needle, D_simc_gauges_alt_vbe_cm_l_brt, D_simc_gauges_alt_vbe_cm_l_fl,
   D_simc_gauges_alt_vbe_cm_l_btn_mode},
  {1, "sim/operation/failures/rel_static2", D_gauges_alt_vbe_alt_right, D_gauges_alt_vbe_press_right, D_gauges_alt_vbe_brt_right,
   D_gauges_alt_vbe_press_knob_right, D_gauges_alt_vbe_fl_knob_right, D_gauges_alt_vbe_mode_right, D_gauges_alt_vbe_flightlevel_right,
   D_gauges_alt_vbe_mode_but_right, D_elec_bus27_volt_right, D_switchers_ovhd_vbe_2_on, D_gauges_alt_vbe_std_right,
   "sim/operation/failures/rel_cop_alt", D_simc_gauges_alt_vbe_right_h_push, D_simc_gauges_alt_vbe_right_p_push,
   D_simc_gauges_alt_vbe_cm_r_border, D_simc_gauges_alt_vbe_cm_r_test, D_simc_gauges_alt_vbe_cm_r_test2,
   D_simc_gauges_alt_vbe_cm_r_needle, D_simc_gauges_alt_vbe_cm_r_brt, D_simc_gauges_alt_vbe_cm_r_fl,
   D_simc_gauges_alt_vbe_cm_r_btn_mode},
};
struct St {
  VbeDisplay d;
  double mod_but_last, press_knob_last, fl_knob_last, flight_level, altitude_ft, altitude_mtr, altitude_msl, border_blink_timer;
  int mode_last;
  bool cm_power_last, cm_menu_test;
  double cm_hold, cm_quiet_t, cm_fl_last, cm_press_last, cm_brtk_last, cm_hp_last, cm_pp_last, cm_mb_last, cm_blink_t;
  bool cm_blink_on, cm_hold_done;
  double cm_rep, cm_rep_acc;
  int cm_mode_last;
};
static St st[2];
static const SimRef temp = XP("sim/weather/aircraft/temperature_ambient_deg_c"), ext = XP("sim/graphics/view/view_is_external"),
  p_amb = XP("sim/weather/aircraft/barometer_current_pas"),
  qnh_set = XP("sim/cockpit2/gauges/actuators/barometer_setting_in_hg_pilot");

void init() {
  for (int i = 0; i < 2; i++) {
    const Ids &I = kIds[i]; St &s = st[i];
    s = St{};
    s.d.power = true; s.d.mode = (int)G(I.vbe_mode); s.d.brightness = 0.5; s.mod_but_last = 0;
    s.d.press = G(I.pressure); s.press_knob_last = G(I.press_knob); s.fl_knob_last = G(I.fl_knob);
    s.d.flight_level_show = 0; s.flight_level = 0; s.d.show_border = true;
    s.d.altitude_100 = 250; s.d.altitude_1000 = 15; s.d.minus_10 = true;
    s.d.border_mode = 0; s.mode_last = 0;
  }
}

static D vbe_type_d() { static const D t = (D)dyn("tu154b2/custom/anim/vbe_type", 'f'); return t; }

static void upd_cm(const Ids &I, St &s, bool MASTER) {
  VbeDisplay &d = s.d; VbeDisplay::Cm &c = d.cm;
  const double passed = dt();
  const double mb = G(I.mode_button), hp = G(I.h_push), pp = G(I.p_push), brtk = G(I.brt_knob);
  double fl = G(I.flightlevel), press = G(I.pressure);
  c.mode = (int)G(I.vbe_mode);
  c.alt_m = s.altitude_mtr;
  const bool mb_edge = mb > 0 && s.cm_mb_last <= 0, up_edge = hp > 0 && s.cm_hp_last <= 0, dn_edge = pp > 0 && s.cm_pp_last <= 0;
  if (!d.power) {
    c.test = 0; c.test_t = 0; c.brt = 0; c.ev = 0; c.ev_t = c.h_t = c.p_t = 0; c.border = 0; s.cm_menu_test = false;
    s.cm_power_last = false; s.cm_hold = 0; s.cm_hold_done = false; c.sel = 0; c.sel_t = 0; s.cm_rep = 0;
  } else {
    if (!s.cm_power_last) { c.test = 1; c.test_t = -1; c.brt = 0; s.cm_menu_test = false; c.sel = 0; c.sel_t = 0; }
    s.cm_power_last = true;
    bool eat = false;
    if (c.test == 3 && (mb_edge || up_edge || dn_edge)) { c.test = 0; c.test_t = 0; s.cm_menu_test = false; s.cm_hold_done = true; eat = true; }
    if (mb > 0) s.cm_hold += passed; else { s.cm_hold = 0; s.cm_hold_done = false; }
    if (s.cm_hold >= 2 && !s.cm_hold_done && c.test == 0) {
      s.cm_hold_done = true; c.ev = 0; c.sel = 0; c.sel_t = 0;
      c.test = 1; c.test_t = 0; s.cm_menu_test = true;
    }
    if (c.test > 0) {
      c.test_t += passed;
      if (s.cm_menu_test) {
        if (c.test == 1 && c.test_t >= 3) c.test = 3;
        if (c.test_t >= 13) { c.test = 0; c.test_t = 0; s.cm_menu_test = false; }
      } else {
        if (c.test_t >= 4) c.test = 2;
        if (c.test_t >= 7) { c.test = 0; c.test_t = 0; }
      }
    }
    if (!s.cm_menu_test && (c.test == 1 || c.test == 2)) c.brt = c.test_t <= 0 ? 0 : std::fmin(1.0, c.test_t / 1.5);
    else c.brt = 1;
    c.ev_t = std::fmax(0, c.ev_t - passed); c.h_t = c.p_t = 0;
    if (c.ev_t <= 0) c.ev = 0;
    c.sel_t = std::fmax(0, c.sel_t - passed);
    if (c.sel_t <= 0) c.sel = 0;
    if (c.test == 0 && !eat) {
      if (mb_edge) { if (c.sel_t > 0) c.sel = (c.sel + 1) % 5; c.sel_t = 8; }
      const int dir = hp > 0 && pp <= 0 ? 1 : pp > 0 && hp <= 0 ? -1 : 0;
      int steps = 0;
      if (dir == 0) { s.cm_rep = 0; s.cm_rep_acc = 0; }
      else {
        if (up_edge || dn_edge) { steps = 1; s.cm_rep = 0; s.cm_rep_acc = 0; }
        else {
          s.cm_rep += passed;
          if (s.cm_rep > 0.5 && c.sel != 2 && c.sel != 4) {
            s.cm_rep_acc += passed * (s.cm_rep > 2.5 ? 25 : 8);
            steps = (int)s.cm_rep_acc; s.cm_rep_acc -= steps;
          }
        }
        c.sel_t = 8;
      }
      if (steps > 0 && MASTER) {
        if (c.sel == 0) { press = clampv(std::floor(press + 0.5) + dir * steps, 700, 1080); P(I.pressure, press); }
        else if (c.sel == 1) {
          if (c.mode == 0) fl = (std::floor(fl / 100 + 0.5) + dir * steps) * 100;
          else fl = (std::floor(fl * 3.28084 / 100 + 0.5) + dir * steps) * 100 / 3.28084;
          fl = clampv(fl, 0, 13000); P(I.flightlevel, fl);
        } else if (c.sel == 2) { c.mode = dir > 0 ? 0 : 1; P(I.vbe_mode, c.mode); }
        else if (c.sel == 3) { P(I.brt_knob, clampv(std::floor(brtk * 20 + 0.5) / 20 + dir * steps * 0.05, 0.1, 1)); c.ev = 2; c.ev_t = 2; }
        else if (dir > 0) { press = 1013; P(I.pressure, press); }
        else { fl = 0; P(I.flightlevel, fl); c.ev = 3; c.ev_t = 3; }
      }
      if (std::fabs(brtk - s.cm_brtk_last) > 0.002) { c.ev = 2; c.ev_t = 2; }
    }
  }
  c.brt_pct = std::floor(clampv(G(I.brt_knob), 0, 1) * 100 + 0.5);
  s.cm_mode_last = c.mode; s.cm_fl_last = fl; s.cm_press_last = press; s.cm_brtk_last = G(I.brt_knob);
  s.cm_hp_last = hp; s.cm_pp_last = pp; s.cm_mb_last = mb;
  c.fl_show = c.mode == 0 ? std::floor(fl + 0.5) : std::floor(fl * 3.28084 / 100 + 0.5) * 100;
  s.cm_blink_t += passed;
  if (s.cm_blink_t > 0.5) { s.cm_blink_t = 0; s.cm_blink_on = !s.cm_blink_on; }
  const double cur = c.mode == 0 ? std::floor(c.alt_m / 5) * 5 : std::floor(c.alt_m / 0.3048 / 10) * 10;
  const double diff = std::fabs(c.fl_show - cur), d_far = c.mode == 0 ? 150 : 500, d_near = c.mode == 0 ? 60 : 200;
  if (!d.power || c.test == 1 || c.test == 2) c.border = 0;
  else if (c.test == 3) c.border = s.cm_blink_on ? 1 : 0;
  else if (fl > 0) c.border = diff >= d_far ? 2 : diff >= d_near ? (s.cm_blink_on ? 2 : 0) : 1;
  else c.border = 0;
  const double units = c.mode == 0 ? c.alt_m : c.alt_m / 0.3048;
  P(I.cm_border, c.border); P(I.cm_test, c.test); P(I.cm_test2, c.test_t); P(I.cm_brt, c.brt * d.brightness);
  P(I.cm_needle, lmod(units, 1000) * 0.36); P(I.cm_fl, c.fl_show); P(I.cm_btn_mode, c.test == 3 ? 1 : 0);
}

static double wrapk(double k) { while (k > 11) k -= 10; while (k < -1) k += 10; return k; }

static void upd(const Ids &I, St &s) {
  VbeDisplay &d = s.d;
  bool MASTER = G(D_tu154b2_crew_ismaster) != 1;
  double passed = dt();
  int num = I.num;
  d.power = G(I.bus27) > 13 && G(I.vbe_on) == 1 && sim(I.fail) < 6;
  if (!d.power) { d.brightness = 0; P(I.pressure, 1013); P(I.vbe_mode, 0); d.self_test_timer = 0; s.flight_level = 0; }
  else d.brightness = std::pow(G(I.brt_knob), 0.8);
  double mod_but = G(I.mode_button);
  d.mode = (int)G(I.vbe_mode);
  if (MASTER) {
    if (mod_but != s.mod_but_last && mod_but == 1 && G(vbe_type_d()) != 3) d.mode = 1 - d.mode;
    s.mod_but_last = mod_but;
    P(I.vbe_mode, d.mode);
  }
  double pk = wrapk(G(I.press_knob));
  P(I.press_knob, pk);
  d.press = G(I.pressure);
  if (MASTER) {
    double diff = pk - s.press_knob_last;
    s.press_knob_last = pk;
    if (d.power && std::fabs(diff) < 5) d.press += diff;
    d.press = clampv(d.press, 700, 1080);
    if (G(I.vbe_std) == 1) d.press = 1013;
    P(I.pressure, d.press);
  }
  s.flight_level = G(I.flightlevel);
  if (MASTER) {
    double fk = wrapk(G(I.fl_knob));
    P(I.fl_knob, fk);
    double diff = fk - s.fl_knob_last;
    s.fl_knob_last = fk;
    if (d.power && std::fabs(diff) < 5) s.flight_level += d.mode == 0 ? diff * 100 : diff * 30.4799990246;
    s.flight_level = clampv(s.flight_level, 0, 13000);
    P(I.flightlevel, s.flight_level);
    d.flight_level_show = d.mode == 0 ? s.flight_level : std::floor(s.flight_level * 3.28084 / 100 + 0.5) * 100;
    bool staticFail = sim(I.static_fail) == 6 || G(D_anim_sensors_caps) == 1;
    if (d.power && !staticFail) {
      if (num == 0 && G(D_simc_b2_kontur_90th) != 0 && G(vbe_type_d()) != 2) qnh_set.put(d.press * 0.02953);
      s.altitude_mtr = ind_alt_ft(p_amb(), d.press * 100) * 0.3048;
      s.altitude_msl = s.altitude_mtr / 0.3048 - (d.press * 0.02952998 - 29.92) * 1000;
    }
    s.altitude_ft = s.altitude_mtr * 3.28084;
    P(I.alt_mtr, s.altitude_mtr);
    if (num == G(D_switchers_vbe_select)) P(D_gauges_alt_vbe_msl, s.altitude_msl);
  } else {
    s.altitude_mtr = G(I.alt_mtr);
    s.altitude_ft = s.altitude_mtr * 3.28084;
  }
  double am = s.altitude_mtr, af = s.altitude_ft;
  if (d.mode == 0) d.altitude_1000 = am > 0 ? std::floor(am * 0.001) : std::ceil(am * 0.001);
  else d.altitude_1000 = af > 0 ? std::floor(af * 0.001) : std::ceil(af * 0.001);
  if (d.mode == 0) d.altitude_100 = am > 0 ? std::floor((am - d.altitude_1000 * 1000) * 0.2) * 5 : std::ceil((am - d.altitude_1000 * 1000) * 0.2) * 5;
  else d.altitude_100 = af > 0 ? std::floor((af - d.altitude_1000 * 1000) / 15) * 15 : std::ceil((af - d.altitude_1000 * 1000) / 15) * 15;
  if (d.altitude_100 <= -100) { d.altitude_100 = std::fabs(d.altitude_100); d.negative = true; } else d.negative = false;
  d.show_E = d.altitude_1000 < 1 && d.altitude_1000 > -1;
  d.minus_1 = d.negative && d.altitude_1000 > -1;
  d.minus_10 = d.altitude_1000 <= -1;
  d.needle_angle = d.altitude_100 * 360 / 1000 + 90;
  if (d.mode == 0) {
    double fd = std::fabs(std::floor(am * 0.2) * 5 - d.flight_level_show);
    d.border_mode = (fd >= 150 && d.flight_level_show > 0) ? 2 : (fd >= 60 && d.flight_level_show > 0) ? 1 : 0;
  } else {
    double fd = std::fabs(std::floor(af / 15) * 15 - d.flight_level_show);
    d.border_mode = (fd >= 500 && d.flight_level_show > 0) ? 2 : (fd >= 200 && d.flight_level_show > 0) ? 1 : 0;
  }
  if (d.border_mode == 2) d.show_border = true;
  else if (d.border_mode == 1) { s.border_blink_timer += passed; if (s.border_blink_timer > 0.5) { s.border_blink_timer = 0; d.show_border = !d.show_border; } }
  else d.show_border = false;
  bool external = ext() == 1;
  if (((s.mode_last != d.border_mode && d.border_mode == 1) || (s.mode_last == 0 && d.border_mode == 2) || (s.mode_last == 2 && d.border_mode == 1)) &&
      d.self_test_timer > 8 && num == 0 && !external && G(D_simc_b2_kontur_90th) == 1)
    d.alarm_play++;
  s.mode_last = d.border_mode;
  d.self_test_timer += passed;
  double t = d.self_test_timer;
  if (t < 17) {
    if (t < 6) {
      if (t > 2 && t < 3.5 && num == 0 && !external && G(D_simc_b2_kontur_90th) == 1) d.alarm_play++;
      else if (external || t >= 3.5) d.alarm_stop++;
      d.mode = 0; d.show_E = d.minus_1 = d.minus_10 = d.show_pr2 = false;
      d.altitude_100 = 888; d.altitude_1000 = 88; d.flight_level_show = 88800; d.show_border = false;
      d.needle_angle = t * 30 + 90; d.border_mode = 2;
    } else if (t < 12) {
      d.mode = 1; d.show_E = d.minus_1 = d.minus_10 = d.show_pr2 = false;
      d.altitude_100 = 888; d.altitude_1000 = 88; d.flight_level_show = 88800; d.show_border = true;
      d.needle_angle = t * 30 + 90; d.border_mode = 2;
    } else if (t < 16) {
      d.mode = 1; d.show_pr2 = true; d.show_E = d.minus_1 = d.minus_10 = false;
      d.altitude_100 = -1; d.altitude_1000 = 0; d.flight_level_show = 0; d.show_border = false; d.border_mode = 2;
    } else { d.show_pr2 = false; d.mode = 0; d.show_border = false; }
  }
  if (G(vbe_type_d()) == 3) upd_cm(I, s, MASTER);
}
void update_l() { upd(kIds[0], st[0]); }
void update_r() { upd(kIds[1], st[1]); }
}
const VbeDisplay &vbe_display(int num) { return vbe::st[num ? 1 : 0].d; }
}}
