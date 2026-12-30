// The sky must be carried by the wind, never turned or stretched by it.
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
  constexpr double dt = .05, degrees = 57.29577951308232;
  constexpr int deck = 1;
  const float parallax = pixelviewSkyDecks()[deck].speed;
  double worstCourse = 0, worstSpeed = 0;
  // Once the wind has settled, clouds follow it at the speed it asks for,
  // whatever the wind was like when the world began.
  const int winds[][2] = {{1, 0}, {0, 1}, {-1, 0}, {1, 1}, {-1, 1}, {0, -1}};
  for (int born : {1, 5})
    for (const auto& wind : winds)
      for (int strength : {1, 5}) {
        double t = 100;
        World w = skyBornIn(1, 0, born, t);
        w.wind = {wind[0], wind[1], strength};
        for (int k = 0; k < 1400; ++k) visualMotionAt(w, t += dt);
        const auto before = pixelviewSkyFieldAt(w, t).d[deck];
        const double want = 2.4 * (.85 + .35 * strength) * std::hypot(wind[0], wind[1]) * parallax;
        const int frames = int(8. / want / dt);
        for (int k = 0; k < frames; ++k) visualMotionAt(w, t += dt);
        const auto after = pixelviewSkyFieldAt(w, t).d[deck];
        const Shift m = findShift(before, after, W / 5, W - W / 5, H / 5, H - H / 5, 12);
        const double speed = std::hypot(m.x, m.y) / (frames * dt);
        const double course = std::remainder(std::atan2(m.y, m.x) - std::atan2(wind[1], wind[0]),
                                             6.283185307179586) * degrees;
        worstCourse = std::max(worstCourse, std::fabs(course));
        worstSpeed = std::max(worstSpeed, std::fabs(speed / want - 1));
      }
  check(worstCourse < 4, "clouds drift off the wind's course");
  check(worstSpeed < .08, "clouds do not keep the wind's speed");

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

  // Streaks may change direction only while nobody can see them.
  t = 100;
  World s = skyBornIn(1, 0, 4, t);
  bool vanished = false;
  for (int k = 0; k < 1400; ++k) {
    if (k == 100) s.wind = {0, 1, 4};
    const auto old = s.visualMotion;
    visualMotionAt(s, t += dt);
    const auto& now = s.visualMotion;
    if (now.streakHeading != old.streakHeading) check(now.streakFade == 0.f, "visible streaks swing round");
    check(std::fabs(now.streakFade - old.streakFade) <= .0401f, "streaks fade, not blink");
    vanished |= now.streakFade == 0.f;
  }
  check(vanished && s.visualMotion.streakFade == 1.f, "streaks come back after a turn");
  check(std::fabs(s.visualMotion.streakHeading - 1.5707963f) < .06f, "streaks return along the new wind");

  std::printf("PASS %dx%d sky: off course by at most %.1f degrees, speed within %.1f%%, twist in a turn %.2f cells\n",
              W, H, worstCourse, worstSpeed * 100, twist);
}
