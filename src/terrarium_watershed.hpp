#pragma once

// A local-grid drainage solver. This is the usual priority-flood principle:
// starting at the open edges, visit the lowest reachable spill level first.
// A newly visited cell drains to the already visited neighbor. Bucket queues
// exploit Terrarium's 8-bit height field: O(cells + 256), not a heap per tick.
// This module owns no world state and uses no simulation RNG.
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <vector>

namespace terrarium::watershed {

struct Drainage {
  int width = 0, height = 0;
  std::vector<int> parent;         // -1 = map edge, otherwise a cardinal neighbor
  std::vector<uint8_t> spill;      // minimum escape elevation to any edge
  std::vector<uint32_t> area;      // catchment area including the cell itself
  std::vector<int> order;          // downstream-before-upstream topological order
};

inline uint32_t mix(uint32_t x) {
  x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15;
  x *= 0x846ca68bu; return x ^ (x >> 16);
}

inline Drainage solve(const std::vector<uint8_t>& elevation, int w, int h,
                      uint32_t seed) {
  Drainage g;
  if (w < 1 || h < 1 || uint64_t(w) * uint64_t(h) > uint64_t(std::numeric_limits<int>::max()) ||
      elevation.size() != size_t(w) * size_t(h)) return g;
  const int n = w*h;
  g.width = w; g.height = h;
  g.parent.assign(n, -2); // unvisited
  g.spill.resize(n);
  g.area.assign(n, 1);
  g.order.reserve(n);
  std::array<std::vector<int>, 256> buckets;
  std::vector<int> edge;
  for (int y=0; y<h; ++y) for (int x=0; x<w; ++x) {
    if (x==0 || x==w-1 || y==0 || y==h-1) edge.push_back(y*w+x);
  }
  // Seed-dependent ordering only breaks equal-height ties; a different
  // hydrology seed need not consume any random draws from plants/animals.
  std::sort(edge.begin(), edge.end(), [seed](int a, int b) {
    uint32_t ha=mix(uint32_t(a)^seed), hb=mix(uint32_t(b)^seed);
    return ha == hb ? a < b : ha < hb;
  });
  for (int i : edge) {
    g.parent[i] = -1; g.spill[i] = elevation[i];
    buckets[elevation[i]].push_back(i);
  }
  constexpr int DX[4] = {1,0,-1,0}, DY[4] = {0,1,0,-1};
  for (unsigned level=0; level<256; ++level) {
    // New equal-height entries go to the tail, giving broad, short paths
    // through flats instead of arbitrarily long threads along contours.
    for (size_t k=0; k<buckets[level].size(); ++k) {
      int i=buckets[level][k]; g.order.push_back(i);
      int x=i%w, y=i/w;
      unsigned turn=mix(uint32_t(i)^seed)&3u;
      for (unsigned off=0; off<4; ++off) {
        unsigned d=(off+turn)&3u;
        int nx=x+DX[d], ny=y+DY[d];
        if (nx<0 || ny<0 || nx>=w || ny>=h) continue;
        int j=ny*w+nx;
        if (g.parent[j] != -2) continue;
        g.parent[j]=i;
        uint8_t z=uint8_t(std::max(level, unsigned(elevation[j])));
        g.spill[j]=z;
        buckets[z].push_back(j);
      }
    }
  }
  for (auto it=g.order.rbegin(); it!=g.order.rend(); ++it) {
    int p=g.parent[*it];
    if (p>=0) g.area[p] += g.area[*it];
  }
  return g;
}

// The cap applies to every channel cell, not just to a traversal prefix.
// All cells with area >= one uniform threshold form closed downstream paths.
inline uint32_t channelThreshold(const Drainage& g, uint32_t minimum,
                                 size_t maxCells) {
  if (g.area.empty() || maxCells==0) return uint32_t(g.area.size())+1;
  std::vector<uint32_t> hist(g.area.size()+1,0);
  for (uint32_t a:g.area) ++hist[a];
  size_t cells=0;
  uint32_t threshold=uint32_t(g.area.size())+1;
  minimum=std::max(1u,minimum);
  for (size_t a=g.area.size(); a>=minimum; --a) {
    if (cells+hist[a]>maxCells) break;
    cells+=hist[a]; threshold=uint32_t(a);
    if (a==1) break;
  }
  return threshold;
}

} // namespace terrarium::watershed
