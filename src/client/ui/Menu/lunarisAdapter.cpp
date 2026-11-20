#include "client/modules/movement/freecam.hpp"
#include "client/ui/Menu/lunarisAdapter.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "api/managers/modules/moduleManager.hpp"
#include "api/managers/binds/bindManager.hpp"
#include "util/color/themeUtil.hpp"
#include <memory>
#include <sstream>
#include <array>
#include "client/modules/visuals/hands.hpp"
#include "client/modules/combat/prediction.hpp"
#include "client/hooks/hooks.hpp"
namespace weaver_lunaris {
namespace {
using namespace client_gui::detail;
class Adapter final:public lunaris::Module {
    int id_;
public:
    Adapter(const char* name,const char* description,lunaris::Category category,int id):Module(name,description,category),id_(id) {
        if(id==0) {
            addBool("Отображать рамки","Линии рамок игроков",&esp_lines);
            addEnum("Тип бокса","Объёмный 3D или плоская 2D-рамка",&box_style,{"3D","2D"});
            addBool("Теги","Плашки с именами над игроками",&esp_tags);
            addFloat("Толщина линий","Толщина рамки",&line_width,1,4,"%.1f");
            addFloat("Непрозрачность","Альфа рамок",&esp_color[3],0,1,"%.2f");
            addBool("Иконка предмета","Предмет в руке над игроком",&esp_item_icon);
            addBool("Патроны","Количество патронов в магазине",&esp_item_ammo);
            addFloat("Размер иконки","Размер предмета над тегом",&esp_icon_size,24,128,"%.0f");
        } else if(id==1) addBool("Название клиента","Показывать weaver",&hud);
        else if(id==2) {
            addFloat("Размер стрелок","Размер стрелок к игрокам",&arrow_size,5,30,"%.0f");
            addFloat("Отступ от прицела","Радиус круга вокруг прицела",&arrow_radius,25,250,"%.0f");
            addEnum("Режим","Стрелки вокруг прицела или линии к игрокам",&arrow_mode,{"Arrow","Tracer"});
            addFloat("Толщина Tracer","Толщина линий к игрокам",&tracer_width,1,4,"%.1f");
            
        } else if(id==5){addEnum("Режим","Настройка приближения",&zoom_mode,{"Slider","Scroll"});addFloat("Сила","Кратность приближения",&zoom_strength,1,20,"%.1fx");addFloat("Плавность","Время перехода",&zoom_smoothing,0,1,"%.2f");}
        else if(id==11){addBool("Тряска при уроне","Отменять поворот камеры при получении урона",&cancel_hurt);}
        else if(id==10){namespace h=client_gui::hands;addBool("Обводка","Контур рук и предмета",&h::outline);addBool("Свечение","Мягкое свечение",&h::glow);addBool("Шлейф","История движения рук",&h::trail);addEnum("Режим шлейфа","Стиль свечения",&h::trail_mode,{"Обычный","Энергия"});addFloat("Длина шлейфа","Длительность следа",&h::trail_length,.2f,1,"%.2f");addBool("Скрыть оригинал","Скрывать исходные руки",&h::hide_original);addEnum("Заливка","Эффект поверхности",&h::fill,{"Нет","Блюр","Зеркало","Жидкое стекло"});addFloat("Плотность заливки","Плотность поверхности",&h::opacity,.1f,1,"%.2f");addFloat("Толщина обводки","Толщина контура",&h::thickness,.5f,3,"%.1f");addFloat("Радиус свечения","Размытие",&h::radius,4,24,"%.0f");addFloat("Яркость","Яркость свечения",&h::brightness,.3f,2.5f,"%.1f");}
        else if(id==12){}
        else if(id==15){addFloat("Скорость","Скорость свободной камеры; Shift — ускорение ×3",&client_gui::freecam::speed,1,50,"%.1f");}
        else if(id==13){addBool("Только гуи","Движение только в ClickGui weaver; выключите для контейнеров",&screen_walk_only_gui);}
        else if(id>=6&&id<=9){addEnum("Размер","Размер HUD",&hud_sizes[id-6],{"S","M","L","XL"});if(id==7)addBool("Только активные","Список включённых модулей",&keys_only_active);if(id==8){addFloat("Холод ниже","Показывать холод при температуре ниже этого значения",&status_cold,-30,20,"%.0f°C");addFloat("Жара выше","Показывать жару при температуре выше этого значения",&status_hot,20,60,"%.0f°C");}}
        else if(id==4) {
            addFloat("FOV","Поле выбора цели",&aim_fov,1,180,"%.0f");
            addEnum("Место наводки","Точка на теле игрока",&aim_part,{"Голова","Грудь","Ноги"});
            addEnum("Приоритет цели","Как выбирать игрока внутри FOV",&aim_priority,{"Дистанция","Ближе к прицелу","Баланс"});
            addBool("Мультипойнты","Запасные точки только когда основная закрыта; при открытии возврат к основной",&aim_multipoints);
            addFloat("Smooth","1 — быстро; больше — плавнее",&aim_smooth,1,10,"%.1f");
            addBool("Рисовать FOV","Круг поля выбора цели",&aim_draw_fov);
            addBool("Работать всегда","Наводиться без удержания ПКМ",&aim_always);
            addBool("Предикт","Упреждение по скорости движения цели",&aim_predict);
            addEnum("Режим предикта","Умный — полёт пули; обычный — добавочная задержка. Оба учитывают половину RTT",&aim_predict_mode,{"Умный","Обычный"});
            addFloat("Доп. задержка","Обычный режим: добавка к половине RTT и возрасту снимка",&aim_predict_ms,0,1000,"%.0f мс");
        }
    }
    const char* status()const override{if(id_==15&&client_gui::freecam::enabled)return client_gui::freecam::active.load()?"Полёт":"Ожидание камеры";if(id_==12&&no_recoil_on)return recoil_ready.load()?"Профиль":"Нет профиля";if(id_==14&&fullbright_on)return fullbright_ready.load()?"Свет":"Поиск карты";return nullptr;}
    bool holdBind()const override {return id_==5;}
    bool enabled()const override {
        if(id_==15)return client_gui::freecam::enabled;
        if(id_==0)return client_gui::detail::enabled&&client_gui::detail::enabled->load();
        if(id_==1)return menu_open.load();
        if(id_==2)return arrows;
        if(id_==3)return array_list;
        if(id_==4)return aim_on;
        if(id_==13)return screen_walk_on;if(id_==12)return no_recoil_on;if(id_==14)return fullbright_on;
        if(id_==11)return no_render;
        if(id_==10)return client_gui::hands::enabled;
        if(id_==5)return zoom_on;if(id_==6)return watermark_on;if(id_==7)return keybinds_on;if(id_==8)return status_on;if(id_==9)return targethud_on;
        return false;
    }
    void setEnabled(bool value)override {
        if(id_==15){client_gui::freecam::enabled=value;if(!value)client_gui::freecam::reset();}
        if(id_==0&&client_gui::detail::enabled)client_gui::detail::enabled->store(value);
        if(id_==1)menu_open.store(value);
        if(id_==2)arrows=value;
        if(id_==3)array_list=value;
        if(id_==4)aim_on=value;
        if(id_==13)screen_walk_on=value;if(id_==12)no_recoil_on=value;if(id_==14)fullbright_on=value;
        if(id_==11)no_render=value;
        if(id_==10)client_gui::hands::enabled=value;
        if(id_==5)zoom_on=value;if(id_==6)watermark_on=value;if(id_==7)keybinds_on=value;if(id_==8)status_on=value;if(id_==9)targethud_on=value;
    }
    void drawExtra()override {if(id_==10&&!client_gui::hands::error().empty())ImGui::TextWrapped("%s",client_gui::hands::error().c_str());if(id_==4){bool silent=false;ImGui::BeginDisabled();ImGui::Checkbox("Silent (недоступен)",&silent);ImGui::EndDisabled();ImGui::TextDisabled(aim_always?"Наведение без ПКМ":"Удерживайте ПКМ");if(aim_predict)ImGui::TextWrapped("%s",client_gui::prediction::status_text());}if(id_==12)ImGui::TextDisabled(recoil_ready.load()?"Профиль отдачи обработан":"Ожидается активный профиль оружия");}
};
std::vector<std::unique_ptr<Adapter>> adapters;
std::string last_config;
int last_color=-1;
}
void initialize() {
    using lunaris::Category;
    if(adapters.empty()) {
        adapters.emplace_back(std::make_unique<Adapter>("PlayerESP","Рамки других игроков",Category::Visuals,0));
        adapters.emplace_back(std::make_unique<Adapter>("ClickGui","Меню weaver на Insert",Category::Display,1));
        adapters.emplace_back(std::make_unique<Adapter>("Arrows","Направления к игрокам вокруг прицела",Category::Visuals,2));
        adapters.emplace_back(std::make_unique<Adapter>("ArrayList","Список включённых модулей",Category::Display,3));
        adapters.emplace_back(std::make_unique<Adapter>("AimBot","Наведение при удержании ПКМ: место наводки, FOV и Smooth",Category::Combat,4));
        adapters.emplace_back(std::make_unique<Adapter>("Zoom","Приближение камеры",Category::Visuals,5));
        adapters.emplace_back(std::make_unique<Adapter>("Watermark","Ник, FPS и время сессии",Category::Display,6));
        adapters.emplace_back(std::make_unique<Adapter>("Keybinds","Модули с назначенными клавишами",Category::Display,7));
        adapters.emplace_back(std::make_unique<Adapter>("Status","Радиация, комфорт и другие показатели RustMe",Category::Display,8));
        adapters.emplace_back(std::make_unique<Adapter>("TargetHUD","Игрок под прицелом: ник и дистанция",Category::Display,9));
        adapters.emplace_back(std::make_unique<Adapter>("Hands","ShaderHands: обводка, свечение, шлейф и заливка рук",Category::Visuals,10));
        adapters.emplace_back(std::make_unique<Adapter>("NoRender","Отключение тряски камеры при уроне",Category::Visuals,11));
        adapters.emplace_back(std::make_unique<Adapter>("NoRecoil","Убирает коэффициенты отдачи и толчка активного профиля оружия",Category::Combat,12));
        adapters.emplace_back(std::make_unique<Adapter>("ScreenWalk","Движение с открытым интерфейсом",Category::Movement,13));
        adapters.emplace_back(std::make_unique<Adapter>("FullBright","Полная яркость стандартной карты освещения",Category::Visuals,14));
        adapters.emplace_back(std::make_unique<Adapter>("Freecam","Свободная камера: клавиши движения, Space вверх, Ctrl вниз, Shift ускорение",Category::Movement,15));
        for(auto& value:adapters)lunaris::modules::add(value.get());
    }
    module_keys[0]=binding.load();
    for(unsigned i=0;i<adapters.size();++i)adapters[i]->setKey(module_keys[i]);
    lunaris::theme::set(theme_index);
    last_config.clear();last_color=-1;
    reset_capture();
}
void before_frame(){lunaris::binds::tick(client_gui::detail::menu_open.load());lunaris::modules::tickAll();}
void commit() {
    for(unsigned i=0;i<adapters.size();++i)module_keys[i]=adapters[i]->key();
    binding.store(module_keys[0]);
    theme_index=lunaris::theme::current();blue=lunaris::theme::p().accent.u32();
    std::ostringstream out;
    for(int key:module_keys)out<<key<<' ';
    out<<binding.load()<<' '<<client_gui::detail::enabled->load()<<' '<<hud<<' '<<array_list<<' '<<arrows<<' '<<arrow_size<<' '<<arrow_radius<<' '<<aim_fov<<' '<<theme_index<<' '<<line_width<<' '<<esp_lines<<' '<<color_choice;
    out<<' '<<aim_on;
    out<<' '<<aim_priority<<' '<<aim_multipoints;
    out<<' '<<esp_item_icon<<' '<<esp_item_ammo<<' '<<esp_icon_size;
    out<<' '<<box_style<<' '<<esp_tags<<' '<<aim_part<<' '<<aim_smooth;
    out<<' '<<arrow_mode<<' '<<tracer_width<<' '<<zoom_mode<<' '<<zoom_strength<<' '<<zoom_smoothing<<' '<<watermark_on<<' '<<keybinds_on<<' '<<status_on<<' '<<targethud_on<<' '<<hud_size<<' '<<keys_only_active;
    out<<' '<<no_render<<' '<<cancel_hurt;
    namespace h=client_gui::hands;out<<' '<<h::enabled<<' '<<h::outline<<' '<<h::glow<<' '<<h::trail<<' '<<h::hide_original<<' '<<h::fill<<' '<<h::trail_mode<<' '<<h::trail_length<<' '<<h::opacity<<' '<<h::thickness<<' '<<h::radius<<' '<<h::brightness;
    out<<' '<<aim_draw_fov<<' '<<aim_always<<' '<<status_cold<<' '<<status_hot;
    for(int size:hud_sizes)out<<' '<<size;out<<' '<<screen_walk_on<<' '<<screen_walk_only_gui<<' '<<aim_predict<<' '<<aim_predict_mode<<' '<<aim_predict_ms;
    out<<' '<<no_recoil_on<<' '<<fullbright_on;
    out<<' '<<client_gui::freecam::enabled<<' '<<client_gui::freecam::speed;
    for(float value:esp_color)out<<' '<<value;
    if(out.str()!=last_config){last_config=out.str();save_config();}
}
void reset_capture(){lunaris::binds::cancelCapture();lunaris::binds::clearKeys();}
}
