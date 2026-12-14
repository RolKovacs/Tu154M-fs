#include "screens.h"
#include "../sys/avx/avx_screens.h"

namespace t154 {
namespace scr_tcas_ce {

static const float OX = 2100, OY = 1000 - 960;
static int seg, basic;

static void init() {
  seg = g::bfont("main_panel/tcas/segmental.fnt");
  basic = g::bfont("basic_font.fnt");
}
static void comp_text(int f, float x, float y, float w, float h, float sw, float sh, const char *s, g::Col c) {
  g::save(); g::translate(x, y); g::scale(w / sw, h / sh); g::btext(f, 0, 0, s, c); g::restore();
}

static void draw() {
  const avx::TcasScreen &S = avx::tcas_screen();
  if (!S.ce_active) return;
  g::save();
  g::translate(OX, OY);
  g::rect(0, 960, 610, 350, g::rgba(11 / 255.f, 11 / 255.f, 11 / 255.f));
  const int m = S.ce_mode;
  comp_text(seg, 230, 1238, 267, 67, 170, 45, S.ce_text, g::rgba(1, 0.8f, 0.7f));
  if (m == 5) comp_text(basic, 47, 977, 110, 110, 100, 100, "ATC FAIL", g::rgba(1, 0.8f, 0.3f));
  if (m != 100) comp_text(basic, 70, 1255, 110, 110, 100, 100, "1    1", g::rgba(0.8f, 0.8f, 0.8f));
  if (m == 5) comp_text(basic, 70, 1255, 110, 110, 100, 100, "  2    2", g::rgba(0.8f, 0.8f, 0.8f));
  if (S.ce_lamp) g::rect(2, 1240, 50, 50, g::rgba(0.3f, 0.8f, 0.3f));
  g::restore();
}

T154_SCREEN(tcas_ce, scr::PANEL, 121, init, draw)

}
}
