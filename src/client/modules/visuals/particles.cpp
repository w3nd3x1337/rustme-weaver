#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/visuals/particles.hpp"
#include "client/client.hpp"
#include "client/render/layers.hpp"
#include "client/render/renderer.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "util/color/themeUtil.hpp"
#include "client/ui/Menu/widgets.hpp"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <random>
#include <unordered_map>

namespace client_gui::particles {
bool enabled=false,on_walk=true,on_players=true,on_idle=false,glow=false;
int color_mode=1,shape=0;
float rate=14,size=3.5f,lifetime=1.6f,gravity=1.2f;
std::atomic<unsigned> alive{0};

namespace {
struct Particle {
    double x{},y{},z{};
    double vx{},vy{},vz{};
    float age{},life{},hue{};
};
std::deque<Particle> pool;
std::unordered_map<internal_client::Address,internal_client::Vec3> previous;
ULONGLONG last_tick{};
float idle_timer{};
std::mt19937 engine{std::random_device{}()};

float uniform(float low,float high){std::uniform_real_distribution<float> range(low,high);return range(engine);}

void emit(double x,double y,double z,double spread,double lift,float hue) {
    if(pool.size()>=4096)return;
    Particle particle;
    particle.x=x;particle.y=y;particle.z=z;
    particle.vx=uniform(-static_cast<float>(spread),static_cast<float>(spread));
    particle.vy=uniform(0,static_cast<float>(lift));
    particle.vz=uniform(-static_cast<float>(spread),static_cast<float>(spread));
    particle.life=lifetime*uniform(.7f,1.3f);
    particle.hue=hue;
    pool.push_back(particle);
}

// Звезда и сердце рисуются полигонами: отдельных текстур для них нет,
// а форма узнаётся и в несколько пикселей.
void star(ImDrawList* draw,ImVec2 centre,float radius,ImU32 color) {
    ImVec2 points[10];
    for(int i=0;i<10;++i) {
        constexpr float pi=3.14159265f;
        float angle=-pi/2+i*pi/5;
        float length=i%2?radius*.45f:radius;
        points[i]={centre.x+std::cos(angle)*length,centre.y+std::sin(angle)*length};
    }
    draw->AddConvexPolyFilled(points,10,color);
}

void heart(ImDrawList* draw,ImVec2 centre,float radius,ImU32 color) {
    draw->AddCircleFilled({centre.x-radius*.45f,centre.y-radius*.25f},radius*.55f,color,10);
    draw->AddCircleFilled({centre.x+radius*.45f,centre.y-radius*.25f},radius*.55f,color,10);
    ImVec2 points[3]{{centre.x-radius*.95f,centre.y-radius*.05f},{centre.x+radius*.95f,centre.y-radius*.05f},{centre.x,centre.y+radius}};
    draw->AddConvexPolyFilled(points,3,color);
}
}

void clear(){pool.clear();previous.clear();alive.store(0);}

void step(const internal_client::Frame& frame,int axis) {
    if(!enabled||!frame.camera_valid){if(!pool.empty())clear();return;}
    ULONGLONG now=GetTickCount64();
    float dt=last_tick?std::clamp((now-last_tick)*.001f,0.f,.1f):0.f;
    last_tick=now;

    const auto& origin=frame.origins[0];
    float hue=static_cast<float>(std::fmod(now*.00006,1.0));

    // Спавн. Шагов столкновения нет, поэтому частицы просто сносит вниз.
    float budget=rate*dt;
    int count=static_cast<int>(budget)+(uniform(0,1)<budget-std::floor(budget)?1:0);
    if(on_players) {
        for(const auto& entity:frame.entities) {
            internal_client::Vec3 centre{(entity.min.x+entity.max.x)/2,entity.min.y,(entity.min.z+entity.max.z)/2};
            auto found=previous.find(entity.address);
            double moved=found==previous.end()?0:std::hypot(std::hypot(centre.x-found->second.x,centre.y-found->second.y),centre.z-found->second.z);
            previous[entity.address]=centre;
            if(moved<.02||moved>8)continue;
            double height=(entity.max.y-entity.min.y)*uniform(.1f,.9f);
            for(int i=0;i<std::max(1,count/2);++i)
                emit(centre.x+uniform(-.3f,.3f),centre.y+height,centre.z+uniform(-.3f,.3f),.25,.35,hue+uniform(0,.15f));
        }
        if(previous.size()>512)previous.clear();
    }
    if(on_walk) {
        double moved=std::hypot(std::hypot(origin.x-frame.origins[1].x,origin.y-frame.origins[1].y),origin.z-frame.origins[1].z);
        if(moved>.0005)for(int i=0;i<count;++i)
            emit(origin.x+uniform(-.4f,.4f),origin.y+uniform(-1.4f,.2f),origin.z+uniform(-.4f,.4f),.2,.25,hue+uniform(0,.15f));
    }
    if(on_idle) {
        idle_timer+=dt;
        if(idle_timer>.25f) {
            idle_timer=0;
            for(int i=0;i<std::max(1,count);++i) {
                float angle=uniform(0,6.2831853f),distance=uniform(2,14);
                emit(origin.x+std::cos(angle)*distance,origin.y+uniform(-6,6),origin.z+std::sin(angle)*distance,.05,.05,hue+uniform(0,.2f));
            }
        }
    }

    // Движение и старение.
    double fall=gravity*.015;
    for(auto& particle:pool) {
        particle.age+=dt;
        particle.vy-=fall*dt*60;
        particle.x+=particle.vx*dt;particle.y+=particle.vy*dt;particle.z+=particle.vz*dt;
        particle.vx*=1-std::min(.9,dt*1.2);particle.vz*=1-std::min(.9,dt*1.2);
    }
    while(!pool.empty()&&pool.front().age>=pool.front().life)pool.pop_front();
    pool.erase(std::remove_if(pool.begin(),pool.end(),[](const Particle& p){return p.age>=p.life;}),pool.end());
    alive.store(static_cast<unsigned>(pool.size()));
    if(pool.empty())return;

    // Проекция теми же матрицами, что и рамки игроков.
    ImVec2 display=ImGui::GetIO().DisplaySize;
    const auto& view=frame.camera_matrix;const auto& projection=frame.projection_matrix;
    auto* draw=client_gui::draw_layer(client_gui::Layer::Esp);
    auto accent=lunaris::theme::p().accent;
    for(const auto& particle:pool) {
        double dx=particle.x-origin.x,dy=particle.y-origin.y,dz=particle.z-origin.z;
        double x=axis?dz:dx,z=axis?dx:dz;
        double ex=view[0]*x+view[4]*dy+view[8]*z+view[12];
        double ey=view[1]*x+view[5]*dy+view[9]*z+view[13];
        double ez=view[2]*x+view[6]*dy+view[10]*z+view[14];
        double cx=projection[0]*ex+projection[4]*ey+projection[8]*ez+projection[12];
        double cy=projection[1]*ex+projection[5]*ey+projection[9]*ez+projection[13];
        double cw=projection[3]*ex+projection[7]*ey+projection[11]*ez+projection[15];
        if(cw<=1e-6)continue;
        float sx=static_cast<float>((cx/cw+1)*display.x/2),sy=static_cast<float>((1-cy/cw)*display.y/2);
        if(!std::isfinite(sx)||!std::isfinite(sy))continue;
        if(sx<-64||sy<-64||sx>display.x+64||sy>display.y+64)continue;
        float fade=1-particle.age/std::max(.01f,particle.life);
        float radius=std::max(.8f,size*static_cast<float>(1.0/std::max(.35,cw))*.5f);
        if(radius>40)continue;
        ImU32 color;
        if(color_mode==1){float r=0,g=0,b=0;ImGui::ColorConvertHSVtoRGB(std::fmod(particle.hue,1.f),.75f,1,r,g,b);
            color=IM_COL32(static_cast<int>(r*255),static_cast<int>(g*255),static_cast<int>(b*255),static_cast<int>(fade*230));}
        else color=accent.withAlpha(fade).u32();
        if(glow)lunaris::clickgui::ui::glow(draw,{sx-radius,sy-radius},{sx+radius,sy+radius},radius,radius*2.2f,accent.withAlpha(fade*.5f));
        if(shape==1)star(draw,{sx,sy},radius*1.6f,color);
        else if(shape==2)heart(draw,{sx,sy},radius*1.3f,color);
        else draw->AddCircleFilled({sx,sy},radius,color,10);
    }
}
}
