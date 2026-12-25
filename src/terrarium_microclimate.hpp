#pragma once
// Compact orographic proxy. Precompute eight directions at world seed; rain
// uses the actual wind's blow-to direction, not a camera or an RNG stream.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstddef>
#include <vector>

namespace terrarium::microclimate {
inline constexpr int DX[8]={1,-1,0,0,1,1,-1,-1};
inline constexpr int DY[8]={0,0,1,-1,1,-1,1,-1};
inline int direction(int dx,int dy) {
  for(int d=0;d<8;++d) if(DX[d]==dx&&DY[d]==dy)return d;
  return -1;
}
struct Climate {
  std::array<std::vector<int8_t>,8> rain;
  std::array<float,8> shadow{};
  void clear(){for(auto& map:rain){std::vector<int8_t>().swap(map);}shadow.fill(0);}
  bool valid()const{return !rain[0].empty();}
};
// Approximate temperature offset in simulated degrees, -6..+6; absolute
// temperature is deliberately not claimed for this stylized 8-bit relief.
inline int thermalOffset(int elevation){return std::clamp((128-elevation)/20,-6,6);}
inline Climate build(const std::vector<std::vector<uint8_t>>& z,
                     const std::vector<std::vector<uint8_t>>& water,int w,int h){
  Climate c;if(w<=0||h<=0)return c;
  for(int d=0;d<8;++d){
    auto& map=c.rain[d];map.resize(size_t(w)*h);
    int64_t shadowSum=0;int cells=0;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
      int height=z[y][x], lift=0, shelter=0;
      for(int distance:{1,3,6,10}){
        int nx=x-DX[d]*distance,ny=y-DY[d]*distance;
        if(nx<0||nx>=w||ny<0||ny>=h)break;
        int dz=height-z[ny][nx];
        if(dz>0)lift=std::max(lift,dz);
        else shelter=std::max(shelter,-dz);
      }
      // A taller upstream obstruction wins against a small local slope.
      int v=std::clamp(lift-shelter*2,-64,64);
      map[y*w+x]=int8_t(v);
      if(!water[y][x]){shadowSum+=std::max(0,-v);++cells;}
    }
    c.shadow[d]=cells?float(shadowSum)/(64.f*cells):0.f;
  }
  return c;
}
inline int exposure(const Climate& c,int dir,int index,int strength){
  return c.valid()&&dir>=0&&dir<8?int(c.rain[dir][index])*std::clamp(strength,0,5)/5:0;
}
} // namespace terrarium::microclimate
