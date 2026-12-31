// 1.2.2 only. A data file owns both the level table and the current run.
// Validate the back-reference in the game manager before trusting a candidate.
struct Reader {
  U file = 0, cursor = 0, lo = 0, hi = 0, vt = 0;
  int delay = 0;
  U owner = 0, scene = 0;
  bool wasPlaying = false;
  template <class T> T read(const Host &h, U a) const {
    T v{};
    if (a >= lo && a <= hi - sizeof(v) &&
        h.read_memory(h.userdata, a, &v, sizeof(v)))
      return v;
    return {};
  }
  U ptr(const Host &h, U a) const { return read<U>(h, a); }
  bool valid(const Host &h, U f) const {
    if (!f || ptr(h, f) != vt)
      return false;
    U owner = ptr(h, f + 8), arr = ptr(h, f + 0xc0);
    return owner && ptr(h, owner + 0x20) == f && read<int>(h, arr) == 155 &&
           ptr(h, arr + 8) && ptr(h, f + 0xd8);
  }
  // The game keeps its language ID here. It is 15 until the language is known.
  static int language(const Host &h) {
    int id = -1;
    if (!h.read_memory(h.userdata, h.main_base + 0x140bde8, &id, 4) || id < 0 ||
        id >= int(size(languages)))
      return 0;
    return languages[id];
  }
  void sample(const Host &h, Model &m) {
    m.lang = language(h);
    m.linked = false;
    m.live = {9, 9};
    m.inStage = false;
    m.current = -1;
    m.found.fill(false);
    if (!h.get_heap_begin || !h.get_heap_end || !h.get_read_pointer)
      return;
    lo = h.get_heap_begin(h.userdata);
    hi = h.get_heap_end(h.userdata);
    if (!lo || hi <= lo || hi - lo < 4096)
      return;
    vt = h.main_base + 0x138f450;
    U stageVT = h.main_base + 0x138bdd0;
    if (!valid(h, file))
      file = 0;
    if (!file && owner) {
      U candidate = ptr(h, owner + 0x20);
      if (valid(h, candidate))
        file = candidate;
    }
    if (scene && (ptr(h, scene) != stageVT || ptr(h, scene + 0x158) != owner))
      scene = 0;
    if (!file || (wasPlaying && !scene)) {
      if (delay > 0)
        --delay;
      else {
        if (cursor < lo || cursor >= hi)
          cursor = lo;
        // Test known locations first but never depend on them. The heap moves
        // between runs.
        if (!owner) {
          U f = lo + 0x7166b7a0;
          if (ptr(h, f) == vt && read<int>(h, ptr(h, f + 0xc0)) == 155)
            owner = ptr(h, f + 8);
        }
        if (!owner || wasPlaying) {
          for (int i = 0; i < 1536; i++, cursor += 4096) {
            if (cursor + 4096 > hi) {
              cursor = lo;
              delay = 70;
              break;
            }
            const auto p = h.get_read_pointer(h.userdata, cursor, 4096);
            if (!p)
              continue;
            for (int j = 0; j < 4096; j += 8) {
              U a;
              memcpy(&a, p + j, 8);
              U f = cursor + j;
              if (!owner && a == vt && read<int>(h, ptr(h, f + 0xc0)) == 155)
                owner = ptr(h, f + 8);
              if (owner && a == stageVT && ptr(h, f + 0x158) == owner) {
                scene = f;
                break;
              }
            }
            if (owner && (!wasPlaying || scene))
              break;
          }
        }
      }
    }
    if (!file)
      return;
    U records = ptr(h, ptr(h, file + 0xc0) + 8), run = ptr(h, file + 0xd8);
    array<array<uint32_t, 7>, 155> rows{};
    if (records < lo || records > hi - sizeof(rows) ||
        !h.read_memory(h.userdata, records, rows.data(), sizeof(rows)))
      return;
    int course = read<uint8_t>(h, run + 12) == 1 ? read<int>(h, run + 8) : 0;

    if (course && !wasPlaying) {
      cursor = lo + 0x79000000;
      U candidate = lo + 0x7a468a90;
      if (ptr(h, candidate) == stageVT && ptr(h, candidate + 0x158) == owner)
        scene = candidate;
      delay = 0;
    }
    wasPlaying = course != 0;
    constexpr int forms[] = {1, 0, 3, 2, 4, 5, 7, 6, 10, 11};
    constexpr int stock[] = {12, 1, 2, 3, 4, 5, 7, 6};
    auto index = [&](U addr, const auto &table) {
      int v = -1;
      if (addr >= lo && addr <= hi - 4 &&
          h.read_memory(h.userdata, addr, &v, 4) && v >= 0 &&
          size_t(v) < size(table))
        return table[v];
      return 9;
    };
    if (read<uint8_t>(h, owner + 0x60) == 0) {
      U player = ptr(h, file + 0x18);
      m.live[0] = index(player + 0x14, forms);
      U tray = ptr(h, file + 0xd0);
      if (course) {
        U group = ptr(h, ptr(h, scene + 0x90) + 0x50);
        U actor = ptr(h, ptr(h, group));
        U state = ptr(h, ptr(h, actor + 0x1c8) + 0x88);
        if (scene && read<int>(h, group + 12) > 0 &&
            read<int>(h, group + 12) <= 64 && state) {
          int form = index(state, forms);
          if (form != 9) {
            m.live[0] = form;
            m.inStage = true;
          }
        }
        tray = ptr(h, run + 0x50);
      }
      m.live[1] = index(ptr(h, tray + 8), stock);
    }
    for (int j = 0; j < int(size(courses)); j++) {
      const auto &c = courses[j];
      if (!c.code)
        continue;
      auto &r = rows[c.code];
      uint32_t stars = r[5];
      bool stamp = r[0] & 65536;
      if (course == c.code) {
        m.current = j;
        stars |= read<uint32_t>(h, ptr(h, run + 0x58));
        stamp |= read<uint8_t>(h, run + 0x19) == 1;
      }
      for (int i = 0; i < c.stars; i++)
        m.found[c.first + i] = (stars >> i) & 1;
      if (c.stamps)
        m.found[c.first + c.stars] = stamp;
    }
    m.linked = true;
  }
};
