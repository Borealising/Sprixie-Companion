#include "dsmod_module_extensions.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <zlib.h>
using namespace std;
using Host = EdenDsmodHostApi;
using U = uint64_t;
using Color = uint32_t;
struct Course {
  int world, code, stars, stamps, first, count;
  const char *name, *mark;
};
struct Note {
  const char *name;
  const char *hint;
};
// A translation table, sorted by the English text.
struct Text {
  const char *en, *text;
};
struct Table {
  const Text *rows;
  int count;
};
#include "art.h"
#include "data.h"
constexpr U title = 0x010028600ebda000;
constexpr int N = size(notes), W = 1240, H = 1080;
const char *worlds[] = {"1",    "2",        "3",      "4",
                        "5",    "6",        "Castle", "Bowser",
                        "Star", "Mushroom", "Flower", "Crown"};
const char *gear[] = {"Small",       "Mushroom",        "Super Bell",
                      "Fire Flower", "Super Leaf",      "Boomerang",
                      "Lucky Bell",  "Invincible Leaf", "Mega",
                      "Auto",        "White Cat",       "Giga Cat",
                      "Empty"};
const char *tabs[] = {"Worlds", "Cat Shines", "Items", "Live"};
const Text *find(int lang, const char *en) {
  auto &t = tables[lang];
  auto end = t.rows + t.count;
  auto it = lower_bound(t.rows, end, en, [](const Text &a, const char *b) {
    return strcmp(a.en, b) < 0;
  });
  return it != end && !strcmp(it->en, en) ? it : nullptr;
}
// Returns Latin-1. Untranslated text, or language 0, stays in English.
const char *translate(int lang, const char *en) {
  auto row = find(lang, en);
  return row ? row->text : en;
}
string num(int n) { return to_string(n); }
string tally(int a, int b) { return num(a) + " / " + num(b); }
struct Model {
  int lang = 0; // index in tables, 0 is English
  int page = 0, w = 0, c = 0, offset = 0, focus = -1, current = -1;
  array<int, 2> live{9, 9};
  int pin = -1;
  bool revealed = false;
  // Follow the first outstanding objective until the user selects a specific
  // one.
  int slots() const {
    if (page != 6 || current < 0)
      return 0;
    auto &t = courses[current];
    return min(5, t.count - (target() - t.first) / 5 * 5);
  }
  int target() const {
    if (current < 0)
      return -1;
    auto &t = courses[current];
    if (pin >= t.first && pin < t.first + t.count)
      return pin;
    for (int j = 0; j < t.count; j++)
      if (!got(t.first + j))
        return t.first + j;
    return t.first + t.count - 1;
  }
  void follow(int previous) {
    if (previous != current) {
      pin = -1;
      revealed = false;
    }
  }
  bool inStage = false;
  bool linked = false;
  array<bool, N> manual{}, found{};
  bool usable() const {
    return page == 5 && inStage && live[1] >= 1 && live[1] <= 7;
  }
  bool got(int i) const { return manual[i] || found[i]; }
  int count(int a, int n) const {
    int v = 0;
    for (int i = a; i < a + n; i++)
      v += got(i);
    return v;
  }
  int row(int i) const {
    return page == 3 && i >= 0 && i < 5 && offset + i < courses[c].count
               ? courses[c].first + offset + i
               : -1;
  }
  void select(int i) {
    c = i;
    w = courses[i].world;
    page = 3;
    offset = 0;
    focus = -1;
  }
  bool act(string op, int i) {
    if (i < 0 || i > 15)
      return false;
    if (op == "tab" && i < 4) {
      page = i == 3 ? 6 : i == 2 ? 5 : i;
      if (i == 3) {
        pin = -1;
        revealed = false;
      }
    } else if (page == 6 && op == "gear") {
      page = 5;
    } else if (page == 6 && op == "list") {
      if (current < 0)
        page = 0;
      else {
        int k = target();
        select(current);
        offset = (k - courses[c].first) / 5 * 5;
      }
    } else if (page == 6 && current >= 0) {
      auto &t = courses[current];
      int k = target(), start = (k - t.first) / 5 * 5;
      if (op == "pick" && i < 5 && start + i < t.count) {
        pin = t.first + start + i;
        revealed = true;
      } else if (op == "reveal") {
        revealed = !revealed;
        pin = revealed ? k : -1;
      } else if (op == "slide" && i < 2 && t.count > 5) {
        int n = (t.count + 4) / 5;
        pin = t.first + 5 * ((start / 5 + (i ? 1 : n - 1)) % n);
        revealed = false;
      } else
        return false;
    } else if (page == 4 && op == "step" && i < 2) {
      auto &t = courses[c];
      focus = t.first + (focus - t.first + (i ? 1 : t.count - 1)) % t.count;
      offset = (focus - t.first) / 5 * 5;
    } else if (page == 0 && op == "world" && i < 12) {
      w = i;
      page = 2;
    } else if (page == 1 && op == "isle") {
      for (int j = 0; j < int(size(courses)); j++)
        if (courses[j].world == i + 12)
          select(j);
    } else if (page == 2 && op == "course") {
      for (int j = 0; j < int(size(courses)); j++)
        if (courses[j].world == w && i-- == 0) {
          select(j);
          break;
        }
    } else if (page == 3 && op == "hint" && row(i) >= 0) {
      focus = row(i);
      page = 4;
    } else if (page == 3 && op == "turn" && i <= 1) {
      int n = (courses[c].count + 4) / 5;
      offset = 5 * ((offset / 5 + (i ? 1 : n - 1)) % n);
    } else if (op == "back" && page >= 2 && page <= 4)
      page = page == 4 ? 3 : page == 2 ? 0 : w >= 12 ? 1 : 2;
    else
      return false;
    return true;
  }
};
#include "reader.h"
constexpr Color ink = 0x263455, white = 0xffffff, gold = 0xffd348,
                red = 0xe11608, green = 0x049864, blue = 0x2169ac;
struct Canvas {
  Pixels a = Pixels(W * H);
  vector<unsigned char> font = vector<unsigned char>(1280 * 1344);
  Art art;
  int lang = 0;
  const char *tr(const char *en) const { return translate(lang, en); }
  string world(int w) const {
    return w < 6 ? tr("World ") + string(worlds[w]) : tr(worlds[w]);
  }
  Canvas() {
    uLongf n = font.size();
    uncompress(font.data(), &n, letters, sizeof letters);
  }
  static Color rgba(Color c) {
    return 0xff000000 | ((c & 255) << 16) | (c & 65280) | (c >> 16);
  }
  void mix(int x, int y, Color c, unsigned t) {
    if (unsigned(x) >= W || unsigned(y) >= H || !t)
      return;
    auto &q = a[y * W + x];
    if (t == 255) {
      q = c | 0xff000000;
      return;
    }
    Color v = 0xff000000;
    for (int i = 0; i <= 16; i += 8)
      v |= ((((c >> i) & 255) * t + ((q >> i) & 255) * (255 - t) + 127) / 255)
           << i;
    q = v;
  }
  void box(int x, int y, int w, int h, int r, Color col) {
    r = min({r, w / 2, h / 2});
    for (int k = max(0, -y); k < min(h, H - y); k++) {
      double d = max(0., r - .5 - min(k, h - 1 - k));
      int pad = round(r - sqrt(r * r - d * d));
      int l = max(0, x + pad), end = min(W, x + w - pad);
      if (l < end)
        fill(a.begin() + (k + y) * W + l, a.begin() + (k + y) * W + end,
             rgba(col));
    }
  }
  void dot(int x, int y, int r, Color c) {
    box(x - r, y - r, 2 * r, 2 * r, r, c);
  }
  void card(int x, int y, int w, int h, Color c = white, int r = 31) {
    box(x, y + 8, w, h, r, 0x487188);
    box(x, y, w, h, r, c);
  }
  int len(string s) {
    int l = 0;
    for (unsigned char c : s)
      if (c >= 32)
        l += ::advance[c - 32];
    return l;
  }
  void text(int x, int y, string s, int px, Color color, int maxw = 1190,
            bool center = true) {
    int l = len(s);
    if (!l)
      return;
    double z = min(px / 64., maxw / double(l));
    double at = x - (center ? l * z / 2 : 0);
    int top = y - round(z * 44);
    for (unsigned char c : s) {
      if (c < 32)
        continue;
      int id = c - 32;
      for (int j = 0; j < 96 * z; j++)
        for (int i = 0; i < 80 * z; i++)
          mix(round(at) + i - 3 * z, top + j, rgba(color),
              font[(id / 16 * 96 + int(j / z)) * 1280 + id % 16 * 80 +
                   int(i / z)]);
      at += ::advance[id] * z;
    }
  }
  static size_t middle(const string &s) {
    size_t best = string::npos;
    for (size_t p = s.find(' '); p != string::npos; p = s.find(' ', p + 1))
      if (best == string::npos || abs(int(s.size() - 2 * p)) <
                                      abs(int(s.size() - 2 * best)))
        best = p;
    return best;
  }
  // Translated names can be longer. Use two smaller lines when one line would
  // shrink too much. English always keeps its single line.
  void fit(int x, int y, string s, int px, int small, Color color, int maxw,
           bool center = true, int up = 0) {
    size_t p = middle(s);
    if (!lang || len(s) * px * 78 / 100 <= maxw * 64 || p == string::npos) {
      text(x, y, s, px, color, maxw, center);
      return;
    }
    y -= up;
    text(x, y - small / 2, s.substr(0, p), small, color, maxw, center);
    text(x, y + small / 2, s.substr(p + 1), small, color, maxw, center);
  }
  void icon(int x, int y, int r, int kind) {
    if (kind == 0 && !art.star.empty()) {
      glyph(art.star, x, y, r * 2, 0x51ee45, 0x10612f);
      return;
    }
    if (kind == 2 && !art.shine.empty()) {
      sprite(art.shine, x, y, r * 2);
      return;
    }
    if (kind == 1 && !art.stamp.empty()) {
      sprite(art.stamp, x, y, r * 2);
      return;
    }
    if (kind == 1) {
      box(x - r, y + r / 4, 2 * r, r * 3 / 4, 6, ink);
      box(x - r + 4, y + r / 4 + 4, 2 * r - 8, r / 3, 2, 0x63cbff);
      dot(x, y - r / 4, r * 2 / 3, blue);
      dot(x - r / 6, y - r / 2, r / 6, white);
      return;
    }
    for (int k = 0; k < 2; k++) {
      int rr = r - k * 4;
      int n = kind == 2 ? 20 : 10;
      for (int j = -rr; j <= rr; j++) {
        vector<double> v;
        for (int i = 0; i < n; i++) {
          auto p = [&](int q) {
            double t = q * 6.2831853 / n;
            double rad = q % 2 ? rr * (kind == 2 ? .71 : .55) : rr;
            return pair<double, double>{sin(t) * rad, -cos(t) * rad};
          };
          auto b = p(i), e = p(i + 1);
          if ((b.second > j) != (e.second > j))
            v.push_back(b.first + (j - b.second) * (e.first - b.first) /
                                      (e.second - b.second));
        }
        sort(v.begin(), v.end());
        for (size_t i = 1; i < v.size(); i += 2)
          box(x + round(v[i - 1]), y + j, round(v[i] - v[i - 1]), 1, 0,
              k ? (kind == 2 ? gold : 0x59e860) : ink);
      }
    }
    for (int side : {-1, 1})
      box(x + side * r / 5 - 3, y - r / 4, 6, r / 2, 3, ink);
  }
  void heading(int x, string label, int limit, int mid = 77) {
    size_t p = middle(label);
    if (lang && p != string::npos && len(label) * 55 > limit * 64) {
      display(x, label.substr(0, p), limit, mid - 28, .46);
      display(x, label.substr(p + 1), limit, mid + 23, .46);
    } else
      display(x, label, limit, mid);
  }
  void display(int x, string label, int limit, int mid, double most = .79) {
    int px = most < .79 ? 46 : 64;
    vector<pair<int, int>> bounds;
    int width = 0;
    for (unsigned char ch : label) {
      if (ch == ' ') {
        width += 43;
        bounds.emplace_back(0, 37);
        continue;
      }
      if (art.display[ch].empty()) {
        text(x, mid, label, px, white, limit, false);
        return;
      }
      int l = 97, r = 0;
      for (int j = 0; j < 123 * 97; j++)
        if (art.display[ch][j] > 32) {
          l = min(l, j % 97);
          r = max(r, j % 97 + 1);
        }
      if (r <= l) {
        text(x, mid, label, px, white, limit, false);
        return;
      }
      bounds.emplace_back(l, r);
      width += r - l + 6;
    }
    double scale = min(most, double(limit) / max(width, 1));
    double at = x;
    for (size_t i = 0; i < label.size(); i++) {
      auto [l, r] = bounds[i];
      auto &tile = art.display[(unsigned char)label[i]];
      if (!tile.empty())
        for (int pass : {1, 0})
          for (int j = 0; j < 123 * scale; j++)
            for (int k = 0; k < (r - l) * scale; k++) {
              auto alpha = tile[int(j / scale) * 97 + l + int(k / scale)];
              mix(round(at) + k, mid - 1 - 65 * scale + j + pass * 5,
                  rgba(pass ? 0x942023 : white), alpha);
            }
      at += (r - l + 6) * scale;
    }
  }
  void glyph(const Pixels &im, int x, int y, int sz, Color bright, Color dark) {
    int n = sqrt(im.size());
    if (!n)
      return;
    for (int j = 0; j < sz; j++)
      for (int i = 0; i < sz; i++) {
        int v = im[j * n / sz * n + i * n / sz] & 255;
        mix(x - sz / 2 + i, y - sz / 2 + j, rgba(v > 185 ? bright : dark),
            min(255, v * 3));
      }
  }
  void sprite(const Pixels &im, int x, int y, int sz) {
    int n = sqrt(im.size());
    if (!n)
      return;
    for (int j = 0; j < sz; j++)
      for (int i = 0; i < sz; i++) {
        auto c = im[j * n / sz * n + i * n / sz];
        mix(x - sz / 2 + i, y - sz / 2 + j, c, c >> 24);
      }
  }
  void wrap(string s, int y, int px, int limit) {
    vector<string> lines;
    string line;
    while (!s.empty()) {
      auto p = s.find(' ');
      string a = s.substr(0, p);
      s = p == string::npos ? "" : s.substr(p + 1);
      if (len(line + " " + a) * px > limit * 64) {
        lines.push_back(line);
        line = "";
      }
      line += (line.empty() ? "" : " ") + a;
    }
    if (!line.empty())
      lines.push_back(line);
    y -= int(lines.size() - 1) * px / 2;
    for (auto &l : lines) {
      text(620, y, l, px, ink, limit);
      y += px;
    }
  }
  void badge(const Course &course, int x, int y, Color bg) {
    string mark = course.mark;
    if (mark.empty()) {
      icon(x, y, 31, 1);
      return;
    }
    box(x - 73, y - 35, 146, 70, 29, bg);
    if (art.stage[2].empty()) {
      string world = tr(worlds[course.world]), name = tr(course.mark);
      if (world.size() + name.size() > 6) {
        text(x, y - 14, world + "-", 28, white, 132);
        text(x, y + 14, name, 29, white, 132);
      } else
        text(x, y, world + "-" + name, 38, white, 132);
      return;
    }
    constexpr int worldGlyph[] = {13, 14, 15, 16, 17, 18, 7, 22, 2, 3, 5, 6};
    int symbol = mark == "Toad"      ? 24
                 : mark == "Castle"  ? 63
                 : mark == "Train"   ? 64
                 : mark == "Tank"    ? 65
                 : mark == "Crown"   ? 6
                 : mark == "Mystery" ? 47
                 : mark == "Sprixie" ? 46
                                     : 0;
    auto draw = [&](int g, int dx, int size) {
      glyph(art.stage[g], x + dx, y, size, 0x1b2c49, white);
    };
    bool two = !symbol && mark.size() == 2;
    draw(worldGlyph[course.world], two ? -48 : -42, 49);
    box(x + (two ? -33 : -13), y - 4, 24, 9, 4, white);
    if (symbol)
      draw(symbol, 42, 51);
    else
      for (int j = 0; j < int(mark.size()); j++) {
        int code = mark[j] >= 'A' ? 25 + mark[j] - 'A' : 12 + mark[j] - '0';
        draw(code, two ? 10 + 39 * j : 42, two ? 41 : 49);
      }
  }
  // The rail represents checklist order, independent of level geometry.
  void dashboard(const Model &m, int stars, int stamps) {
    const Course *t = m.current < 0 ? nullptr : &courses[m.current];
    int k = m.target(), w = t ? t->world : 0;
    constexpr Color tones[] = {0x08765a, 0xad551e, 0x216599, 0x12695f,
                               0x2d689e, 0x594797, 0x9e2d21, 0x682466,
                               0x403f91, 0x9b394b, 0x95512f, 0x78316d};
    constexpr Color cream = 0xfffae9;
    for (int y = 0; y < 560; y++)
      for (int x = 0; x < W; x++) {
        int b = scenery[(y / 2) * 620 + x / 2];
        a[y * W + x] = rgba(0x082137);
        mix(x, y, rgba(tones[w]), b);
        if (b > 150)
          mix(x, y, rgba(0xacfcff), (b - 150) * 2);
        mix(x, y, rgba(0x06172d), max(0, 148 - y / 2));
      }
    for (int x = 0; x < W; x++) {
      int y = 470 + int(12 * sin(x * .009));
      box(x, y, 1, H - y, 0, cream);
    }
    if (t) {
      text(58, 62, tr("WORLD"), 43, gold, 169, false);
      badge(*t, 304, 62, ink);
    } else
      text(58, 62, tr("SPRIXIE KINGDOM"), 43, gold, 560, false);
    // The heading renderer is also used by the other pages.
    heading(54, t ? tr(t->name) : tr("World map"), 800, 151);
    box(903, 63, 286, 93, 46, gold);
    text(1046, 109, t ? tr("Checklist  >") : tr("Worlds  >"), 44, ink, 256);
    if (t) {
      int total = m.count(t->first, t->count), start = (k - t->first) / 5 * 5;
      int n = m.slots();
      text(60, 217, tally(total, t->count) + tr(" collected"), 36, white, 500,
           false);
      if (t->count > 5) {
        text(1098, 218, tally(start / 5 + 1, (t->count + 4) / 5), 35, white);
        for (int i : {0, 1}) {
          dot(60 + i * 1120, 334, 42, white);
          text(60 + i * 1120, 333, i ? ">" : "<", 64, ink);
        }
      }
      int x0 = 620 - (n - 1) * 102;
      box(x0, 324, (n - 1) * 204, 20, 10, 0x678291);
      for (int j = 0; j < n; j++) {
        int x = x0 + 204 * j, idx = t->first + start + j;
        bool got = m.got(idx);
        if (j && got && m.got(idx - 1))
          box(x - 204 + (idx - 1 == k ? 82 : 68), 327, 72, 14, 0, 0x72ee88);
        if (idx == k)
          dot(x, 334, 82, gold);
        dot(x, 334, 68, got ? 0x3dbd61 : white);
        dot(x, 334, 58, got ? 0xe0ffce : 0xdfe9ef);
        icon(x, 334, 46, idx - t->first < t->stars ? 0 : 1);
        if (got) {
          dot(x + 46, 378, 25, green);
          checkmark(x + 46, 378, 3);
        } else {
          dot(x + 47, 377, 23, ink);
          text(x + 47, 376, "?", 32, white);
        }
      }
      box(39, 458, 1162, 239, 49, 0xeee5c8);
      box(39, 450, 1162, 239, 49, white);
      text(620, 502, tr(notes[k].name), 51, tones[w], 1010);
      if (m.revealed)
        wrap(tr(notes[k].hint), 595, 40, 1060);
      else {
        text(620, 572,
             total == t->count ? tr("All collected!")
             : m.got(k)        ? tr("Collected")
                               : tr("Still to find"),
             41, ink);
        text(620, 635, tr("Tap to reveal the hint"), 35, blue);
      }
    } else {
      for (int i : {0, 1}) {
        int x = 315 + i * 610;
        box(x - 263, 251, 526, 149, 57, white);
        icon(x - 163, 326, 60, i);
        text(x + 55, 326, i ? tally(stamps, 85) : tally(stars, 380), 66, ink,
             330);
      }
      text(620, 552,
           m.linked ? tr("Ready for the next course")
                    : tr("Waiting for 3D World"),
           57, ink, 1090);
      text(620, 628, tr("Stay on Live to follow your course automatically."), 40,
           blue, 1090);
    }
    for (int i : {0, 1}) {
      int x = 43 + 589 * i, id = m.live[i];
      box(x, 730, 563, 175, 43, 0xeee6ce);
      dot(x + 90, 817, 69, white);
      if (id >= 1 && id <= 7 && !art.items[id].empty())
        sprite(art.items[id], x + 90, 817, 115);
      else if (i == 0 && !art.face.empty())
        sprite(art.face, x + 90, 817, 104);
      else
        text(x + 90, 817,
             id == 12  ? "-"
             : id == 9 ? "?"
                       : string(1, tr(gear[id])[0]),
             62, blue);
      text(x + 178, 780, i ? tr("RESERVE") : tr("CURRENT"), 32, 0x695d47, 309, false);
      text(x + 178, 846, id == 9 ? tr("Waiting") : tr(gear[id]), 51, ink, 310, false);
      text(x + 516, 818, ">", 60, ink);
    }
  }
  void checkmark(int x, int y, int r) {
    for (int i = 0; i <= 9; i++)
      dot(x - 11 + i, y + i - 2, r, white);
    for (int i = 0; i <= 16; i++)
      dot(x - 2 + i, y + 7 - i, r, white);
  }
  void paint(const Model &m, const Host *host = nullptr) {
    art.init(host);
    lang = m.lang;
    auto &c = courses[m.c];
    int p = m.page;
    bool lake = p == 1 || ((p == 3 || p == 4) && m.w >= 12);
    int stars = 0, stamps = 0, shines = 0, starMax = 0, stampMax = 0;
    for (auto &t : courses) {
      if (p == 2 && t.world != m.w)
        continue;
      starMax += t.stars;
      stampMax += t.stamps;
      stars += m.count(t.first, t.stars);
      stamps += m.count(t.first + t.stars, t.stamps);
      if (t.world >= 12)
        shines += m.count(t.first, t.count);
    }
    if (p == 6)
      dashboard(m, stars, stamps);
    else {
      uLongf bytes = a.size() * 4;
      uncompress((Bytef *)a.data(), &bytes,
                 lake     ? bg1
                 : p == 0 ? bg0
                          : bg2,
                 lake     ? sizeof bg1
                 : p == 0 ? sizeof bg0
                          : sizeof bg2);
      if (!art.paper.empty()) {
        for (int y = 0; y < H; y++)
          for (int x = 0; x < W; x++) {
            int shade = art.paper[y * 1920 + x + 340] & 255;
            mix(x, y, rgba(lake ? 0x352466 : 0x0a6788),
                (255 - shade) * (p == 0 ? 45 : 75) / 100);
          }
      }
      Color head = lake ? 0x572baa : red;
      box(0, 0, W, 135, 0, head);
      for (int x = 0; x < W; x += 22) {
        for (int j = 0; j < 11; j++)
          box(x + j, 135 + j, 22 - 2 * j, 1, 0, head);
        box(x, 0, 11, 11, 0, lake ? 0x6c3cc4 : 0xee3622);
        box(x + 11, 11, 11, 11, 0, lake ? 0x6c3cc4 : 0xee3622);
      }
      if (p >= 2 && p <= 4) {
        box(39, 32, 110, 86, 37, white);
        text(94, 76, "<", 77, ink);
      }
      string title = p == 0   ? tr("Sprixie Kingdom")
                     : p == 1 ? tr("Lake Lapcat")
                     : p == 2 ? tr("World ") + string(tr(worlds[m.w]))
                     : p == 5 ? tr("Power-ups")

                              : tr(c.name);
      bool marked = (p == 3 || p == 4) && *c.mark;
      if (marked)
        badge(c, 245, 77, ink);
      heading(marked             ? 340
              : p >= 2 && p <= 4 ? 173
                                 : 58,
              title,
              marked   ? 635
              : p == 0 ? 585
              : p == 2 ? 471
              : p == 1 ? 772
                       : 790);
      if (p == 0 || p == 2) {
        card(672, 36, 275, 74, white);
        icon(718, 75, 35, 0);
        text(842, 75, tally(stars, starMax), 44, ink, 178);
        card(964, 36, 225, 74, white);
        icon(1006, 74, 33, 1);
        text(1115, 75, tally(stamps, stampMax), 43, ink, 136);
      }
      if (p == 1) {
        card(875, 36, 307, 74, white);
        icon(922, 75, 35, 2);
        text(1058, 75, tally(shines, 100), 46, ink);
      }
      if (p == 3 || p == 4)
        text(1098, 77, tally(m.count(c.first, c.count), c.count), 46, gold,
             173);
      if (p == 0)
        for (int i = 0; i < 12; i++) {
          int x = 170 + 300 * (i / 4 == 1 ? 3 - i % 4 : i % 4),
              y = 297 + i / 4 * 245 + (i % 2 ? -20 : 15);
          int n = 0, b = 0;
          for (auto &t : courses)
            if (t.world == i) {
              n += m.count(t.first, t.count);
              b += t.count;
            }
          if (i < 6 && !art.digits[i + 1].empty()) {
            dot(x, y - 47, 54, white);
            dot(x, y - 47, 49, red);
            glyph(art.digits[i + 1], x, y - 47, 90, white, 0x982219);
          } else if (i >= 6 && !art.paw.empty()) {
            dot(x, y - 47, 52, 0xed5630);
            if (i == 8)
              icon(x, y - 47, 45, 0);
            else
              sprite(i == 9    ? art.items[1]
                     : i == 10 ? art.items[3]
                     : i == 11 ? art.flag
                               : art.paw,
                     x, y - 47, 88);
          }
          card(x - 118, y + 8, 236, 86, n == b ? gold : white, 41);
          text(x, y + 39, world(i), 42,
               ink, 212);
          box(x - 82, y + 68, 164, 12, 6, 0xdce6ed);
          box(x - 82, y + 68, n * 164 / b, 12, 6, green);
        }
      if (p == 1) {
        int i = 0;
        for (auto &t : courses)
          if (t.world >= 12) {
            int x = 172 + i % 4 * 298, y = 253 + i / 4 * 193;
            card(x - 138, y - 83, 276, 170, i >= 12 ? 0xffefbc : white);
            fit(x, y - 41, tr(t.name), 36, 27, ink, 251);
            icon(x - 71, y + 27, 38, 2);
            text(x + 38, y + 25, tally(m.count(t.first, t.count), t.count), 45,
                 ink);
            i++;
          }
      }
      if (p == 2) {
        int i = 0;
        for (auto &t : courses)
          if (t.world == m.w) {
            int x = 35 + i % 2 * 595, y = 158 + i / 2 * 112,
                n = m.count(t.first, t.count);
            bool playing = m.current >= 0 && &t == &courses[m.current];
            card(x, y, 575, 93,
                 playing        ? gold
                 : n == t.count ? 0xe0ffcb
                                : white);
            badge(t, x + 87, y + 46,
                  n == t.count ? green
                  : playing    ? red
                               : blue);
            fit(x + 175, y + 30, tr(t.name), 38, 25, ink, 382, false, 4);
            if (t.count <= 6) {
              for (int j = 0; j < t.count; j++) {
                int xx = x + 192 + j * 42;
                int kind = j < t.stars ? 0 : 1;
                if (m.got(t.first + j))
                  icon(xx, y + 68, 18, kind);
                else {
                  dot(xx, y + 68, 15, kind ? blue : green);
                  dot(xx, y + 68, 11, white);
                }
              }
            } else {
              box(x + 175, y + 62, 244, 12, 6, 0xd1dbe3);
              box(x + 175, y + 62, 244 * n / t.count, 12, 6, green);
            }
            text(x + 490, y + 68, tally(n, t.count), 30, ink, 128);
            i++;
          }
      }
      if (p == 3) {
        for (int j = 0; j < 5; j++) {
          int k = m.row(j);
          if (k < 0)
            break;
          int y = 170 + 132 * j;
          card(42, y, 1156, 114, m.got(k) ? 0xe2ffce : white);
          dot(109, y + 56, 43, m.got(k) ? green : 0xc3d4e1);
          if (!m.got(k))
            dot(109, y + 56, 35, white);
          else {
            for (int l = 0; l < 16; l++)
              dot(89 + l, y + 56 + l, 5, white);
            for (int l = 0; l < 29; l++)
              dot(104 + l, y + 71 - l, 5, white);
          }
          icon(220, y + 59, 43, lake ? 2 : k - c.first >= c.stars ? 1 : 0);
          fit(299, y + 58, tr(notes[k].name), 49, 40, ink, 653, false);
          text(1080, y + 57, m.found[k] ? tr("Live  >") : tr("Hint  >"), 38,
               m.found[k] ? green : blue, 180);
        }
        if (c.count > 5) {
          for (int i = 0; i < 2; i++) {
            card(74 + i * 785, 848, 308, 81, gold);
            text(228 + i * 785, 889, i ? tr("Next  >") : tr("<  Prev"), 41, ink,
                 280);
          }
          text(620, 889, tally(m.offset / 5 + 1, (c.count + 4) / 5), 47, ink);
        } else {
          card(152, 848, 936, 81);
          text(620, 889, tr("Tap a circle to mark it or a name for a hint"),
               39, ink, 890);
        }
      }
      if (p == 4) {
        card(60, 210, 1120, 600);
        icon(620, 298, 66, lake ? 2 : m.focus - c.first >= c.stars ? 1 : 0);
        text(620, 416, tr(notes[m.focus].name), 60, blue, 970);
        wrap(tr(notes[m.focus].hint), 598, 46, 957);
        if (c.count > 1) {
          for (int i : {0, 1}) {
            card(45 + 815 * i, 831, 335, 91, gold, 44);
            text(212 + 815 * i, 875, i ? tr("Next  >") : tr("<  Previous"), 42,
                 ink, 305);
          }
          card(453, 831, 334, 91, white, 44);
          text(620, 875, tally(m.focus - c.first + 1, c.count), 43, ink);
        }
      }
      if (p == 5) {
        for (int i = 0; i < 2; i++) {
          int x = 325 + 590 * i, id = m.live[i];
          bool ready = i && m.usable();
          Color accent = i ? red : blue;
          card(x - 275, 205, 550, 678, white, 65);
          box(x - 249, 231, 498, 110, 53, accent);
          text(x, 285, i ? tr("Reserve") : tr("Current"), 63, white);
          dot(x, 510, 153, i ? 0xffedd9 : 0xd7f3ff);
          dot(x, 510, 136, i ? 0xfff7e9 : 0xf1fbff);
          if (id >= 1 && id <= 7 && !art.items[id].empty())
            sprite(art.items[id], x, 508, 238);
          else if (id == 0 && !art.face.empty())
            sprite(art.face, x, 508, 201);
          else
            text(x, 510,
                 id == 9    ? "?"
                 : id == 12 ? "-"
                            : tr(gear[id]),
                 81, accent, 237);
          text(x, 711, id == 9 ? tr("Waiting") : tr(gear[id]), 56, ink, 488);
          if (ready) {
            box(x - 206, 764, 412, 91, 45, red);
            if (!art.up.empty())
              sprite(art.up, x - 143, 809, 66);
            text(x + 25, 809, tr("Tap to use"), 49, white, 280);
          } else
            text(x, 809,
                 id == 9    ? tr("Enter a course")
                 : !i       ? (m.inStage ? tr("Player 1") : tr("World map"))
                 : id == 12 ? tr("No spare item")
                            : tr("Use in a course"),
                 39, 0x697687);
        }
      }
    }
    box(0, 953, W, 127, 0, white);
    int sel = p == 5 ? 2 : p == 6 ? 3 : lake ? 1 : 0;
    for (int i = 0; i < 4; i++) {
      int x = i * 310 + 155;
      box(x - 147, 966, 294, 101, 50, i == sel ? red : 0xe9eef3);
      if (i == 0)
        icon(x - 96, 1016, 37, 0);
      if (i == 1)
        icon(x - 96, 1016, 36, 2);
      if (i == 2) {
        if (art.items[2].empty())
          icon(x - 96, 1016, 33, 1);
        else
          sprite(art.items[2], x - 96, 1016, 74);
      }
      if (i == 3) {
        if (art.face.empty())
          dot(x - 96, 1016, 18, green);
        else
          sprite(art.face, x - 96, 1016, 80);
      }
      text(x + 37, 1017, tr(tabs[i]), 46, i == sel ? white : ink, 184);
    }
    if (m.linked)
      dot(1206, 989, 11, 0x48e68e);
  }
};
struct State {
  Model m;
  Reader reader;
  mutex lock;
  Canvas canvas;
  uint64_t rev = 0;
  char id[64] = {};
  bool dirty = true;
  chrono::steady_clock::time_point last{};
};
EdenDsmodBool supports(const char *b) { return b && !strcmp(b, build); }
void *create(const Host *h, const char *) {
  return h && h->title_id == title && h->read_memory && h->publish_i64 &&
                 h->publish_text && h->begin_output && h->end_output
             ? new State
             : nullptr;
}
void destroy(void *p) { delete static_cast<State *>(p); }
void sample(void *p, const Host *h) {
  auto &s = *static_cast<State *>(p);
  lock_guard<mutex> guard(s.lock);
  auto t = chrono::steady_clock::now();
  if (t - s.last < chrono::milliseconds(75))
    return;
  s.last = t;
  auto old = s.m;
  if (h->get_i64)
    for (int i = 0; i < N; i++)
      s.m.manual[i] = h->get_i64(h->userdata, keys[i], 0) > 0;
  s.reader.sample(*h, s.m);
  s.m.follow(old.current);
  s.dirty |= old.lang != s.m.lang || old.live != s.m.live || old.inStage != s.m.inStage ||
             old.manual != s.m.manual || old.found != s.m.found ||
             old.linked != s.m.linked || old.current != s.m.current;
}
void tick(void *p, const Host *h) {
  auto &s = *static_cast<State *>(p);
  lock_guard<mutex> guard(s.lock);
  auto d = h->userdata;
  if (s.dirty) {
    snprintf(s.id, sizeof s.id, "module:sprixie:%llu",
             (unsigned long long)++s.rev);
    s.dirty = false;
  }
  h->begin_output(d);
  h->publish_i64(d, "spr.slots", s.m.slots());
  h->publish_i64(d, "spr.use", s.m.usable());
  h->publish_text(d, "spr.frame", s.id);
  h->publish_i64(d, "spr.page", s.m.page);
  for (int j = 0; j < 5; j++) {
    int i = s.m.row(j);
    h->publish_i64(d, ("spr.row" + num(j)).c_str(),
                   i >= 0 && !s.m.found[i] ? i + 1 : 0);
  }
  h->end_output(d);
}
EdenDsmodBool action(void *p, const char *op, int64_t i) {
  if (!p || !op || i < 0 || i > 15)
    return false;
  auto &s = *static_cast<State *>(p);
  lock_guard<mutex> guard(s.lock);
  bool ok = s.m.act(op, i);
  s.dirty |= ok;
  return ok;
}
EdenDsmodBool image(void *p, const Host *h, const char *key, void *d,
                    EdenDsmodImageSink sink) {
  if (!p || !key || !sink)
    return false;
  auto &s = *static_cast<State *>(p);
  Model m;
  {
    lock_guard<mutex> guard(s.lock);
    if (strcmp(key, s.id))
      return false;
    m = s.m;
  }
  s.canvas.paint(m, h);
  sink(d, W, H, (const uint8_t *)s.canvas.a.data(), W * H * 4);
  return true;
}
void configure(void *, const EdenDsmodHostExtensions *) {}
constexpr EdenDsmodModuleApi api{EDEN_DSMOD_MODULE_ABI_VERSION,
                                 sizeof(EdenDsmodModuleApi),
                                 0,
                                 EDEN_DSMOD_MODULE_ABI_HASH,
                                 title,
                                 "Sprixie",
                                 EDEN_DSMOD_CAP_ROMFS_READ |
                                     EDEN_DSMOD_CAP_EXTENSIONS |
                                     EDEN_DSMOD_CAP_NO_TICK_WHEN_HIDDEN,
                                 supports,
                                 create,
                                 destroy,
                                 sample,
                                 tick};
constexpr EdenDsmodModuleExtensions ext{EDEN_DSMOD_EXT_VERSION,
                                        sizeof(EdenDsmodModuleExtensions),
                                        EDEN_DSMOD_EXT_HASH,
                                        configure,
                                        action,
                                        image};
extern "C" __attribute__((visibility("default"))) const EdenDsmodModuleApi *
eden_dsmod_get_module(uint32_t v, U h) {
  return v == api.abi_version && h == EDEN_DSMOD_MODULE_ABI_HASH ? &api
                                                                 : nullptr;
}
extern "C" __attribute__((visibility("default")))
const EdenDsmodModuleExtensions *
eden_dsmod_get_extensions(uint32_t v, U h) {
  return v == EDEN_DSMOD_EXT_VERSION && h == EDEN_DSMOD_EXT_HASH ? &ext
                                                                 : nullptr;
}
#ifdef TEST
int main() {
  Model m;
  Canvas canvas;
  auto save = [&](string name) {
    canvas.paint(m);
    auto f = fopen(("dist/" + name + ".rgba").c_str(), "wb");
    assert(f);
    fwrite(canvas.a.data(), 4, W * H, f);
    fclose(f);
  };
  save("map");
  m.act("world", 0);
  save("courses");
  m.act("course", 0);
  m.manual[0] = true;
  save("check");
  m.act("hint", 0);
  save("guide");
  m.act("tab", 1);
  save("lake");
  m.act("tab", 2);
  assert(!m.usable());
  m.linked = m.inStage = true;
  m.live = {2, 2};
  assert(m.usable());
  save("items");
  m.live[1] = 12;
  assert(!m.usable());
  m.live[1] = 2;
  m.inStage = false;
  assert(!m.usable());
  m.inStage = true;
  m.act("tab", 0);
  assert(!m.usable());
  m.act("tab", 3);
  assert(m.slots() == 0 && m.target() == -1);
  m.current = 0;
  m.follow(-1);
  m.found[1] = true;
  assert(m.target() == 2);
  save("live");
  assert(m.act("pick", 0) && m.revealed && m.target() == 0);
  m.current = -1;
  m.follow(0);
  assert(!m.revealed && m.pin == -1 && m.slots() == 0);
  assert(!m.act("pick", 0));
  m.current = 0;
  m.follow(-1);
  m.found[2] = true;
  assert(m.target() == 3);
  assert(m.act("gear", 0) && m.page == 5);
  assert(m.act("tab", 3));
  for (int i = 0; i < int(size(courses)); i++) {
    const auto &t = courses[i];
    if (!t.code)
      continue;
    m.current = i;
    m.manual.fill(false);
    m.found.fill(false);
    m.act("tab", 3);
    assert(m.target() == t.first);
    for (int j = 0; j < t.count; j++) {
      if (j && j % 5 == 0)
        assert(m.act("slide", 1));
      assert(m.slots() == min(5, t.count - j / 5 * 5));
      assert(m.act("pick", j % 5));
      assert(m.target() == t.first + j && m.revealed);
    }
    assert(m.act("list", 0));
    assert(m.row((t.count - 1) % 5) == t.first + t.count - 1);
  }
  for (int i = 0; i < int(size(courses)); i++) {
    m.current = -1;
    m.select(i);
    auto &c = courses[i];
    for (int j = 0; j < c.count; j++) {
      if (j && j % 5 == 0)
        m.act("turn", 1);
      assert(m.row(j % 5) == j + c.first);
      assert(m.act("hint", j % 5));
      assert(m.focus == j + c.first);
      assert(m.act("step", 1));
      assert(m.focus == c.first + (j + 1) % c.count);
      assert(m.act("step", 0));
      assert(m.focus == c.first + j);
      assert(m.act("back", 0));
    }
  }
  // Translations: every table is sorted and complete, and the unknown ID is
  // English.
  for (int l = 1; l < int(size(tables)); l++) {
    for (int i = 1; i < tables[l].count; i++)
      assert(strcmp(tables[l].rows[i - 1].en, tables[l].rows[i].en) < 0);
    for (auto &n : notes)
      assert(find(l, n.name) && (!*n.hint || find(l, n.hint)));
    for (auto &c : courses)
      assert(find(l, c.name));
  }
  Host host{};
  static int id;
  host.read_memory = [](void *, U, void *out, size_t n) -> EdenDsmodBool {
    memcpy(out, &id, n);
    return true;
  };
  for (id = -1; id < 17; id++)
    assert(Reader::language(host) == (id == 5 || id == 14 ? 1 : 0));
  assert(!strcmp(translate(0, "Mushroom"), "Mushroom"));
  assert(!strcmp(translate(1, "Mushroom"), "Champi\361\363n"));
  m = Model{};
  m.lang = 1;
  save("es-map");
  m.act("world", 0);
  save("es-courses");
  m.act("tab", 1);
  save("es-lake");
  m.linked = m.inStage = true;
  m.live = {2, 2};
  m.current = 0;
  m.act("tab", 3);
  save("es-live");
}
#endif
