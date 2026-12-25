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
 std::puts("PASS nonblocking DSP handoff: UI lock held, callback completed within 250ms, two viewers recover.");
}
