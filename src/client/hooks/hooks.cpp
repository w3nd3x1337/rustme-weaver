#include "client/modules/combat/hit_notification.hpp"
#include "client/modules/combat/friends.hpp"
#include "client/render/layers.hpp"
#include "client/modules/visuals/ambience.hpp"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/client.hpp"
#include "client/hooks/hooks.hpp"
#include "client/modules/visuals/item_icons.hpp"
#include "client/modules/visuals/crosshair.hpp"
#include "client/modules/visuals/chams.hpp"
#include "client/modules/visuals/native_skins.hpp"
#include "client/render/renderer.hpp"
#include "client/modules/combat/aimbot.hpp"
#include "client/modules/combat/silent_state.hpp"
#include "client/modules/combat/multipoint.hpp"
#include <unordered_map>
#include <limits>
#include "client/modules/visuals/zoom.hpp"
#include "client/modules/movement/freecam.hpp"
#include "client/modules/visuals/viewmodel.hpp"
#include "client/modules/visuals/particles.hpp"
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/misc/autoarmor.hpp"
#include "api/managers/binds/bindManager.hpp"
#include "client/modules/visuals/hands.hpp"
#include "client/modules/display/hud.hpp"
#include "client/modules/combat/prediction.hpp"
#include "client/modules/visuals/fullbright.hpp"
#include "client/modules/visuals/saturation.hpp"
#include "client/ui/Menu/guiState.hpp"
#include <gl/GL.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <unordered_set>
#include <cstring>
#include "minhook/include/MinHook.h"
#include <tlhelp32.h>
namespace internal_client {
using SwapFn=BOOL (WINAPI*)(HDC);
using TranslateFFn=void (APIENTRY*)(GLfloat,GLfloat,GLfloat);
using TranslateDFn=void (APIENTRY*)(GLdouble,GLdouble,GLdouble);
SwapFn original_swap{};
TranslateFFn original_translate_f{};
TranslateDFn original_translate_d{};
thread_local bool inside_draw = false;
thread_local bool hand_pass=false;
thread_local bool binding_texture=false;
void install_context_hooks();
thread_local std::unordered_set<Address> drawn;
struct RenderBox {
    HGLRC context{};Address entity{};std::string name,item;int ammo{-1};client_gui::Health health;
    std::array<GLdouble, 16> modelview{}, projection{};
    std::array<GLint, 4> viewport{};
    double width{}, height{}, depth{};
};
thread_local std::vector<RenderBox> pending_boxes;
thread_local std::unordered_map<Address,std::vector<client_gui::aim::Candidate>> depth_targets;
thread_local bool depth_captured=false;
std::atomic<bool> depth_ready{false};
std::atomic<unsigned> visible_points{0};
bool aim_depth_ready(){return depth_ready.load();}
unsigned aim_visible_points(){return visible_points.load();}
std::array<unsigned,2> axis_votes{};
std::atomic<unsigned> callbacks{0};
bool hooks_initialized{};
struct CallbackGuard { CallbackGuard() { callbacks.fetch_add(1); } ~CallbackGuard() { callbacks.fetch_sub(1); } };
#include "client/hooks/loot_bridge.inc"

void capture_aim_depth() {
    using namespace client_gui;
    bool held=aim::activation_held((GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0,(GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0,aim::silent::enabled.load());
    if(client_gui::freecam::active.load()||depth_captured||!detail::aim_on||detail::menu_open.load()||!detail::game_window||GetForegroundWindow()!=detail::game_window||(!detail::aim_always&&!held)||pending_boxes.empty())return;
    if(wglGetCurrentContext()!=detail::game_context)return;
    GLint viewport_values[4]{},bits=0;glGetIntegerv(GL_VIEWPORT,viewport_values);glGetIntegerv(GL_DEPTH_BITS,&bits);
    RECT client{};if(!GetClientRect(detail::game_window,&client)||viewport_values[2]!=client.right||viewport_values[3]!=client.bottom||bits<16)return;
    depth_captured=true;depth_ready.store(false);visible_points.store(0);depth_targets.clear();
    using BindBuffer=void(APIENTRY*)(GLenum,GLuint);using BindFramebuffer=void(APIENTRY*)(GLenum,GLuint);
    auto bind_buffer=reinterpret_cast<BindBuffer>(wglGetProcAddress("glBindBuffer"));
    auto bind_framebuffer=reinterpret_cast<BindFramebuffer>(wglGetProcAddress("glBindFramebuffer"));
    GLint pack=0,read_fbo=0,draw_fbo=0;
    if(bind_buffer){glGetIntegerv(0x88ED,&pack);bind_buffer(0x88EB,0);}
    if(bind_framebuffer){glGetIntegerv(0x8CAA,&read_fbo);glGetIntegerv(0x8CA6,&draw_fbo);bind_framebuffer(0x8CA8,draw_fbo);}
    glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);glPixelStorei(GL_PACK_ALIGNMENT,1);glPixelStorei(GL_PACK_ROW_LENGTH,0);glPixelStorei(GL_PACK_SKIP_PIXELS,0);glPixelStorei(GL_PACK_SKIP_ROWS,0);glPixelStorei(GL_PACK_SWAP_BYTES,GL_FALSE);
    struct Restore {BindBuffer buffer;BindFramebuffer framebuffer;GLint pack,read_fbo;~Restore(){glPopClientAttrib();if(buffer)buffer(0x88EB,pack);if(framebuffer)framebuffer(0x8CA8,read_fbo);}} restore{bind_buffer,bind_framebuffer,pack,read_fbo};
    auto shared=std::atomic_load(&latest_frame);const float base_fov=shared?shared->base_fov:90;
    unsigned visible=0;bool read_any=false;
    for(const auto& box:pending_boxes){
        if(box.context!=wglGetCurrentContext()||box.viewport[2]!=viewport_values[2]||box.viewport[3]!=viewport_values[3])continue;
        struct Query {aim::Point point;int x,y;};std::vector<Query> queries;
        int left=box.viewport[0]+box.viewport[2],bottom=box.viewport[1]+box.viewport[3],right=box.viewport[0],top=box.viewport[1];
        for(auto probe:aim::probes(box.width,box.height,box.depth,detail::aim_part,detail::aim_multipoints,aim::silent::enabled.load())){
            auto point=aim::front_surface(box.modelview,probe.local,box.width,box.height,box.depth,probe.part);
            auto pixel=aim::project_point(box.projection,point,box.viewport);
            if(!pixel.valid)continue;
            double distance=std::hypot(std::hypot(point.x,point.y),point.z),angle=std::acos(std::clamp(-point.z/distance,-1.,1.))*180/3.141592653589793;
            if(point.index!=0&&box.entity!=aim::silent::burst_target.load()&&angle>aim::selection_fov(detail::aim_fov,base_fov,float(box.projection[5]))*.5+2)continue;
            int x=std::clamp(static_cast<int>(pixel.x),box.viewport[0],box.viewport[0]+box.viewport[2]-1),y=std::clamp(static_cast<int>(pixel.y),box.viewport[1],box.viewport[1]+box.viewport[3]-1);
            queries.push_back({point,x,y});left=std::min(left,x);right=std::max(right,x);bottom=std::min(bottom,y);top=std::max(top,y);
        }
        if(queries.empty())continue;
        int width=right-left+1,height=top-bottom+1;
        std::vector<float> depth;
        if(width<=512&&height<=512){depth.assign(static_cast<size_t>(width)*height,std::numeric_limits<float>::quiet_NaN());glReadPixels(left,bottom,width,height,GL_DEPTH_COMPONENT,GL_FLOAT,depth.data());}
        auto& candidates=depth_targets[box.entity];
        for(const auto& query:queries){float value=std::numeric_limits<float>::quiet_NaN();if(!depth.empty())value=depth[static_cast<size_t>(query.y-bottom)*width+query.x-left];else glReadPixels(query.x,query.y,1,1,GL_DEPTH_COMPONENT,GL_FLOAT,&value);if(std::isfinite(value)&&value>=0&&value<=1)read_any=true;if(aim::depth_visible(box.projection,query.point,value,box.viewport)){candidates.push_back({box.entity,query.point.x,query.point.y,query.point.z,true,0,0,0,0,query.point.index});visible++;}}
    }
    visible_points.store(visible);depth_ready.store(read_any);
}

void observe_translation(double x, double y, double z) {
    translate_count.fetch_add(1, std::memory_order_relaxed);
    if (inside_draw || (!drawing_enabled.load()&&!client_gui::detail::aim_on) || stop_requested.load() || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z)) return;
    if (x*x + z*z < 1 || std::abs(x) > 1024 || std::abs(y) > 512 || std::abs(z) > 1024) return;
    auto frame = std::atomic_load(&latest_frame);
    if (!frame || frame->entities.empty() || !wglGetCurrentContext()) return;
    const Entity* best_entity = nullptr;
    double best_error = 0.49, other_axis_error = 1e30;
    int best_axis = 0;
    std::array<double, 2> axis_error{ 1e30, 1e30 };
    for (const auto& entity : frame->entities) {
        if (drawn.count(entity.address)) continue;
        Vec3 feet{ (entity.min.x + entity.max.x)/2, entity.min.y, (entity.min.z + entity.max.z)/2 };
        for (const auto& origin : frame->origins) for (int axis = 0; axis < 2; ++axis) {
            double a = feet.x - origin.x, b = feet.z - origin.z;
            double px = axis ? b : a, pz = axis ? a : b, py = feet.y - origin.y;
            double error = (px-x)*(px-x) + (py-y)*(py-y) + (pz-z)*(pz-z);
            axis_error[axis] = std::min(axis_error[axis], error);
            if (error < best_error) { best_error = error; best_entity = &entity; best_axis = axis; }
        }
    }
    if (!best_entity) return;
    other_axis_error = axis_error[1-best_axis];
    if (other_axis_error - best_error > 0.5) {
        axis_votes[best_axis]++;
        if (axis_votes[best_axis] >= 10 && axis_votes[best_axis] > axis_votes[1-best_axis] * 3) preferred_axis.store(best_axis);
    }
    GLint matrix_mode = 0; glGetIntegerv(GL_MATRIX_MODE, &matrix_mode);
    if (matrix_mode != GL_MODELVIEW) return;
    std::array<GLfloat, 16> projection{}; glGetFloatv(GL_PROJECTION_MATRIX, projection.data());
    if (std::abs(projection[11] + 1) > 0.01 || std::abs(projection[15]) > 0.01) return;
    RenderBox box;
    box.context = wglGetCurrentContext();box.entity=best_entity->address;box.name=best_entity->name;box.item=best_entity->item;box.ammo=best_entity->ammo;box.health=best_entity->health;
    glGetDoublev(GL_MODELVIEW_MATRIX, box.modelview.data());
    glGetDoublev(GL_PROJECTION_MATRIX, box.projection.data());
    glGetIntegerv(GL_VIEWPORT, box.viewport.data());
    box.width = best_axis ? best_entity->max.z-best_entity->min.z : best_entity->max.x-best_entity->min.x;
    box.depth = best_axis ? best_entity->max.x-best_entity->min.x : best_entity->max.z-best_entity->min.z;
    box.height = best_entity->max.y-best_entity->min.y;
    pending_boxes.push_back(box);
    drawn.insert(best_entity->address);

}

unsigned render_pending() {
    static std::mutex render_mutex;
    std::unique_lock<std::mutex> render_lock(render_mutex,std::try_to_lock);
    if(!render_lock.owns_lock()||inside_draw)return 0;
    struct DrawScope{DrawScope(){inside_draw=true;}~DrawScope(){inside_draw=false;}} draw_scope;
    if (!wglGetCurrentContext()) return 0;
    if (stop_requested.load()) { client_gui::shutdown(); return 0; }
    auto shared=std::atomic_load(&latest_frame);
    if(!shared)client_gui::display::set_data({});else {auto hud=shared->hud;hud.ping_ms=shared->ballistics.ping_valid?shared->ballistics.ping_ms:-1;client_gui::display::set_scene_data(hud);}
    if (!client_gui::begin_frame(wglGetCurrentDC(), directory, drawing_enabled)) return 0;
    inside_draw = true;client_gui::native_skins::end();client_gui::saturation::apply();update_game_effects();client_gui::fullbright::update();
    static client_gui::prediction::Tracker velocity_tracker;static Address velocity_world{};
    unsigned rendered = 0;
    if(!shared)client_gui::fastloot::release();
    if(shared) {
        Frame frame=*shared;refresh_camera(frame);
        for(const auto& box:pending_boxes)if(box.context==wglGetCurrentContext()&&std::isfinite(box.projection[5])&&box.projection[5]>0&&std::abs(box.projection[11]+1)<.01&&std::abs(box.projection[15])<.01){frame.projection_matrix=box.projection;break;}
        if(frame.world!=velocity_world){velocity_tracker.reset();velocity_world=frame.world;}
        if(frame.camera_valid) {
            int axis=preferred_axis.load();if(axis<0)axis=1;
            std::vector<client_gui::ArrowTarget> targets;
            std::vector<client_gui::aim::Candidate> aim_targets;
            client_gui::prediction::Result idle_prediction;idle_prediction.status=!client_gui::detail::aim_predict?client_gui::prediction::Status::Off:!frame.ballistics.valid?client_gui::prediction::Status::NoProfile:!frame.ballistics.ping_valid?client_gui::prediction::Status::NoPing:client_gui::detail::aim_predict_mode==1?client_gui::prediction::Status::Normal:client_gui::prediction::Status::Smart;client_gui::prediction::record(idle_prediction);
            auto hud=frame.hud;hud.ping_ms=frame.ballistics.ping_valid?frame.ballistics.ping_ms:-1;double best_hover=.04;
            for(const auto& entity:frame.entities) {
                double dx=(entity.min.x+entity.max.x)/2-frame.origins[0].x;
                double dy=entity.min.y-frame.origins[0].y;
                double dz=(entity.min.z+entity.max.z)/2-frame.origins[0].z;
                double x=axis?dz:dx,z=axis?dx:dz;
                auto direction=client_gui::world_direction(frame.camera_matrix,x,z);
                const auto& view=frame.camera_matrix;const auto& projection=frame.projection_matrix;
                double ey=dy+.1,ex=view[0]*x+view[4]*ey+view[8]*z+view[12],vy=view[1]*x+view[5]*ey+view[9]*z+view[13],ez=view[2]*x+view[6]*ey+view[10]*z+view[14];
                double cx=projection[0]*ex+projection[4]*vy+projection[8]*ez+projection[12],cy=projection[1]*ex+projection[5]*vy+projection[9]*ez+projection[13],cw=projection[3]*ex+projection[7]*vy+projection[11]*ez+projection[15];
                if(cw>1e-6&&std::abs(cx)<=cw&&std::abs(cy)<=cw){auto display=ImGui::GetIO().DisplaySize;direction.screen_x=static_cast<float>((cx/cw+1)*display.x/2);direction.screen_y=static_cast<float>((1-cy/cw)*display.y/2);direction.projected=true;}
                targets.push_back(direction);
                auto tracking_id=entity.name.empty()?entity.address:std::hash<std::string>{}(entity.name);
                auto velocity=velocity_tracker.observe(tracking_id,{(entity.min.x+entity.max.x)/2,entity.min.y,(entity.min.z+entity.max.z)/2},frame.sample_tick*.001);
                double fraction=client_gui::detail::aim_part==0?.92:client_gui::detail::aim_part==1?.63:.16;
                double target_y=dy+(entity.max.y-entity.min.y)*fraction;const auto& camera=frame.camera_matrix;
                auto captured=std::find_if(pending_boxes.begin(),pending_boxes.end(),[&](const auto& b){return b.entity==entity.address&&b.context==wglGetCurrentContext();});
                auto visible=depth_targets.find(entity.address);
                if(visible!=depth_targets.end()&&GetTickCount64()-frame.sample_tick<=150&&(!client_gui::friends::filter||!client_gui::friends::contains(entity.name))){
                    double age=std::clamp((GetTickCount64()-frame.sample_tick)*.001,0.,.25);
                    for(auto candidate:visible->second){
                        double wx=camera[0]*candidate.x+camera[1]*candidate.y+camera[2]*candidate.z;
                        double wy=camera[4]*candidate.x+camera[5]*candidate.y+camera[6]*candidate.z;
                        double wz=camera[8]*candidate.x+camera[9]*candidate.y+camera[10]*candidate.z;
                        auto lead=client_gui::prediction::calculate({axis?wz:wx,wy,axis?wx:wz},velocity,client_gui::detail::aim_predict,client_gui::detail::aim_predict_mode,client_gui::detail::aim_predict_ms*.001,frame.ballistics,age);
                        client_gui::prediction::record(lead);
                        if(lead.status==client_gui::prediction::Status::OutOfRange)continue;
                        double lx=axis?lead.offset.z:lead.offset.x,lz=axis?lead.offset.x:lead.offset.z;
                        candidate.distance=std::hypot(std::hypot(candidate.x,candidate.y),candidate.z);candidate.lead_x=camera[0]*lx+camera[4]*lead.offset.y+camera[8]*lz;candidate.lead_y=camera[1]*lx+camera[5]*lead.offset.y+camera[9]*lz;candidate.lead_z=camera[2]*lx+camera[6]*lead.offset.y+camera[10]*lz;aim_targets.push_back(candidate);
                    }
                }
                if(drawing_enabled.load()) {
                    auto model=frame.camera_matrix;
                    for(int row=0;row<4;++row)model[12+row]+=model[row]*x+model[4+row]*dy+model[8+row]*z;
                    double width=axis?entity.max.z-entity.min.z:entity.max.x-entity.min.x;
                    double depth=axis?entity.max.x-entity.min.x:entity.max.z-entity.min.z;

                    if(captured!=pending_boxes.end()){if(client_gui::draw_box(captured->modelview,captured->projection,captured->viewport,captured->width,captured->height,captured->depth,entity.name,entity.item,entity.ammo,entity.health))++rendered;}
                    else if(client_gui::draw_box(model,frame.projection_matrix,frame.viewport,width,entity.max.y-entity.min.y,depth,entity.name,entity.item,entity.ammo,entity.health))++rendered;
                }
            }
            for(const auto& entity:frame.entities){double dx=(entity.min.x+entity.max.x)/2-frame.origins[0].x,dz=(entity.min.z+entity.max.z)/2-frame.origins[0].z,dy=(entity.min.y+entity.max.y)/2-frame.origins[0].y,x=axis?dz:dx,z=axis?dx:dz;auto& v=frame.camera_matrix;double ex=v[0]*x+v[4]*dy+v[8]*z+v[12],ey=v[1]*x+v[5]*dy+v[9]*z+v[13],ez=v[2]*x+v[6]*dy+v[10]*z+v[14];double error=ez<0?std::hypot(ex,ey)/-ez:1e30;if(error<best_hover&&drawn.count(entity.address)){best_hover=error;hud.target={entity.name,static_cast<float>(std::hypot(std::hypot(dx,dz),dy))};}}
            if(drawing_enabled.load()&&client_gui::world_esp::enabled)for(const auto& marker:frame.markers){
                if(!client_gui::world_esp::visible(marker.kind))continue;
                double dx=marker.position.x-frame.origins[0].x,dy=marker.position.y-frame.origins[0].y,dz=marker.position.z-frame.origins[0].z;
                double distance=std::hypot(std::hypot(dx,dz),dy);if(distance>client_gui::world_esp::distance)continue;
                double x=axis?dz:dx,z=axis?dx:dz;auto& v=frame.camera_matrix;auto& p=frame.projection_matrix;
                double ex=v[0]*x+v[4]*dy+v[8]*z+v[12],ey=v[1]*x+v[5]*dy+v[9]*z+v[13],ez=v[2]*x+v[6]*dy+v[10]*z+v[14];
                double cx=p[0]*ex+p[4]*ey+p[8]*ez+p[12],cy=p[1]*ex+p[5]*ey+p[9]*ez+p[13],cw=p[3]*ex+p[7]*ey+p[11]*ez+p[15];
                if(cw<=1e-6||std::abs(cx)>cw||std::abs(cy)>cw)continue;
                auto display=ImGui::GetIO().DisplaySize;ImVec2 point{float((cx/cw+1)*display.x/2),float((1-cy/cw)*display.y/2)};
                std::string text=marker.kind==client_gui::world_esp::Kind::Item?client_gui::items::display_name(marker.identifier):client_gui::world_esp::label(marker.kind);
                if(marker.kind==client_gui::world_esp::Kind::Corpse){
                    text="Труп";
                    if(!marker.owner.empty())text+=" "+marker.owner;
                }
                auto* font=client_gui::detail::esp_font?client_gui::detail::esp_font:client_gui::detail::regular;
                if(!font)continue;
                auto size=font->CalcTextSizeA(font->FontSize,1e6f,0,text.c_str());float scale=font->FontSize/14.f;
                point.x=std::floor(point.x-size.x/2);point.y=std::floor(point.y);
                auto* layer=client_gui::draw_layer(client_gui::Layer::Esp);
                layer->AddRectFilled({point.x-4*scale,point.y-3*scale},{point.x+size.x+4*scale,point.y+size.y+3*scale},IM_COL32(0,0,0,150));
                layer->AddText(font,font->FontSize,point,IM_COL32(245,245,245,255),text.c_str());
                if(marker.kind==client_gui::world_esp::Kind::Item){
                    if(const auto* icon=client_gui::items::find(marker.identifier)){
                        float icon_size=32*scale,center=point.x+size.x*.5f,bottom=point.y-7*scale;
                        ImVec2 lo{std::round(center-icon_size*.5f),std::round(bottom-icon_size)},hi{lo.x+icon_size,lo.y+icon_size};
                        for(int ox=-1;ox<=1;++ox)for(int oy=-1;oy<=1;++oy){
                            if(!ox&&!oy)continue;
                            layer->AddImage(static_cast<ImTextureID>(icon->atlas),{lo.x+ox*scale,lo.y+oy*scale},{hi.x+ox*scale,hi.y+oy*scale},{icon->u0,icon->v0},{icon->u1,icon->v1},IM_COL32(0,0,0,150));
                        }
                        layer->AddImage(static_cast<ImTextureID>(icon->atlas),lo,hi,{icon->u0,icon->v0},{icon->u1,icon->v1});
                    }
                }
            }
            client_gui::particles::step(frame,axis);
            client_gui::display::set_data(std::move(hud));
            client_gui::draw_arrows(targets);
            client_gui::aim::draw_fov(frame.projection_matrix,frame.base_fov);client_gui::aim::configure_control(frame.mouse_sensitivity,frame.base_fov,frame.invert_mouse,frame.camera_matrix,frame.projection_matrix,frame.input_valid);client_gui::aim::update(aim_targets,axis,depth_captured&&depth_ready.load());
            loot_bridge::text_input.store(ImGui::GetIO().WantTextInput);
        } else if(drawing_enabled.load())for(const auto& box:pending_boxes) {
            if(box.context==wglGetCurrentContext()&&client_gui::draw_box(box.modelview,box.projection,box.viewport,box.width,box.height,box.depth,box.name,box.item,box.ammo,box.health))++rendered;
        }
    }
    {auto snapshot=std::atomic_load(&latest_frame);
     bool available=snapshot&&snapshot->camera_valid&&snapshot->aiming_valid&&!snapshot->screen_open&&
        !client_gui::detail::menu_open.load()&&GetTickCount64()-snapshot->sample_tick<300;
     client_gui::crosshair::draw(snapshot&&snapshot->aiming,available);}
    client_gui::hit_notification::draw();
    client_gui::end_frame();
    inside_draw = false;
    return rendered;
}
thread_local bool viewmodel_applied=false;
void apply_viewmodel();
void APIENTRY translate_f(GLfloat x, GLfloat y, GLfloat z) {
    CallbackGuard guard;
    original_translate_f(x,y,z);
    apply_viewmodel();
    try { observe_translation(x,y,z); } catch (...) { inside_draw = false; }
}
void APIENTRY translate_d(GLdouble x, GLdouble y, GLdouble z) {
    CallbackGuard guard;
    original_translate_d(x,y,z);
    try { observe_translation(x,y,z); } catch (...) { inside_draw = false; }
}
void reset_hurt_sequence();
void reset_freecam_frame();
BOOL WINAPI swap(HDC dc) {
    CallbackGuard guard;
    install_context_hooks();
    swap_count.fetch_add(1);
    static bool toggle_held = false, stop_held = false, menu_held = false;
    HWND foreground = GetForegroundWindow();
    DWORD foreground_pid = 0;
    if (foreground) GetWindowThreadProcessId(foreground, &foreground_pid);
    if (foreground && foreground_pid == GetCurrentProcessId()) {
        bool menu = (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0;
        if (menu && !menu_held) client_gui::detail::menu_open.store(!client_gui::detail::menu_open.load());
        menu_held = menu;
        bool toggle = (GetAsyncKeyState(VK_F8) & 0x8000) != 0, stop = (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
        if (toggle && !toggle_held) drawing_enabled.store(!drawing_enabled.load());
        if (stop && !stop_held) stop_requested.store(true);
        toggle_held = toggle; stop_held = stop;
    }
    rendered_last_frame.store(render_pending());
    client_gui::chams::cancel();reset_hurt_sequence();reset_freecam_frame();hand_pass=false;viewmodel_applied=false;client_gui::viewmodel::reset();drawn.clear(); pending_boxes.clear();depth_targets.clear();depth_captured=false;client_gui::hands::end_frame();client_gui::particles::end_depth_frame();
    client_gui::zoom::next_frame();client_gui::ambience::next_frame();
    return original_swap(dc);
}


using MatrixFFn=void(APIENTRY*)(const GLfloat*);using MatrixDFn=void(APIENTRY*)(const GLdouble*);
using FrustumFn=void(APIENTRY*)(GLdouble,GLdouble,GLdouble,GLdouble,GLdouble,GLdouble);
MatrixFFn original_load_f{},original_mult_f{};MatrixDFn original_load_d{},original_mult_d{};FrustumFn original_frustum{};
using GetFloatFn=void(APIENTRY*)(GLenum,GLfloat*);
GetFloatFn original_get_float{};
thread_local bool freecam_applied=false;
void reset_freecam_frame(){freecam_applied=false;if(!client_gui::freecam::enabled||!std::atomic_load(&latest_frame))client_gui::freecam::reset();}
void APIENTRY get_float(GLenum name,GLfloat* values){
    CallbackGuard guard;
    if(name==GL_MODELVIEW_MATRIX&&!inside_draw&&!stop_requested.load()&&client_gui::ready()&&wglGetCurrentContext()==client_gui::detail::game_context&&!freecam_applied&&camera_capture_target(values)){
        freecam_applied=true;
        auto shared=std::atomic_load(&latest_frame);
        if(!shared){client_gui::freecam::reset();}
        else{
            Frame frame=*shared;refresh_camera(frame);
            // Render origins come from the current renderer, while the view is captured directly.
            if(!frame.camera_valid)client_gui::freecam::reset();
            else{
                std::array<double,16> view{};glGetDoublev(GL_MODELVIEW_MATRIX,view.data());
                int axis=preferred_axis.load();if(axis<0)axis=1;
                auto origin=frame.origins[0];
                bool focused=GetForegroundWindow()==client_gui::detail::game_window;
                bool input=focused&&!client_gui::detail::menu_open.load()&&!frame.screen_open&&!ImGui::GetIO().WantTextInput&&!weaver::binds::captureTarget()&&!weaver::binds::captureSetting();
                auto key=[](int code){return (GetAsyncKeyState(code)&0x8000)?1.:0.;};
                bool applied=client_gui::freecam::controller.step(view,{axis?origin.z:origin.x,origin.y,axis?origin.x:origin.z},frame.world,GetTickCount64()*.001,client_gui::freecam::enabled,input,key('W')-key('S'),key('D')-key('A'),key(VK_SPACE)-key(VK_CONTROL),key(VK_SHIFT)!=0,client_gui::freecam::speed);
                client_gui::freecam::active.store(applied);
                if(applied){GLint mode=0;glGetIntegerv(GL_MATRIX_MODE,&mode);glMatrixMode(GL_MODELVIEW);original_load_d(view.data());glMatrixMode(mode);update_screen_walk(client_gui::detail::menu_open.load(),false,false,focused);}
            }
        }
    }
    original_get_float(name,values);
}
bool zoom_projection(){if(inside_draw||stop_requested.load()||!client_gui::ready()||wglGetCurrentContext()!=client_gui::detail::game_context)return false;GLint mode=0;glGetIntegerv(GL_MATRIX_MODE,&mode);return mode==GL_PROJECTION;}
void APIENTRY load_f(const GLfloat* m){CallbackGuard guard;if(zoom_projection()&&m){std::array<float,16> copy;std::copy_n(m,16,copy.begin());client_gui::zoom::projection(copy.data());original_load_f(copy.data());}else original_load_f(m);}
void APIENTRY mult_f(const GLfloat* m){CallbackGuard guard;if(zoom_projection()&&m){std::array<float,16> copy;std::copy_n(m,16,copy.begin());client_gui::zoom::projection(copy.data());original_mult_f(copy.data());}else original_mult_f(m);}
void APIENTRY load_d(const GLdouble* m){CallbackGuard guard;if(zoom_projection()&&m){std::array<double,16> copy;std::copy_n(m,16,copy.begin());client_gui::zoom::projection(copy.data());original_load_d(copy.data());}else original_load_d(m);}
void APIENTRY mult_d(const GLdouble* m){CallbackGuard guard;if(zoom_projection()&&m){std::array<double,16> copy;std::copy_n(m,16,copy.begin());client_gui::zoom::projection(copy.data());original_mult_d(copy.data());}else original_mult_d(m);}
void APIENTRY frustum(GLdouble l,GLdouble r,GLdouble b,GLdouble t,GLdouble n,GLdouble f){CallbackGuard guard;if(zoom_projection()){std::array<double,16> m{};m[0]=(2*n)/(r-l);m[5]=(2*n)/(t-b);m[11]=-1;client_gui::zoom::projection(m.data());double xscale=m[0]/((2*n)/(r-l)),yscale=m[5]/((2*n)/(t-b));l/=xscale;r/=xscale;b/=yscale;t/=yscale;}original_frustum(l,r,b,t,n,f);}



using RotateFn=void(APIENTRY*)(GLfloat,GLfloat,GLfloat,GLfloat);RotateFn original_rotate{};
struct HurtSequence {int phase{};float angle{},roll{};HGLRC context{};std::array<double,16> before{},after{};};
thread_local HurtSequence hurt_sequence;
void reset_hurt_sequence(){hurt_sequence.phase=0;}std::atomic<unsigned> hurt_cancellations{0};
unsigned hurt_cancel_count(){return hurt_cancellations.load();}
void APIENTRY rotate(GLfloat angle,GLfloat x,GLfloat y,GLfloat z){CallbackGuard guard;auto& s=hurt_sequence;
 if(inside_draw||stop_requested.load()||!client_gui::detail::no_render||!client_gui::detail::cancel_hurt||!client_gui::ready()||wglGetCurrentContext()!=client_gui::detail::game_context){s.phase=0;original_rotate(angle,x,y,z);return;}
 GLint mode=0,depth=0;glGetIntegerv(GL_MATRIX_MODE,&mode);glGetIntegerv(GL_MODELVIEW_STACK_DEPTH,&depth);std::array<double,16> current{};glGetDoublev(GL_MODELVIEW_MATRIX,current.data());
 bool camera=mode==GL_MODELVIEW&&depth<=2&&std::hypot(std::hypot(current[12],current[13]),current[14])<4;
 bool continuous=s.phase&&s.context==wglGetCurrentContext();for(unsigned i=0;i<16&&continuous;++i)continuous=std::abs(current[i]-s.after[i])<1e-6;
 bool yaw=x==0&&y==1&&z==0,roll=x==0&&y==0&&z==1;
 if(camera&&continuous&&s.phase==2&&yaw&&std::abs(angle+s.angle)<.0001f){original_load_d(s.before.data());s.phase=0;hurt_cancellations.fetch_add(1);return;}
 if(camera&&continuous&&s.phase==1&&roll&&std::isfinite(angle)&&std::abs(angle)<=14){s.phase=2;s.roll=angle;}
 else if(camera&&yaw&&std::isfinite(angle)){s.phase=1;s.angle=angle;s.before=current;s.context=wglGetCurrentContext();}else s.phase=0;
 original_rotate(angle,x,y,z);if(s.phase)glGetDoublev(GL_MODELVIEW_MATRIX,s.after.data());
}

// Проход отрисовки рук ограничен очисткой глубины и переходом в орто-проекцию:
// внутри него первая же трансформация принадлежит модели в руках, поэтому
// собственный сдвиг накладывается сразу после неё.
void apply_viewmodel() {
    namespace vm=client_gui::viewmodel;
    if(!hand_pass||viewmodel_applied||!vm::enabled||inside_draw||stop_requested.load())return;
    if(!client_gui::ready()||wglGetCurrentContext()!=client_gui::detail::game_context)return;
    GLint mode=0;glGetIntegerv(GL_MATRIX_MODE,&mode);
    if(mode!=GL_MODELVIEW)return;
    viewmodel_applied=true;
    original_translate_f(vm::offset_x,vm::offset_y,vm::offset_z);
    if(vm::pitch)original_rotate(vm::pitch,1,0,0);
    if(vm::yaw)original_rotate(vm::yaw,0,1,0);
    if(vm::roll)original_rotate(vm::roll,0,0,1);
    float scale=vm::scale>.05f?vm::scale:.05f;
    if(scale!=1)glScalef(scale,scale,scale);
    vm::active.store(true);
}

using ClearFn=void(APIENTRY*)(GLbitfield);using OrthoFn=void(APIENTRY*)(GLdouble,GLdouble,GLdouble,GLdouble,GLdouble,GLdouble);
ClearFn original_clear{};OrthoFn original_ortho{};
void APIENTRY clear(GLbitfield flags){CallbackGuard guard;if(!inside_draw&&!stop_requested.load()&&flags==GL_DEPTH_BUFFER_BIT){try{capture_aim_depth();}catch(...){depth_targets.clear();depth_ready.store(false);}inside_draw=true;client_gui::particles::capture_world_depth();client_gui::ambience::draw();inside_draw=false;client_gui::hands::capture();hand_pass=true;viewmodel_applied=false;inside_draw=true;try{auto frame=std::atomic_load(&latest_frame);client_gui::native_skins::begin(frame?client_gui::native_skins::Target{frame->skin_weapon.empty()?frame->local_item:frame->skin_weapon,frame->skin_textures}:client_gui::native_skins::Target{},frame&&client_gui::ready()&&wglGetCurrentContext()==client_gui::detail::game_context&&GetTickCount64()-frame->sample_tick<250);}catch(...){client_gui::native_skins::end();}inside_draw=false;}original_clear(flags);}
void APIENTRY ortho(GLdouble l,GLdouble r,GLdouble b,GLdouble t,GLdouble n,GLdouble f){CallbackGuard guard;if(!inside_draw&&!stop_requested.load()){inside_draw=true;client_gui::native_skins::end();inside_draw=false;client_gui::hands::composite();hand_pass=false;}original_ortho(l,r,b,t,n,f);}

using BindTextureFn=void(APIENTRY*)(GLenum,GLuint);BindTextureFn original_bind_texture{};
BindTextureFn original_driver_bind{};
HGLRC texture_hook_context{};
struct BindScope{bool previous=binding_texture;BindScope(){binding_texture=true;}~BindScope(){binding_texture=previous;}};
void APIENTRY bind_texture(GLenum target,GLuint id){CallbackGuard guard;if(inside_draw||binding_texture||stop_requested.load())original_bind_texture(target,id);else{BindScope scope;client_gui::fullbright::bind_texture(original_bind_texture,target,client_gui::native_skins::remap(target,id));}}
void APIENTRY driver_bind_texture(GLenum target,GLuint id){CallbackGuard guard;if(inside_draw||binding_texture||stop_requested.load())original_driver_bind(target,id);else{BindScope scope;client_gui::fullbright::bind_texture(original_driver_bind,target,client_gui::native_skins::remap(target,id));}}
void install_context_hooks(){
 HGLRC context=wglGetCurrentContext();if(!context||context==texture_hook_context||original_driver_bind||stop_requested.load())return;texture_hook_context=context;
 auto driver=reinterpret_cast<void*>(wglGetProcAddress("glBindTexture"));auto exported=reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"),"glBindTexture"));
 if(!driver||reinterpret_cast<uintptr_t>(driver)<=3||driver==reinterpret_cast<void*>(-1))return;
 if(driver==exported){client_gui::native_skins::direct_remap.store(true);return;}
 if(MH_CreateHook(driver,reinterpret_cast<void*>(&driver_bind_texture),reinterpret_cast<void**>(&original_driver_bind))==MH_OK){
  if(MH_EnableHook(driver)==MH_OK){client_gui::native_skins::direct_remap.store(true);log_line("Driver texture binding bridge enabled");}
  else{MH_RemoveHook(driver);original_driver_bind=nullptr;}
 }
}
using UploadTextureFn=void(APIENTRY*)(GLenum,GLint,GLint,GLint,GLsizei,GLsizei,GLenum,GLenum,const void*);UploadTextureFn original_upload{};
void APIENTRY upload_texture(GLenum target,GLint level,GLint x,GLint y,GLsizei w,GLsizei h,GLenum format,GLenum type,const void* data){CallbackGuard guard;if(inside_draw||stop_requested.load())original_upload(target,level,x,y,w,h,format,type,data);else client_gui::fullbright::upload(original_upload,target,level,x,y,w,h,format,type,data);}
void check_hook(MH_STATUS status, const char* stage) { if (status != MH_OK) throw std::runtime_error(std::string(stage) + ": " + MH_StatusToString(status)); }
void install_hooks() {
        check_hook(MH_Initialize(), "initialize"); hooks_initialized = true;
        check_hook(MH_CreateHookApi(L"gdi32.dll", "SwapBuffers", reinterpret_cast<void*>(&swap), reinterpret_cast<void**>(&original_swap)), "SwapBuffers");
        check_hook(MH_CreateHookApi(L"opengl32.dll", "glTranslatef", reinterpret_cast<void*>(&translate_f), reinterpret_cast<void**>(&original_translate_f)), "glTranslatef");
        check_hook(MH_CreateHookApi(L"opengl32.dll", "glTranslated", reinterpret_cast<void*>(&translate_d), reinterpret_cast<void**>(&original_translate_d)), "glTranslated");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glLoadMatrixf",reinterpret_cast<void*>(&load_f),reinterpret_cast<void**>(&original_load_f)),"glLoadMatrixf");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glMultMatrixf",reinterpret_cast<void*>(&mult_f),reinterpret_cast<void**>(&original_mult_f)),"glMultMatrixf");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glLoadMatrixd",reinterpret_cast<void*>(&load_d),reinterpret_cast<void**>(&original_load_d)),"glLoadMatrixd");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glMultMatrixd",reinterpret_cast<void*>(&mult_d),reinterpret_cast<void**>(&original_mult_d)),"glMultMatrixd");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glFrustum",reinterpret_cast<void*>(&frustum),reinterpret_cast<void**>(&original_frustum)),"glFrustum");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glClear",reinterpret_cast<void*>(&clear),reinterpret_cast<void**>(&original_clear)),"glClear");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glOrtho",reinterpret_cast<void*>(&ortho),reinterpret_cast<void**>(&original_ortho)),"glOrtho");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glRotatef",reinterpret_cast<void*>(&rotate),reinterpret_cast<void**>(&original_rotate)),"glRotatef");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glBindTexture",reinterpret_cast<void*>(&bind_texture),reinterpret_cast<void**>(&original_bind_texture)),"glBindTexture");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glTexSubImage2D",reinterpret_cast<void*>(&upload_texture),reinterpret_cast<void**>(&original_upload)),"glTexSubImage2D");
        check_hook(MH_CreateHookApi(L"opengl32.dll","glGetFloatv",reinterpret_cast<void*>(&get_float),reinterpret_cast<void**>(&original_get_float)),"glGetFloatv");
        loot_bridge::install();
        check_hook(MH_EnableHook(MH_ALL_HOOKS), "enable");
}
void remove_hooks() {
    loot_bridge::stop();
    if (hooks_initialized) MH_DisableHook(MH_ALL_HOOKS);
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (callbacks.load() && GetTickCount64() < deadline) Sleep(10);
    if (hooks_initialized && !callbacks.load()) { MH_RemoveHook(MH_ALL_HOOKS); MH_Uninitialize(); original_driver_bind=nullptr;texture_hook_context=nullptr;client_gui::native_skins::direct_remap.store(false); }
    hooks_initialized=false;
}
std::size_t pending_count() {return pending_boxes.size();}
}
