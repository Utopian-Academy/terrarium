// SDL-free invariants and independent minimax shortest-path oracle.
#include "terrarium_core.hpp"
#include "terrarium_watershed.hpp"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <queue>
#include <numeric>
#include <memory>
using namespace terrarium::watershed;

static void check(bool ok, const char* what) {
  if (!ok) { std::fprintf(stderr,"FAIL: %s\n",what); std::exit(1); }
}
static std::vector<int> oracle(const std::vector<uint8_t>& z,int w,int h) {
  const int n=w*h;
  std::vector<int> best(n,256);
  using Node=std::pair<int,int>;
  std::priority_queue<Node,std::vector<Node>,std::greater<Node>> q;
  for(int i=0;i<n;++i)if(i%w==0||i%w==w-1||i/w==0||i/w==h-1){
    best[i]=z[i];q.emplace(best[i],i);
  }
  while(!q.empty()){
    auto [v,i]=q.top();q.pop();if(v!=best[i])continue;
    for(int j=0;j<n;++j)if(std::abs(i%w-j%w)+std::abs(i/w-j/w)==1){
      int d=std::max(v,int(z[j]));if(d<best[j]){best[j]=d;q.emplace(d,j);}
    }
  }
  return best;
}
static void verify(const std::vector<uint8_t>& z,int w,int h,uint32_t seed) {
  auto g=solve(z,w,h,seed), same=solve(z,w,h,seed);
  check(g.parent==same.parent&&g.spill==same.spill&&g.order==same.order&&g.area==same.area,"identical seed deterministic");
  const int n=w*h;
  check(int(g.order.size())==n,"every cell visited");
  auto expected=oracle(z,w,h);
  std::vector<int> pos(n,-1);uint32_t rootArea=0;
  for(int k=0;k<n;++k){int i=g.order[k];check(i>=0&&i<n&&pos[i]<0,"unique visit");pos[i]=k;}
  std::vector<uint32_t> sum(n,1);
  for(int i=0;i<n;++i){
    check(g.spill[i]==expected[i],"minimum spill elevation equals independent Dijkstra oracle");
    int p=g.parent[i];
    bool edge=i%w==0||i%w==w-1||i/w==0||i/w==h-1;
    check((p==-1)==edge,"only edge cells drain outside");
    if(p<0){rootArea+=g.area[i];continue;}
    check(p<n&&std::abs(i%w-p%w)+std::abs(i/w-p/w)==1,"parent cardinal neighbor");
    check(pos[p]<pos[i]&&g.spill[p]<=g.spill[i],"acyclic monotone path");
    sum[p]+=g.area[i];
  }
  check(rootArea==uint32_t(n)&&sum==g.area,"conservation of accumulated catchment area");
  for(int cap:{0,1,n/4,n}){
    uint32_t t=channelThreshold(g,2,cap);int count=0;
    for(int i=0;i<n;++i)if(g.area[i]>=t){++count;int p=g.parent[i];check(p<0||g.area[p]>=t,"channel reaches outlet without gap");}
    check(count<=cap,"channel footprint cap");
  }
}
static uint64_t digest(const World& w,const Rng& r) {
  uint64_t x=1469598103934665603ull;
  auto add=[&](uint64_t v){x^=v;x*=1099511628211ull;};
  add(w.worldSeed);add(r.state);
  for(int y=0;y<H;++y)for(int k=0;k<W;++k){add(w.terrain[y][k]);add(w.height[y][k]);add(w.water[y][k]);add(w.moist[y][k]);add(w.entities[y][k]);}
  for(auto p:w.springs){add(p.first);add(p.second);}
  return x;
}
int main() {
  check(solve({},-1,2,0).parent.empty(),"invalid negative dimension");
  check(solve({1},2,2,0).parent.empty(),"mismatched dimensions");
  verify({11},1,1,1);verify(std::vector<uint8_t>(18,77),1,18,9);
  verify(std::vector<uint8_t>(63,42),7,9,123);
  std::vector<uint8_t> bowl(49,80);for(int y=1;y<6;++y)for(int x=1;x<6;++x)bowl[y*7+x]=1;
  bowl[3*7]=19;verify(bowl,7,7,3);
  for(uint32_t seed=0;seed<50;++seed){
    std::vector<uint8_t> z(99);for(unsigned i=0;i<z.size();++i)z[i]=uint8_t(mix(i+seed*437u));
    verify(z,11,9,seed);
  }
  using clock=std::chrono::steady_clock;
  int changed=0;double legacyMs=0,wsMs=0,tickMs=0;
  for(int b=0;b<BIOME_COUNT;++b)for(int k=0;k<3;++k)for(int isl=0;isl<2;++isl){
    // Heap allocation is deliberate on Windows, where default stack is 1 MB.
    auto a=std::make_unique<World>(),c=std::make_unique<World>(),d=std::make_unique<World>();
    Rng ra(1000+k*347),rc(1000+k*347),rd(1000+k*347);
    a->island=c->island=d->island=bool(isl);c->watersheds=d->watersheds=true;
    auto t=clock::now();seedWorld(*a,ra,Biome(b));auto u=clock::now();seedWorld(*c,rc,Biome(b));auto v=clock::now();
    seedWorld(*d,rd,Biome(b));check(digest(*c,rc)==digest(*d,rd),"integrated world seed deterministic");
    bool supported=!isl&&b!=CITY&&b!=SKY&&b!=OCEAN;
    if(!supported)check(digest(*a,ra)==digest(*c,rc),"unsupported worlds exact legacy fallback");
    else {
      changed+=digest(*a,ra)!=digest(*c,rc);
      legacyMs+=std::chrono::duration<double,std::milli>(u-t).count();
      wsMs+=std::chrono::duration<double,std::milli>(v-u).count();
      for(auto p:c->springs)check(p.first>=0&&p.first<W&&p.second>=0&&p.second<H,"spring coordinates valid");
      std::string banner;auto start=clock::now();
      for(int tick=0;tick<16;++tick){step(*c,rc,banner,tick);g_stepEvents.clear();}
      tickMs+=std::chrono::duration<double,std::milli>(clock::now()-start).count();
      for(int y=0;y<H;++y)for(int x=0;x<W;++x)check(c->water[y][x]<=7,"dynamic water stays bounded");
    }
  }
  check(changed==18,"all 18 supported seed paths exercised");
  std::printf("PASS watershed topology, oracle (54 maps), deterministic integration, exact fallback. %dx%d: mean seed legacy %.3f ms; watershed %.3f ms; opt-in tick %.3f ms.\n",W,H,legacyMs/18,wsMs/18,tickMs/(18*16));
}
