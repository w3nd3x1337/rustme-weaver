#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/modules/visuals/particles.hpp"
#include "client/client.hpp"
#include "client/render/layers.hpp"
#include "client/render/renderer.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "util/color/themeUtil.hpp"
#include "client/ui/Menu/umbrella/umbrella.hpp"
#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <random>
#include <unordered_map>
#include "client/modules/visuals/weaver_particle_textures.hpp"
#include "client/modules/visuals/weaver_particle_physics.hpp"

namespace client_gui::particles {
bool enabled=false,on_walk=true,on_players=true,on_idle=false,glow=false;
int color_mode=1,shape=0;
float rate=20,size=3.5f,lifetime=1.6f,gravity=1.2f;
std::atomic<unsigned> alive{0};

namespace {
struct Particle {
    double x{},y{},z{};
    double vx{},vy{},vz{};
    float age{},life{},hue{};
    float world_size{};bool ambient=false;
    weaver::Particle physics;
};
std::deque<Particle> pool;
double walkX=0,walkZ=0;ULONGLONG walkTick=0;bool walkValid=false;
ULONGLONG last_tick{};
float idle_timer{},simulation_time{};
internal_client::Address last_world{};
std::mt19937 engine{std::random_device{}()};
std::vector<float> world_depth;int depth_width=0,depth_height=0;bool depth_valid=false;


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
    particle.physics.position=particle.physics.previous={x,y,z};
    particle.physics.velocity={particle.vx/20,particle.vy/20,particle.vz/20};
    particle.physics.gravity=gravity*.0014f;particle.physics.lifetime=std::max(1,int(std::round(particle.life*20)));
    pool.push_back(particle);
}

}

bool depth_visible(float particle_depth,float scene_depth){return std::isfinite(particle_depth)&&std::isfinite(scene_depth)&&particle_depth>=0&&particle_depth<=1&&particle_depth<=scene_depth+0.000005f;}
void end_depth_frame(){depth_valid=false;}
void capture_world_depth(){
 if(!enabled||depth_valid||!detail::initialized.load()||wglGetCurrentContext()!=detail::game_context)return;
 GLint viewport[4]{};glGetIntegerv(GL_VIEWPORT,viewport);RECT client{};
 if(!GetClientRect(detail::game_window,&client)||viewport[0]||viewport[1]||viewport[2]!=client.right||viewport[3]!=client.bottom||viewport[2]<=0||viewport[3]<=0||viewport[2]>8192||viewport[3]>8192)return;
 GLfloat projection[16]{};glGetFloatv(GL_PROJECTION_MATRIX,projection);if(std::abs(projection[11]+1)>.01f||std::abs(projection[15])>.01f)return;
 GLint pack=0;glGetIntegerv(0x88ED,&pack);using BindBuffer=void(APIENTRY*)(GLenum,GLuint);auto bind=(BindBuffer)wglGetProcAddress("glBindBuffer");if(pack&&!bind)return;
 world_depth.resize(size_t(viewport[2])*viewport[3]);if(bind)bind(0x88EB,0);
 glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);glPixelStorei(GL_PACK_ALIGNMENT,1);glPixelStorei(GL_PACK_ROW_LENGTH,0);glPixelStorei(GL_PACK_SKIP_ROWS,0);glPixelStorei(GL_PACK_SKIP_PIXELS,0);
 glReadPixels(0,0,viewport[2],viewport[3],GL_DEPTH_COMPONENT,GL_FLOAT,world_depth.data());
 glPopClientAttrib();if(bind)bind(0x88EB,pack);depth_width=viewport[2];depth_height=viewport[3];depth_valid=true;
}
void release(){clear();world_depth.clear();depth_width=depth_height=0;depth_valid=false;weaver::release_textures();}
bool textures_ready(){for(int i=0;i<11;++i)if(!weaver::sprite(i))return false;return true;}
void clear(){pool.clear();walkValid=false;walkTick=0;alive.store(0);last_tick=0;idle_timer=simulation_time=0;last_world=0;}

void step(const internal_client::Frame& frame,int axis) {
    if(!enabled||!frame.camera_valid){if(!pool.empty())clear();return;}
    if(last_world!=frame.world){clear();last_world=frame.world;}
    ULONGLONG now=GetTickCount64();
    float dt=last_tick?std::clamp((now-last_tick)*.001f,0.f,.1f):0.f;
    last_tick=now;

    const auto& origin=frame.origins[0];
    float hue=static_cast<float>(std::fmod(now*.00006,1.0));

    // Original walk emitter: two particles per changed player movement tick.
    // Use the local player's coordinates; moving a free camera must not create a trail.
    if(frame.hud.position_valid){
        if(!walkValid){walkX=frame.hud.position_x;walkZ=frame.hud.position_z;walkTick=frame.hud.position_tick;walkValid=true;}
        if(frame.hud.position_tick>=walkTick+50){
            double dx=frame.hud.position_x-walkX,dz=frame.hud.position_z-walkZ;
            double seconds=(frame.hud.position_tick-walkTick)*.001;
            if(on_walk&&std::hypot(dx,dz)>.0001&&std::hypot(dx,dz)<8&&seconds<=1){
                for(int i=0;i<2&&pool.size()<4096;++i){
                    emit(walkX+uniform(-.5f,.5f),origin.y-1.62+uniform(0,1.8f),walkZ+uniform(-.5f,.5f),0,0,hue+uniform(0,.15f));
                    auto& particle=pool.back();particle.ambient=true;particle.life=.8f;particle.physics.lifetime=16;
                    double factor=2*(1+uniform(0,1))*.07;
                    particle.physics.velocity={(dx/seconds/20+uniform(-.1f,.1f))*factor,0,(dz/seconds/20+uniform(-.1f,.1f))*factor};
                    particle.physics.gravity=float(8.0e-6f*175);particle.world_size=uniform(.1f,.225f);
                }
            }
            walkX=frame.hud.position_x;walkZ=frame.hud.position_z;walkTick=frame.hud.position_tick;
        }
    }else walkValid=false;
    if(on_idle) {
        // weaver.tech spawnIdle: a world-space cloud every 15 game ticks.
        idle_timer+=dt;
        if(idle_timer>=.75f) {
            idle_timer=std::fmod(idle_timer,.75f);
            int burst=std::clamp(int(std::round(rate)),3,50)*10;
            for(int i=0;i<burst&&pool.size()<4096;++i) {
                float angle=uniform(0,6.2831853f),distance=uniform(1,30);
                emit(origin.x+std::cos(angle)*distance,origin.y+uniform(-15,15),origin.z+std::sin(angle)*distance,0,0,hue+uniform(0,.2f));
                auto& particle=pool.back();particle.ambient=true;
                particle.physics.velocity={uniform(-3,3)*.07,uniform(-1,1)*.07,uniform(-3,3)*.07};
                particle.life=2.5f;particle.physics.lifetime=50;particle.physics.gravity=float(8.0e-6f*175);
                particle.world_size=uniform(.1f,.225f);
            }
        }
    }else idle_timer=0;

    // Original free-flight integration at 20 ticks/s, interpolated only for drawing.
    simulation_time+=dt;
    while(simulation_time>=.05f){
        simulation_time-=.05f;
        for(auto& particle:pool)particle.physics.tick();
    }
    float partial=simulation_time/.05f;
    for(auto& particle:pool){auto position=particle.physics.interpolated(partial);
        particle.x=position.x;particle.y=position.y;particle.z=position.z;particle.age=particle.physics.age*.05f;
    }
    pool.erase(std::remove_if(pool.begin(),pool.end(),[](const Particle& p){return p.physics.dead;}),pool.end());
    alive.store(static_cast<unsigned>(pool.size()));
    if(pool.empty()||!depth_valid)return;

    // Проекция теми же матрицами, что и рамки игроков.
    ImVec2 display=ImGui::GetIO().DisplaySize;
    const auto& view=frame.camera_matrix;const auto& projection=frame.projection_matrix;
    auto* draw=client_gui::draw_layer(client_gui::Layer::Esp);
    ImVec4 accent=ImGui::ColorConvertU32ToFloat4(client_gui::umbrella::theme_accent());
    for(const auto& particle:pool) {
        double dx=particle.x-origin.x,dy=particle.y-origin.y,dz=particle.z-origin.z;
        double x=axis?dz:dx,z=axis?dx:dz;
        double ex=view[0]*x+view[4]*dy+view[8]*z+view[12];
        double ey=view[1]*x+view[5]*dy+view[9]*z+view[13];
        double ez=view[2]*x+view[6]*dy+view[10]*z+view[14];
        double cx=projection[0]*ex+projection[4]*ey+projection[8]*ez+projection[12];
        double cy=projection[1]*ex+projection[5]*ey+projection[9]*ez+projection[13];
        double cz=projection[2]*ex+projection[6]*ey+projection[10]*ez+projection[14];
        double cw=projection[3]*ex+projection[7]*ey+projection[11]*ez+projection[15];
        if(cw<=1e-6)continue;
        float sx=static_cast<float>((cx/cw+1)*display.x/2),sy=static_cast<float>((1-cy/cw)*display.y/2);
        if(!std::isfinite(sx)||!std::isfinite(sy))continue;
        if(sx<-64||sy<-64||sx>display.x+64||sy>display.y+64)continue;
        float fade=1-particle.age/std::max(.01f,particle.life);
        if(particle.ambient)fade=particle.physics.alpha();
        float radius=std::max(.8f,size*static_cast<float>(1.0/std::max(.35,cw))*.5f);
        if(particle.ambient)radius=std::clamp(float(particle.world_size*std::abs(projection[5])*display.y/(2*cw)),.6f,32.f);
        if(radius>40)continue;
        // Test against world depth captured before the first-person depth clear.
        float depth=float((cz/cw+1)*.5);bool visible=true;
        float extent=radius*1.6f;
        const ImVec2 offsets[]={{0,0},{-extent,0},{extent,0},{0,-extent},{0,extent}};
        for(auto offset:offsets){int px=int((sx+offset.x)*depth_width/display.x),py=depth_height-1-int((sy+offset.y)*depth_height/display.y);
            if(px<0||py<0||px>=depth_width||py>=depth_height||!depth_visible(depth,world_depth[size_t(py)*depth_width+px])){visible=false;break;}
        }
        if(!visible)continue;

        ImU32 color;
        if(color_mode==1){float r=0,g=0,b=0;ImGui::ColorConvertHSVtoRGB(std::fmod(particle.hue,1.f),.75f,1,r,g,b);
            color=IM_COL32(static_cast<int>(r*255),static_cast<int>(g*255),static_cast<int>(b*255),static_cast<int>(fade*230));}
        else color=ImGui::ColorConvertFloat4ToU32(ImVec4(accent.x,accent.y,accent.z,fade));
        if(glow){
            // A compact radial gradient behind the sprite, independent of its quad.
            ImVec4 tint=ImGui::ColorConvertU32ToFloat4(color);
            constexpr int segments=32;
            const float radii[]={0.f,extent*.55f,extent*.95f,extent*1.35f};
            const float opacity[]={.12f,.10f,.045f,0.f};
            ImVec2 uv=ImGui::GetFontTexUvWhitePixel();
            draw->PrimReserve(segments*6*3,segments*4);
            unsigned base=draw->_VtxCurrentIdx;
            for(int ring=0;ring<4;++ring){
                ImU32 shade=ImGui::ColorConvertFloat4ToU32(ImVec4(tint.x,tint.y,tint.z,fade*opacity[ring]));
                for(int i=0;i<segments;++i){float angle=i*6.283185307f/segments;
                    draw->PrimWriteVtx({sx+std::cos(angle)*radii[ring],sy+std::sin(angle)*radii[ring]},uv,shade);
                }
            }
            for(int ring=0;ring<3;++ring)for(int i=0;i<segments;++i){
                unsigned next=(i+1)%segments,a=base+ring*segments+i,b=base+ring*segments+next,c=base+(ring+1)*segments+i,d=base+(ring+1)*segments+next;
                draw->PrimWriteIdx(ImDrawIdx(a));draw->PrimWriteIdx(ImDrawIdx(b));draw->PrimWriteIdx(ImDrawIdx(c));
                draw->PrimWriteIdx(ImDrawIdx(c));draw->PrimWriteIdx(ImDrawIdx(b));draw->PrimWriteIdx(ImDrawIdx(d));
            }
        }
        if(auto texture=weaver::sprite(shape)){
            float extent=radius*1.6f;
            draw->AddImage(static_cast<ImTextureID>(texture),{sx-extent,sy-extent},{sx+extent,sy+extent},{0,0},{1,1},color);
        }
    }
}
}
