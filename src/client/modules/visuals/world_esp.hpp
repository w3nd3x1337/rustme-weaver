#pragma once
#include <string>
#include <string_view>
#include <cmath>
namespace client_gui::world_esp {
enum class Kind {Unknown,Corpse,LootBag,Cupboard,Chest,Item};
inline bool enabled=false,corpses=true,bags=true,cupboards=true,chests=true,items=true;
inline float distance=150;
inline Kind classify(std::string_view id){
 if(id=="player_corpse"||id=="corpse")return Kind::Corpse;
 if(id=="loot_bag"||id=="item_drop_backpack"||id=="large_loot_bag"||id=="small_loot_bag")return Kind::LootBag;
 if(id=="tool_cupboard"||id=="cupboard")return Kind::Cupboard;
 if(id=="wooden_box"||id=="large_wooden_box"||id=="wood_box"||id=="large_wood_box"||id=="rust_chest")return Kind::Chest;
 return Kind::Unknown;
}
inline bool visible(Kind k){return k==Kind::Corpse?corpses:k==Kind::LootBag?bags:k==Kind::Cupboard?cupboards:k==Kind::Chest?chests:k==Kind::Item?items:false;}
inline const char* label(Kind k){return k==Kind::Corpse?"Труп игрока":k==Kind::LootBag?"Мешочек":k==Kind::Cupboard?"Шкаф":k==Kind::Chest?"Сундук":"";}
}
