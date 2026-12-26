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
  const char *name;
};
struct Note {
  const char *name;
  const char *hint;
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
string num(int n) { return to_string(n); }
string tally(int a, int b) { return num(a) + " / " + num(b); }
struct Model {
  int page = 0, w = 0, c = 0, offset = 0, focus = -1, current = -1;
  array<int, 2> live{9, 9};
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
      if (i == 3) {
        if (current >= 0)
          select(current);
        else
          page = 6;
      } else
        page = i == 2 ? 5 : i;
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
  vector<unsigned char> font = vector<unsigned char>(1280 * 576);
  Art art;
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
      if (c >= 32 && c < 128)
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
      if (c < 32 || c >= 128)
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
  void heading(int x, string label, int limit) {
    vector<pair<int, int>> bounds;
    int width = 0;
    for (unsigned char ch : label) {
      if (ch == ' ') {
        width += 43;
        bounds.emplace_back(0, 37);
        continue;
      }
      if (ch >= 128 || art.display[ch].empty()) {
        text(x, 77, label, 64, white, limit, false);
        return;
      }
      int l = 97, r = 0;
      for (int j = 0; j < 123 * 97; j++)
        if (art.display[ch][j] > 32) {
          l = min(l, j % 97);
          r = max(r, j % 97 + 1);
        }
      if (r <= l) {
        text(x, 77, label, 64, white, limit, false);
        return;
      }
      bounds.emplace_back(l, r);
      width += r - l + 6;
    }
    double scale = min(.79, double(limit) / max(width, 1));
    double at = x;
    for (size_t i = 0; i < label.size(); i++) {
      auto [l, r] = bounds[i];
      auto &tile = art.display[(unsigned char)label[i]];
      if (!tile.empty())
        for (int pass : {1, 0})
          for (int j = 0; j < 123 * scale; j++)
            for (int k = 0; k < (r - l) * scale; k++) {
              auto alpha = tile[int(j / scale) * 97 + l + int(k / scale)];
              mix(round(at) + k, 76 - 65 * scale + j + pass * 5,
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
  void paint(const Model &m, const Host *host = nullptr) {
    art.init(host);
    auto &c = courses[m.c];
    int p = m.page;
    bool lake = p == 1 || ((p == 3 || p == 4) && m.w >= 12);
    uLongf bytes = a.size() * 4;
    uncompress((Bytef *)a.data(), &bytes,
               lake     ? bg1
               : p == 0 ? bg0
                        : bg2,
               lake     ? sizeof bg1
               : p == 0 ? sizeof bg0
                        : sizeof bg2);
    int stars = 0, stamps = 0, shines = 0;
    for (auto &t : courses) {
      stars += m.count(t.first, t.stars);
      stamps += m.count(t.first + t.stars, t.stamps);
      if (t.world >= 12)
        shines += m.count(t.first, t.count);
    }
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
    string title = p == 0   ? "Sprixie Kingdom"
                   : p == 1 ? "Lake Lapcat"
                   : p == 2 ? string("World ") + worlds[m.w]
                   : p == 5 ? "Power-ups"
                   : p == 6 ? "Now playing"
                            : c.name;
    heading(p >= 2 && p <= 4 ? 173 : 58, title,
            p == 0   ? 585
            : p == 2 ? 471
            : p == 1 ? 772
                     : 790);
    if (p == 0 || p == 2) {
      card(672, 36, 275, 74, white);
      icon(718, 75, 35, 0);
      text(842, 75, tally(stars, 380), 44, ink, 178);
      card(964, 36, 225, 74, white);
      icon(1006, 74, 33, 1);
      text(1115, 75, tally(stamps, 85), 43, ink, 136);
    }
    if (p == 1) {
      card(875, 36, 307, 74, white);
      icon(922, 75, 35, 2);
      text(1058, 75, tally(shines, 100), 46, ink);
    }
    if (p == 3 || p == 4)
      text(1098, 77, tally(m.count(c.first, c.count), c.count), 46, gold, 173);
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
        text(x, y + 39, i < 6 ? string("World ") + worlds[i] : worlds[i], 42,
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
          text(x, y - 41, t.name, 36, ink, 251);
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
          card(x, y, 575, 93, n == t.count ? 0xcdf9be : white);
          dot(x + 48, y + 46, 32, n == t.count ? green : blue);
          text(x + 48, y + 47, num(i + 1), 37, white);
          text(x + 93, y + 47, t.name, 40, ink, 348, false);
          text(x + 506, y + 48, tally(n, t.count), 34, green, 108);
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
        text(299, y + 58, notes[k].name, 49, ink, 653, false);
        text(1080, y + 57, m.found[k] ? "Live  >" : "Hint  >", 38,
             m.found[k] ? green : blue, 180);
      }
      if (c.count > 5) {
        for (int i = 0; i < 2; i++) {
          card(74 + i * 785, 848, 308, 81, gold);
          text(228 + i * 785, 889, i ? "Next  >" : "<  Prev", 41, ink);
        }
        text(620, 889, tally(m.offset / 5 + 1, (c.count + 4) / 5), 47, ink);
      } else {
        card(152, 848, 936, 81);
        text(620, 889, "Tap a circle to mark it or a name for a hint", 39, ink);
      }
    }
    if (p == 4) {
      card(60, 210, 1120, 600);
      icon(620, 298, 66, lake ? 2 : m.focus - c.first >= c.stars ? 1 : 0);
      text(620, 416, notes[m.focus].name, 60, blue, 970);
      wrap(notes[m.focus].hint, 598, 46, 957);
    }
    if (p == 5) {
      for (int i = 0; i < 2; i++) {
        int x = 325 + 590 * i, id = m.live[i];
        bool ready = i && m.usable();
        Color accent = i ? red : blue;
        card(x - 275, 205, 550, 678, white, 65);
        box(x - 249, 231, 498, 110, 53, accent);
        text(x, 285, i ? "Reserve" : "Current", 63, white);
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
                          : gear[id],
               81, accent, 237);
        text(x, 711, id == 9 ? "Waiting" : gear[id], 56, ink, 488);
        if (ready) {
          box(x - 206, 764, 412, 91, 45, red);
          if (!art.up.empty())
            sprite(art.up, x - 143, 809, 66);
          text(x + 25, 809, "Tap to use", 49, white, 280);
        } else
          text(x, 809,
               id == 9    ? "Enter a course"
               : !i       ? (m.inStage ? "Player 1" : "World map")
               : id == 12 ? "No spare item"
                          : "Use in a course",
               39, 0x697687);
      }
    }
    if (p == 6) {
      card(80, 263, 1080, 440);
      icon(620, 350, 60, 0);
      text(620, 457,
           m.linked ? "Course records connected" : "Waiting for a course", 57,
           ink);
      wrap("Enter a 3D World course, then tap Live. You can browse both maps "
           "at any time.",
           592, 39, 900);
    }
    box(0, 953, W, 127, 0, white);
    int sel = p == 5 ? 2 : p == 6 ? 3 : lake ? 1 : 0;
    for (int i = 0; i < 4; i++) {
      const char *labels[] = {"Worlds", "Cat Shines", "Items", "Live"};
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
      text(x + 37, 1017, labels[i], 46, i == sel ? white : ink, 184);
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
  s.dirty |= old.live != s.m.live || old.inStage != s.m.inStage ||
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
  for (int i = 0; i < int(size(courses)); i++) {
    m.select(i);
    auto &c = courses[i];
    for (int j = 0; j < c.count; j++) {
      if (j && j % 5 == 0)
        m.act("turn", 1);
      assert(m.row(j % 5) == j + c.first);
      assert(m.act("hint", j % 5));
      assert(m.focus == j + c.first);
      assert(m.act("back", 0));
    }
  }
}
#endif
