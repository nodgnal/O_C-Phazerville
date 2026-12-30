// v6.5 list layout: every kit, lane, page and cursor row; names and values never touch,
// every character exists in the firmware font, the cursor row is always on screen.
// g++ -std=c++17 -Istub -I.. list_test.cc -o list_test && ./list_test
#include "HSApplication.h"
#define private public
#include "JansFreakout.h"
#undef private
#include <cstdio>
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL: " __VA_ARGS__); printf("\n"); } } while (0)
int main() {
  static AppJansFreakout a; a.Init(); OC::IOFrame f;
  int rows = 0, worst = 0;
  for (int kit = 0; kit < 2; ++kit) {
    a.engine.LoadKit(kit); a.ApplyScales(); a.engine.ResetPosition();
    for (int t = 0; t < 3000; ++t) a.Process(&f);
    for (int ln = 0; ln < jf::kLanes; ++ln) for (int pg = 0; pg < 2; ++pg) {
      a.page = AppJansFreakout::PAGE_LANE; a.lane_sel = ln; a.lane_page = pg;
      int8_t list[AppJansFreakout::P_COUNT]; const int n = a.BuildList(ln, list);
      for (int c = 0; c < n; ++c) {
        a.cursor = c; screen().clear(); screen().bad_chars = 0; a.DrawMenu();
        CHECK(screen().bad_chars == 0, "kit %d lane %d page %d row %d: bad chars", kit, ln, pg, c);
        // the cursor row is one of the 4 rows (inverted at x 0)
        bool seen = false; for (int r = 0; r < 4; ++r) seen |= screen().px[30 + r * 8][0] == '#';
        CHECK(seen, "kit %d lane %d page %d row %d: cursor off screen", kit, ln, pg, c);
        const int top = c - 1 < 0 ? 0 : (c - 1 > (n > 4 ? n - 4 : 0) ? (n > 4 ? n - 4 : 0) : c - 1);
        for (int r = 0; r < 4 && top + r < n; ++r) {
          const int p = list[top + r];
          const int nl = (int)strlen(a.FullName(p, a.engine.lane[ln].type == jf::TYPE_TRIG));
          // value text recorded in the text row: find its first column from the right
          const std::string &row = screen().text[(31 + r * 8) / 8];
          int last = 21; while (last >= 0 && row[last] == ' ') --last;
          int first = last; while (first > 0 && row[first - 1] != ' ') --first;
          // the value may hold a space only in a two-word name; measure the gap to the name
          const int gap = first - nl;
          if (gap < worst || rows == 0) worst = gap;
          CHECK(gap >= 1, "kit %d lane %d row %d: '%s' value touches the name", kit, ln, top + r, row.c_str());
          ++rows;
        }
      }
    }
  }
  printf("%d rows drawn, smallest gap %d char%s\n", rows, worst, worst == 1 ? "" : "s");
  printf(fails ? "FAILED %d\n" : "ALL PASS\n", fails);
  return fails != 0;
}
