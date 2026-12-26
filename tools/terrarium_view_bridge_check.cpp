#include "TerrariumShared.hpp"
#include <future>
#include <cstdio>
#include <cstdlib>
#include <chrono>
static void check(bool ok,const char* what){if(!ok){std::fprintf(stderr,"FAIL: %s\n",what);std::exit(1);}}
int main(){
 TerrariumViewBridge view(32);
 std::vector<uint32_t> local1(32),local2(32);uint32_t s1=0,s2=0;
 auto draw=[](auto& pixels){std::fill(pixels.begin(),pixels.end(),42u);};
 check(view.tryPublish(draw,1,2,3),"first publish");
 check(view.copyIfNew(local1,s1)&&view.copyIfNew(local2,s2)&&local1==local2&&local1.front()==42,"independent editor copies");
 check(!view.copyIfNew(local1,s1),"no redundant copy");
 std::unique_lock<std::mutex> editorLock(view.mutex);
 auto dsp=std::async(std::launch::async,[&]{return view.tryPublish(draw,4,5,6);});
 bool completed=dsp.wait_for(std::chrono::milliseconds(250))==std::future_status::ready;
 editorLock.unlock();
 check(completed&&!dsp.get(),"DSP skips rather than waits on editor");
 check(view.sequence.load()==1&&view.tick.load()==1,"failed publish retains coherent state");
 check(view.tryPublish([](auto& p){std::fill(p.begin(),p.end(),7u);},4,5,6),"resume after editor contention");
 check(view.copyIfNew(local1,s1)&&view.copyIfNew(local2,s2)&&local1.front()==7&&local2.front()==7,"both viewers recover");
 // A slow render may take tens of milliseconds; its drawing phase must
 // not own the editor's read lock. Prove the prior complete frame remains
 // available while the writer is deliberately held mid-draw.
 std::promise<void> started,finish;
 auto startSignal=started.get_future(),finishSignal=finish.get_future();
 auto producer=std::async(std::launch::async,[&]{
   return view.tryPublish([&](auto& p){
     started.set_value();finishSignal.wait();std::fill(p.begin(),p.end(),11u);
   },7,8,9);
 });
 startSignal.wait();
 std::vector<uint32_t> oldFrame(32);uint32_t oldSeen=0;
 auto reader=std::async(std::launch::async,[&]{return view.copyIfNew(oldFrame,oldSeen);});
 const bool readerReady=reader.wait_for(std::chrono::milliseconds(500))==std::future_status::ready;
 auto another=std::async(std::launch::async,[&]{return view.tryPublish(draw,11,12,13);});
 const bool writerReady=another.wait_for(std::chrono::milliseconds(500))==std::future_status::ready;
 finish.set_value();
 const bool published=producer.get();
 const bool copied=reader.get();
 check(readerReady&&copied&&oldFrame.front()==7,"editor can read old complete frame during slow draw");
 check(writerReady&&!another.get(),"competing producer never waits for active draw");
 check(published&&view.copyIfNew(oldFrame,oldSeen)&&oldFrame.front()==11,"next complete frame published");

 auto a=view.registerDsp();
 check(a!=0&&view.displayOwner()==a,"one DSP owner");
 check(view.tryPublish(draw,1,0,0,a)&&view.copyIfNew(local1,s1,a),"owner can publish and copy");
 auto b=view.registerDsp();
 check(b!=a&&view.displayOwner()==0,"ambiguous owners hidden");
 check(!view.tryPublish(draw,2,0,0,a)&&!view.tryPublish(draw,2,0,0,b),"both DSPs skip ambiguous editor");
 view.unregisterDsp(a);
 check(view.displayOwner()==b,"surviving owner");
 s2=0;
 check(!view.copyIfNew(local2,s2,b),"reject previous owner's last frame");
 check(!view.tryPublish(draw,3,0,0,a),"stale publisher rejected");
 check(view.tryPublish([](auto& p){std::fill(p.begin(),p.end(),9u);},3,0,0,b)&&
       view.copyIfNew(local2,s2,b)&&local2.front()==9,"survivor publishes its own frame");
 view.unregisterDsp(b);
 check(view.displayOwner()==0&&!view.tryPublish(draw,4,0,0,b),"destroyed owner invalidated");
 std::puts("PASS nonblocking DSP handoff: contention, independent viewers, unambiguous instance ownership.");
}
