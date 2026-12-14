#include "screens.h"
#include "../sys/avx/avx_screens.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace t154 {
namespace scr_srpbz_ce {

static const float W = 1000, H = 770;
static int font, img_welcome, img_scale1, img_scale2, img_clock;

static void init() {
  font = g::bfont("main_panel/taws_ce/taws_scr_cp1251.fnt");
  img_welcome = g::image_part(g::image("main_panel/taws_ce/taws_welcome.png"), 0, 254, 1000, 770);
  img_scale1 = g::image_part(g::image("main_panel/taws_ce/taws_scale_1.png"), 0, 254, 1000, 770);
  img_scale2 = g::image_part(g::image("main_panel/taws_ce/taws_scale_2.png"), 0, 254, 1000, 770);
  img_clock = g::image_part(g::image("main_panel/taws_ce/taws_clock.png"), 0, 254, 1000, 770);
}

static const char *cp(const char *s) {
  static char b[128];
  size_t n = 0;
  for (const unsigned char *p = (const unsigned char *)s; *p && n < sizeof b - 1;) {
    unsigned c = *p++;
    if (c >= 0xC0 && (*p & 0xC0) == 0x80) {
      unsigned u = c >= 0xE0 && (p[1] & 0xC0) == 0x80 ? ((c & 0x0F) << 12) | ((p[0] & 0x3F) << 6) | (p[1] & 0x3F) : ((c & 0x1F) << 6) | (p[0] & 0x3F);
      p += c >= 0xE0 ? 2 : 1;
      c = u >= 0x410 && u <= 0x44F ? 0xC0 + (u - 0x410) : u == 0x401 ? 0xA8 : u == 0x451 ? 0xB8 : u == 0xB0 ? 0xB0 : '?';
    }
    b[n++] = (char)c;
  }
  b[n] = 0;
  return b;
}
static void bt(float x, float y, const char *s, g::Col c) { g::btext(font, x, y, cp(s), c); }
static void td(float x, float y, float w, float h, const char *s, g::Col c) {
  g::save(); g::translate(x, y); g::scale(w / 100, h / 100); bt(0, 0, s, c); g::restore();
}
static inline g::Col C(float r, float gg, float b, float a = 1) { return g::rgba(r, gg, b, a); }
static const g::Col DARK = {0.1f, 0.1f, 0.1f, 1};

static void welcome(const avx::SrpbzCe &S) {
  if (!S.wel_work) return;
  const int ph = S.wel_phase;
  g::rect(0, 0, W, H, DARK);
  if (ph == 1) g::rect(0, 0, W, H, C(1, 1, 0.5f));
  if (ph == 2) {
    const g::Col BL = C(0.2f, 0.5f, 1), WH = g::WHITE;
    g::rect(0, 0, W, H, BL);
    g::rect(380, 400, 330, 200, WH); g::rect(385, 405, 320, 190, BL);
    g::rect(390, 410, 100, 180, WH); g::rect(395, 415, 90, 170, BL);
    g::rect(495, 410, 100, 180, WH); g::rect(500, 415, 90, 170, BL);
    g::rect(600, 410, 100, 180, WH); g::rect(605, 415, 90, 170, BL);
    td(413, 480, 220, 150, S.counter_text, WH);
  }
  if (ph == 4) g::tex(img_welcome, 0, 0, W, H);
  if (ph == 5) {
    g::rect(0, 0, W, H, C(0.7f, 0.7f, 0.6f));
    g::rect(330, 335, 340, 80, DARK);
    td(360, 350, 185, 160, "НЕТ РП", C(1, 0.8f, 0));
  }
  g::rect(0, 0, W, H, C(0.07f, 0.08f, 0.075f, (float)(1 - S.wel_brt)));
}

static void map_top(const avx::SrpbzCe &S) {
  if (!S.top_work) return;
  static const g::Col COL[10] = {{0, 0, 0, 1}, {0.1f, 0.1f, 0.1f, 1}, {0.2f, 0.5f, 0.2f, 1}, {0.3f, 1, 0.3f, 1}, {1, 1, 0.3f, 1},
                                 {1, 0.8f, 0.2f, 1}, {1, 0.6f, 0.2f, 1}, {1, 0.3f, 0.3f, 1}, {0.1f, 0.1f, 1, 1}, {1, 0.1f, 1, 1}};
  const float cw = W / 80, ch = H / 60;
  for (int y = 0; y < 60; y++) {
    const float y0 = std::round(y * ch), y1 = std::round((y + 1) * ch);
    for (int x = 0; x < 80;) {
      int c = S.top[x][y], e = x + 1;
      while (e < 80 && S.top[e][y] == c) e++;
      const float x0 = std::round(x * cw), x1 = std::round(e * cw);
      g::rect(x0, y0, x1 - x0, y1 - y0, COL[c >= 1 && c <= 9 ? c : 1]);
      x = e;
    }
  }
  g::tex(img_scale1, 0, 0, W, H);
  g::rect(0, 600, 120, 120, DARK);
  td(0, 660, 160, 160, S.top_range, g::WHITE);
  td(20, 610, 160, 160, "км", g::WHITE);
}

static void side_draw(const avx::SrpbzCe &S) {
  const int n = 60;
  const float xc = 800.f / n;
  const g::Col RED = C(1, 0.3f, 0.3f), ORG = C(1, 0.6f, 0.2f), DYL = C(1, 0.8f, 0.2f), YEL = C(1, 1, 0.3f), GRN = C(0.3f, 1, 0.3f);
  for (int i = 0; i < n; i++) {
    double h = std::min(S.side_h[i], 900.0);
    const float X = std::round(i * xc), xw = std::round((i + 1) * xc) - X;
    if (h > 660) {
      g::rect(X, 520, xw, (float)std::min((h - 660) * 0.39, 82.0), RED);
      g::rect(X, 390, xw, 130, ORG); g::rect(X, 260, xw, 130, DYL); g::rect(X, 130, xw, 130, YEL); g::rect(X, 0, xw, 130, GRN);
    } else if (h > 330) {
      g::rect(X, 390, xw, (float)std::min((h - 330) * 0.39, 130.0), ORG);
      g::rect(X, 260, xw, 130, DYL); g::rect(X, 130, xw, 130, YEL); g::rect(X, 0, xw, 130, GRN);
    } else if (h > 0) {
      g::rect(X, 260, xw, (float)(h * 0.39), DYL); g::rect(X, 130, xw, 130, YEL); g::rect(X, 0, xw, 130, GRN);
    } else if (h > -330) {
      g::rect(X, 130, xw, (float)(-(-330 - h) * 0.39), YEL); g::rect(X, 0, xw, 130, GRN);
    } else if (h > -660) {
      g::rect(X, 0, xw, (float)(-(-660 - h) * 0.39), GRN);
    }
  }
  double vvi = S.side_vvi, speed = S.side_gs;
  double step = S.side_dist * 1000 / 80;
  if (speed > 0) {
    double line_length = std::min(80.0, speed * 60 / step), step_time = step / speed, y_step = vvi * step_time * 0.39, y_last = 260;
    for (int i = 0; i <= line_length; i++) {
      double cy = y_last + y_step;
      if (cy + y_step > 620 || cy < -20) break;
      g::rect(i * 10.f, (float)(cy - 5), 10, (float)(std::fabs(y_step) + 5), C(1, 0, 1));
      y_last = cy;
    }
  }
}
static void map_side(const avx::SrpbzCe &S) {
  if (!S.side_work) return;
  g::rect(0, 0, W, H, DARK);
  g::save(); g::translate(197, 167); side_draw(S); g::restore();
  g::tex(img_scale2, 0, 0, W, H);
  td(800, 100, 160, 160, S.side_range, g::WHITE);
}

static void clock_spd(double spd) {
  g::rect(155, 0, 10, 350, g::WHITE);
  for (int i = (int)std::floor((spd - 150) / 50) * 50; i <= (int)std::floor((spd + 150) / 50) * 50; i += 50) {
    float lp = (float)(168 + (i - spd) * 1.2);
    if (i % 100 == 0) {
      if (lp > 0 && lp < 345) g::rect(135, lp, 20, 5, g::WHITE);
      float tp = (float)(156 + (i - spd) * 1.2);
      if (tp > 0 && tp < 320) {
        char b[16];
        if (i > 0) snprintf(b, sizeof b, " %d", i); else if (i == 0) snprintf(b, sizeof b, "     0"); else snprintf(b, sizeof b, "%d", i);
        bt(i < 1000 ? 50.f : 25.f, tp, b, g::WHITE);
      }
    } else if (lp > 0 && lp < 345) g::rect(125, lp, 30, 5, g::WHITE);
  }
}
static void clock_sec(double sec) {
  g::rect(18, 0, 10, 350, g::WHITE);
  for (int i = (int)std::floor((sec - 15) / 5) * 5; i <= (int)std::floor((sec + 15) / 5) * 5; i += 5) {
    float lp = (float)(168 + (i - sec) * 11);
    if (i % 10 == 0) {
      if (lp > 0 && lp < 345) g::rect(27, lp, 30, 5, g::WHITE);
      float tp = (float)(156 + (i - sec) * 11);
      if (tp > 0 && tp < 320) {
        int t = i >= 60 ? i - 60 : i < 0 ? i + 60 : i;
        char b[8]; snprintf(b, sizeof b, "%d", t);
        bt(60, tp, b, g::WHITE);
      }
    } else if (lp > 0 && lp < 345) g::rect(27, lp, 20, 5, g::WHITE);
  }
}
static void clock_crs(double crs) {
  g::rect(0, 65, 480, 10, g::WHITE);
  for (int i = (int)std::floor((crs - 40) / 10) * 10; i <= (int)std::floor((crs + 40) / 10) * 10; i += 10) {
    float lp = (float)(240 + (i - crs) * 6);
    if (i % 30 == 0) {
      if (lp > 0 && lp < 475) g::rect(lp, 45, 5, 20, g::WHITE);
      float tp = (float)(218 + (i - crs) * 6);
      if (tp > 0 && tp < 430) {
        int t = i / 10;
        if (t >= 36) t -= 36; else if (t < 0) t += 36;
        char b[8]; snprintf(b, sizeof b, t < 10 ? " %d" : "%d", t);
        bt(tp, 10, b, g::WHITE);
      }
    } else if (lp > 0 && lp < 475) g::rect(lp, 30, 5, 35, g::WHITE);
  }
}
static void clock(const avx::SrpbzCe &S) {
  if (!S.clk_work) return;
  g::rect(0, 0, W, H, DARK);
  td(420, 680, 180, 150, S.course_text, g::WHITE);
  td(240, 130, 190, 140, S.lat_text, g::WHITE);
  td(240, 70, 190, 140, S.lon_text, g::WHITE);
  td(525, 342, 190, 140, S.time_text, g::WHITE);
  td(250, 342, 190, 140, S.speed_text, g::WHITE);
  g::save(); g::component(46, 222, 180, 287, 180, 350); clock_spd(S.speed_scale); g::restore();
  g::save(); g::component(742, 222, 180, 287, 180, 350); clock_sec(S.seconds); g::restore();
  g::save(); g::translate(245, 580); clock_crs(S.course); g::restore();
  g::tex(img_clock, 0, 0, W, H);
}

static void test(const avx::SrpbzCe &S) {
  if (!S.test_work) return;
  static const g::Col ST[8] = {{0.1f, 0.1f, 0.1f, 1}, {0.3f, 1, 0.3f, 1}, {1, 1, 0.3f, 1}, {1, 0.6f, 0.2f, 1},
                               {1, 0.3f, 0.3f, 1}, {1, 1, 0.3f, 1}, {1, 0.3f, 0.3f, 1}, {1, 0.3f, 1, 1}};
  for (int i = 0; i < 8; i++) g::rect(125.f * i, 0, 125, H, ST[i]);
  g::rect(150, 335, 700, 80, DARK);
  td(170, 350, 185, 160, S.test_msg, g::WHITE);
}

static void msg(const avx::SrpbzCe &S) {
  const int m = S.msg;
  if (m != 0 && m != 2 && m != 7) g::rect(100, 690, 800, 80, DARK);
  struct T { int m; float xr; const char *ru; float xe; const char *en; };
  static const T TX[] = {{1, 250, "ТЯНИ ВВЕРХ", 340, "PULL UP"}, {3, 250, "ТЯНИ ВВЕРХ", 340, "PULL UP"},
                         {4, 350, "ЗЕМЛЯ", 320, "TERRAIN"}, {5, 160, "ВПЕРЕДИ ЗЕМЛЯ", 200, "TERRAIN AHEAD"},
                         {6, 210, "НИЗКО ЗЕМЛЯ", 150, "TOO LOW TERRAIN"}, {8, 210, "НИЗКО ШАССИ", 200, "TOO LOW GEAR"},
                         {9, 140, "НИЗКО ЗАКРЫЛКИ", 190, "TOO LOW FLAPS"}, {10, 140, "ПРОВЕРЬ ВЫСОТУ", 180, "CHECK ALTITUDE"},
                         {11, 140, "ОПАСНЫЙ СПУСК", 300, "SINK RATE"}, {12, 210, "НЕ СНИЖАЙСЯ", 280, "DON'T SINK"},
                         {13, 300, "ГЛИССАДА", 250, "GLIDESLOPE"}};
  for (const T &t : TX) {
    if (t.m != m) continue;
    g::Col c = (m == 1 || m == 3) ? C(1, 0.3f, 0.3f) : C(1, 1, 0.3f);
    if (S.eng) td(t.xe, 710, 185, 160, t.en, c); else td(t.xr, 710, 185, 160, t.ru, c);
    break;
  }
  g::rect(0, 0, W, H, C(0.07f, 0.08f, 0.075f, (float)(1 - S.brt)));
}

static void draw() {
  const avx::SrpbzCe &S = avx::srpbz_ce();
  if (!S.active) return;
  g::rect(0, 0, W, H, C(0.07f, 0.08f, 0.075f));
  welcome(S);
  map_top(S);
  map_side(S);
  clock(S);
  test(S);
  msg(S);
}

T154_DEVICE(srpbz_ce, "SRPBZ_CE", 1000, 770, init, draw, nullptr, nullptr)

}
}
