#pragma once

namespace t154 {
namespace avx {
namespace nvu_auto {

enum { MAXP = 80, MAXL = 60 };
struct Pt { char id[12]; double lat, lon; };
struct Leg {
  char from[12], to[12];
  double lat0, lon0, lat1, lon1;
  double S;
  double tc0, tc1;
  double zpu;
  int turn_sel;
  double turn_deg;
  int bcn;
  char bname[24]; int chan;
  double Sm, Zm, uk;
};
struct State {
  int source;
  int np; Pt pts[MAXP];
  int nl; Leg legs[MAXL];
  bool calc_ok, loaded, crew;
  int leg;
  int active_set;
  double off;
  char msg[96];
  int msg_code;
  char typed[200];
};
const State &state();
void set_source(int s);
void set_crew(bool on);
void set_typed(const char *s);
bool calc();
bool load();
void load_next();
double live_zpu(int i);

}
}
}
