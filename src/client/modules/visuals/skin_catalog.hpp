#pragma once
#include <vector>
#include <string>
namespace client_gui::skins {
struct Weapon {std::string name;std::vector<std::string> variants;};
inline const std::vector<Weapon> catalog{
    {"assault_rifle",{"default","beta","black_gold","festive_fighter","heat_seeker","rainbow_pony","raptor","recycler","toxic","t_bone","vaybae","year_of_the_rabbit"}},
    {"bolt_rifle",{"default","caution","chameleon"}},
    {"bow",{"default","a1dan8992","bownana","pumpkin_bow"}},
    {"crossbow",{"default","gold_spirit","rainbow_pony"}},
    {"double_barrel_shotgun",{"default","baguette","barrelnana","ghost_blaster","no_mercy","toy_blaster"}},
    {"eoka",{"default","candycane"}},
    {"hmlmg",{"default","training"}},
    {"l96",{"default","abyss","rainbow_pony","soulmate"}},
    {"lr300",{"default","heat_seeker"}},
    {"m249",{"default","popstar","rainbow_pony"}},
    {"m39",{"default","abyss","veridian"}},
    {"mp5",{"default","bombshell","fatalistic","heat_seeker","nuke_vibe","venomous"}},
    {"pipe_shotgun",{"default","pure_evil"}},
    {"pump_shotgun",{"default","rainbow_pony"}},
    {"python_revolver",{"default","blackout","heat_seeker"}},
    {"revolver",{"default","frostbitten","heat_seeker"}},
    {"rocket_launcher",{"default","aircraft_parts","black_ops","carrot","knock_knock","pixel","rainbow_pony","silithur"}},
    {"semi_auto_pistol",{"default","heat_seeker","pumpkin_hunter"}},
    {"semi_auto_rifle",{"default","berserker","chameleon","heat_seeker","lunar","rainbow_pony","slime_monster","workbench"}},
    {"sks",{"default","heat_seeker","thundergold","training"}},
    {"smg",{"default","alien_relic","minicopter","monster","rainbow_pony","redemption"}},
    {"thompson",{"default","chameleon","croc","heat_seeker","lunar","mk_ultra"}},
};
}
