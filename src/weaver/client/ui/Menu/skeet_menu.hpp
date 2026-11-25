#pragma once
#include "imgui.h"
#include "api/managers/modules/moduleManager.hpp"
#include "api/managers/binds/bindManager.hpp"
#include <algorithm>
#include <cmath>
namespace weaver::clickgui::skeet_menu {
inline ImFont* font=nullptr;
inline int category=0;
inline Module* selected[(int)Category::Count]{};
inline void setting(Setting* s){
 ImGui::PushID(s);ImGui::SetNextItemWidth(-1);
 switch(s->type){
 case SettingType::Bool:ImGui::Checkbox(s->name,static_cast<BoolSetting*>(s)->ref);break;
 case SettingType::Float:{auto* v=static_cast<FloatSetting*>(s);ImGui::TextUnformatted(s->name);ImGui::SliderFloat("##value",v->ref,v->min,v->max,v->format);break;}
 case SettingType::Int:{auto* v=static_cast<IntSetting*>(s);ImGui::TextUnformatted(s->name);ImGui::SliderInt("##value",v->ref,v->min,v->max);break;}
 case SettingType::Enum:case SettingType::Mode:{
  std::vector<const char*>* options=nullptr;std::function<int()> get;std::function<void(int)> set;
  if(s->type==SettingType::Enum){auto* e=static_cast<EnumSetting*>(s);options=&e->options;get=e->get;set=e->set;}
  else{auto* e=static_cast<ModeSetting*>(s);options=&e->options;get=e->get;set=e->set;}
  if(!get||!set)break;int value=get();ImGui::TextUnformatted(s->name);
  if(ImGui::BeginCombo("##value",value>=0&&value<(int)options->size()?(*options)[value]:"-")){
   for(int i=0;i<(int)options->size();++i)if(ImGui::Selectable((*options)[i],value==i))set(i);
   ImGui::EndCombo();
  }break;
 }
 case SettingType::List:{auto* list=static_cast<ListSetting*>(s);ImGui::TextUnformatted(s->name);if(ImGui::BeginCombo("##value","Select...")){
  for(int i=0;i<(int)std::min<size_t>(32,list->options.size());++i)if(ImGui::Selectable(list->options[i],list->has(i),ImGuiSelectableFlags_DontClosePopups))list->flip(i);ImGui::EndCombo();}break;}
 case SettingType::Bind:{auto* b=static_cast<BindSetting*>(s);auto text=binds::captureSetting()==b?std::string("Press a key..."):binds::keyName(b->ref->load());ImGui::TextUnformatted(s->name);if(ImGui::Button(text.c_str(),{-1,0}))binds::beginCapture(b);break;}
 }
 if(ImGui::IsItemHovered()&&s->description&&*s->description)ImGui::SetTooltip("%s",s->description);
 ImGui::Spacing();ImGui::PopID();
}
// Frame geometry and accent colours adapted from the supplied
// Skeet-hook-source-main/src/menu/window_render.cpp RenderQueue implementation.
inline void frame(ImDrawList* dl,ImVec2 p,ImVec2 size,float d){
 auto inset=[&](float n,ImU32 c,bool fill){ImVec2 a{p.x+n*d,p.y+n*d},b{p.x+size.x-n*d,p.y+size.y-n*d};if(fill)dl->AddRectFilled(a,b,c);else dl->AddRect(a,b,c);};
 inset(0,IM_COL32(12,12,12,255),false);inset(1,IM_COL32(60,60,60,255),false);inset(2,IM_COL32(40,40,40,255),true);inset(5,IM_COL32(60,60,60,255),false);inset(6,IM_COL32(12,12,12,255),true);
 // Restrained tiled background replaces the source renderer's engine texture.
 dl->PushClipRect({p.x+7*d,p.y+10*d},{p.x+size.x-7*d,p.y+size.y-7*d},true);
 for(float y=p.y+12*d;y<p.y+size.y;y+=4*d)for(float x=p.x+8*d;x<p.x+size.x;x+=4*d)dl->AddRectFilled({x,y},{x+d,y+d},IM_COL32(23,23,23,255));
 dl->PopClipRect();float mid=p.x+size.x*.5f;
 dl->AddRectFilledMultiColor({p.x+7*d,p.y+7*d},{mid,p.y+9*d},IM_COL32(55,177,218,255),IM_COL32(204,70,205,255),IM_COL32(204,70,205,255),IM_COL32(55,177,218,255));
 dl->AddRectFilledMultiColor({mid,p.y+7*d},{p.x+size.x-7*d,p.y+9*d},IM_COL32(204,70,205,255),IM_COL32(204,227,53,255),IM_COL32(204,227,53,255),IM_COL32(204,70,205,255));
}
inline void group(const char* title,float d){
 auto* dl=ImGui::GetWindowDrawList();auto p=ImGui::GetWindowPos(),s=ImGui::GetWindowSize();
 dl->AddRect({p.x,p.y+6*d},{p.x+s.x-1,p.y+s.y-1},IM_COL32(0,0,0,255));
 dl->AddRect({p.x+1,p.y+7*d},{p.x+s.x-2,p.y+s.y-2},IM_COL32(52,52,52,255));
 auto t=ImGui::CalcTextSize(title);dl->AddRectFilled({p.x+10*d,p.y},{p.x+18*d+t.x,p.y+13*d},IM_COL32(17,17,17,255));dl->AddText({p.x+14*d,p.y},IM_COL32(220,220,220,255),title);
 ImGui::SetCursorPos({0,24*d});ImGui::Indent(12*d);
}
inline void draw(float d){
 ImGuiStyle saved=ImGui::GetStyle();auto& st=ImGui::GetStyle();
 st.WindowRounding=st.ChildRounding=st.FrameRounding=st.PopupRounding=st.ScrollbarRounding=st.GrabRounding=0;
 st.WindowPadding={12*d,12*d};st.FramePadding={5*d,3*d};st.ItemSpacing={8*d,7*d};st.WindowBorderSize=0;st.FrameBorderSize=1;st.ScrollbarSize=9*d;
 st.Colors[ImGuiCol_Text]={.85f,.85f,.85f,1};st.Colors[ImGuiCol_TextDisabled]={.45f,.45f,.45f,1};
 st.Colors[ImGuiCol_WindowBg]={0,0,0,0};st.Colors[ImGuiCol_ChildBg]={.067f,.067f,.067f,1};st.Colors[ImGuiCol_PopupBg]={.075f,.075f,.075f,1};
 st.Colors[ImGuiCol_Border]={.22f,.22f,.22f,1};st.Colors[ImGuiCol_FrameBg]={.13f,.13f,.13f,1};st.Colors[ImGuiCol_FrameBgHovered]={.18f,.18f,.18f,1};st.Colors[ImGuiCol_FrameBgActive]={.2f,.2f,.2f,1};
 st.Colors[ImGuiCol_CheckMark]=st.Colors[ImGuiCol_SliderGrab]={.65f,.78f,.27f,1};st.Colors[ImGuiCol_SliderGrabActive]={.78f,.91f,.4f,1};
 st.Colors[ImGuiCol_Button]={.13f,.13f,.13f,1};st.Colors[ImGuiCol_ButtonHovered]={.2f,.2f,.2f,1};st.Colors[ImGuiCol_ButtonActive]={.25f,.25f,.25f,1};
 st.Colors[ImGuiCol_Header]={.21f,.24f,.13f,1};st.Colors[ImGuiCol_HeaderHovered]={.24f,.27f,.17f,1};st.Colors[ImGuiCol_HeaderActive]=st.Colors[ImGuiCol_Header];
 if(font)ImGui::PushFont(font);
 ImGui::SetNextWindowSize({760*d,560*d},ImGuiCond_FirstUseEver);ImGui::SetNextWindowSizeConstraints({650*d,450*d},{1100*d,850*d});
 ImGui::SetNextWindowPos({ImGui::GetIO().DisplaySize.x*.5f-380*d,ImGui::GetIO().DisplaySize.y*.5f-280*d},ImGuiCond_FirstUseEver);
 if(ImGui::Begin("weaver_skeet",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)){
  auto p=ImGui::GetWindowPos(),size=ImGui::GetWindowSize();auto* dl=ImGui::GetWindowDrawList();frame(dl,p,size,d);
  ImGui::SetCursorPos({18*d,20*d});ImGui::TextUnformatted("weaver");ImGui::SameLine();ImGui::TextDisabled("/ skeet");
  const char* tabs[]={"Combat","Movement","Player","Visuals","Misc","Display","Friend"};
  ImGui::SetCursorPos({8*d,58*d});ImGui::BeginChild("navigation",{112*d,size.y-88*d},false,ImGuiWindowFlags_NoBackground);
  for(int i=0;i<(int)Category::Count;++i){ImGui::PushID(i);if(ImGui::Selectable(tabs[i],category==i,0,{0,48*d}))category=i;ImGui::PopID();}ImGui::EndChild();
  auto list=modules::inCategory((Category)category);auto*& active=selected[category];if(std::find(list.begin(),list.end(),active)==list.end())active=list.empty()?nullptr:list.front();
  float top=58*d,bottom=32*d,height=size.y-top-bottom,left=136*d,width=212*d;
  ImGui::SetCursorPos({left,top});ImGui::BeginChild("modules",{width,height},false);group("Modules",d);
  for(auto* mod:list){ImGui::PushID(mod);bool enabled=mod->enabled();if(mod->holdBind()){if(ImGui::Button(binds::captureTarget()==mod?"...":"Bind",{44*d,0}))binds::beginCapture(mod);}else if(ImGui::Checkbox("##enabled",&enabled))mod->setEnabled(enabled);ImGui::SameLine();
   if(ImGui::Selectable(mod->name(),active==mod))active=mod;
   if(ImGui::IsItemClicked(ImGuiMouseButton_Middle))binds::beginCapture(mod);
   if(ImGui::IsItemHovered()&&mod->description())ImGui::SetTooltip("%s",mod->description());ImGui::PopID();
  }ImGui::EndChild();
  ImGui::SetCursorPos({left+width+14*d,top});ImGui::BeginChild("options",{size.x-left-width-32*d,height},false);group(active?active->name():"Settings",d);
  if(active){ImGui::PushID(active);auto key=binds::captureTarget()==active?std::string("Press a key..."):binds::keyName(active->key());ImGui::TextDisabled("Keybind");ImGui::SameLine();if(ImGui::Button(key.c_str())){if(binds::captureTarget()==active)binds::cancelCapture();else binds::beginCapture(active);}ImGui::Separator();
   for(auto& s:active->settings())if(!s->visible||s->visible())setting(s.get());
   ImGui::PushTextWrapPos(ImGui::GetWindowWidth()-12*d);active->drawExtra();ImGui::PopTextWrapPos();ImGui::PopID();
  }ImGui::EndChild();
  ImGui::SetCursorPos({136*d,size.y-23*d});ImGui::TextDisabled("Insert: menu   |   Drag empty space to move   |   Middle click: bind");
 }
 ImGui::End();if(font)ImGui::PopFont();ImGui::GetStyle()=saved;
}
}
