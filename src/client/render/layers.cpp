#include "client/render/layers.hpp"
#include "imgui_internal.h"
#include <array>
#include <vector>
namespace client_gui {namespace {std::array<ImDrawList*,4> layers{};}
ImDrawList* draw_layer(Layer layer){auto i=(unsigned)layer;IM_ASSERT(i<layers.size()&&layers[i]);return layers[i];}
void begin_layers(){auto& io=ImGui::GetIO();for(auto*& list:layers){if(!list)list=IM_NEW(ImDrawList)(ImGui::GetDrawListSharedData());list->_ResetForNewFrame();list->PushTextureID(io.Fonts->TexID);list->PushClipRect({0,0},io.DisplaySize,false);}}
void merge_layers(ImDrawData* data){std::vector<ImDrawList*> gui(data->CmdLists.begin(),data->CmdLists.end());data->CmdLists.clear();data->CmdListsCount=0;data->TotalIdxCount=data->TotalVtxCount=0;for(auto* list:layers){list->PopClipRect();list->PopTextureID();bool callbacks=false;for(const auto& command:list->CmdBuffer)callbacks|=command.UserCallback!=nullptr;if(list->VtxBuffer.Size||callbacks)data->AddDrawList(list);}for(auto* list:gui)data->AddDrawList(list);}
void release_layers(){for(auto*& list:layers){if(list)IM_DELETE(list);list=nullptr;}}
}
