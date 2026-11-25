#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/visuals/native_skins.hpp"
#include "client/modules/visuals/skin_bundle.hpp"
#include "client/ui/Menu/guiState.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <unordered_map>
#include <map>
#include <fstream>
#include <algorithm>
namespace client_gui::native_skins {
namespace {
std::unordered_map<unsigned,Image> images;
struct Mip {GLint level{},width{},height{};std::vector<unsigned char> pixels;};
struct Texture {GLuint source{},target{};unsigned source_resource{},target_resource{};ULONGLONG verified{};std::vector<Mip> original,replacement;};
std::vector<Texture> textures;
std::unordered_map<GLuint,GLuint> replacements;
struct Bound {GLuint source{},target{};};
std::map<GLint,Bound> touched;
std::vector<std::pair<GLuint,GLuint>> changed;
bool pass=false,initialized=false;
HGLRC context=nullptr;
using ActiveTexture=void(APIENTRY*)(GLenum);using BindBuffer=void(APIENTRY*)(GLenum,GLuint);using GenerateMipmap=void(APIENTRY*)(GLenum);
ActiveTexture active_texture=nullptr;
constexpr GLenum active_enum=0x84E0;
std::uint64_t hash(const std::vector<unsigned char>& bytes){std::uint64_t h=14695981039346656037ull;for(auto b:bytes){h^=b;h*=1099511628211ull;}return h;}
struct Pixels {
 GLint binding{},pack{},unpack{};BindBuffer bind{};
 bool valid=false;
 Pixels(){
  glGetIntegerv(GL_TEXTURE_BINDING_2D,&binding);glGetIntegerv(0x88ED,&pack);glGetIntegerv(0x88EF,&unpack);bind=reinterpret_cast<BindBuffer>(wglGetProcAddress("glBindBuffer"));if((pack||unpack)&&!bind)return;
  glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);if(bind){bind(0x88EB,0);bind(0x88EC,0);}
  glPixelStorei(GL_PACK_ALIGNMENT,1);glPixelStorei(GL_PACK_ROW_LENGTH,0);glPixelStorei(GL_PACK_SKIP_PIXELS,0);glPixelStorei(GL_PACK_SKIP_ROWS,0);
  glPixelStorei(GL_UNPACK_ALIGNMENT,1);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);glPixelStorei(GL_UNPACK_SKIP_PIXELS,0);glPixelStorei(GL_UNPACK_SKIP_ROWS,0);valid=true;
 }
 ~Pixels(){if(!valid)return;glBindTexture(GL_TEXTURE_2D,binding);glPopClientAttrib();if(bind){bind(0x88EB,pack);bind(0x88EC,unpack);}}
};
GLuint prepare(GLuint source,const ImagePair& pair){
 if(!source||!glIsTexture(source))return 0;
 auto src=image(pair.source),dst=image(pair.target);if(!src||!dst)return 0;
 for(auto& cached:textures)if(cached.source==source&&cached.source_resource==pair.source&&cached.target_resource==pair.target&&GetTickCount64()-cached.verified<1000&&glIsTexture(cached.target))return cached.target;
 Pixels pixels;if(!pixels.valid)return 0;
 glBindTexture(GL_TEXTURE_2D,source);GLint width=0,height=0,internal=0;glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_WIDTH,&width);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_HEIGHT,&height);glGetTexLevelParameteriv(GL_TEXTURE_2D,0,GL_TEXTURE_INTERNAL_FORMAT,&internal);
 if(width!=int(src->width)||height!=int(src->height)||width<1||height<1||dst->width!=src->width||dst->height!=src->height)return 0;
 std::vector<unsigned char> actual(size_t(width)*height*4);glGetTexImage(GL_TEXTURE_2D,0,GL_RGBA,GL_UNSIGNED_BYTE,actual.data());
 bool flip=false;auto original_hash=hash(actual);
 if(original_hash!=hash(src->pixels)){
  auto reversed=src->pixels;size_t stride=size_t(width)*4;
  for(int y=0;y<height;++y)std::copy_n(src->pixels.data()+size_t(y)*stride,stride,reversed.data()+size_t(height-1-y)*stride);
  if(original_hash!=hash(reversed)){mismatches.fetch_add(1);return 0;}flip=true;
 }
 for(auto& cached:textures)if(cached.source==source&&cached.source_resource==pair.source&&cached.target_resource==pair.target&&glIsTexture(cached.target)){cached.verified=GetTickCount64();return cached.target;}
 std::vector<Mip> original;
 for(int level=0;level<16;++level){GLint w=0,h=0;glGetTexLevelParameteriv(GL_TEXTURE_2D,level,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,level,GL_TEXTURE_HEIGHT,&h);if(w<=0||h<=0)break;Mip mip{level,w,h,std::vector<unsigned char>(size_t(w)*h*4)};glGetTexImage(GL_TEXTURE_2D,level,GL_RGBA,GL_UNSIGNED_BYTE,mip.pixels.data());original.push_back(std::move(mip));if(w==1&&h==1)break;}
 GLint min=0,mag=0,s=0,t=0;glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,&min);glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,&mag);glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,&s);glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,&t);
 auto data=dst->pixels;if(flip){size_t stride=size_t(dst->width)*4;for(unsigned y=0;y<dst->height;++y)std::copy_n(dst->pixels.data()+size_t(y)*stride,stride,data.data()+size_t(dst->height-1-y)*stride);}
 GLuint texture=0;glGenTextures(1,&texture);if(!texture)return 0;glBindTexture(GL_TEXTURE_2D,texture);
 auto mipmap=reinterpret_cast<GenerateMipmap>(wglGetProcAddress("glGenerateMipmap"));
 glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,mipmap?min:GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,mag);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,s);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,t);
 glTexImage2D(GL_TEXTURE_2D,0,(internal==0x8C41||internal==0x8C43)?0x8C43:0x8058,dst->width,dst->height,0,GL_RGBA,GL_UNSIGNED_BYTE,data.data());if(mipmap)mipmap(GL_TEXTURE_2D);
 std::vector<Mip> replacement;
 for(const auto& level:original){GLint w=0,h=0;glGetTexLevelParameteriv(GL_TEXTURE_2D,level.level,GL_TEXTURE_WIDTH,&w);glGetTexLevelParameteriv(GL_TEXTURE_2D,level.level,GL_TEXTURE_HEIGHT,&h);if(w!=level.width||h!=level.height){glDeleteTextures(1,&texture);return 0;}Mip mip{level.level,w,h,std::vector<unsigned char>(size_t(w)*h*4)};glGetTexImage(GL_TEXTURE_2D,level.level,GL_RGBA,GL_UNSIGNED_BYTE,mip.pixels.data());replacement.push_back(std::move(mip));}
 textures.push_back({source,texture,pair.source,pair.target,GetTickCount64(),std::move(original),std::move(replacement)});return texture;
}
}
const Image* image(unsigned resource){
 auto cached=images.find(resource);if(cached!=images.end())return &cached->second;
 auto bytes=skin_bundle::resource(resource);if(!skin_bundle::valid_png(bytes)||bytes.size>16*1024*1024)return nullptr;
 HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);struct Scope{bool own;~Scope(){if(own)CoUninitialize();}} scope{SUCCEEDED(init)};
 using Microsoft::WRL::ComPtr;ComPtr<IWICImagingFactory> factory;ComPtr<IWICStream> stream;ComPtr<IWICBitmapDecoder> decoder;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICFormatConverter> converter;
 if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||FAILED(factory->CreateStream(&stream))||FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data),DWORD(bytes.size)))||FAILED(factory->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnLoad,&decoder))||FAILED(decoder->GetFrame(0,&frame))||FAILED(factory->CreateFormatConverter(&converter))||FAILED(converter->Initialize(frame.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return nullptr;
 Image value;if(FAILED(converter->GetSize(&value.width,&value.height))||!value.width||!value.height||value.width>4096||value.height>4096)return nullptr;
 value.pixels.resize(size_t(value.width)*value.height*4);if(FAILED(converter->CopyPixels(nullptr,value.width*4,UINT(value.pixels.size()),value.pixels.data())))return nullptr;
 return &images.emplace(resource,std::move(value)).first->second;
}
std::vector<const char*> weapon_names(){std::vector<const char*> out;for(auto& w:catalog)out.push_back(w.name.c_str());return out;}
std::vector<const char*> variant_names(size_t i){std::vector<const char*> out;for(auto& v:catalog.at(i).variants)out.push_back(v=="default"?"Стандартный":v.c_str());return out;}
void initialize(){if(initialized)return;initialized=true;auto found=std::find_if(catalog.begin(),catalog.end(),[](const auto& w){return w.name=="assault_rifle";});if(found!=catalog.end()){weapon=int(found-catalog.begin());selected[weapon]=1;}
 if(!detail::config_file.empty()){std::ifstream file(detail::config_file.parent_path()/L"native-skins.cfg");std::string name,variant;while(file>>name>>variant){if(name=="enabled"){enabled=variant=="1";continue;}for(size_t i=0;i<catalog.size();++i)if(catalog[i].name==name){auto& v=catalog[i].variants;auto entry=std::find(v.begin(),v.end(),variant);if(entry!=v.end())selected[i]=int(entry-v.begin());}}}}
void save(){if(detail::config_file.empty())return;std::ofstream file(detail::config_file.parent_path()/L"native-skins.cfg");file<<"enabled "<<enabled<<'\n';for(size_t i=0;i<catalog.size();++i){int n=std::clamp(selected[i],0,int(catalog[i].variants.size()-1));file<<catalog[i].name<<' '<<catalog[i].variants[n]<<'\n';}}
void begin(const Target& target,bool allowed){
 end();ready.store(false);if(!enabled||!allowed||!wglGetCurrentContext())return;
 if(context&&context!=wglGetCurrentContext())return;context=wglGetCurrentContext();
 if(!active_texture)active_texture=reinterpret_cast<ActiveTexture>(wglGetProcAddress("glActiveTexture"));if(!active_texture)return;
 const Variant* chosen=nullptr;
 for(size_t i=0;i<catalog.size();++i)if(catalog[i].name==target.weapon&&selected[i]>0&&selected[i]<int(catalog[i].variants.size()))for(auto& v:variants)if(target.weapon==v.weapon&&catalog[i].variants[selected[i]]==v.name)chosen=&v;
 if(!chosen)return;
 // Prepare the full changed-material set before enabling any replacement.
 for(auto& pair:chosen->images){if(pair.slot>=target.textures.size()){replacements.clear();return;}auto source=target.textures[pair.slot];auto texture=prepare(source,pair);if(!texture){replacements.clear();return;}replacements[source]=texture;}
 pass=!replacements.empty();ready.store(pass);
 if(pass){Pixels pixels;if(!pixels.valid){pass=false;ready.store(false);replacements.clear();return;}
  for(const auto& pair:replacements)for(auto& entry:textures)if(entry.source==pair.first&&entry.target==pair.second){glBindTexture(GL_TEXTURE_2D,entry.source);for(auto& mip:entry.replacement)glTexSubImage2D(GL_TEXTURE_2D,mip.level,0,0,mip.width,mip.height,GL_RGBA,GL_UNSIGNED_BYTE,mip.pixels.data());changed.push_back({entry.source,entry.target});uploads.fetch_add(1);break;}
 }

 if(pass){GLint unit=0;glGetIntegerv(active_enum,&unit);for(int i=0;i<8;++i){active_texture(0x84C0+i);GLint bound=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);auto replacement=remap(GL_TEXTURE_2D,bound);if(replacement!=GLuint(bound))glBindTexture(GL_TEXTURE_2D,replacement);}active_texture(unit);}
}
GLuint remap(GLenum target,GLuint original){
 if(!pass||!enabled||target!=GL_TEXTURE_2D)return original;
 GLint unit=0;glGetIntegerv(active_enum,&unit);auto found=replacements.find(original);
 if(found==replacements.end()){touched.erase(unit);return original;}
 touched[unit]={original,found->second};bindings.fetch_add(1);return found->second;
}
void end(){
 if(!changed.empty()&&context==wglGetCurrentContext()){Pixels pixels;if(pixels.valid)for(auto& pair:changed)for(auto& entry:textures)if(entry.source==pair.first&&entry.target==pair.second&&glIsTexture(entry.source)){glBindTexture(GL_TEXTURE_2D,entry.source);for(auto& mip:entry.original)glTexSubImage2D(GL_TEXTURE_2D,mip.level,0,0,mip.width,mip.height,GL_RGBA,GL_UNSIGNED_BYTE,mip.pixels.data());restores.fetch_add(1);break;}}
 changed.clear();
 if(context&&context==wglGetCurrentContext()&&active_texture){GLint unit=0;glGetIntegerv(active_enum,&unit);for(auto& item:touched){active_texture(item.first);GLint bound=0;glGetIntegerv(GL_TEXTURE_BINDING_2D,&bound);if(GLuint(bound)==item.second.target)glBindTexture(GL_TEXTURE_2D,item.second.source);}active_texture(unit);}
 pass=false;touched.clear();replacements.clear();
}
void shutdown(){end();if(context==wglGetCurrentContext())for(auto& texture:textures)if(texture.target)glDeleteTextures(1,&texture.target);textures.clear();images.clear();context=nullptr;ready.store(false);}
}
