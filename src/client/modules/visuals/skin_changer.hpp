#pragma once
#include "client/modules/visuals/skin_catalog.hpp"
#include "client/modules/visuals/skin_legacy_catalog.hpp"
#include <map>
#include "client/render/assets.hpp"
#include "client/ui/Menu/guiState.hpp"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <algorithm>
#include <stdexcept>
namespace client_gui::skins {
inline bool enabled=false,initialized=false;
inline int weapon=0;
inline std::vector<int> selected(catalog.size(),0);
inline std::string message="Выбери скины и нажми Применить";
inline std::filesystem::path pack_path(){
 wchar_t buffer[32768]{};DWORD n=GetEnvironmentVariableW(L"APPDATA",buffer,32768);
 if(!n||n>=32768)throw std::runtime_error("APPDATA unavailable");
 return std::filesystem::path(buffer)/L"rustme-launcher/profiles/prod-b/resourcepacks/WeaverSkins";
}
inline void initialize(){
 if(initialized)return;initialized=true;
 auto config=detail::config_file.parent_path()/L"skins.cfg";std::ifstream file(config);std::string name,variant;
 while(file>>name>>variant){for(size_t i=0;i<catalog.size();++i)if(catalog[i].name==name){auto& v=catalog[i].variants;auto found=std::find(v.begin(),v.end(),variant);if(found!=v.end())selected[i]=int(found-v.begin());}}

}
inline std::vector<const char*> weapon_names(){std::vector<const char*> out;for(const auto& w:catalog)out.push_back(w.name.c_str());return out;}
inline std::vector<const char*> variant_names(size_t i){std::vector<const char*> out;for(const auto& v:catalog.at(i).variants)out.push_back(v=="default"?"Стандартный":v.c_str());return out;}
inline void save(){
 if(detail::config_file.empty())return;
 auto path=detail::config_file.parent_path()/L"skins.cfg";std::ofstream out(path);
 for(size_t i=0;i<catalog.size();++i){auto& w=catalog[i];int n=std::clamp(selected[i],0,int(w.variants.size()-1));out<<w.name<<' '<<w.variants[n]<<'\n';}
 if(!out)throw std::runtime_error("Cannot save skin selections");
}
inline void atomic_copy(const std::filesystem::path& source,const std::filesystem::path& target){
 std::filesystem::create_directories(target.parent_path());auto temporary=target;temporary+=L".pending";
 std::filesystem::copy_file(source,temporary,std::filesystem::copy_options::overwrite_existing);
 if(!MoveFileExW(temporary.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Cannot commit skin resource");
}
inline void apply_to(const std::filesystem::path& root){
 try{
  auto metadata=weaver::assets::find(L"skins/pack.mcmeta");if(metadata.empty())throw std::runtime_error("Skin assets missing");
  // Validate every source before changing any model in the pack.
  std::vector<std::filesystem::path> sources(catalog.size());
  for(size_t i=0;i<catalog.size();++i){auto& w=catalog[i];selected[i]=std::clamp(selected[i],0,int(w.variants.size()-1));
   if(enabled&&selected[i]){std::string relative="skins/models/"+w.name+"/"+w.variants[selected[i]]+".glb";sources[i]=weaver::assets::find(std::wstring(relative.begin(),relative.end()));if(sources[i].empty())throw std::runtime_error("Selected model missing");}
  }
  std::map<std::string,std::filesystem::path> legacy;
  for(const auto& item:legacy_catalog){legacy.try_emplace(item.target);if(enabled&&selected[item.weapon]==int(item.variant)){
    std::string relative=item.source;auto source=weaver::assets::find(std::wstring(relative.begin(),relative.end()));if(source.empty())throw std::runtime_error("Legacy model missing");legacy[item.target]=source;
  }}
  atomic_copy(metadata,root/L"pack.mcmeta");unsigned changes=0;
  for(size_t i=0;i<catalog.size();++i){
   auto target=root/L"assets/minecraft/models/weapons"/catalog[i].name/L"default.glb";
   if(!sources[i].empty()){atomic_copy(sources[i],target);++changes;}
   else if(std::filesystem::is_regular_file(target))std::filesystem::remove(target);
  }
  for(const auto& item:legacy){auto target=root/item.first;if(item.second.empty()){if(std::filesystem::is_regular_file(target))std::filesystem::remove(target);}else atomic_copy(item.second,target);}
  save();message=changes?"Ресурсы готовы: WeaverSkins сверху, затем F3+T":"Стандартные модели восстановлены. Нажми F3+T";
 }catch(const std::exception& e){message=std::string("Ошибка: ")+e.what();}
}
inline void apply(){try{apply_to(pack_path());}catch(const std::exception& e){message=e.what();}}
inline void restore(){enabled=false;apply();}
}
