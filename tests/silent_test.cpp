#include "client/modules/combat/silent.hpp"
#include "client/modules/combat/silent_state.hpp"
#include <iostream>
#include <limits>
#include <stdexcept>
namespace s=client_gui::aim::silent;
using namespace client_gui::aim;
void require(bool value,const char* reason){if(!value)throw std::runtime_error(reason);}
int main(){try{
    const std::array<double,16> view{1,0,0,0,0,1,0,0,0,0,1,0,123,456,789,1};
    auto center=s::solve({{1,0,0,-10,true}},view,0,12);
    require(center&&std::abs(std::abs(center->angles.yaw)-180)<.001&&std::abs(center->angles.pitch)<.001,"Center direction or translation failed");
    auto other_axis=s::solve({{1,0,0,-10,true}},view,1,12);
    require(other_axis&&std::abs(other_axis->angles.yaw-90)<.001,"Swapped world axis failed");
    for(auto priority:{Priority::Crosshair,Priority::Distance,Priority::Balanced}){
        Candidate primary{2,1,0,-20,true,0,0,0,20,0},edge{3,0,0,-5,true,0,0,0,5,1};
        auto result=s::solve({edge,primary},view,0,12,priority);require(result&&result->target==2,"Multipoint replaced primary");
        primary.visible=false;result=s::solve({primary,edge},view,0,12,priority);require(result&&result->target==3,"Occluded primary blocked fallback");
    }
    require(!s::solve({{1,1,0,-10,true}},view,0,.1f),"Small zoom cone accepted off-center target");
    require(s::solve({{1,0,0,-10,true}},view,0,.1f).has_value(),"Small zoom cone rejected center");
    auto invalid=view;invalid[0]=2;require(!s::solve({{1,0,0,-10,true}},invalid,0,12),"Scaled camera accepted");
    auto prediction=s::solve({{1,0,0,-10,true,1,1,0}},view,0,12);
    require(prediction&&prediction->angles.pitch<0&&prediction->angles.yaw<0,"Predicted direction lost");
    require(!s::solve({{1,0,0,-10,true,0,0,20}},view,0,12),"Prediction behind camera accepted");
    require(!s::solve({{1,0,0,-10,false}},view,0,12),"Hidden target selected");
    Candidate head_edge{77,0,.5,-10,true,0,0,0,10,1},body_backup{77,0,0,-10,true,0,0,0,10,101};
    auto selected_zone=s::solve({body_backup,head_edge},view,0,12,Priority::Crosshair);require(selected_zone&&selected_zone->angles.pitch<0,"Backup body zone displaced a visible selected-zone point");
    head_edge.visible=false;auto backup_zone=s::solve({body_backup,head_edge},view,0,12,Priority::Crosshair);require(backup_zone&&std::abs(backup_zone->angles.pitch)<.001,"Visible body backup was unavailable after selected zone occlusion");
    for(auto pair:{std::array<float,3>{578.06f,-141.775f,578.225f},{179,-179,181},{-179,179,-181},{720,45,765},{-720,-45,-765}}){
        auto result=s::preserve_winding({pair[1],-3},{pair[0],2});require(result&&std::abs(result->yaw-pair[2])<.001&&result->pitch==-3,"Shot yaw jumped a full turn");
    }
    s::BurstTarget burst;Candidate first{1,.1,0,-10,true},nearby{2,0,0,-10,true};
    auto acquired=burst.step({first},view,0,12,Priority::Crosshair,true);require(acquired&&acquired->target==1,"Burst initial acquisition failed");
    first.x=3;auto tracked=burst.step({nearby,first},view,0,12,Priority::Crosshair,true);
    require(tracked&&tracked->target==1&&tracked->angles.yaw!=acquired->angles.yaw,"Burst switched target or froze angles after recoil");
    require(!burst.step({},view,0,12,Priority::Crosshair,true)&&burst.target()==1,"One missing sample discarded burst identity");
    auto resumed=burst.step({first},view,0,12,Priority::Crosshair,true);require(resumed&&resumed->target==1,"Visible target outside initial cone was not recovered during burst");
    first.visible=false;auto fallback=burst.step({first,nearby},view,0,12,Priority::Crosshair,true);require(fallback&&fallback->target==2,"Burst kept an occluded target");
    burst.reset();first.visible=true;burst.step({Candidate{1,.1,0,-10,true}},view,0,12,Priority::Crosshair,true);
    auto released=burst.step({first,nearby},view,0,12,Priority::Crosshair,false);require(released&&released->target==2&&!burst.target(),"Released burst retained outside-FOV target");
    require(!burst.step({first},view,0,12,Priority::Crosshair,true),"New burst acquired outside FOV");
    s::Angles published{};s::set_enabled(true);s::publish(s::Solution{17,{12,-3}});
    require(s::current(published)&&published.yaw==12&&published.pitch==-3,"Fresh target publication failed");
    for(unsigned shot=0;shot<32;++shot)require(s::current(published)&&published.yaw==12&&published.pitch==-3,"Burst consumed its target after a shot");
    auto before_hold=GetTickCount64();s::publish(s::Solution{17,{12,-3}},160);
    require(s::expires.load()>=before_hold+160&&s::current(published),"Slow-frame burst lifetime was not applied");
    s::expires.store(GetTickCount64()-1);require(!s::current(published),"Expired solution was accepted");
    require(s::read_current(published)==s::ReadStatus::Expired,"Expired shot reason was lost");
    s::publish(s::Solution{17,{12,-3}});s::clear();require(!s::current(published),"Cleared target remained active");
    require(s::read_current(published)==s::ReadStatus::Missing,"Cleared shot reason was lost");
    s::publish(s::Solution{17,{12,-3}});s::set_enabled(false);
    require(!s::current(published)&&!s::target_id.load(),"Disabled Silent retained a target");
    s::publish(s::Solution{17,{12,-3}});require(!s::current(published),"Disabled Silent accepted a queued publication");
    s::clear();
    std::array<std::byte,96> bytes{};for(size_t i=0;i<bytes.size();++i)bytes[i]=std::byte(i);
    uint32_t type=0x23456;std::memcpy(bytes.data()+8,&type,4);
    auto before=bytes;const s::PacketLayout layout{80,72,44};
    require(s::patch_object_image(bytes.data(),bytes.size(),layout,type,{450,-20}),"Relocated fields rejected");
    float yaw{},pitch{};std::memcpy(&yaw,bytes.data()+72,4);std::memcpy(&pitch,bytes.data()+44,4);
    require(yaw==90&&pitch==-20,"Relocated packet angles wrong");
    for(size_t i=0;i<bytes.size();++i)if((i<72||i>=76)&&(i<44||i>=48))require(bytes[i]==before[i],"Unrelated packet bytes modified");
    before=bytes;
    for(auto bad:{s::PacketLayout{80,8,44},s::PacketLayout{80,72,72},s::PacketLayout{80,80,44},s::PacketLayout{80,73,44},s::PacketLayout{128,72,44}})
        require(!s::patch_object_image(bytes.data(),bytes.size(),bad,type,{0,0})&&bytes==before,"Invalid layout wrote data");
    require(!s::patch_object_image(bytes.data(),bytes.size(),layout,type+1,{0,0})&&bytes==before,"Wrong packet class accepted");
    require(!s::patch_object_image(bytes.data(),bytes.size(),layout,type,{std::numeric_limits<float>::quiet_NaN(),0})&&bytes==before,"Invalid angle wrote data");
    std::cout<<"PASS: Silent direction math, zoom cones, primary priority, prediction, relocated packet fields and rejected invalid layouts; no runtime hook tested\n";return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
