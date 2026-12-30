// Changing wind must move the sky's clouds, never turn or stretch them.
// Motion is measured from the drawn cloud field alone, by finding the shift
// that best lines up two frames, so it does not trust the code it checks.
#include "terrarium_pixelview.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

static void check(bool ok, const char* why) {
  if (!ok) { std::fprintf(stderr, "FAIL sky drift: %s\n", why); std::exit(1); }
}

struct Shift { double x, y; };

static Shift findShift(const std::vector<float>& before, const std::vector<float>& after,
                       int x0, int x1, int y0, int y1, int reach) {
  auto cost = [&](int sx, int sy) {
    double sum = 0;
    int n = 0;
    for (int y = y0; y < y1; y += 2)
      for (int x = x0; x < x1; x += 2) {
        const int px = x - sx, py = y - sy;
        if (px < 0 || py < 0 || px >= W || py >= H) continue;
        const double d = after[size_t(y) * W + x] - before[size_t(py) * W + px];
        sum += d * d;
        ++n;
      }
    return n ? sum / n : 1e9;
  };
  double best = 1e9;
  int bx = 0, by = 0;
  for (int sy = -reach; sy <= reach; ++sy)
    for (int sx = -reach; sx <= reach; ++sx) {
      const double c = cost(sx, sy);
      if (c < best) { best = c; bx = sx; by = sy; }
    }
  auto fraction = [&](double low, double high) {
    const double bend = low - 2 * best + high;
    return bend > 0 ? .5 * (low - high) / bend : 0.;
  };
  return {bx + fraction(cost(bx - 1, by), cost(bx + 1, by)),
          by + fraction(cost(bx, by - 1), cost(bx, by + 1))};
}

static World skyBornIn(int dx, int dy, int strength, double t) {
  World w;
  Rng r(123);
  seedWorld(w, r, SKY);
  w.wind = {dx, dy, strength};
  visualMotionAt(w, t);
  return w;
}

int main() {
  constexpr double dt = .05;
  constexpr int deck = 1;
  // In the middle of a turn both sides of the picture move the same way.
  double t = 100;
  World w = skyBornIn(1, 0, 3, t);
  w.wind = {-1, 1, 3};
  for (int k = 0; k < 100; ++k) visualMotionAt(w, t += dt);
  const auto before = pixelviewSkyFieldAt(w, t).d[deck];
  for (int k = 0; k < 20; ++k) visualMotionAt(w, t += dt);
  const auto after = pixelviewSkyFieldAt(w, t).d[deck];
  const Shift left = findShift(before, after, W / 10, W * 35 / 100, H * 3 / 8, H * 5 / 8, 16);
  const Shift right = findShift(before, after, W * 65 / 100, W * 9 / 10, H * 3 / 8, H * 5 / 8, 16);
  const double twist = std::hypot(left.x - right.x, left.y - right.y);
  check(twist < 1, "the sky turns around the centre");
  check(std::hypot(left.x, left.y) > .3 && std::hypot(right.x, right.y) > .3, "the clouds stand still in a wind");

  std::printf("PASS %dx%d sky: twist in a turn %.2f cells\n", W, H, twist);
}
