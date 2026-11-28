#include "client/modules/combat/hit_feedback.hpp"
#include <mmsystem.h>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

namespace client_gui::hit_feedback {
namespace {
struct Clip { WAVEFORMATEX format{}; std::vector<unsigned char> pcm; };
std::shared_ptr<const Clip> decode(std::vector<unsigned char> wav,float percent) {
    if(!adjust_volume(wav,percent))return {};
    auto clip=std::make_shared<Clip>();
    for(size_t p=12;p+8<=wav.size();) {
        uint32_t n{};std::memcpy(&n,wav.data()+p+4,4);
        if(n>wav.size()-p-8)return {};
        if(!std::memcmp(wav.data()+p,"fmt ",4)) {
            if(n<16)return {};
            std::memcpy(&clip->format,wav.data()+p+8,16);
        }
        if(!std::memcmp(wav.data()+p,"data",4))
            clip->pcm.assign(wav.begin()+p+8,wav.begin()+p+8+n);
        p+=8+size_t(n)+(n&1);
    }
    const auto& f=clip->format;
    if(f.wFormatTag!=WAVE_FORMAT_PCM||f.wBitsPerSample!=16||!f.nChannels||f.nChannels>2||
       f.nSamplesPerSec<8000||f.nSamplesPerSec>192000||f.nBlockAlign!=f.nChannels*2||
       f.nAvgBytesPerSec!=f.nSamplesPerSec*f.nBlockAlign||clip->pcm.empty()||
       clip->pcm.size()%f.nBlockAlign)return {};
    return clip;
}
struct Voice {
    HWAVEOUT device{};WAVEHDR header{};std::shared_ptr<const Clip> clip;
    ~Voice(){if(device){waveOutUnprepareHeader(device,&header,sizeof(header));waveOutClose(device);}}
};
class Playback {
    std::mutex mutex;std::condition_variable wake;
    std::deque<std::shared_ptr<const Clip>> pending;
    std::vector<std::unique_ptr<Voice>> voices;
    std::thread worker;bool stopping=false;
    std::atomic<unsigned> active{0},completed{0};
    void run() {
        for(;;) {
            std::deque<std::shared_ptr<const Clip>> requests;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait_for(lock,std::chrono::milliseconds(10),[&]{return stopping||!pending.empty();});
                if(stopping)break;
                requests.swap(pending);
            }
            // A new hit never resets, reuses or frees an active playback buffer.
            for(auto it=voices.begin();it!=voices.end();) {
                if((*it)->header.dwFlags&WHDR_DONE){it=voices.erase(it);--active;++completed;}
                else ++it;
            }
            for(auto& clip:requests) {
                if(voices.size()>=128){++play_failures;continue;}
                auto voice=std::make_unique<Voice>();voice->clip=std::move(clip);
                auto format=voice->clip->format;
                if(waveOutOpen(&voice->device,WAVE_MAPPER,&format,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){++play_failures;continue;}
                voice->header.lpData=reinterpret_cast<LPSTR>(const_cast<unsigned char*>(voice->clip->pcm.data()));
                voice->header.dwBufferLength=static_cast<DWORD>(voice->clip->pcm.size());
                if(waveOutPrepareHeader(voice->device,&voice->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR||
                   waveOutWrite(voice->device,&voice->header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR){++play_failures;continue;}
                voices.push_back(std::move(voice));++active;
            }
        }
        // Reset is reserved for client shutdown, never for a subsequent hit.
        for(auto& voice:voices)waveOutReset(voice->device);
        voices.clear();active.store(0);
    }
public:
    ~Playback(){stop();}
    bool enqueue(std::shared_ptr<const Clip> clip) {
        if(!clip)return false;
        std::lock_guard<std::mutex> lock(mutex);
        if(stopping||pending.size()>=128)return false;
        if(!worker.joinable())worker=std::thread([this]{run();});
        pending.push_back(std::move(clip));wake.notify_one();return true;
    }
    void stop() {
        {std::lock_guard<std::mutex> lock(mutex);stopping=true;pending.clear();wake.notify_one();}
        if(worker.joinable())worker.join();
        {std::lock_guard<std::mutex> lock(mutex);stopping=false;}
    }
    unsigned count()const{return active.load();}
    unsigned done()const{return completed.load();}
};
Playback& playback(){static Playback instance;return instance;}
struct CachedSound { std::wstring path;std::filesystem::file_time_type modified{};float gain=-1;std::shared_ptr<const Clip> clip; };
std::mutex cache_mutex;
CachedSound cache[sound_count];
}
bool preview() {
    const int selected=sound;
    if(selected<0||selected>=sound_count)return false;
    const float gain=std::isfinite(volume)?std::clamp(volume,0.f,100.f):0.f;
    try {
        auto path=weaver::assets::find(std::wstring(L"sounds/hits/")+sounds[selected]);
        if(path.empty())return false;
        std::lock_guard<std::mutex> lock(cache_mutex);
        auto modified=std::filesystem::last_write_time(path);
        auto& entry=cache[selected];
        if(!entry.clip||entry.path!=path||entry.modified!=modified||entry.gain!=gain) {
            std::ifstream file(std::filesystem::path(path),std::ios::binary|std::ios::ate);
            if(!file)return false;
            auto size=file.tellg();if(size<12||size>8*1024*1024)return false;file.seekg(0);
            std::vector<unsigned char> wav(static_cast<size_t>(size));
            if(!file.read(reinterpret_cast<char*>(wav.data()),size))return false;
            auto clip=decode(std::move(wav),gain);if(!clip)return false;
            entry={path,modified,gain,std::move(clip)};
        }
        return playback().enqueue(entry.clip);
    }catch(...){return false;}
}
bool detail::play_wav(std::vector<unsigned char> wav,float percent){return playback().enqueue(decode(std::move(wav),percent));}
void shutdown(){playback().stop();std::lock_guard<std::mutex> lock(cache_mutex);for(auto& entry:cache)entry={};}
unsigned active_sounds(){return playback().count();}
unsigned completed_sounds(){return playback().done();}
}
