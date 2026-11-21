#pragma once
namespace internal_client::layout {
enum class Role {Minecraft,MinecraftStatic,Camera,CameraStatic,Entity,EntityStatic,World,WorldStatic,Renderer,RendererStatic,Bounds,BoundsStatic,App,AppStatic,MetabolismState,MetabolismStateStatic,Key,KeyStatic,ItemStack,ItemStackStatic,Sprite,SpriteStatic,Resource,ResourceStatic,SpriteOwner,SpriteOwnerStatic,Widget,WidgetStatic,LootWidget,LootWidgetStatic,Container,ContainerStatic,GuiContainer,GuiContainerStatic,Timer,TimerStatic,Network,NetworkStatic,MetabolismHolder,MetabolismHolderStatic,FireHolder,FireHolderStatic,SpriteCache,SpriteCacheStatic,PlayerInventory,PlayerInventoryStatic,Player,PlayerStatic,PlayerNetwork,PlayerNetworkStatic};
inline unsigned field(Role role,unsigned value) {
 if(session.layout_version!=20261121)return value;
 switch(role){
 case Role::Minecraft:switch(value){case 116:return 112;case 56:return 12;case 124:return 208;case 132:return 284;case 140:return 332;case 148:return 240;case 152:return 120;case 160:return 264;case 164:return 304;case 176:return 124;case 180:return 300;case 184:return 244;case 188:return 272;case 76:return 56;case 200:return 152;case 208:return 308;case 236:return 204;case 244:return 236;case 248:return 280;case 252:return 180;case 98:return 100;case 268:return 188;case 276:return 252;case 288:return 140;case 292:return 256;case 320:return 260;case 102:return 93;case 103:return 97;case 352:return 328;case 228:return 164;default:return value;}
 case Role::MinecraftStatic:switch(value){case 112:return 116;case 116:return 120;case 120:return 112;case 124:return 128;default:return value;}
 case Role::Camera:switch(value){default:return value;}
 case Role::CameraStatic:switch(value){case 112:return 116;case 116:return 112;case 120:return 128;case 124:return 120;case 128:return 124;default:return value;}
 case Role::Entity:switch(value){case 12:return 200;case 272:return 304;case 172:return 240;case 250:return 255;case 276:return 272;case 280:return 324;case 284:return 280;case 288:return 308;case 292:return 328;case 296:return 312;case 200:return 232;case 304:return 284;case 64:return 136;case 308:return 296;case 216:return 196;case 112:return 40;case 316:return 276;case 324:return 300;case 328:return 332;case 332:return 288;default:return value;}
 case Role::EntityStatic:switch(value){case 120:return 148;case 128:return 132;default:return value;}
 case Role::World:switch(value){case 64:return 96;case 68:return 124;case 72:return 88;case 76:return 120;case 80:return 132;case 84:return 112;case 88:return 80;case 92:return 72;case 96:return 64;case 40:return 12;case 100:return 68;case 104:return 76;case 108:return 144;case 112:return 148;case 116:return 108;case 61:return 60;case 120:return 128;case 124:return 100;case 128:return 116;case 132:return 152;case 136:return 104;case 140:return 84;case 144:return 140;case 148:return 92;case 152:return 136;default:return value;}
 case Role::WorldStatic:switch(value){default:return value;}
 case Role::Renderer:switch(value){case 72:return 100;case 88:return 108;case 96:return 72;case 100:return 88;case 68:return 70;case 69:return 68;case 104:return 84;case 108:return 92;case 92:return 80;case 40:return 24;case 32:return 40;case 48:return 56;case 56:return 32;case 24:return 48;default:return value;}
 case Role::RendererStatic:switch(value){default:return value;}
 case Role::Bounds:switch(value){case 16:return 56;case 24:return 32;case 32:return 40;case 56:return 16;case 40:return 24;default:return value;}
 case Role::BoundsStatic:switch(value){default:return value;}
 case Role::App:switch(value){case 12:return 32;case 16:return 40;case 52:return 65;case 53:return 55;case 54:return 80;case 20:return 16;case 55:return 59;case 56:return 58;case 57:return 56;case 58:return 82;case 59:return 53;case 28:return 12;case 60:return 64;case 61:return 69;case 62:return 63;case 63:return 92;case 64:return 91;case 66:return 62;case 67:return 66;case 68:return 76;case 69:return 74;case 70:return 88;case 71:return 72;case 72:return 67;case 32:return 28;case 96:return 108;case 73:return 77;case 74:return 84;case 100:return 104;case 76:return 78;case 77:return 89;case 104:return 116;case 78:return 71;case 79:return 83;case 40:return 24;case 80:return 61;case 108:return 120;case 81:return 79;case 82:return 70;case 83:return 90;case 84:return 86;case 85:return 73;case 86:return 54;case 88:return 75;case 89:return 81;case 112:return 96;case 116:return 112;case 44:return 20;case 120:return 100;case 90:return 60;case 92:return 68;case 48:return 44;case 24:return 48;default:return value;}
 case Role::AppStatic:switch(value){default:return value;}
 case Role::MetabolismState:switch(value){case 20:return 60;case 32:return 28;case 40:return 64;case 48:return 52;case 52:return 48;case 60:return 40;case 56:return 20;default:return value;}
 case Role::MetabolismStateStatic:switch(value){default:return value;}
 case Role::Key:switch(value){case 12:return 16;case 16:return 12;default:return value;}
 case Role::KeyStatic:switch(value){case 112:return 120;case 116:return 124;case 124:return 112;case 120:return 116;default:return value;}
 case Role::ItemStack:switch(value){case 28:return 48;case 36:return 44;case 40:return 28;case 44:return 36;case 52:return 40;default:return value;}
 case Role::ItemStackStatic:switch(value){default:return value;}
 case Role::Sprite:switch(value){case 12:return 16;case 24:return 12;case 16:return 24;default:return value;}
 case Role::SpriteStatic:switch(value){default:return value;}
 case Role::Resource:switch(value){default:return value;}
 case Role::ResourceStatic:switch(value){default:return value;}
 case Role::SpriteOwner:switch(value){default:return value;}
 case Role::SpriteOwnerStatic:switch(value){case 112:return 120;case 116:return 140;case 120:return 144;case 124:return 112;case 128:return 148;case 132:return 116;case 140:return 132;case 144:return 156;case 148:return 152;case 152:return 128;case 156:return 124;default:return value;}
 case Role::Widget:switch(value){case 48:return 132;case 52:return 64;case 56:return 84;case 60:return 144;case 16:return 24;case 64:return 128;case 68:return 72;case 72:return 48;case 76:return 96;case 80:return 152;case 24:return 16;case 88:return 124;case 92:return 56;case 96:return 92;case 100:return 104;case 104:return 88;case 108:return 76;case 112:return 108;case 45:return 40;case 120:return 140;case 124:return 148;case 128:return 52;case 132:return 112;case 136:return 100;case 140:return 116;case 144:return 60;case 148:return 68;case 152:return 156;case 156:return 120;default:return value;}
 case Role::WidgetStatic:switch(value){default:return value;}
 case Role::LootWidget:switch(value){case 176:return 192;case 180:return 184;case 184:return 188;case 188:return 196;case 192:return 176;case 196:return 180;default:return value;}
 case Role::LootWidgetStatic:switch(value){default:return value;}
 case Role::Container:switch(value){case 36:return 28;case 16:return 12;case 20:return 16;case 44:return 40;case 28:return 36;case 12:return 20;case 40:return 44;default:return value;}
 case Role::ContainerStatic:switch(value){default:return value;}
 case Role::GuiContainer:switch(value){case 112:return 120;case 116:return 124;case 88:return 68;case 132:return 136;case 136:return 132;default:return value;}
 case Role::GuiContainerStatic:switch(value){default:return value;}
 case Role::Timer:switch(value){default:return value;}
 case Role::TimerStatic:switch(value){default:return value;}
 case Role::Network:switch(value){case 52:return 56;case 56:return 64;case 60:return 52;case 64:return 60;default:return value;}
 case Role::NetworkStatic:switch(value){default:return value;}
 case Role::MetabolismHolder:switch(value){default:return value;}
 case Role::MetabolismHolderStatic:switch(value){default:return value;}
 case Role::FireHolder:switch(value){default:return value;}
 case Role::FireHolderStatic:switch(value){case 112:return 116;case 116:return 112;default:return value;}
 case Role::SpriteCache:switch(value){case 20:return 24;case 24:return 20;default:return value;}
 case Role::SpriteCacheStatic:switch(value){default:return value;}
 case Role::PlayerInventory:switch(value){case 20:return 28;case 24:return 20;case 28:return 36;case 32:return 40;case 36:return 32;case 40:return 24;default:return value;}
 case Role::PlayerInventoryStatic:switch(value){default:return value;}
 case Role::Player:switch(value){case 708:return 736;case 664:return 680;case 712:return 732;case 716:return 708;case 720:return 728;case 724:return 720;case 728:return 712;case 732:return 744;case 736:return 740;case 740:return 748;case 744:return 716;case 748:return 724;default:return value;}
 case Role::PlayerStatic:switch(value){case 112:return 120;case 116:return 128;case 124:return 112;case 132:return 116;default:return value;}
 case Role::PlayerNetwork:switch(value){case 760:return 756;default:return value;}
 case Role::PlayerNetworkStatic:switch(value){default:return value;}
 }return value;
}
}
