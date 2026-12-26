// Read a small, bounded subset of the player's own layout textures on the image
// worker.
using Pixels = std::vector<uint32_t>;
struct Art {
  Pixels display[128], stage[66];
  Pixels items[13], stamp, paper, star, shine, paw, flag, digits[10], face, up;
  bool tried = false;
  static uint32_t word(const std::vector<uint8_t> &b, size_t i) {
    if (i > b.size() || b.size() - i < 4)
      return 0;
    uint32_t w;
    memcpy(&w, b.data() + i, 4);
    return w;
  }
  static std::vector<uint8_t> unpack(std::vector<uint8_t> b) {
    if (b.size() < 16 || memcmp(b.data(), "Yaz0", 4))
      return {};
    size_t n = __builtin_bswap32(word(b, 4));
    if (n > 14000000)
      return {};
    std::vector<uint8_t> d;
    d.reserve(n);
    size_t i = 16;
    while (d.size() < n && i < b.size()) {
      int m = b[i++];
      for (int bit = 128; bit && d.size() < n; bit >>= 1) {
        if (i >= b.size())
          return {};
        if (m & bit) {
          d.push_back(b[i++]);
          continue;
        }
        if (i + 1 >= b.size())
          return {};
        size_t len = b[i] >> 4, off = (b[i] & 15) * 256 + b[i + 1] + 1;
        i += 2;
        if (!len && i >= b.size())
          return {};
        if (!len)
          len = b[i++] + 16;
        if (off > d.size() || d.size() + len + 2 > n)
          return {};
        for (size_t k = 0; k < len + 2; k++)
          d.push_back(d[d.size() - off]);
      }
    }
    return d.size() == n ? d : std::vector<uint8_t>{};
  }
  void load(const Host &h, const char *path, size_t bytes) {
    std::vector<uint8_t> src(bytes);
    if (h.read_romfs(h.userdata, path, 0, src.data(), bytes) != bytes)
      return;
    auto b = unpack(std::move(src));
    size_t base = 0;
    for (size_t i = 0; i + 128 < b.size(); i += 4) {
      if (!memcmp(&b[i], "BNTX", 4))
        base = i;
      if (!base || memcmp(&b[i], "BRTI", 4))
        continue;
      size_t p = base + word(b, i + 96) + 2;
      if (p + 48 > b.size())
        continue;
      std::string name((char *)&b[p], strnlen((char *)&b[p], 48));
      Pixels *target = nullptr;
      const char *names[] = {"",       "SuperKinoko", "Animal", "FireFlower",
                             "Konoha", "Boomerang",   "SpBell", "AssistKonoha"};
      for (int j = 1; j <= 7; j++)
        if (name == std::string("SKPIcon") + names[j] + "^l")
          target = &items[j];
      if (name == "NyIconStampMini^l")
        target = &stamp;
      auto w = word(b, i + 36), height = word(b, i + 40), fmt = word(b, i + 28);
      unsigned bh = 1u << (word(b, i + 52) & 7);
      if (name == "SKPMapBase^r" && w == 1920 && height == 1080)
        target = &paper;
      if (name == "SKP_IconComplete^l")
        target = &paw;
      if (name == "SKPItemstockBtnUpD^t")
        target = &up;
      bool sheet = name == "0" && w == 1024 && height == 1024;
      if (!sheet &&
          (!target || (target != &paper && (w > 256 || height > 256))))
        continue;
      if (!w || !height || (fmt != 0xb06 && fmt != 0x1d01 && fmt != 0x1e01))
        continue;
      size_t at = base + word(b, base + word(b, i + 112));
      unsigned block = fmt == 0xb06 ? 1 : 4, k = block == 1      ? 4
                                                 : fmt == 0x1d01 ? 8
                                                                 : 16;
      unsigned pitch = (((w + block - 1) / block) * k + 63) / 64;
      auto pixel = [&](unsigned x, unsigned y) -> uint32_t {
        unsigned u = x / block * k, index = 4 * (y % 4) + x % 4;
        y /= block;
        size_t pos = at + (y / (8 * bh)) * pitch * bh * 512 +
                     (u / 64) * bh * 512 + (y / 8 % bh) * 512 +
                     (u % 64 / 32) * 256 + (y % 8 / 2) * 64 +
                     (u % 32 / 16) * 32 + y % 2 * 16 + u % 16;
        if (pos + k > b.size())
          return 0;
        if (block == 1)
          return word(b, pos);
        auto channel = [&](size_t a) -> unsigned {
          uint64_t bits;
          memcpy(&bits, &b[a], 8);
          unsigned l = b[a], r = b[a + 1], v = (bits >> (16 + 3 * index)) & 7;
          if (v < 2)
            return v ? r : l;
          if (l <= r && v >= 6)
            return v == 6 ? 0 : 255;
          unsigned den = l > r ? 7 : 5;
          return (l * (den + 1 - v) + r * (v - 1)) / den;
        };
        return channel(pos) * 0x10101u |
               ((k == 16 ? channel(pos + 8) : 255u) << 24);
      };
      auto crop = [&](Pixels &out, unsigned x, unsigned y, unsigned n) {
        out.resize(n * n);
        for (unsigned j = 0; j < n; j++)
          for (unsigned l = 0; l < n; l++)
            out[j * n + l] = pixel(x + l, 1023 - y - j);
      };
      if (sheet) {
        if (fmt == 0x1d01 && base >= 4096 &&
            word(b, base - 4096 + 60) == 0x7e02a18c) {
          // MarioFont128 uses two 7 x 6 sheets of outlined map symbols.
          for (int g : {2,  3,  5,  6,  7,  12, 13, 14, 15, 16, 17, 18, 19,
                        20, 21, 22, 24, 25, 26, 27, 46, 47, 63, 64, 65}) {
            if (g == 46)
              at += 524288;
            crop(stage[g], g % 7 * 141, g % 42 / 7 * 162 + 10, 141);
          }
        } else if (fmt == 0xb06) {
          crop(face, 0, 356, 164);
          at += 4194304;
          crop(shine, 46, 267, 61);
          crop(flag, 621, 37, 123);
        } else if (fmt == 0x1d01 && base >= 4096 &&
                   word(b, base - 4096 + 60) == 0x63017a60) {
          const char *order =
              " !'-ABCDEFGHIJKLMNOPRSTUVWYZabcdefghijklmnopqrstuvwxyz";
          for (unsigned g = 1; order[g]; g++) {
            auto &tile = display[(unsigned)order[g]];
            for (unsigned y = 0; y < 123; y++)
              for (unsigned x = 0; x < 97; x++)
                tile.push_back(pixel(g % 10 * 97 + x, 1023 - g / 10 * 123 - y) &
                               255);
          }
        } else if (fmt == 0x1d01 && base >= 4096 &&
                   word(b, base - 4096 + 60) == 0x84019c98) {
          crop(star, 612, 314, 153);
          for (int j = 0; j < 10; j++)
            crop(digits[j], (j + 3) % 6 * 153, (j + 3) / 6 * 157, 153);
        }
        continue;
      }
      unsigned side = max(w, height);
      target->assign(target == &paper ? w * height : side * side, 0);
      for (unsigned y = 0; y < height; y++)
        for (unsigned x = 0; x < w; x++)
          (*target)[(y + (target == &paper ? 0 : (side - height) / 2)) * side +
                    x + (side - w) / 2] = pixel(x, y);
    }
  }
  void init(const Host *h) {
    if (!h || !h->read_romfs || tried)
      return;
    tried = true;
    load(*h, "LocalizedData/UsEn/LayoutData/FontData.szs", 943937);
    load(*h, "LayoutData/MapMenu.szs", 957722);
    load(*h, "LayoutData/ListClearStar.szs", 21598);
    load(*h, "LayoutData/ButtonItemStockParts.szs", 318359);
    load(*h, "LayoutData/CourseSelectSceneLayout.szs", 15329);
  }
};
