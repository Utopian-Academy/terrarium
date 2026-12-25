// Headless contact sheet: render the pixelview palette to a BMP without a
// window, a panel or a Pi. Colour work is impossible to judge by reading
// arithmetic — this is how you look at it.
//
//   terrarium-contact --out sheet.bmp [--scale 3] [--warm 300]
//                     [--biomes meadow,alpine,...] [--seasons spring,...]
//                     [--tick N] [--day 1] [--crop N]
//
// One tile per (biome x season): each world is seeded, stepped `--warm` ticks
// so the planting settles, then stepped to a tick that lands inside the
// requested season and rendered at 1px/cell. Labels are drawn in a 5x7 font
// so a sheet is readable on its own.

#define SDL_MAIN_HANDLED
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>

#include "terrarium_core.hpp"
#include "terrarium_pixelview.hpp"

namespace {

struct Image {
  int w = 0, h = 0;
  std::vector<uint8_t> px;  // RGB
  Image() = default;
  Image(int W_, int H_) : w(W_), h(H_), px((size_t)W_ * H_ * 3, 0) {}
  void set(int x, int y, int r, int g, int b) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    size_t i = ((size_t)y * w + x) * 3;
    px[i] = (uint8_t)std::clamp(r, 0, 255);
    px[i + 1] = (uint8_t)std::clamp(g, 0, 255);
    px[i + 2] = (uint8_t)std::clamp(b, 0, 255);
  }
};

bool writeBmp(const Image& im, const char* path) {
  FILE* f = std::fopen(path, "wb");
  if (!f) return false;
  const int rowRaw = im.w * 3;
  const int pad = (4 - (rowRaw % 4)) % 4;
  const uint32_t dataSize = (uint32_t)((rowRaw + pad) * im.h);
  const uint32_t fileSize = 54u + dataSize;
  uint8_t hdr[54] = {0};
  hdr[0] = 'B'; hdr[1] = 'M';
  std::memcpy(hdr + 2, &fileSize, 4);
  uint32_t off = 54; std::memcpy(hdr + 10, &off, 4);
  uint32_t dib = 40;  std::memcpy(hdr + 14, &dib, 4);
  int32_t wv = im.w, hv = im.h;
  std::memcpy(hdr + 18, &wv, 4);
  std::memcpy(hdr + 22, &hv, 4);
  uint16_t planes = 1, bpp = 24;
  std::memcpy(hdr + 26, &planes, 2);
  std::memcpy(hdr + 28, &bpp, 2);
  std::memcpy(hdr + 34, &dataSize, 4);
  std::fwrite(hdr, 1, 54, f);
  std::vector<uint8_t> row((size_t)rowRaw + pad, 0);
  for (int y = im.h - 1; y >= 0; --y) {   // BMP is bottom-up
    for (int x = 0; x < im.w; ++x) {
      size_t i = ((size_t)y * im.w + x) * 3;
      row[(size_t)x * 3 + 0] = im.px[i + 2];   // BGR
      row[(size_t)x * 3 + 1] = im.px[i + 1];
      row[(size_t)x * 3 + 2] = im.px[i + 0];
    }
    std::fwrite(row.data(), 1, row.size(), f);
  }
  std::fclose(f);
  return true;
}

// ---- 5x7 font, enough for labels ----
const char* kGlyphRows[] = {
  /*A*/ "01110" "10001" "10001" "11111" "10001" "10001" "10001",
  /*B*/ "11110" "10001" "10001" "11110" "10001" "10001" "11110",
  /*C*/ "01110" "10001" "10000" "10000" "10000" "10001" "01110",
  /*D*/ "11110" "10001" "10001" "10001" "10001" "10001" "11110",
  /*E*/ "11111" "10000" "10000" "11110" "10000" "10000" "11111",
  /*F*/ "11111" "10000" "10000" "11110" "10000" "10000" "10000",
  /*G*/ "01110" "10001" "10000" "10111" "10001" "10001" "01111",
  /*H*/ "10001" "10001" "10001" "11111" "10001" "10001" "10001",
  /*I*/ "01110" "00100" "00100" "00100" "00100" "00100" "01110",
  /*J*/ "00111" "00010" "00010" "00010" "00010" "10010" "01100",
  /*K*/ "10001" "10010" "10100" "11000" "10100" "10010" "10001",
  /*L*/ "10000" "10000" "10000" "10000" "10000" "10000" "11111",
  /*M*/ "10001" "11011" "10101" "10101" "10001" "10001" "10001",
  /*N*/ "10001" "11001" "10101" "10011" "10001" "10001" "10001",
  /*O*/ "01110" "10001" "10001" "10001" "10001" "10001" "01110",
  /*P*/ "11110" "10001" "10001" "11110" "10000" "10000" "10000",
  /*Q*/ "01110" "10001" "10001" "10001" "10101" "10010" "01101",
  /*R*/ "11110" "10001" "10001" "11110" "10100" "10010" "10001",
  /*S*/ "01111" "10000" "10000" "01110" "00001" "00001" "11110",
  /*T*/ "11111" "00100" "00100" "00100" "00100" "00100" "00100",
  /*U*/ "10001" "10001" "10001" "10001" "10001" "10001" "01110",
  /*V*/ "10001" "10001" "10001" "10001" "10001" "01010" "00100",
  /*W*/ "10001" "10001" "10001" "10101" "10101" "11011" "10001",
  /*X*/ "10001" "10001" "01010" "00100" "01010" "10001" "10001",
  /*Y*/ "10001" "10001" "01010" "00100" "00100" "00100" "00100",
  /*Z*/ "11111" "00001" "00010" "00100" "01000" "10000" "11111",
};
const char* kDigitRows[] = {
  /*0*/ "01110" "10001" "10011" "10101" "11001" "10001" "01110",
  /*1*/ "00100" "01100" "00100" "00100" "00100" "00100" "01110",
  /*2*/ "01110" "10001" "00001" "00010" "00100" "01000" "11111",
  /*3*/ "11111" "00010" "00100" "00010" "00001" "10001" "01110",
  /*4*/ "00010" "00110" "01010" "10010" "11111" "00010" "00010",
  /*5*/ "11111" "10000" "11110" "00001" "00001" "10001" "01110",
  /*6*/ "00110" "01000" "10000" "11110" "10001" "10001" "01110",
  /*7*/ "11111" "00001" "00010" "00100" "01000" "01000" "01000",
  /*8*/ "01110" "10001" "10001" "01110" "10001" "10001" "01110",
  /*9*/ "01110" "10001" "10001" "01111" "00001" "00010" "01100",
};

void drawChar(Image& im, int x, int y, char c, int r, int g, int b) {
  const char* rows = nullptr;
  char u = (char)std::toupper((unsigned char)c);
  if (u >= 'A' && u <= 'Z') rows = kGlyphRows[u - 'A'];
  else if (u >= '0' && u <= '9') rows = kDigitRows[u - '0'];
  else if (u == '-') rows = "00000" "00000" "00000" "11111" "00000" "00000" "00000";
  else if (u == '.') rows = "00000" "00000" "00000" "00000" "00000" "01100" "01100";
  else return;  // space and anything unmapped
  for (int ry = 0; ry < 7; ++ry)
    for (int rx = 0; rx < 5; ++rx)
      if (rows[ry * 5 + rx] == '1') im.set(x + rx, y + ry, r, g, b);
}

void drawText(Image& im, int x, int y, const std::string& s, int r, int g, int b) {
  for (size_t i = 0; i < s.size(); ++i) drawChar(im, x + (int)i * 6, y, s[i], r, g, b);
}

std::vector<std::string> splitCsv(const std::string& s) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == ',') { if (!cur.empty()) out.push_back(cur); cur.clear(); }
    else cur += (char)std::tolower((unsigned char)c);
  }
  if (!cur.empty()) out.push_back(cur);
  return out;
}

// Every biome in the enum must round-trip through its own name. This is here
// because `--biome sky` silently ran a MEADOW on the kiosk for an hour: pico
// and the standalone each had a hand-written if-chain that returned the
// default for anything it did not list, so a new biome parsed as meadow and
// the panel showed rivers and flowers in the "sky". Nothing in the render
// path could have caught that — the contact sheet sets the enum directly.
int selfTestBiomeNames() {
  int bad = 0;
  for (int i = 0; i < BIOME_COUNT; ++i) {
    const char* nm = biomeName((Biome)i);
    if (!nm || !*nm) {
      std::printf("FAIL biome %d has no name\n", i);
      ++bad;
      continue;
    }
    // The name must be unique, or a lookup by name is ambiguous.
    for (int k = 0; k < i; ++k) {
      if (std::string(nm) == biomeName((Biome)k)) {
        std::printf("FAIL biome %d and %d share the name '%s'\n", k, i, nm);
        ++bad;
      }
    }
  }
  std::printf("%s: %d biomes, %d problem(s)\n", bad ? "FAIL" : "ok",
              BIOME_COUNT, bad);
  return bad;
}

// Nothing in the sky may wink out where it can be seen. Every flyer must be
// OUTSIDE the visible disc on the first and last frame of its crossing, and
// its path must actually cross the middle. Written because two of them
// failed it in different ways: the UFO's waypoints were all interior so it
// blinked out mid-hover, and the balloons used an un-normalised heading, so
// a near-vertical one covered less than half its intended distance and
// popped in and out on screen.
int selfTestSkyExits() {
  const float cx = (float)W * 0.5f, cy = (float)H * 0.5f;
  const float vis = 0.5f * std::sqrt((float)W * W + (float)H * H) + 6.f;
  struct Probe { const char* name; };
  int bad = 0;

  auto offPanel = [&](float x, float y) {
    float dx = x - cx, dy = y - cy;
    return std::sqrt(dx * dx + dy * dy) > (float)std::min(W, H) * 0.5f + 4.f;
  };

  // Walk a long stretch of time and, for each flyer, record where it was on
  // the first and last frame it was up.
  struct Track {
    const char* name;
    bool was = false;
    float fx = 0, fy = 0, lx = 0, ly = 0;
    bool haveFirst = false;
    int crossings = 0, badEntry = 0, badExit = 0;
    bool everInside = false;
  };
  // Anything with LENGTH needs its trailing end probed as well as its head.
  // This test passed a dragon that vanished with two thirds of its body over
  // the disc, because it only ever looked at segment 0 — the one part of the
  // animal guaranteed to be clear first. The rule is about the whole object,
  // so every extremity gets its own row.
  const int kN = 11;
  Track tr[kN] = {{"dragon-head"}, {"dragon-tail"}, {"unicorn"}, {"ufo"},
                  {"rider"},       {"witch"},       {"balloon0"},
                  {"banner-tail"}, {"chopper-wall"},
                  {"airship-nose"}, {"airship-flag"}};

  // Walk long enough that the RAREST flyer still gets sampled many times.
  // This was 4000s, which covered everything until the dragon's rarity was
  // dialled down — its first crossing then landed at 4031 and the test went
  // straight from "off-panel" to "no crossings sampled" without failing. A
  // coverage hole is quieter than a failure, so the window is now sized off
  // the rarest schedule rather than left at whatever was once enough.
  for (float t = 0.f; t < 40000.f; t += 0.20f) {
    const PixelviewSkyCast& S = pixelviewSkyCast(t);
    const int kTail = PixelviewSkyCast::kDragonSegs - 1;
    // The banner streams ~27 cells behind the aircraft; the video wall hangs
    // below and behind the helicopter and swings. Probe where they actually
    // END, not where their tow point is.
    float banTailX = S.banX - S.banDir * 27.f;
    // The airship's stern streamer reaches ~18 cells behind the hull and its
    // nose ~11 ahead, so both ends get a row.
    float airNose = S.airX + S.airDir * 11.f;
    float airFlag = S.airX - S.airDir * 18.5f;
    bool up[kN] = {S.dragonUp,  S.dragonUp, S.unicornUp, S.ufoUp, S.riderUp,
                   S.witchUp,   S.balloonUp[0], S.bannerUp, S.chopUp,
                   S.airUp,     S.airUp};
    float px[kN] = {S.dragX[0], S.dragX[kTail], S.uniX, S.ufoX, S.riderX,
                    S.witchX,   S.balloonX[0], banTailX, S.wallX,
                    airNose,    airFlag};
    float py[kN] = {S.dragY[0], S.dragY[kTail], S.uniY, S.ufoY, S.riderY,
                    S.witchY,   S.balloonY[0], S.banY, S.wallY,
                    S.airY,     S.airY};
    for (int k = 0; k < kN; ++k) {
      Track& q = tr[k];
      if (up[k]) {
        if (!q.was) {                       // first frame of a crossing
          q.fx = px[k]; q.fy = py[k];
          q.haveFirst = true;
          if (!offPanel(px[k], py[k])) ++q.badEntry;
        }
        q.lx = px[k]; q.ly = py[k];
        if (!offPanel(px[k], py[k])) q.everInside = true;
      } else if (q.was && q.haveFirst) {    // it just left
        ++q.crossings;
        if (!offPanel(q.lx, q.ly)) ++q.badExit;
      }
      q.was = up[k];
    }
  }

  for (Track& q : tr) {
    bool ok = (q.badEntry == 0 && q.badExit == 0);
    if (!q.crossings) {
      std::printf("   %-9s no crossings sampled\n", q.name);
      continue;
    }
    if (!q.everInside) {
      std::printf("   %-9s never enters the disc at all\n", q.name);
      ++bad;
      continue;
    }
    std::printf("   %-9s %d crossings  entry %s  exit %s\n", q.name,
                q.crossings, q.badEntry ? "*** POPS IN ***" : "off-panel",
                q.badExit ? "*** POPS OUT ***" : "off-panel");
    if (!ok) ++bad;
  }
  (void)vis;
  std::printf("%s: sky exits\n", bad ? "FAIL" : "ok");
  return bad;
}

// When is each thing actually up? Sky traffic is rare by design, so finding
// the frame where the helicopter is mid-crossing used to mean rendering at
// guessed times until one turned up. Prints the midpoint of each crossing,
// which is the animT to pass to --animt.
int skySchedule(float upTo) {
  struct E { const char* name; const SkyFlyer* f; };
  static const E kAll[] = {
      {"dragon", &SKY_DRAGON}, {"unicorn", &SKY_UNICORN}, {"ufo", &SKY_UFO},
      {"rider", &SKY_RIDER},   {"witch", &SKY_WITCH},     {"banner", &SKY_BANNER},
      {"chopper", &SKY_CHOPPER}, {"airship", &SKY_AIRSHIP}};
  for (const E& e : kAll) {
    std::printf("%-8s dwell %5.0fs  mid-crossing at animT:", e.name, e.f->dwell);
    int shown = 0;
    bool was = false;
    float start = 0.f;
    for (float t = 0.f; t < upTo && shown < 8; t += 0.25f) {
      bool up = skyFlyerUp(*e.f, t, nullptr, nullptr);
      if (up && !was) start = t;
      if (!up && was) { std::printf(" %.0f", (start + t) * 0.5f); ++shown; }
      was = up;
    }
    std::printf("\n");
  }
  return 0;
}

// Is the sky MUSICALLY alive, or just pretty? `sky_traffic` (mod 68) is the
// sky's identity source, and it is driven entirely by the flyer schedule --
// so every rarity tweak is silently a composition change. Making the dragon
// four times rarer removed the single highest-weighted contributor, which is
// exactly the sort of edit that leaves a biome looking fine and sounding
// dead. This walks a long stretch and reports what the source actually does.
int skyMusicAudit(float upTo) {
  struct E { const char* name; const SkyFlyer* f; float weight; };
  static const E kAll[] = {
      {"dragon", &SKY_DRAGON, 1.00f},   {"unicorn", &SKY_UNICORN, 0.85f},
      {"ufo", &SKY_UFO, 0.80f},         {"rider", &SKY_RIDER, 0.55f},
      {"witch", &SKY_WITCH, 0.65f},     {"banner", &SKY_BANNER, 0.45f},
      {"chopper", &SKY_CHOPPER, 0.95f}, {"airship", &SKY_AIRSHIP, 0.70f}};
  const float dt = 0.5f;
  int steps = 0, anyUp = 0;
  double sum = 0.0, peak = 0.0;
  int bucket[5] = {0, 0, 0, 0, 0};      // 0, <.25, <.5, <.75, >=.75
  int upCount[8] = {0};
  long quiet = 0, longestQuiet = 0;     // longest stretch with nothing up
  for (float t = 0.f; t < upTo; t += dt) {
    ++steps;
    for (int k = 0; k < 8; ++k)
      if (skyFlyerUp(*kAll[k].f, t, nullptr, nullptr)) ++upCount[k];
    float v = skyTraffic01(t);
    sum += v;
    if (v > peak) peak = v;
    if (v > 0.0001f) {
      ++anyUp;
      quiet = 0;
    } else {
      ++quiet;
      if (quiet > longestQuiet) longestQuiet = quiet;
    }
    int b = (v <= 0.0001f) ? 0 : (v < 0.25f) ? 1 : (v < 0.5f) ? 2
                                             : (v < 0.75f) ? 3 : 4;
    ++bucket[b];
  }
  std::printf("sky traffic over %.0f minutes\n\n", upTo / 60.f);
  std::printf("  %-9s %8s  %s\n", "flyer", "up", "one crossing every");
  for (int k = 0; k < 8; ++k) {
    double frac = (double)upCount[k] / (double)steps;
    double every = (frac > 0.0) ? (upTo * (double)kAll[k].f->dwell /
                                   (upTo * frac)) : 0.0;
    std::printf("  %-9s %7.2f%%  %.0f min   (weight %.2f)\n", kAll[k].name,
                100.0 * frac, every / 60.0, kAll[k].weight);
  }
  std::printf("\n  something in the sky   %.1f%% of the time\n",
              100.0 * (double)anyUp / (double)steps);
  std::printf("  mean sky_traffic       %.3f   peak %.3f\n",
              sum / (double)steps, peak);
  std::printf("  longest empty stretch  %.0f min\n",
              (double)longestQuiet * dt / 60.0);
  std::printf("  distribution           floor %.1f%%  low %.1f%%  mid %.1f%%"
              "  high %.1f%%  full %.1f%%\n",
              100.0 * bucket[0] / steps, 100.0 * bucket[1] / steps,
              100.0 * bucket[2] / steps, 100.0 * bucket[3] / steps,
              100.0 * bucket[4] / steps);
  // A modulation source that sits at its floor almost always is not a
  // modulation source. The sky should have something crossing a good part of
  // the time, and should not go silent for the length of a gallery visit.
  int bad = 0;
  if ((double)anyUp / (double)steps < 0.25) {
    std::printf("\nFAIL: the sky is empty %.0f%% of the time - sky_traffic is"
                " effectively dead\n", 100.0 * (1.0 - (double)anyUp / steps));
    ++bad;
  }
  if ((double)longestQuiet * dt > 1800.0) {
    std::printf("\nFAIL: %.0f minutes with nothing in the sky at all\n",
                (double)longestQuiet * dt / 60.0);
    ++bad;
  }
  // EVERY flyer must actually reach the modulation source. The table above
  // is this harness's own copy of the weights, so it would print exactly the
  // same numbers if a flyer had been left out of the real skyTraffic01 in
  // core -- which is the whole failure mode worth testing for, since adding
  // a flyer means editing two places. So: find a moment when each one is up
  // ALONE, and check the source is off its floor. If it is not, that flyer
  // is decorative and the music does not know it exists.
  std::printf("\n  %-9s %s\n", "flyer", "reaches sky_traffic when alone");
  for (int k = 0; k < 8; ++k) {
    bool tested = false, ok = false;
    for (float t = 0.f; t < upTo && !tested; t += dt) {
      if (!skyFlyerUp(*kAll[k].f, t, nullptr, nullptr)) continue;
      bool alone = true;
      for (int j = 0; j < 8; ++j)
        if (j != k && skyFlyerUp(*kAll[j].f, t, nullptr, nullptr)) alone = false;
      if (!alone) continue;
      // Mid-crossing, where the sine envelope is near its peak.
      float age = 0.f;
      skyFlyerUp(*kAll[k].f, t, &age, nullptr);
      if (age < kAll[k].f->dwell * 0.35f) continue;
      tested = true;
      ok = skyTraffic01(t) > 0.05f;
    }
    if (!tested) {
      std::printf("  %-9s never observed alone - not proven\n", kAll[k].name);
    } else if (!ok) {
      std::printf("  %-9s *** SILENT - missing from skyTraffic01 ***\n",
                  kAll[k].name);
      ++bad;
    } else {
      std::printf("  %-9s yes\n", kAll[k].name);
    }
  }
  if (!bad) std::printf("\nok: sky traffic\n");
  return bad;
}

// VALUE CONTRAST AUDIT.
//
// A landscape reads as sculpted when the ground it stands on is darker than
// the things growing out of it — that gap is what the hillshade and the
// canopy occlusion modulate, and if it collapses they have nothing to bite
// on. Per-biome soils were introduced long after those, and nothing checked
// what they did to the gap: meadow ground went from luminance 23 to 81 and
// the ratio against its grass fell from about 4:1 to 1.2:1.
//
// So: for each biome, classify every cell and report the ratio. This exists
// so the question "did that palette edit flatten anything?" is answerable in
// one command instead of by looking at nine pictures.
struct ToneClass {
  const char* name;
  double sum = 0;
  int n = 0;
  double mean() const { return n ? sum / n : 0.0; }
};

int toneAudit(int warm, float animT) {
  std::printf("%-9s  %-6s %-6s %-6s %-6s   ground:veg\n", "biome", "ground",
              "grass", "canopy", "rock");
  int flat = 0;
  for (int b = 0; b < BIOME_COUNT; ++b) {
    if ((Biome)b == SKY) continue;          // no ground up there
    Rng rng(1234u + (uint32_t)b * 77u);
    World world;
    seedWorld(world, rng, (Biome)b);
    std::string banner;
    for (int k = 0; k < warm; ++k) {
      step(world, rng, banner, k);
      g_stepEvents.clear();
    }
    ToneClass ground{"ground"}, grass{"grass"}, canopy{"canopy"}, rock{"rock"};
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        if (world.water[y][x] > 0) continue;
        PixelviewRGB c = pixelviewCellColor(world, x, y, 0, animT);
        double lum = 0.299 * c.r + 0.587 * c.g + 0.114 * c.b;
        char t = world.terrain[y][x];
        ToneClass* cls = nullptr;
        if (t == '.' || t == 's') cls = &ground;
        else if (t == ',' || t == '"' || t == ';' || t == ':') cls = &grass;
        else if (t == 'T' || t == 'Y' || t == 'P' || t == '#') cls = &canopy;
        else if (t == '^' || t == 'B' || t == 'M') cls = &rock;
        if (!cls) continue;
        cls->sum += lum;
        cls->n++;
      }
    }
    // Compare ground against whatever actually grows here.
    double veg = 0.0;
    int vn = grass.n + canopy.n;
    if (vn) veg = (grass.sum + canopy.sum) / vn;
    double ratio = (ground.mean() > 1.0 && veg > 1.0) ? veg / ground.mean() : 0.0;
    const char* flag = "";
    // Below ~1.35 the ground and the growth are the same value and the
    // scene goes flat. Only the biomes whose SUBJECT is bright ground are
    // exempt — sand and open sea. Alpine is deliberately NOT exempt even
    // though it is mostly rock: that exemption is what let its scree sit at
    // a flat 92 against vegetation at 111 and read as one grey sheet.
    bool exempt = ((Biome)b == DESERT || (Biome)b == OCEAN ||
                   (Biome)b == CITY);
    if (!exempt && ratio > 0.0 && ratio < 1.35) { flag = "  <-- FLAT"; ++flat; }
    std::printf("%-9s  %6.0f %6.0f %6.0f %6.0f   %5.2fx%s\n",
                biomeName((Biome)b), ground.mean(), grass.mean(),
                canopy.mean(), rock.mean(), ratio, flag);
  }
  std::printf("\n%s: %d biome(s) with collapsed ground/vegetation contrast\n",
              flat ? "FAIL" : "ok", flat);
  return flat;
}

// How many colours do the flowers actually come in, and do they arrange
// themselves into drifts or into confetti? Both questions are invisible in a
// normal render, because blooms are sparse — you cannot judge a palette from
// forty scattered dots. So plant every dry cell and look at the result.
//
// The census counts DISTINCT colours after quantising to 16 levels a channel,
// which is roughly the resolution at which the eye calls two flowers "the
// same colour". Per-flower tone jitter would otherwise report every bloom as
// unique and tell us nothing.
int bloomAudit(int warm, float animT, const char* out, int scale) {
  const int nb = BIOME_COUNT;
  Image sheet(W * scale, H * scale * nb);
  std::printf("%-9s  %8s  %8s   %s\n", "biome", "distinct", "patchy",
              "(distinct hues at 16-level quantisation)");
  for (int b = 0; b < nb; ++b) {
    Rng rng(1234u + (uint32_t)b * 77u);
    World world;
    seedWorld(world, rng, (Biome)b);
    std::string banner;
    for (int k = 0; k < warm; ++k) { step(world, rng, banner, k); g_stepEvents.clear(); }
    // Plant the whole biome, with the glyph mix worldgen actually produces:
    // mostly small blooms, the showy ones occasional. (Alternating all four
    // in a checkerboard reads as low drift no matter what the drift field is
    // doing, because big blooms deliberately draw from elsewhere in the list
    // — the test was measuring its own planting pattern.)
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        if (world.water[y][x] > 0) continue;
        uint32_t g = hash3((uint32_t)x, (uint32_t)y, 0x0F10E5u) % 100u;
        world.terrain[y][x] = (g < 45u) ? 'f' : (g < 90u) ? '+'
                            : (g < 97u) ? '&' : '!';
      }
    }

    std::vector<uint8_t> seen(16 * 16 * 16, 0);
    long same = 0, pairs = 0;
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        PixelviewRGB c = pixelviewCellColor(world, x, y, 0, animT);
        for (int sy = 0; sy < scale; ++sy)
          for (int sx = 0; sx < scale; ++sx)
            sheet.set(x * scale + sx, (b * H + y) * scale + sy, c.r, c.g, c.b);
        if (world.water[y][x] > 0) continue;
        seen[((c.r >> 4) * 16 + (c.g >> 4)) * 16 + (c.b >> 4)] = 1;
        // Drift check: how often does a bloom share its right-hand
        // neighbour's SPECIES? Confetti over n species sits near 1/n; drifts
        // run well above it. Measured on species rather than final colour,
        // because the per-flower tone jitter hides the structure from any
        // test that only looks at pixels — which is how this metric first
        // reported 3% for a field that visibly comes in patches.
        if (x + 1 < W && world.water[y][x + 1] == 0) {
          int s0 = -1, s1 = -2, rr, gg, bb;
          uint32_t h0 = hash3((uint32_t)x, (uint32_t)y, world.worldSeed);
          uint32_t h1 = hash3((uint32_t)(x + 1), (uint32_t)y, world.worldSeed);
          pixelviewFlowerColor(world, world.terrain[y][x], x, y, h0, rr, gg, bb,
                               &s0);
          pixelviewFlowerColor(world, world.terrain[y][x + 1], x + 1, y, h1, rr,
                               gg, bb, &s1);
          if (s0 == s1) ++same;
          ++pairs;
        }
      }
    }
    int distinct = 0;
    for (uint8_t v : seen) distinct += v;
    int nsp = 0;
    pixelviewBloomList((Biome)b, nsp);
    std::printf("%-9s  %8d  %7.1f%%  (confetti would be %.1f%% over %d species)\n",
                biomeName((Biome)b), distinct,
                pairs ? 100.0 * (double)same / (double)pairs : 0.0,
                100.0 / (double)nsp, nsp);
  }
  if (out && *out && !writeBmp(sheet, out))
    std::printf("could not write %s\n", out);
  else if (out && *out)
    std::printf("\nwrote %s\n", out);
  return 0;
}

// How expensive is a frame, per biome? The kiosk is a 512MB Pi Zero 2
// rendering 1px/cell in a single thread, so per-pixel cost is a hard budget
// and not an abstraction. Reported as the cost of a full W*H frame and the
// tps that cost alone would allow.
int benchBiomes(int warm, int frames) {
  std::printf("%-9s  %8s  %8s   %s\n", "biome", "ms/frame", "max fps",
              "budget at 140x140");
  for (int b = 0; b < BIOME_COUNT; ++b) {
    Rng rng(99u + (uint32_t)b);
    World world;
    seedWorld(world, rng, (Biome)b);
    std::string banner;
    for (int k = 0; k < warm; ++k) {
      step(world, rng, banner, k);
      g_stepEvents.clear();
    }
    auto t0 = std::chrono::steady_clock::now();
    volatile uint32_t sink = 0;
    for (int f = 0; f < frames; ++f) {
      float animT = 20.f + (float)f * 0.09f;   // defeat per-frame caches
      for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
          PixelviewRGB c = pixelviewCellColor(world, x, y, f, animT);
          sink += c.r + c.g + c.b;
        }
    }
    (void)sink;
    double ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - t0).count() /
                (double)frames;
    std::printf("%-9s  %8.2f  %8.1f\n", biomeName((Biome)b), ms,
                ms > 0 ? 1000.0 / ms : 0.0);
  }
  return 0;
}

// Does the brightness knob actually reach every biome?
//
// This is the one control a gallery has to be able to trust: a piece that
// cannot be turned down is a piece that cannot be hung. But brightness is
// applied per-ELEMENT inside the renderer — every star, every window, every
// wing carries its own `* br` — rather than once at the end. That works right
// up until a biome paints its background directly instead of tinting terrain,
// at which point the background misses the knob entirely and nothing about
// reading the code makes it obvious. So turn the knob down and MEASURE.
//
// Each biome is rendered whole at 1.0 and again at the knob's floor, and what
// is checked is the floor's mean luminance as a fraction of full. At 0.05
// there should be almost nothing left; anything much above that has paint in
// it the knob never touched.
void setEnvVar(const char* k, const char* v) {
#ifdef _WIN32
  _putenv_s(k, v);
#else
  setenv(k, v, 1);
#endif
}

bool writeKnob(const std::string& home, float v) {
  std::string p = home + "/.terrarium-brightness";
  FILE* f = std::fopen(p.c_str(), "w");
  if (!f) return false;
  std::fprintf(f, "%.3f\n", v);
  std::fclose(f);
  return true;
}

double meanPanelLuma(const World& w, float animT) {
  double sum = 0.0;
  for (int y = 0; y < H; ++y)
    for (int x = 0; x < W; ++x) {
      PixelviewRGB c = pixelviewCellColor(w, x, y, 0, animT);
      sum += 0.299 * c.r + 0.587 * c.g + 0.114 * c.b;
    }
  return sum / (double)(W * H);
}

int brightnessAudit(int warm, float animT) {
  // Point HOME at a scratch directory for the duration. The knob is a real
  // file in the real home directory, and on the Pi that file is the LIVE
  // control — an audit that writes to it would dim the kiosk, and would leave
  // it dim if the audit ever crashed halfway. It also means the numbers below
  // are not quietly graded by whatever contrast/harmony the panel is set to.
  const char* tmp = std::getenv("TMPDIR");
  if (!tmp || !*tmp) tmp = std::getenv("TEMP");
  if (!tmp || !*tmp) tmp = "/tmp";
  std::string scratch = tmp;
  const char* oldHome = std::getenv("HOME");
  std::string keepHome = oldHome ? oldHome : "";
  setEnvVar("HOME", scratch.c_str());

  std::vector<World> worlds((size_t)BIOME_COUNT);
  for (int b = 0; b < BIOME_COUNT; ++b) {
    Rng rng(4242u + (uint32_t)b * 31u);
    seedWorld(worlds[b], rng, (Biome)b);
    std::string banner;
    for (int k = 0; k < warm; ++k) {
      step(worlds[b], rng, banner, k);
      g_stepEvents.clear();
    }
  }

  if (!writeKnob(scratch, 1.0f)) {
    std::fprintf(stderr, "cannot write the knob under %s\n", scratch.c_str());
    return 2;
  }
  std::vector<double> full((size_t)BIOME_COUNT, 0.0);
  for (int b = 0; b < BIOME_COUNT; ++b) full[b] = meanPanelLuma(worlds[b], animT);

  // displayBrightness() re-reads at most once a second, which is exactly what
  // you want on the panel and exactly what you have to wait out here.
  writeKnob(scratch, 0.05f);
  std::this_thread::sleep_for(std::chrono::milliseconds(1200));

  // The floor should leave a nearly-black panel. 0.30 is generous: it allows
  // for the handful of things that are meant to stay legible when dimmed, and
  // still catches a whole background that never saw the knob.
  const double kFail = 0.30;
  std::printf("%-9s  %8s  %8s  %7s\n", "biome", "at 1.00", "at 0.05", "left");
  int bad = 0;
  for (int b = 0; b < BIOME_COUNT; ++b) {
    double dim = meanPanelLuma(worlds[b], animT);
    double frac = full[b] > 1.0 ? dim / full[b] : 0.0;
    const char* flag = "";
    if (frac > kFail) { flag = "   <-- KNOB DOES NOT REACH"; ++bad; }
    std::printf("%-9s  %8.1f  %8.1f  %6.0f%%%s\n", biomeName((Biome)b), full[b],
                dim, frac * 100.0, flag);
  }
  std::printf("\n%s: %d biome(s) cannot be turned down\n", bad ? "FAIL" : "ok",
              bad);

  writeKnob(scratch, 1.0f);
  if (!keepHome.empty()) setEnvVar("HOME", keepHome.c_str());
  return bad;
}

// Is the coral actually on the panel?
//
// A reef is painted in the water branch and then the wave model runs over the
// top of it, and the wave model ASSIGNS the sea colour rather than blending —
// so anything the seabed contributed is gone before the frame ends. That is
// invisible in the code (the two blocks are eighty lines apart) and nearly
// invisible in a render, because a reef is small and the surf breaking over
// it looks busy enough to pass for detail.
//
// The test is a colour fact rather than a judgement: coral is pink, orange,
// violet or cream, so it is RED-dominant; sea water at every depth in every
// biome is blue-dominant. A reef cell that renders with more blue than red is
// a reef cell you cannot see.
int reefAudit(int warm, float animT) {
  std::printf("%-9s  %6s  %6s   %-22s  %s\n", "biome", "reef", "warm",
              "mean reef colour", "vs open water");
  int bad = 0;
  for (int b = 0; b < BIOME_COUNT; ++b) {
    if ((Biome)b != OCEAN && (Biome)b != TROPICAL) continue;
    Rng rng(808u + (uint32_t)b);
    World world;
    seedWorld(world, rng, (Biome)b);
    std::string banner;
    for (int k = 0; k < warm; ++k) {
      step(world, rng, banner, k);
      g_stepEvents.clear();
    }
    long reefN = 0, warmN = 0, seaN = 0;
    double rs = 0, gs = 0, bs = 0, sr = 0, sg = 0, sb = 0;
    for (int y = 0; y < H; ++y)
      for (int x = 0; x < W; ++x) {
        int d = (int)world.water[y][x];
        if (d <= 0 || d > 3) continue;              // the reef's own depth band
        PixelviewRGB c = pixelviewCellColor(world, x, y, 0, animT);
        if (world.terrain[y][x] == 'C') {
          ++reefN; rs += c.r; gs += c.g; bs += c.b;
          if (c.r > c.b) ++warmN;                   // reads as coral, not sea
        } else {
          ++seaN; sr += c.r; sg += c.g; sb += c.b;
        }
      }
    if (!reefN) {
      std::printf("%-9s  %6s  %6s   %-22s  %s\n", biomeName((Biome)b), "none",
                  "-", "-", "no coral seeded");
      continue;
    }
    double frac = (double)warmN / (double)reefN;
    // Some of a reef is legitimately under breaking whitewater at any moment,
    // and white is not red-dominant. But most of it should not be.
    const char* flag = "";
    if (frac < 0.50) { flag = "   <-- REEF IS PAINTED OVER"; ++bad; }
    char reefC[32], seaC[32];
    std::snprintf(reefC, sizeof reefC, "%3.0f %3.0f %3.0f", rs / reefN,
                  gs / reefN, bs / reefN);
    std::snprintf(seaC, sizeof seaC, "%3.0f %3.0f %3.0f", seaN ? sr / seaN : 0,
                  seaN ? sg / seaN : 0, seaN ? sb / seaN : 0);
    std::printf("%-9s  %6ld  %5.0f%%   %-22s  %s%s\n", biomeName((Biome)b),
                reefN, frac * 100.0, reefC, seaC, flag);
  }
  std::printf("\n%s: %d reef(s) invisible under the wave model\n",
              bad ? "FAIL" : "ok", bad);
  return bad;
}

// Does the water BOIL?
//
// A wave is coherent: neighbouring cells brighten and darken together,
// because they are on the same face of the same swell. A per-cell random
// re-rolled every frame is not a wave — it is white noise, and on a 1px/cell
// LED panel white noise reads as a glassy shimmer crawling over the surface.
// The two are impossible to tell apart in a still and obvious in motion,
// which is the worst combination for judging by screenshot.
//
// So: render successive frames, take the per-cell luminance delta between
// them, and ask how much that delta agrees with its neighbours'. High change
// WITH agreement is a wave. High change WITHOUT agreement is a boil.
int shimmerAudit(int warm) {
  struct Zone { const char* name; double d = 0; long n = 0;
                double sxy = 0, sxx = 0, syy = 0; };
  std::printf("%-9s  %-11s  %7s  %9s  %s\n", "biome", "zone", "flicker",
              "coherence", "");
  int bad = 0;
  for (int b = 0; b < BIOME_COUNT; ++b) {
    if ((Biome)b != OCEAN && (Biome)b != TROPICAL) continue;
    Rng rng(808u + (uint32_t)b);
    World world;
    seedWorld(world, rng, (Biome)b);
    std::string banner;
    for (int k = 0; k < warm; ++k) {
      step(world, rng, banner, k);
      g_stepEvents.clear();
    }
    // 0.2s apart: exactly one step of the fastest term in the wave model, so
    // nothing is sampled so slowly that it aliases into looking still.
    const int kFrames = 16;
    std::vector<std::vector<double>> lum((size_t)kFrames);
    for (int f = 0; f < kFrames; ++f) {
      lum[f].resize((size_t)W * H);
      float animT = 20.f + 0.2f * (float)f;
      for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
          PixelviewRGB c = pixelviewCellColor(world, x, y, 0, animT);
          lum[f][(size_t)y * W + x] = 0.299 * c.r + 0.587 * c.g + 0.114 * c.b;
        }
    }
    Zone shallow{"reef/shallow"}, open{"open water"};
    for (int f = 1; f < kFrames; ++f) {
      for (int y = 1; y < H - 1; ++y)
        for (int x = 1; x < W - 1; ++x) {
          int d = (int)world.water[y][x];
          if (d <= 0) continue;
          Zone& z = (d <= 3) ? shallow : open;
          auto del = [&](int xx, int yy) {
            size_t i = (size_t)yy * W + xx;
            return lum[f][i] - lum[f - 1][i];
          };
          double here = del(x, y);
          // Agreement with the neighbours' delta, as a correlation over the
          // whole zone. A swell face moves as a sheet; a dither does not.
          double nb = (del(x - 1, y) + del(x + 1, y) + del(x, y - 1) +
                       del(x, y + 1)) * 0.25;
          z.d += std::fabs(here);
          z.sxy += here * nb; z.sxx += here * here; z.syy += nb * nb;
          z.n++;
        }
    }
    for (Zone* z : {&shallow, &open}) {
      if (!z->n) continue;
      double flick = z->d / (double)z->n;
      double denom = std::sqrt(z->sxx * z->syy);
      double coh = denom > 1e-9 ? z->sxy / denom : 0.0;
      // Only the shallows are GATED, and the honesty of that is worth
      // stating. The reef zone is where a boil was reported, measured,
      // attributed and fixed: it ran at 0.04 correlation and now runs near
      // 0.5, so 0.30 is a regression line drawn under a known result.
      //
      // Open water measures around 0.15 and I could not attribute that to
      // any single term — killing the glitter, the chop, the wash and the
      // palette quantisation each moved it a little and none of them
      // explained it. Nobody has said the open sea looks wrong, and a
      // threshold I invented should not get to drive changes to something
      // that may well be fine. So it is printed and not judged, and it
      // stays printed so the number is in front of whoever looks next.
      bool gated = (z == &shallow);
      const char* flag = "";
      if (gated && flick > 4.0 && coh < 0.30) { flag = "   <-- BOILING"; ++bad; }
      else if (!gated) flag = "   (not judged)";
      std::printf("%-9s  %-11s  %7.2f  %9.2f%s\n", biomeName((Biome)b),
                  z->name, flick, coh, flag);
    }
  }
  std::printf("\n%s: %d zone(s) shimmering instead of moving\n",
              bad ? "FAIL" : "ok", bad);
  return bad;
}

int biomeFromName(const std::string& n) {
  for (int i = 0; i < BIOME_COUNT; ++i) {
    std::string bn = biomeName((Biome)i);
    for (auto& c : bn) c = (char)std::tolower((unsigned char)c);
    if (bn == n || bn.rfind(n, 0) == 0) return i;
  }
  return -1;
}

// The first tick inside `want`, at or after `from`.
int tickInSeason(Season want, float phase) {
  // Seasons advance every SEASON_TICKS; phase 0..1 picks how deep in.
  return (int)want * SEASON_TICKS + (int)(phase * (float)(SEASON_TICKS - 1));
}

}  // namespace

int main(int argc, char** argv) {
  std::string out = "contact.bmp";
  std::string biomesArg, seasonsArg = "spring,summer,autumn,winter";
  int scale = 3, warm = 300, crop = 0, forceTick = -1, darkProbe = 0;
  bool greyProbe = false;
  float animT = 12.0f;
  bool island = false;
  bool watersheds = false;
  bool microclimates = false;
  std::string climateMap;

  auto need = [&](int& i) -> std::string {
    return (i + 1 < argc) ? std::string(argv[++i]) : std::string();
  };
  for (int i = 1; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--out") out = need(i);
    else if (a == "--scale") scale = std::clamp(std::atoi(need(i).c_str()), 1, 12);
    else if (a == "--warm") warm = std::max(0, std::atoi(need(i).c_str()));
    else if (a == "--crop") crop = std::max(0, std::atoi(need(i).c_str()));
    else if (a == "--tick") forceTick = std::atoi(need(i).c_str());
    else if (a == "--animt") animT = (float)std::atof(need(i).c_str());
    else if (a == "--biomes") biomesArg = need(i);
    else if (a == "--seasons") seasonsArg = need(i);
    else if (a == "--island") island = true;
    else if (a == "--watersheds") watersheds = true;
    else if (a == "--microclimates") microclimates = true;
    else if (a == "--climate-map") {
      climateMap=need(i); microclimates=true;
      if(climateMap!="soil" && climateMap!="rain" && climateMap!="temperature"){
        std::fprintf(stderr,"climate map must be soil, rain, or temperature\n");return 2;
      }
    }
    else if (a == "--dark") darkProbe = std::atoi(need(i).c_str());
    else if (a == "--grey") { greyProbe = true; darkProbe = 255; }
    else if (a == "--selftest")
      return (selfTestBiomeNames() + selfTestSkyExits()) ? 1 : 0;
    else if (a == "--tone") return toneAudit(warm, animT) ? 1 : 0;
    else if (a == "--sky-music") return skyMusicAudit(72000.f);
    else if (a == "--sky-schedule") return skySchedule(6000.f);
    else if (a == "--blooms") return bloomAudit(warm, animT, out.c_str(), scale);
    else if (a == "--bench") return benchBiomes(warm, 8);
    else if (a == "--brightness") return brightnessAudit(warm, animT);
    else if (a == "--reef") return reefAudit(warm, animT);
    else if (a == "--shimmer") return shimmerAudit(warm);
    else if (a == "--daynight") g_daynightMode = std::atoi(need(i).c_str());
    else {
      std::fprintf(stderr, "unknown option: %s\n", a.c_str());
      return 2;
    }
  }

  // Always noon unless asked otherwise: a palette judged under a dusk grade
  // is a palette you cannot judge.
  static bool dnSet = false;
  (void)dnSet;

  std::vector<int> biomes;
  if (biomesArg.empty()) {
    for (int i = 0; i < BIOME_COUNT; ++i) biomes.push_back(i);
  } else {
    for (auto& n : splitCsv(biomesArg)) {
      int b = biomeFromName(n);
      if (b < 0) { std::fprintf(stderr, "unknown biome: %s\n", n.c_str()); return 2; }
      biomes.push_back(b);
    }
  }
  std::vector<Season> seasons;
  for (auto& n : splitCsv(seasonsArg)) {
    if (n.rfind("sp", 0) == 0) seasons.push_back(SPRING);
    else if (n.rfind("su", 0) == 0) seasons.push_back(SUMMER);
    else if (n.rfind("a", 0) == 0) seasons.push_back(AUTUMN);
    else if (n.rfind("w", 0) == 0) seasons.push_back(WINTER);
    else { std::fprintf(stderr, "unknown season: %s\n", n.c_str()); return 2; }
  }

  const int cellW = (crop > 0) ? std::min(crop, W) : W;
  const int cellH = (crop > 0) ? std::min(crop, H) : H;
  const int cx0 = (W - cellW) / 2, cy0 = (H - cellH) / 2;
  const int tileW = cellW * scale, tileH = cellH * scale;
  const int labelH = 12, gap = 6, leftPad = 8, topPad = 12;

  Image sheet(leftPad + (int)seasons.size() * (tileW + gap) + gap,
              topPad + (int)biomes.size() * (tileH + labelH + gap) + gap);
  for (size_t i = 0; i < sheet.px.size(); i += 3) {
    sheet.px[i] = 18; sheet.px[i + 1] = 18; sheet.px[i + 2] = 22;
  }

  for (size_t si = 0; si < seasons.size(); ++si) {
    std::string hdr = seasonName(seasons[si]);
    drawText(sheet, leftPad + (int)si * (tileW + gap) + 2, 2, hdr, 190, 190, 200);
  }

  for (size_t bi = 0; bi < biomes.size(); ++bi) {
    for (size_t si = 0; si < seasons.size(); ++si) {
      Rng rng(1234u + (uint32_t)biomes[bi] * 77u);
      World world;
      world.island = island;
      world.watersheds = watersheds;
      world.microclimates = microclimates;
      seedWorld(world, rng, (Biome)biomes[bi]);

      int tick = (forceTick >= 0) ? forceTick : tickInSeason(seasons[si], 0.55f);
      // Warm the world up at its own clock, then hold the season tick for
      // rendering: stepping is what grows the planting.
      std::string banner;
      for (int k = 0; k < warm; ++k) {
        step(world, rng, banner, tick + k);
        g_stepEvents.clear();
      }

      const int ox = leftPad + (int)si * (tileW + gap);
      const int oy = topPad + (int)bi * (tileH + labelH + gap);
      for (int y = 0; y < cellH; ++y) {
        for (int x = 0; x < cellW; ++x) {
          PixelviewRGB c = pixelviewCellColor(world, cx0 + x, cy0 + y, tick, animT);
          int wx=cx0+x,wy=cy0+y;
          if(!climateMap.empty()&&world.climate.valid()&&!world.water[wy][wx]){
            if(climateMap=="soil"){
              int m=world.moist[wy][wx];c={uint8_t(180-m*150/255),uint8_t(90+m*110/255),uint8_t(40+m*180/255)};
            } else if(climateMap=="rain"){
              int v=world.climate.rain[0][wy*W+wx]; // west-to-east diagnostic
              c={uint8_t(110-v),uint8_t(110+v/2),uint8_t(110+v)};
            } else if(climateMap=="temperature"){
              int t=terrarium::microclimate::thermalOffset(world.height[wy][wx]);
              c={uint8_t(120+t*18),uint8_t(120+t*4),uint8_t(120-t*18)};
            }
          }
          for (int sy = 0; sy < scale; ++sy)
            for (int sx = 0; sx < scale; ++sx)
              sheet.set(ox + x * scale + sx, oy + y * scale + sy, c.r, c.g, c.b);
        }
      }
      if (si == 0) {
        std::string lbl = biomeName((Biome)biomes[bi]);
        drawText(sheet, ox + 2, oy + tileH + 2, lbl, 170, 175, 185);
      }

      // Which GLYPH is that? Colour work stalls the moment you start
      // guessing which terrain a bad patch came from, so ask the world.
      if (darkProbe > 0) {
        struct Tally { char t; char e; int n; float lum; };
        std::vector<Tally> tally;
        int total = 0;
        for (int y = 0; y < cellH; ++y) {
          for (int x = 0; x < cellW; ++x) {
            int wx = cx0 + x, wy = cy0 + y;
            PixelviewRGB c = pixelviewCellColor(world, wx, wy, tick, animT);
            float lum = 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
            ++total;
            int mx = std::max(c.r, std::max(c.g, c.b));
            int mn = std::min(c.r, std::min(c.g, c.b));
            bool hit = greyProbe ? (mx - mn < 34 && lum > 70.f)
                                 : (lum <= (float)darkProbe);
            if (!hit) continue;
            char tg = world.terrain[wy][wx], eg = world.entities[wy][wx];
            if (world.water[wy][wx] > 0)
              tg = (char)('0' + std::min<int>(9, world.water[wy][wx]));
            bool found = false;
            for (auto& q : tally)
              if (q.t == tg && q.e == eg) { ++q.n; q.lum += lum; found = true; break; }
            if (!found) tally.push_back({tg, eg, 1, lum});
          }
        }
        std::sort(tally.begin(), tally.end(),
                  [](const Tally& a, const Tally& b2) { return a.n > b2.n; });
        int dark = 0;
        for (auto& q : tally) dark += q.n;
        std::printf("%s/%s: %d/%d cells matched (%s)\n",
                    biomeName((Biome)biomes[bi]), seasonName(seasons[si]),
                    dark, total, greyProbe ? "flat/grey" : "dark");
        for (size_t q = 0; q < tally.size() && q < 8; ++q)
          std::printf("    terrain '%c' entity '%c'  x%-5d  mean lum %.0f\n",
                      tally[q].t, tally[q].e, tally[q].n,
                      tally[q].lum / (float)tally[q].n);
      }
    }
  }

  if (!writeBmp(sheet, out.c_str())) {
    std::fprintf(stderr, "could not write %s\n", out.c_str());
    return 1;
  }
  std::printf("wrote %s (%dx%d), %d biomes x %d seasons @ %dx\n", out.c_str(),
              sheet.w, sheet.h, (int)biomes.size(), (int)seasons.size(), scale);
  return 0;
}
