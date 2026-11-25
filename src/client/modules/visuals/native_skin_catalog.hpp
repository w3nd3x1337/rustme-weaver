#pragma once
#include <vector>
#include <string>
namespace client_gui::native_skins {
struct ImagePair {unsigned slot,source,target;};
struct Variant {const char* weapon;const char* name;std::vector<ImagePair> images;};
inline const std::vector<Variant> variants{
 {"assault_rifle","black_gold",{{0,30024,30027},{1,30025,30026}}},
 {"assault_rifle","heat_seeker",{{0,30024,30028},{1,30025,30026}}},
 {"assault_rifle","rainbow_pony",{{0,30024,30029},{1,30025,30026}}},
 {"assault_rifle","beta",{{0,30024,30030},{1,30025,30026}}},
 {"assault_rifle","festive_fighter",{{0,30024,30031},{1,30025,30026}}},
 {"assault_rifle","raptor",{{0,30024,30032},{1,30025,30026}}},
 {"assault_rifle","recycler",{{0,30024,30033},{1,30025,30026}}},
 {"assault_rifle","t_bone",{{0,30024,30034},{1,30025,30026}}},
 {"assault_rifle","toxic",{{0,30024,30035},{1,30025,30026}}},
 {"assault_rifle","vaybae",{{0,30024,30036},{1,30025,30026}}},
 {"assault_rifle","year_of_the_rabbit",{{0,30024,30037},{1,30025,30026}}},
 {"bow","a1dan8992",{{1,30000,30001}}},
 {"bow","bownana",{{1,30000,30002}}},
 {"crossbow","gold_spirit",{{0,30003,30004}}},
 {"hmlmg","training",{{0,30005,30006}}},
 {"m39","veridian",{{0,30007,30008}}},
 {"python_revolver","blackout",{{2,30009,30010}}},
 {"revolver","frostbitten",{{1,30011,30012}}},
 {"rocket_launcher","aircraft_parts",{{1,30013,30014}}},
 {"rocket_launcher","carrot",{{1,30013,30015}}},
 {"rocket_launcher","knock_knock",{{1,30013,30016}}},
 {"semi_auto_rifle","berserker",{{0,30017,30018}}},
 {"sks","thundergold",{{1,30019,30020}}},
 {"sks","training",{{1,30019,30021}}},
 {"thompson","mk_ultra",{{0,30022,30023}}},
};
struct Weapon {std::string name;std::vector<std::string> variants;};
inline const std::vector<Weapon> catalog{
 {"assault_rifle",{"default","black_gold","heat_seeker","rainbow_pony","beta","festive_fighter","raptor","recycler","t_bone","toxic","vaybae","year_of_the_rabbit"}},
 {"bow",{"default","a1dan8992","bownana"}},
 {"crossbow",{"default","gold_spirit"}},
 {"hmlmg",{"default","training"}},
 {"m39",{"default","veridian"}},
 {"python_revolver",{"default","blackout"}},
 {"revolver",{"default","frostbitten"}},
 {"rocket_launcher",{"default","aircraft_parts","carrot","knock_knock"}},
 {"semi_auto_rifle",{"default","berserker"}},
 {"sks",{"default","thundergold","training"}},
 {"thompson",{"default","mk_ultra"}},
};
}
