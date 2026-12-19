#if !defined(_MSFS_WASM) && !defined(T154_BRIDGE)
#include "core_int.h"
#include <cstdio>
#include <cstdlib>
#include <string>
#include <map>
#include <vector>

namespace t154 {
static std::map<std::string, std::string> &desk_files() { static std::map<std::string, std::string> m; return m; }
void desk_file_put(const char *rel, const char *text) { desk_files()[rel] = text ? text : ""; }
void read_file(const char *rel, FileDone done, void *ud) {
  if (!rel || !done) return;
  std::string r(rel);
  if (r.compare(0, 4, "/XP/") == 0) r = "xp/" + r.substr(4);
  for (char &c : r) if (c == '\\') c = '/';
  auto ov = desk_files().find(r);
  if (ov != desk_files().end()) { std::string t = ov->second; done(r.c_str(), t.c_str(), (unsigned)t.size(), ud); return; }
  const char *root = getenv("T154_PKG_SASL");
  std::string p = std::string(root ? root : "%USERPROFILE%/Documents/Tu154M_MSFS/host/build/pkg/html_ui/Pages/VCockpit/Instruments/TU154M/SASL") + "/" + r;
  FILE *f = fopen(p.c_str(), "rb");
  if (!f) { done(r.c_str(), nullptr, 0, ud); return; }
  std::vector<char> b;
  char tmp[65536];
  size_t n;
  while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) b.insert(b.end(), tmp, tmp + n);
  fclose(f);
  size_t len = b.size();
  b.push_back(0);
  done(r.c_str(), b.data(), len, ud);
}
}
#endif
