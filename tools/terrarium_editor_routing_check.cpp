#include "TerrariumShared.hpp"
#include "terrarium_pixelview.hpp"
#include <cstdlib>
#include <iostream>
#include <thread>
static void require(bool ok,const char* why){
 if(!ok){std::cerr<<"FAIL editor routing: "<<why<<'\n';std::exit(1);}
}
struct Vat {
 TerrariumCoreState core;
#ifndef TERRARIUM_BASELINE_SHARED_PIXEL_CACHE
 PixelviewCacheState cache;
#endif
 World world;
 Rng rng{0xEED731u};
 std::shared_ptr<TerrariumInstanceView> view=std::make_shared<TerrariumInstanceView>((size_t)W*H);
 TerrariumEditorLease editor{view};
 std::vector<uint32_t> local=std::vector<uint32_t>((size_t)W*H);
 uint32_t seen=0;
 int tick=0;
 std::string banner;
 explicit Vat(Biome biome){
   TerrariumCoreScope scope(core);seedWorld(world,rng,biome);
#ifndef TERRARIUM_BASELINE_SHARED_PIXEL_CACHE
   cache.prepare();
#endif
 }
 uint64_t draw(double phase){
   TerrariumCoreScope scope(core);
#ifndef TERRARIUM_BASELINE_SHARED_PIXEL_CACHE
   PixelviewCacheScope pixels(cache);
#endif
   step(world,rng,banner,tick);tick=wrapTick(tick+1);
   require(view->frames.tryPublish([&](auto& px){
     for(int y=0;y<H;++y)for(int x=0;x<W;++x){
       auto c=pixelviewCellColor(world,x,y,tick,phase);
       px[(size_t)y*W+x]=uint32_t(c.r)|(uint32_t(c.g)<<8)|(uint32_t(c.b)<<16)|0xFF000000u;
     }
   },tick,int(world.biome),int(world.weather.state)),"render published");
   require(editor.copyIfNew(local,seen),"editor retrieves its own frame");
   uint64_t digest=14695981039346656037ull;
   for(auto px:local){digest^=px;digest*=1099511628211ull;}
   return digest;
 }
};
using Digests=std::vector<uint64_t>;
constexpr int frames=5;
static Digests solo(Biome biome,double phase){
 Vat v(biome);Digests result;
 for(int i=0;i<frames;++i)result.push_back(v.draw(phase+.2*i));
 return result;
}
static void check(Biome biome){
 // Same seed but distinct visual time: shared traffic/marine caches
 // historically advanced backwards whenever hosts alternated instruments.
 const auto expectedA=solo(biome,1.0),expectedB=solo(biome,4.0);
 require(expectedA!=expectedB,"fixtures contain distinct moving worlds");
 Vat a(biome),b(biome);Digests actualA,actualB;
 for(int i=0;i<frames;++i){actualA.push_back(a.draw(1.0+.2*i));actualB.push_back(b.draw(4.0+.2*i));}
 require(actualA==expectedA&&actualB==expectedB,"interleaved pixel digest changed");
#ifndef TERRARIUM_BASELINE_SHARED_PIXEL_CACHE
 Vat c(biome),d(biome);Digests concurrentA,concurrentB;
 std::thread worker([&]{for(int i=0;i<frames;++i)concurrentB.push_back(d.draw(4.0+.2*i));});
 for(int i=0;i<frames;++i)concurrentA.push_back(c.draw(1.0+.2*i));
 worker.join();
 require(concurrentA==expectedA&&concurrentB==expectedB,"concurrent pixel digest changed");
 Vat e(biome);Digests migrated;
 std::thread first([&]{for(int i=0;i<2;++i)migrated.push_back(e.draw(1.0+.2*i));});
 first.join();
 for(int i=2;i<frames;++i)migrated.push_back(e.draw(1.0+.2*i));
 require(migrated==expectedA,"migrated renderer lost history");
#endif
 std::cout<<"PASS editor pixel digest biome "<<int(biome)<<'\n';
}
int main(){
 auto a=std::make_shared<TerrariumInstanceView>(4),b=std::make_shared<TerrariumInstanceView>(4);
 TerrariumEditorLease first(a),second(a),other(b),unavailable;
 require(a->frames.viewers.load()==2&&b->frames.viewers.load()==1&&!unavailable.alive(),"viewer binding");
 std::vector<uint32_t> p(4),q(4),r(4);uint32_t i=0,j=0,k=0;
 require(a->frames.tryPublish([](auto& px){std::fill(px.begin(),px.end(),1u);},1,0,0),"first frame");
 require(b->frames.tryPublish([](auto& px){std::fill(px.begin(),px.end(),2u);},2,0,0),"second frame");
 require(first.copyIfNew(p,i)&&second.copyIfNew(q,j)&&other.copyIfNew(r,k)&&p==q&&p.front()==1&&r.front()==2,"independent windows");
 a->producerAlive.store(false,std::memory_order_release);a.reset();
 require(!first.alive()&&!second.alive()&&other.alive(),"retained view safe after producer destruction");
 require(!first.copyIfNew(p,i)&&!unavailable.copyIfNew(p,i),"unavailable editor does not guess");
 check(CITY);check(OCEAN);check(SKY);
 std::cout<<"PASS instance editor lifetime and exact renderer isolation\n";
}
