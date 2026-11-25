#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/visuals/item_icons.hpp"
#include "client/render/assets.hpp"
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <sstream>
#include <cstdint>
#include <atomic>
#include <cmath>
#include <vector>
#include <unordered_set>
namespace client_gui::items {
namespace {
std::unordered_map<std::string,Icon> table;
std::unordered_map<std::string,Icon> snapshots;
std::unordered_set<GLuint> snapshot_atlases;
bool loaded=false;
ULONGLONG next_reload=0;
std::atomic<unsigned> registered_count{0};
std::unordered_map<std::string,std::string> localized_names;
bool names_loaded=false;
void snapshot_atlas(GLuint atlas,int width,int height){
    if(snapshot_atlases.count(atlas)||width<1||height<1||width>4096||height>4096)return;
    using BindBuffer=void(APIENTRY*)(GLenum,GLuint);
    auto bind_buffer=reinterpret_cast<BindBuffer>(wglGetProcAddress("glBindBuffer"));
    GLint previous=0,pack=0,unpack=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);glGetIntegerv(0x88ED,&pack);glGetIntegerv(0x88EF,&unpack);
    if((pack||unpack)&&!bind_buffer)return;
    struct Restore{
        GLint previous,pack,unpack;BindBuffer bind_buffer;
        ~Restore(){glBindTexture(GL_TEXTURE_2D,previous);glPopClientAttrib();if(bind_buffer){bind_buffer(0x88EB,pack);bind_buffer(0x88EC,unpack);}}
    };
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);Restore restore{previous,pack,unpack,bind_buffer};
    if(bind_buffer){bind_buffer(0x88EB,0);bind_buffer(0x88EC,0);}
    glPixelStorei(GL_PACK_ALIGNMENT,1);glPixelStorei(GL_PACK_ROW_LENGTH,0);glPixelStorei(GL_PACK_SKIP_ROWS,0);glPixelStorei(GL_PACK_SKIP_PIXELS,0);
    glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);
    std::vector<unsigned char> pixels(size_t(width)*height*4);
    glBindTexture(GL_TEXTURE_2D,atlas);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    for(const auto& row:table){
        const auto& source=row.second;if(source.atlas!=atlas||snapshots.count(row.first))continue;
        int left=int(std::round(source.u0*width)),top=int(std::round(source.v0*height));
        int right=int(std::round(source.u1*width)),bottom=int(std::round(source.v1*height));
        int w=right-left,h=bottom-top;if(left<0||top<0||right>width||bottom>height||w<1||h<1||w>2048||h>2048)continue;
        std::vector<unsigned char> cropped(size_t(w)*h*4);
        bool visible=false;
        for(int y=0;y<h;++y){
            auto src=pixels.data()+(size_t(top+y)*width+left)*4;
            std::memcpy(cropped.data()+size_t(y)*w*4,src,size_t(w)*4);
            for(int x=0;x<w;++x)visible|=src[x*4+3]>0;
        }
        if(!visible)continue;
        GLuint texture=0;glGenTextures(1,&texture);if(!texture)continue;glBindTexture(GL_TEXTURE_2D,texture);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,0x812F);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,0x812F);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,cropped.data());
        snapshots.emplace(row.first,Icon{texture,0,0,1,1});
    }
    snapshot_atlases.insert(atlas);
}
void load_names(){
    names_loaded=true;
    auto path=weaver::assets::find(L"lang/items_ru.tsv");if(path.empty())return;
    std::ifstream file(std::filesystem::path(path),std::ios::binary);
    std::string line;
    while(std::getline(file,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        auto tab=line.find('\t');
        if(tab==std::string::npos||tab==0||tab>64||line.size()>512)continue;
        auto id=line.substr(0,tab),name=line.substr(tab+1);
        if(!name.empty()&&localized_names.size()<8192)localized_names.emplace(std::move(id),std::move(name));
    }
}

// Карту "имя иконки -> страница атласа и UV" снимает биндер один раз за запуск игры:
// в ресурсах игры иконки зашифрованы, а в памяти уже сшиты в атласы, поэтому
// рисуем прямо из текстур игры. Формат: заголовок, затем строки "имя атлас u0 v0 u1 v1".
void load() {
    loaded=true;
    table.clear();registered_count.store(0);
    HMODULE self{};
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&load),&self);
    std::wstring module(32768,0);
    module.resize(GetModuleFileNameW(self,module.data(),static_cast<DWORD>(module.size())));
    if(module.empty())return;
    std::ifstream file(std::filesystem::path(module).parent_path()/L"icons.txt");
    if(!file)return;
    std::string header;
    if(!std::getline(file,header))return;
    std::istringstream info(header);std::string magic;unsigned version=0;DWORD pid=0;uint64_t ticks=0;
    if(!(info>>magic>>version>>pid>>ticks)||magic!="WEAVER_ICONS"||version!=2||pid!=GetCurrentProcessId())return;
    FILETIME created{},exited{},kernel{},user{};
    if(!GetProcessTimes(GetCurrentProcess(),&created,&exited,&kernel,&user))return;
    ULARGE_INTEGER time{};time.LowPart=created.dwLowDateTime;time.HighPart=created.dwHighDateTime;
    if(time.QuadPart+504911232000000000ULL!=ticks)return;
    std::string name;unsigned atlas=0;Icon icon;
    while(file>>name>>atlas>>icon.u0>>icon.v0>>icon.u1>>icon.v1) {
        if(name.empty()||name.size()>64||!atlas)continue;
        if(!(icon.u0>=0&&icon.u1<=1&&icon.v0>=0&&icon.v1<=1&&icon.u1>icon.u0&&icon.v1>icon.v0))continue;
        icon.atlas=static_cast<GLuint>(atlas);
        if(table.size()<4096)table.emplace(name,icon);
    }
    registered_count.store(static_cast<unsigned>(table.size()));

}
}

const Icon* find(const std::string& name) {
    auto snapshot=snapshots.find(name);
    if(snapshot!=snapshots.end())return &snapshot->second;
    auto now=GetTickCount64();
    if(!loaded||now>=next_reload){next_reload=now+5000;load();}
    auto found=table.find(name);
    if(found==table.end()||!glIsTexture(found->second.atlas))return nullptr;
    // Never render an invalid/deleted atlas as a white or unrelated rectangle.
    GLint previous=0,width=0,height=0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&previous);
    glBindTexture(GL_TEXTURE_2D,found->second.atlas);
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);
    glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&height);
    glBindTexture(GL_TEXTURE_2D,previous);
    auto& icon=found->second;
    if(width<=0||height<=0||(icon.u1-icon.u0)*width<1||(icon.v1-icon.v0)*height<1)return nullptr;
    snapshot_atlas(icon.atlas,width,height);
    snapshot=snapshots.find(name);
    return snapshot==snapshots.end()?nullptr:&snapshot->second;
}

std::string display_name(const std::string& identifier){
    if(identifier.empty()||identifier.size()>64)return {};
    std::string result;bool capital=true;
    for(unsigned char c:identifier){
        if(c=='_'){result+=' ';capital=true;continue;}
        if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')))return {};
        result+=capital&&c>='a'&&c<='z'?char(c-'a'+'A'):char(c);capital=false;
    }
    if(!names_loaded)load_names();
    auto localized=localized_names.find(identifier);
    return localized==localized_names.end()?result:localized->second;
}
unsigned registered(){return registered_count.load();}
void release() { for(const auto& row:snapshots)glDeleteTextures(1,&row.second.atlas);snapshots.clear();snapshot_atlases.clear();table.clear();loaded=false;next_reload=0;registered_count.store(0);localized_names.clear();names_loaded=false; }
}
