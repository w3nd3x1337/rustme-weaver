#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/client.hpp"
#include "client/hooks/hooks.hpp"
#include "client/render/renderer.hpp"
#include "client/modules/combat/aimbot.hpp"
#include "client/modules/visuals/zoom.hpp"
#include "client/modules/visuals/hands.hpp"
#include "client/modules/display/hud.hpp"
#include "client/modules/combat/prediction.hpp"
#include "client/modules/visuals/fullbright.hpp"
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
namespace internal_client {
using SwapFn=BOOL (WINAPI*)(HDC);
using TranslateFFn=void (APIENTRY*)(GLfloat,GLfloat,GLfloat);
using TranslateDFn=void (APIENTRY*)(GLdouble,GLdouble,GLdouble);
SwapFn original_swap{};
TranslateFFn original_translate_f{};
TranslateDFn original_translate_d{};
thread_local bool inside_draw = false;
thread_local std::unordered_set<Address> drawn;
struct RenderBox {
    HGLRC context{};Address entity{};std::string name;
    std::array<GLdouble, 16> modelview{}, projection{};
    std::array<GLint, 4> viewport{};
    double width{}, height{}, depth{};
};
thread_local std::vector<RenderBox> pending_boxes;
std::array<unsigned,2> axis_votes{};
std::atomic<unsigned> callbacks{0};
bool hooks_initialized{};
struct CallbackGuard { CallbackGuard() { callbacks.fetch_add(1); } ~CallbackGuard() { callbacks.fetch_sub(1); } };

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
    box.context = wglGetCurrentContext();box.entity=best_entity->address;box.name=best_entity->name;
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
    if (!wglGetCurrentContext()) return 0;
    if (stop_requested.load()) { client_gui::shutdown(); return 0; }
    auto shared=std::atomic_load(&latest_frame);
    if(!shared)client_gui::display::set_data({});else client_gui::display::set_scene_data(shared->hud);
    if (!client_gui::begin_frame(wglGetCurrentDC(), directory, drawing_enabled)) return 0;
    inside_draw = true;update_game_effects();client_gui::fullbright::update();
    static client_gui::prediction::Tracker velocity_tracker;static Address velocity_world{};
    unsigned rendered = 0;
    if(shared) {
        Frame frame=*shared;refresh_camera(frame);if(frame.world!=velocity_world){velocity_tracker.reset();velocity_world=frame.world;}
        if(frame.camera_valid) {
            int axis=preferred_axis.load();if(axis<0)axis=1;
            std::vector<client_gui::ArrowTarget> targets;
            std::vector<client_gui::aim::Candidate> aim_targets;
            client_gui::prediction::set_status(!client_gui::detail::aim_predict?client_gui::prediction::Status::Off:client_gui::detail::aim_predict_mode==1?client_gui::prediction::Status::Normal:!frame.ballistics.valid?client_gui::prediction::Status::NoProfile:!frame.ballistics.ping_valid?client_gui::prediction::Status::NoPing:client_gui::prediction::Status::Smart);
            auto hud=frame.hud;double best_hover=.04;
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
                auto velocity=velocity_tracker.observe(entity.address,{(entity.min.x+entity.max.x)/2,entity.min.y,(entity.min.z+entity.max.z)/2},frame.sample_tick*.001);
                double fraction=client_gui::detail::aim_part==0?.92:client_gui::detail::aim_part==1?.63:.16;
                double target_y=dy+(entity.max.y-entity.min.y)*fraction;const auto& camera=frame.camera_matrix;
                auto captured=std::find_if(pending_boxes.begin(),pending_boxes.end(),[&](const auto& b){return b.entity==entity.address&&b.context==wglGetCurrentContext();});
                if(captured!=pending_boxes.end()){auto& m=captured->modelview;double height=captured->height*fraction;aim_targets.push_back({entity.address,m[4]*height+m[12],m[5]*height+m[13],m[6]*height+m[14],true});}
                else aim_targets.push_back({entity.address,camera[0]*x+camera[4]*target_y+camera[8]*z+camera[12],camera[1]*x+camera[5]*target_y+camera[9]*z+camera[13],camera[2]*x+camera[6]*target_y+camera[10]*z+camera[14],false});
                auto lead=client_gui::prediction::calculate({dx,dy+(entity.max.y-entity.min.y)*fraction,dz},velocity,client_gui::detail::aim_predict,client_gui::detail::aim_predict_mode,client_gui::detail::aim_predict_ms*.001,frame.ballistics);client_gui::prediction::set_status(lead.status);double lx=axis?lead.offset.z:lead.offset.x,lz=axis?lead.offset.x:lead.offset.z;auto& candidate=aim_targets.back();candidate.lead_x=camera[0]*lx+camera[4]*lead.offset.y+camera[8]*lz;candidate.lead_y=camera[1]*lx+camera[5]*lead.offset.y+camera[9]*lz;candidate.lead_z=camera[2]*lx+camera[6]*lead.offset.y+camera[10]*lz;
                if(drawing_enabled.load()) {
                    auto model=frame.camera_matrix;
                    for(int row=0;row<4;++row)model[12+row]+=model[row]*x+model[4+row]*dy+model[8+row]*z;
                    double width=axis?entity.max.z-entity.min.z:entity.max.x-entity.min.x;
                    double depth=axis?entity.max.x-entity.min.x:entity.max.z-entity.min.z;

                    if(captured!=pending_boxes.end()){if(client_gui::draw_box(captured->modelview,captured->projection,captured->viewport,captured->width,captured->height,captured->depth,entity.name))++rendered;}
                    else if(client_gui::draw_box(model,frame.projection_matrix,frame.viewport,width,entity.max.y-entity.min.y,depth,entity.name))++rendered;
                }
            }
            for(const auto& entity:frame.entities){double dx=(entity.min.x+entity.max.x)/2-frame.origins[0].x,dz=(entity.min.z+entity.max.z)/2-frame.origins[0].z,dy=(entity.min.y+entity.max.y)/2-frame.origins[0].y,x=axis?dz:dx,z=axis?dx:dz;auto& v=frame.camera_matrix;double ex=v[0]*x+v[4]*dy+v[8]*z+v[12],ey=v[1]*x+v[5]*dy+v[9]*z+v[13],ez=v[2]*x+v[6]*dy+v[10]*z+v[14];double error=ez<0?std::hypot(ex,ey)/-ez:1e30;if(error<best_hover&&drawn.count(entity.address)){best_hover=error;hud.target={entity.name,static_cast<float>(std::hypot(std::hypot(dx,dz),dy))};}}
            client_gui::display::set_data(std::move(hud));
            client_gui::draw_arrows(targets);
            client_gui::aim::draw_fov(frame.projection_matrix);client_gui::aim::configure_control(frame.mouse_sensitivity,frame.base_fov,frame.invert_mouse,frame.camera_matrix,frame.projection_matrix,frame.input_valid);client_gui::aim::update(aim_targets);
        } else if(drawing_enabled.load())for(const auto& box:pending_boxes) {
            if(box.context==wglGetCurrentContext()&&client_gui::draw_box(box.modelview,box.projection,box.viewport,box.width,box.height,box.depth,box.name))++rendered;
        }
    }
    client_gui::end_frame();
    inside_draw = false;
    return rendered;
}
void APIENTRY translate_f(GLfloat x, GLfloat y, GLfloat z) {
    CallbackGuard guard;
    original_translate_f(x,y,z);
    try { observe_translation(x,y,z); } catch (...) { inside_draw = false; }
}
void APIENTRY translate_d(GLdouble x, GLdouble y, GLdouble z) {
    CallbackGuard guard;
    original_translate_d(x,y,z);
    try { observe_translation(x,y,z); } catch (...) { inside_draw = false; }
}
void reset_hurt_sequence();
BOOL WINAPI swap(HDC dc) {
    CallbackGuard guard;
    swap_count.fetch_add(1);
    static bool toggle_held = false, stop_held = false;
    HWND window = WindowFromDC(dc);
    if (window && GetForegroundWindow() == window) {
        bool toggle = (GetAsyncKeyState(VK_F8) & 0x8000) != 0, stop = (GetAsyncKeyState(VK_F10) & 0x8000) != 0;
        if (toggle && !toggle_held) drawing_enabled.store(!drawing_enabled.load());
        if (stop && !stop_held) stop_requested.store(true);
        toggle_held = toggle; stop_held = stop;
    }
    rendered_last_frame.store(render_pending());
    reset_hurt_sequence();drawn.clear(); pending_boxes.clear();client_gui::hands::end_frame();
    client_gui::zoom::next_frame();
    return original_swap(dc);
}


using MatrixFFn=void(APIENTRY*)(const GLfloat*);using MatrixDFn=void(APIENTRY*)(const GLdouble*);
using FrustumFn=void(APIENTRY*)(GLdouble,GLdouble,GLdouble,GLdouble,GLdouble,GLdouble);
MatrixFFn original_load_f{},original_mult_f{};MatrixDFn original_load_d{},original_mult_d{};FrustumFn original_frustum{};
bool zoom_projection(){if(inside_draw||stop_requested.load()||!client_gui::ready()||wglGetCurrentContext()!=client_gui::detail::game_context)return false;GLint mode=0;glGetIntegerv(GL_MATRIX_MODE,&mode);return mode==GL_PROJECTION;}
void APIENTRY load_f(const GLfloat* m){CallbackGuard guard;if(zoom_projection()&&m){std::array<float,16> copy;std::copy_n(m,16,copy.begin());client_gui::zoom::projection(copy.data());original_load_f(copy.data());}else original_load_f(m);}
void APIENTRY mult_f(const GLfloat* m){CallbackGuard guard;if(zoom_projection()&&m){std::array<float,16> copy;std::copy_n(m,16,copy.begin());client_gui::zoom::projection(copy.data());original_mult_f(copy.data());}else original_mult_f(m);}
void APIENTRY load_d(const GLdouble* m){CallbackGuard guard;if(zoom_projection()&&m){std::array<double,16> copy;std::copy_n(m,16,copy.begin());client_gui::zoom::projection(copy.data());original_load_d(copy.data());}else original_load_d(m);}
void APIENTRY mult_d(const GLdouble* m){CallbackGuard guard;if(zoom_projection()&&m){std::array<double,16> copy;std::copy_n(m,16,copy.begin());client_gui::zoom::projection(copy.data());original_mult_d(copy.data());}else original_mult_d(m);}
void APIENTRY frustum(GLdouble l,GLdouble r,GLdouble b,GLdouble t,GLdouble n,GLdouble f){CallbackGuard guard;if(zoom_projection()){std::array<double,16> m{};m[0]=m[5]=1;m[11]=-1;client_gui::zoom::projection(m.data());l/=m[0];r/=m[0];b/=m[5];t/=m[5];}original_frustum(l,r,b,t,n,f);}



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

using ClearFn=void(APIENTRY*)(GLbitfield);using OrthoFn=void(APIENTRY*)(GLdouble,GLdouble,GLdouble,GLdouble,GLdouble,GLdouble);
ClearFn original_clear{};OrthoFn original_ortho{};
void APIENTRY clear(GLbitfield flags){CallbackGuard guard;if(!inside_draw&&!stop_requested.load()&&flags==GL_DEPTH_BUFFER_BIT)client_gui::hands::capture();original_clear(flags);}
void APIENTRY ortho(GLdouble l,GLdouble r,GLdouble b,GLdouble t,GLdouble n,GLdouble f){CallbackGuard guard;if(!inside_draw&&!stop_requested.load())client_gui::hands::composite();original_ortho(l,r,b,t,n,f);}

using BindTextureFn=void(APIENTRY*)(GLenum,GLuint);BindTextureFn original_bind_texture{};
void APIENTRY bind_texture(GLenum target,GLuint id){CallbackGuard guard;if(inside_draw||stop_requested.load())original_bind_texture(target,id);else client_gui::fullbright::bind_texture(original_bind_texture,target,id);}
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
        check_hook(MH_EnableHook(MH_ALL_HOOKS), "enable");
}
void remove_hooks() {
    if (hooks_initialized) MH_DisableHook(MH_ALL_HOOKS);
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (callbacks.load() && GetTickCount64() < deadline) Sleep(10);
    if (hooks_initialized && !callbacks.load()) { MH_RemoveHook(MH_ALL_HOOKS); MH_Uninitialize(); }
    hooks_initialized=false;
}
std::size_t pending_count() {return pending_boxes.size();}
}
