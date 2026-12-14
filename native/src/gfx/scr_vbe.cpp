#include "screens.h"
#include "widgets.h"
#include "../sys/inst/inst_display.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace t154 {
namespace scr_vbe {

static int scale_img, green_img, yellow_img, hpa_rus_img, hpa_eng_img, borderg_img, ft_img, mtr_img, ALT_img, PR_img, E_img,
    minus_img, needle_img, digits, bold_digits;

static g::Ref vbe_type;
static void init_2a();
static void init_cm();

static void init() {
  vbe_type.bind("tu154b2/custom/anim/vbe_type");
  int s = g::image("main_panel/vbe_altimeter/vbe_scale.png");
  scale_img = g::image_part(s, 0, 82, 424, 424);
  green_img = g::image_part(s, 445, 450, 60, 60);
  yellow_img = g::image_part(s, 445, 387, 60, 60);
  hpa_rus_img = g::image_part(s, 441, 346, 68, 35);
  hpa_eng_img = g::image_part(s, 441, 304, 68, 35);
  borderg_img = g::image_part(s, 5, 3, 153, 50);
  ft_img = g::image_part(s, 448, 259, 46, 35);
  mtr_img = g::image_part(s, 448, 224, 46, 35);
  ALT_img = g::image_part(s, 437, 182, 68, 33);
  PR_img = g::image_part(s, 266, 14, 107, 36);
  E_img = g::image_part(s, 442, 122, 27, 46);
  minus_img = g::image_part(s, 442, 128, 27, 35);
  needle_img = g::image_part(s, 178, 8, 320, 6);
  digits = g::image_part(g::image("black_digit_strip.png"), 12, 195, 40, 784);
  bold_digits = g::image_part(g::image("bold_digit_strip.png"), 12, 195, 40, 784);
  init_2a();
  init_cm();
}

static void draw_one(const inst::VbeDisplay &d) {
  bool p = d.power;
  if (!p) g::rect(0, 0, 424, 424, g::rgba(0.035f, 0.04f, 0.035f, 1));
  if (p && d.mode == 0) g::tex(green_img, 0, 0, 424, 424);
  if (p && d.mode == 1) g::tex(yellow_img, 0, 0, 424, 424);
  if (p && !d.negative && d.altitude_100 >= 0) w::needle(needle_img, (float)d.needle_angle, 47.5f, 47, 320, 320);
  if (p && d.mode == 1 && !d.show_pr2) { g::tex(ALT_img, 185, 213, 60, 25); g::tex(ft_img, 270, 168, 30, 25); }
  if (p && d.mode == 0 && !d.show_pr2) g::tex(mtr_img, 270, 168, 30, 25);
  if (p && d.show_E) g::tex(E_img, 137, 171, 22, 41);
  if (p && (d.altitude_1000 >= 1 || d.altitude_1000 <= -1)) w::digitstape(bold_digits, 135, 168, 60, 50, d.altitude_1000, 2);
  if (p && d.minus_10) g::tex(minus_img, 137, 175, 22, 33);
  if (p && d.minus_1) g::tex(minus_img, 167, 175, 22, 33);
  if (p && !d.show_pr2) w::digitstape(bold_digits, 175, 168, 100, 40, d.altitude_100, 4, 0, std::fabs(d.altitude_1000) >= 1, true);
  if (p && d.mode == 0) g::tex(green_img, 132, 245, 153, 51);
  if (p && d.mode == 1) g::tex(yellow_img, 132, 245, 153, 51);
  if (p && (d.border_mode > 0 || d.flight_level_show == 0) && !d.show_pr2) w::digitstape(digits, 145, 250, 130, 40, d.flight_level_show, 5);
  if (p && d.flight_level_show == 0 && !d.show_pr2) w::digitstape(digits, 223, 250, 26, 40, 0, 1);
  if (p && d.show_border) g::tex(borderg_img, 132, 245, 153, 51);
  if (p && d.show_pr2) g::tex(PR_img, 137, 171, 107, 36);
  if (p && d.mode == 0) g::tex(green_img, 164, 92, 96, 48);
  if (p && d.mode == 1) g::tex(yellow_img, 164, 92, 96, 48);
  if (p && !d.show_pr2) w::digitstape(digits, 160, 100, 90, 35, d.self_test_timer <= 12 ? 1888 : d.press, 4);
  if (p && d.mode == 0) g::tex(hpa_rus_img, 186, 140, 50, 25);
  if (p && d.mode == 1 && !d.show_pr2) g::tex(hpa_eng_img, 185, 140, 50, 25);
  if (p) g::rect(0, 0, 424, 424, g::rgba(0, 0, 0, (float)(1 - d.brightness)));
  g::tex(scale_img, 0, 0, 424, 424);
}


static int b_needle, b_alt, b_ft, b_mtr, b_e, b_minus, b_borderg, b_hpa_rus, b_hpa_eng, b_glow_m, b_glow_ft, b_mask;

static void init_2a() {
  int s = g::image("main_panel/vbe_altimeter/vbe_scale_2010.png");
  b_needle = g::image_part(s, 178, 24, 320, 6);
  b_alt = g::image_part(s, 437, 178, 68, 33);
  b_ft = g::image_part(s, 448, 257, 46, 35);
  b_mtr = g::image_part(s, 448, 220, 46, 35);
  b_e = g::image_part(s, 442, 121, 27, 46);
  b_minus = g::image_part(s, 442, 127, 27, 35);
  b_borderg = g::image_part(s, 5, 4, 153, 50);
  b_hpa_rus = g::image_part(s, 441, 342, 68, 35);
  b_hpa_eng = g::image_part(s, 441, 301, 68, 35);
  b_glow_m = g::image("main_panel/vbe_altimeter/vbe2a_glow_m_2010.png");
  b_glow_ft = g::image("main_panel/vbe_altimeter/vbe2a_glow_ft_2010.png");
  b_mask = g::image("main_panel/vbe_altimeter/vbe2a_mask_2010.png");
}

static void generic_2a(int i, const inst::VbeDisplay &d) {
  static const float GX[2] = {716.8f, 1149.8f}, MX[2] = {714.8f, 1146.8f};
  if (d.power) g::tex(d.mode == 1 ? b_glow_ft : b_glow_m, GX[i], 823.8f, 448.4f, 448.4f);
  else g::rect(GX[i], 823.8f, 448.4f, 448.4f, g::rgba(0, 0, 0, 0.72f));
  g::tex(b_mask, MX[i], 822.8f, 452.9f, 451.4f);
}

static void draw_2a(const inst::VbeDisplay &d) {
  if (!d.power) return;
  if (!d.negative && d.altitude_100 >= 0) w::needle(b_needle, (float)d.needle_angle, 47.5f, 47, 320, 320);
  if (d.mode == 1) { g::tex(b_alt, 185, 213, 60, 25); g::tex(b_ft, 270, 168, 30, 25); }
  if (d.mode == 0) g::tex(b_mtr, 270, 168, 30, 25);
  if (d.show_E) g::tex(b_e, 137, 171, 22, 41);
  if (d.altitude_1000 >= 1 || d.altitude_1000 <= -1) w::digitstape(bold_digits, 135, 168, 60, 50, d.altitude_1000, 2);
  if (d.minus_10) g::tex(b_minus, 137, 175, 22, 33);
  if (d.minus_1) g::tex(b_minus, 167, 175, 22, 33);
  w::digitstape(bold_digits, 175, 168, 100, 40, d.altitude_100, 4, 0, std::fabs(d.altitude_1000) >= 1, true);
  if (d.border_mode > 0 || d.flight_level_show == 0) w::digitstape(digits, 145, 250, 130, 40, d.flight_level_show, 5);
  if (d.flight_level_show == 0) w::digitstape(digits, 223, 250, 26, 40, 0, 1);
  if (d.show_border) g::tex(b_borderg, 132, 245, 153, 51);
  w::digitstape(digits, 160, 100, 90, 35, d.self_test_timer <= 12 ? 1888 : d.press, 4);
  if (d.mode == 0) g::tex(b_hpa_rus, 186, 140, 50, 25);
  if (d.mode == 1) g::tex(b_hpa_eng, 185, 140, 50, 25);
  g::rect(0, 0, 424, 424, g::rgba(0, 0, 0, (float)(1 - d.brightness)));
}

static int c_bg_m, c_bg_ftw, c_bg_test, c_bg_start, c_needle, c_border, c_border2, c_mode2, c_hp, c_hm, c_pp, c_pm, c_perc,
    c_hatch, c_neg, c_line_bl, c_line_wh, c_font;
static const float LBL[3][4] = {{140, 145, 240, 176}, {256, 192, 298, 221}, {160, 238, 222, 268}};
static int c_lbl[3][3];

static void init_cm() {
  const char *P = "main_panel/vbe_altimeter/vbe_cm_";
  char b[96];
  auto I = [&](const char *n) { std::snprintf(b, sizeof b, "%s%s.png", P, n); return g::image(b); };
  c_bg_m = I("bg_M"); c_bg_ftw = I("bg_FTW"); c_bg_test = I("bg_test"); c_bg_start = I("bg_test_start");
  c_needle = I("needle"); c_border = I("border"); c_border2 = I("border_2"); c_mode2 = I("mode2");
  c_hp = g::image_part(I("infoh1"), 0, 28, 36, 20); c_hm = g::image_part(I("infoh2"), 0, 0, 36, 20);
  c_pp = g::image_part(I("infop1"), 0, 28, 36, 20); c_pm = g::image_part(I("infop2"), 0, 0, 36, 20);
  c_perc = I("infoperc"); c_hatch = I("100");
  c_neg = I("neg"); c_line_bl = I("test_bl_line"); c_line_wh = I("test_wh_line");
  c_font = g::font("efb_win/fonts/Inter-SemiBold.ttf");
  const int bgs[3] = {c_bg_m, c_bg_ftw, c_bg_test};
  for (int b = 0; b < 3; b++)
    for (int k = 0; k < 3; k++)
      c_lbl[b][k] = g::image_part(bgs[b], LBL[k][0], 380 - LBL[k][3], LBL[k][2] - LBL[k][0], LBL[k][3] - LBL[k][1]);
}

static const float CK = 424.f / 380.f;
static void art(int img, float x, float y, float w, float h, g::Col c = g::WHITE) { g::tex(img, x * CK, (380 - y - h) * CK, w * CK, h * CK, c); }
static void aline(float x1, float y1, float x2, float y2, g::Col c, float lw = 2) { g::line(x1 * CK, (380 - y1) * CK, x2 * CK, (380 - y2) * CK, c, lw); }
static void amask(float x1, float y1, float x2, float y2) { g::rect(x1 * CK, (380 - y2) * CK, (x2 - x1) * CK, (y2 - y1) * CK, g::BLACK); }
static void abox(float x1, float y1, float x2, float y2, g::Col c) {
  aline(x1, y1, x2, y1, c); aline(x2, y1, x2, y2, c); aline(x2, y2, x1, y2, c); aline(x1, y2, x1, y1, c);
}
static float digits_r(const char *s, float xr, float yb, float size, float pitch, g::Col c) {
  int n = (int)std::strlen(s);
  for (int k = 0; k < n; k++) {
    char ch[2] = {s[k], 0};
    float cx = xr - (n - k - 0.5f) * pitch;
    g::text(c_font, cx * CK, (380 - yb) * CK, ch, size * CK, c, g::CENTER);
  }
  return xr - n * pitch;
}

static void draw_cm(const inst::VbeDisplay &d) {
  const inst::VbeDisplay::Cm &c = d.cm;
  g::rect(0, 0, 424, 424, g::rgba(0.02f, 0.022f, 0.024f, 1));
  if (!d.power) return;
  g::rect(0, 0, 424, 424, g::BLACK);
  const g::Col W = g::WHITE, CY = g::rgba(42 / 255.f, 202 / 255.f, 205 / 255.f, 1);
  if (c.test == 1) {
    float ph = (float)std::fmod(std::fmax(0.0, c.test_t), 2.0) / 2.f;
    if (c.test_t > 0) { art(c_line_wh, -40 + ph * 460, -20, 40, 420); art(c_line_bl, -40 + std::fmod(ph + 0.5f, 1.f) * 460, -20, 40, 420); }
  } else if (c.test == 2) {
    art(c_bg_start, 0, 0, 380, 380);
  } else {
    const bool ft = c.mode == 1 && c.test != 3;
    const bool keys = c.test == 0 && c.sel_t > 0;
    const g::Col T = W;
    const int bgi = c.test == 3 ? 2 : ft ? 1 : 0;
    art(bgi == 2 ? c_bg_test : bgi == 1 ? c_bg_ftw : c_bg_m, 0, 0, 380, 380);
    double v = c.mode == 0 ? c.alt_m : c.alt_m / 0.3048;
    double units = c.test == 3 ? 100 : v;
    float ang = (float)(std::fmod(std::fmod(units, 1000.0) + 1000.0, 1000.0) * 0.36);
    g::tex_rot_c(c_needle, ang, 212, 212, 212 - 9 * CK, 212 - 167.5f * CK, 18 * CK, 335 * CK, T);
    amask(110, 182, 262, 223);
    for (int k = 0; k < 3; k++) {
      amask(LBL[k][0] - 3, LBL[k][1] - 2, LBL[k][2] + 3, LBL[k][3] + 2);
      art(c_lbl[bgi][k], LBL[k][0], LBL[k][1], LBL[k][2] - LBL[k][0], LBL[k][3] - LBL[k][1]);
    }
    amask(127, 87, 253, 137);
    double step = c.mode == 0 ? 5 : 10;
    long q = (long)(v >= 0 ? std::floor(v / step) : std::ceil(v / step)) * (long)step;
    if (c.test == 3) q = 12100;
    long th = std::labs(q) / 1000, hu = std::labs(q) % 1000;
    char sb[16], ss[8];
    const float xr = 266, yb = 217;
    float left;
    if (th > 0) {
      std::snprintf(ss, sizeof ss, "%03ld", hu); std::snprintf(sb, sizeof sb, "%ld", th);
      left = digits_r(ss, xr, yb, 33, 28, T);
      left = digits_r(sb, left - 2, yb, 42, 30, T);
    } else {
      std::snprintf(ss, sizeof ss, "%03ld", hu);
      left = digits_r(ss, xr, yb, 33, 28, T);
      if (q >= 0) art(c_hatch, 115, 184, 29, 29);
    }
    if (q < 0) art(c_neg, left - 20, yb - 22, 16, 16, T);
    if (c.ev == 3) art(c_mode2, 155, 94, 70, 36);
    else {
      long hs = c.test == 3 ? 12100 : (long)c.fl_show;
      if (hs > 0) std::snprintf(sb, sizeof sb, "%ld", hs); else std::snprintf(sb, sizeof sb, "00");
      digits_r(sb, 242, 123, 29, 20, T);
    }
    if (c.border == 1) art(c_border, 131, 91, 118, 42);
    if (c.border == 2) art(c_border2, 131, 91, 118, 42);
    std::snprintf(sb, sizeof sb, "%ld", (long)std::floor(d.press + 0.5));
    const float pw = std::strlen(sb) * 16.5f;
    amask(190 - pw / 2 - 5, 264, 190 + pw / 2 + 5, 293);
    digits_r(sb, 190 + pw / 2, 286, 23, 16.5f, T);
    abox(190 - pw / 2 - 3, 266, 190 + pw / 2 + 3, 291, keys && c.sel == 0 ? CY : W);
    if (keys) {
      const float fs = 19 * CK, xl = 376 * CK, yt = (380 - 23) * CK, ybm = (380 - 359 - 13) * CK;
      if (c.sel == 0) { art(c_pp, 340, 5, 36, 20); art(c_pm, 340, 355, 36, 20); }
      else if (c.sel == 1) { art(c_hp, 340, 5, 36, 20); art(c_hm, 340, 355, 36, 20); aline(150, 138, 246, 138, CY, 3); }
      else if (c.sel == 2) {
        g::text(c_font, xl, yt, "M", fs, c.mode == 0 ? CY : W, g::RIGHT); g::text(c_font, xl, ybm, "FT", fs, c.mode == 1 ? CY : W, g::RIGHT);
        aline(262, 221, 292, 221, CY, 3);
      } else if (c.sel == 3) {
        g::text(c_font, xl, yt, "+", fs * 1.3f, CY, g::RIGHT); art(c_perc, 342, 8, 15, 15);
        g::text(c_font, xl, ybm, "-", fs * 1.3f, CY, g::RIGHT); art(c_perc, 342, 359, 15, 15);
      } else {
        g::text(c_font, xl, yt, "1013", fs * 0.85f, CY, g::RIGHT);
        art(c_hm, 318, 355, 36, 20); g::text(c_font, xl, ybm, "0", fs, CY, g::RIGHT);
      }
    }
    if (c.test == 0 && c.ev == 2) {
      std::snprintf(sb, sizeof sb, "%ld", (long)c.brt_pct);
      float l = 6 + std::strlen(sb) * 12.f;
      digits_r(sb, l, 23, 20, 12, CY);
      art(c_perc, l + 2, 8, 15, 15);
    }
  }
  g::rect(0, 0, 424, 424, g::rgba(0, 0, 0, (float)(1 - d.brightness * c.brt)));
}

static void draw() {
  static const float X[2] = {733, 1166};
  for (int i = 0; i < 2; i++) {
    if (vbe_type.v() == 1) generic_2a(i, inst::vbe_display(i));
    g::save();
    g::translate(X[i], 839);
    if (vbe_type.v() == 1) draw_2a(inst::vbe_display(i));
    else if (vbe_type.v() == 3) draw_cm(inst::vbe_display(i));
    else draw_one(inst::vbe_display(i));
    g::restore();
  }
}

T154_SCREEN(vbe_altimeter, scr::PANEL, 100, init, draw)

}
}
