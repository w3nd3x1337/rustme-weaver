#pragma once
#include <atomic>
#include <string_view>
#include <array>
namespace client_gui::autoarmor {
inline bool enabled=false;
inline std::atomic<unsigned> equipped{0};
inline bool wearable(std::string_view item){
    constexpr std::array items{
        "arctic_suit","bandana_mask","beenie_hat","blue_scientist_suit","bone_armor","bone_helmet","boonie_hat","boots","bucket_helmet","burlap_gloves","burlap_headwrap","burlap_shirt","burlap_shoes","burlap_trousers","coffee_can_helmet","diving_mask","diving_fins","diving_tank","green_scientist_suit","hazmat_suit","heavy_plate_helmet","heavy_plate_jacket","heavy_plate_pants","heavy_scientist_suit","hide_boots","hide_poncho","hide_pants","hide_skirt","hide_vest","hoodie","improvised_balaclava","jacket","leather_gloves","longsleeve_t_shirt","metal_chestplate","metal_facemask","ninja_suit","pants","riot_helmet","road_sign_jacket","road_sign_kilt","roadsign_jacket","roadsign_kilt","roadsign_gloves","snow_jacket","t_shirt","tactical_gloves","tank_top","wolf_headdress","wood_armor_helmet","wood_armor_pants","wood_chestplate","wood_helmet","wood_armor_jacket"
    };
    if(item=="road_signs_kilt"||item=="road_signs_jacket"||item=="road_signs_gloves"||item=="wood_armor_chestplate"||item=="wood_armor_gloves"||item=="shirt")return true;
    for(auto name:items)if(item==name)return true;return false;
}
inline unsigned priority(std::string_view item){
    if(!wearable(item))return 0;
    if(item=="metal_facemask"||item=="metal_chestplate")return 5;
    if(item=="road_sign_jacket"||item=="road_sign_kilt"||item=="road_signs_kilt"||item=="road_signs_jacket"||item=="roadsign_jacket"||item=="roadsign_kilt"||item=="coffee_can_helmet")return 4;
    if(item=="hazmat_suit"||item=="arctic_suit"||item=="ninja_suit")return 3;
    return 2;
}
}
