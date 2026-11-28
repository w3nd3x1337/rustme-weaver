#include "client/modules/combat/hit_feedback.hpp"
#include <iostream>
#include <stdexcept>
using namespace client_gui::hit_feedback;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
template<class Predicate> bool wait_for(Predicate predicate,unsigned timeout){auto deadline=GetTickCount64()+timeout;while(!predicate()){if(GetTickCount64()>=deadline)return false;Sleep(5);}return true;}
std::vector<unsigned char> silent_wav(){
    constexpr unsigned bytes=22050*2; // One second, mono PCM16.
    std::vector<unsigned char> wav(44+bytes);
    auto put=[&](size_t p,uint32_t n,unsigned count){for(unsigned i=0;i<count;++i)wav[p+i]=static_cast<unsigned char>(n>>(i*8));};
    std::memcpy(wav.data(),"RIFF",4);put(4,36+bytes,4);std::memcpy(wav.data()+8,"WAVEfmt ",8);
    put(16,16,4);put(20,1,2);put(22,1,2);put(24,22050,4);put(28,44100,4);put(32,2,2);put(34,16,2);
    std::memcpy(wav.data()+36,"data",4);put(40,bytes,4);return wav;
}
int main(){
    try{
        auto wav=silent_wav();auto failures=play_failures.load(),completed=completed_sounds();
        require(!detail::play_wav({1,2,3},100),"Invalid WAV accepted");
        for(unsigned i=1;i<=3;++i){
            require(detail::play_wav(wav,70),"Playback rejected");
            require(wait_for([&]{return active_sounds()>=i||play_failures.load()!=failures;},1500),"Voice did not start");
            require(play_failures.load()==failures,"Audio device failed");
            Sleep(50);
        }
        require(active_sounds()==3,"A subsequent hit replaced an active sound");
        require(completed_sounds()==completed,"Sound ended before its full duration");
        require(wait_for([&]{return active_sounds()==0;},3500),"Playback never completed");
        require(completed_sounds()==completed+3,"Not all three sounds completed");
        require(detail::play_wav(wav,70),"Shutdown fixture rejected");
        require(wait_for([]{return active_sounds()==1;},1500),"Shutdown fixture did not start");
        shutdown();require(active_sounds()==0,"Shutdown leaked playback");
        require(detail::play_wav(wav,0),"Playback did not restart");
        require(wait_for([]{return active_sounds()==1;},1500),"Restart did not start");
        require(wait_for([]{return active_sounds()==0;},3500),"Restart never completed");
        shutdown();std::cout<<"PASS: three overlapping sounds completed; shutdown/restart; invalid WAV rejected\n";return 0;
    }catch(const std::exception& e){shutdown();std::cerr<<e.what()<<'\n';return 1;}
}
