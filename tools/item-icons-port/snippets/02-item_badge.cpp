// Отрисовка иконки и патронов над игроком (из player_esp.cpp, слой Esp).
// Вызывается из draw_box рядом с плашкой ника, см. README.

// Иконка предмета в руках и патроны в магазине. Иконка берётся из ресурсов игры
// по имени element_name, патроны — из NBT того же стака.
void item_badge(ImVec2 anchor,const std::string& item,int ammo) {
 if(item.empty())return;
 const client_gui::items::Icon* icon=esp_item_icon?client_gui::items::find(item):nullptr;
 bool show_ammo=esp_item_ammo&&ammo>=0;
 if(!icon&&!show_ammo)return;
 auto* draw=client_gui::draw_layer(client_gui::Layer::Esp);
 float size=std::round(esp_icon_size);
 float alpha=std::clamp(esp_color[3],0.0f,1.0f);
 float x=std::round(anchor.x),y=std::round(anchor.y);
 if(icon) {
  ImVec2 lo{x-size/2,y-size},hi{x+size/2,y};
  // Тёмный силуэт под иконкой: без подложки она теряется на светлом фоне,
  // а контур читается на любом.
  float spread=std::max(1.0f,std::round(size/26));
  ImU32 shade=IM_COL32(0,0,0,static_cast<int>(alpha*130));
  for(int dx=-1;dx<=1;++dx)for(int dy=-1;dy<=1;++dy) {
   if(!dx&&!dy)continue;
   draw->AddImage(static_cast<ImTextureID>(icon->atlas),{lo.x+dx*spread,lo.y+dy*spread},{hi.x+dx*spread,hi.y+dy*spread},{icon->u0,icon->v0},{icon->u1,icon->v1},shade);
  }
  draw->AddImage(static_cast<ImTextureID>(icon->atlas),lo,hi,{icon->u0,icon->v0},{icon->u1,icon->v1},IM_COL32(255,255,255,static_cast<int>(alpha*255)));
  y-=size+3;
 }
 if(!show_ammo)return;
 char text[16];std::snprintf(text,sizeof(text),"%d",ammo);
 ImFont* font=lunaris::ttf::at(regular,std::round(regular->FontSize*.8f));
 ImVec2 extent=font->CalcTextSizeA(font->FontSize,FLT_MAX,0,text);
 float pad=std::round(3*font->FontSize/15.0f);
 float width=std::ceil(extent.x+pad*2),height=std::ceil(extent.y+pad);
 float left=x-std::floor(width/2),top=y-height;
 draw->AddRectFilled({left,top},{left+width,top+height},lunaris::color::esp::kBg);
 draw->AddText(font,font->FontSize,{std::floor(left+pad),std::floor(top+pad/2)},lunaris::theme::p().accent.withAlpha(alpha).u32(),text);
}
