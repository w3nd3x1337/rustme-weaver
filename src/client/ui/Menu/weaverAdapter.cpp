#include "client/modules/combat/hit_notification.hpp"
#include "client/modules/combat/fastshoot.hpp"
#include "client/modules/combat/hit_feedback.hpp"
#include "client/modules/combat/silent_state.hpp"
#include "client/modules/combat/friends.hpp"
#include "client/modules/visuals/world_esp.hpp"
#include "client/modules/visuals/ambience.hpp"
#include "client/modules/visuals/fov.hpp"
#include "client/modules/movement/assist.hpp"
#include "client/modules/movement/nofall.hpp"
#include "client/modules/visuals/aspect.hpp"
#include "client/modules/visuals/saturation.hpp"
#include "client/modules/visuals/crosshair.hpp"
#include "client/modules/visuals/chams.hpp"
#include "client/modules/visuals/native_skins.hpp"
#include "client/ui/Menu/weaverAdapter.hpp"
#include "client/ui/Menu/umbrella/umbrella.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "api/managers/modules/moduleManager.hpp"
#include "api/managers/binds/bindManager.hpp"
#include "util/color/themeUtil.hpp"
#include <memory>
#include "client/modules/movement/freecam.hpp"
#include "client/modules/visuals/viewmodel.hpp"
#include "client/modules/visuals/particles.hpp"
#include "client/modules/misc/fastloot.hpp"
#include "client/modules/misc/autoarmor.hpp"
#include <sstream>
#include "client/modules/movement/timer.hpp"
#include <array>
#include "client/modules/visuals/hands.hpp"
#include "client/modules/combat/prediction.hpp"
namespace weaver_ui {
namespace {
using namespace client_gui::detail;
class Adapter final:public weaver::Module {
    int id_;
public:
    Adapter(const char* name,const char* description,weaver::Category category,int id):Module(name,description,category),id_(id) {
        if(id==33){
        }else if(id==32){
        }else if(id==31){
        }else if(id==30){namespace s=client_gui::native_skins;s::initialize();
            addEnum("Оружие","Выбор оружия",&s::weapon,s::weapon_names());
            for(size_t i=0;i<s::catalog.size();++i){auto* setting=addEnum("Скин","Совместимый скин выбранного оружия",&s::selected[i],s::variant_names(i));setting->visible=[i]{return client_gui::native_skins::weapon==int(i);};}
        }else if(id==29){namespace c=client_gui::chams;
            addBool("Через стены","Отрисовка модели и брони поверх препятствий",&c::through_walls);
            addEnum("Шейдер","Заливка отрисованной модели с бронёй",&c::style,{"Flat","Waves","Crystal"});
            addFloat("Непрозрачность","Прозрачность заливки",&c::opacity,0,1,"%.2f");
            addFloat("Скорость","Скорость волн",&c::speed,.1f,4,"%.1f");
        }else if(id==28){namespace c=client_gui::crosshair;
            addFloat("Длина","Длина каждой линии от края зазора при 1080p",&c::length,1,500,"%.0f");
            addFloat("Зазор","Отступ линий от центра при 1080p",&c::gap,0,500,"%.0f");
            addFloat("Скорость появления","3 — без анимации",&c::speed,3,20,"%.0f");
            addEnum("Цвет","Цвет градиентных линий",&c::color_mode,{"От темы","Белый","Чёрный","Свой"});
            addFloat("Непрозрачность","Прозрачность линий",&c::opacity,0,1,"%.2f");
            addFloat("Красный","Красный компонент",&c::red,0,255,"%.0f")->visible=[]{return client_gui::crosshair::color_mode==3;};
            addFloat("Зелёный","Зелёный компонент",&c::green,0,255,"%.0f")->visible=[]{return client_gui::crosshair::color_mode==3;};
            addFloat("Синий","Синий компонент",&c::blue,0,255,"%.0f")->visible=[]{return client_gui::crosshair::color_mode==3;};
        }else if(id==0) {
            addBool("Отображать рамки","Линии рамок игроков",&esp_lines);
            addEnum("Тип бокса","Объёмный 3D или плоская 2D-рамка",&box_style,{"3D","2D"});
            addBool("Corners","Угловая рамка в режиме 2D",&esp_corners);
            addBool("Теги","Плашки с именами над игроками",&esp_tags);
            addBool("Иконка предмета","Иконка над названием предмета",&esp_item_icon);
            addFloat("Размер иконки","Размер предмета над тегом",&esp_icon_size,24,128,"%.0f")->visible=[]{return esp_item_icon;};
            addFloat("Толщина линий","Толщина рамки",&line_width,1,4,"%.1f");
            addFloat("Непрозрачность","Альфа рамок",&esp_color[3],0,1,"%.2f");
        } else if(id==1) addBool("Название клиента","Показывать weaver",&hud);
        else if(id==2) {
            addFloat("Размер стрелок","Размер стрелок к игрокам",&arrow_size,5,30,"%.0f");
            addFloat("Отступ от прицела","Радиус круга вокруг прицела",&arrow_radius,25,250,"%.0f");
            addEnum("Режим","Стрелки вокруг прицела или линии к игрокам",&arrow_mode,{"Arrow","Tracer"});
            addFloat("Толщина Tracer","Толщина линий к игрокам",&tracer_width,1,4,"%.1f");
            
        } else if(id==5){addEnum("Режим","Настройка приближения",&zoom_mode,{"Slider","Scroll"});addFloat("Сила","Кратность приближения",&zoom_strength,1,20,"%.1fx");addFloat("Плавность","Время перехода",&zoom_smoothing,0,1,"%.2f");}
        else if(id==11){addBool("Тряска при уроне","Отменять поворот камеры при получении урона",&cancel_hurt);}
        else if(id==10){namespace h=client_gui::hands;addBool("Обводка","Контур рук и предмета",&h::outline);addBool("Свечение","Мягкое свечение",&h::glow);addBool("Шлейф","История движения рук",&h::trail);addEnum("Режим шлейфа","Стиль свечения",&h::trail_mode,{"Обычный","Энергия"});addFloat("Длина шлейфа","Длительность следа",&h::trail_length,.2f,1,"%.2f");addBool("Скрыть оригинал","Скрывать исходные руки",&h::hide_original);addEnum("Заливка","Эффект поверхности",&h::fill,{"Нет","Блюр","Зеркало","Жидкое стекло"});addFloat("Плотность заливки","Плотность поверхности",&h::opacity,.1f,1,"%.2f");addFloat("Толщина обводки","Толщина контура",&h::thickness,.5f,3,"%.1f");addFloat("Радиус свечения","Размытие",&h::radius,4,24,"%.0f");addFloat("Яркость","Яркость свечения",&h::brightness,.3f,2.5f,"%.1f");}
        else if(id==15){addFloat("Скорость","Скорость камеры; Shift ускоряет в 3 раза",&client_gui::freecam::speed,1,50,"%.1f");}
        else if(id==20){addEnum("Время суток","Локальное время мира",&client_gui::ambience::time_preset,{"Серверное","День","Вечер","Ночь"});addEnum("Небо","Текстуры из weaver.tech",&client_gui::ambience::preset,{"Pink","Disaster","Tornado","Mist","Обычное"});addFloat("Яркость неба","Множитель цвета неба",&client_gui::ambience::brightness,.2f,1.5f,"%.2f");addFloat("Поворот","Поворот скайбокса",&client_gui::ambience::rotation,-180,180,"%.0f°");}
        else if(id==27){addEnum("Звук","Звук игрового подтверждения попадания",&client_gui::hit_feedback::sound,{"Sparkle","Phonk","arena switch","cock","Azusa Nyan","Popue"});addFloat("Громкость","Громкость только HitSound",&client_gui::hit_feedback::volume,0,100,"%.0f%%");addBool("Notification","Подтверждённое попадание по центру",&client_gui::hit_notification::enabled);addFloat("Время плашки","Длительность уведомления",&client_gui::hit_notification::duration,1,5,"%.1f с");addFloat("Позиция плашки","Вертикальная позиция в процентах экрана",&client_gui::hit_notification::vertical,20,85,"%.0f%%");}
        else if(id==26){addBool("Исключать из AimBot","Не наводиться на друзей",&client_gui::friends::filter);}
        else if(id==25){namespace w=client_gui::world_esp;addBool("Предметы на земле","Названия выброшенного оружия и ресурсов",&w::items);addBool("Трупы игроков","Объекты с идентификатором трупа",&w::corpses);addBool("Мешочки","Мешочки с лутом",&w::bags);addBool("Шкафы","Шкафы",&w::cupboards);addBool("Сундуки","Сундуки",&w::chests);addFloat("Дистанция","Максимальная дистанция меток",&w::distance,10,500,"%.0f м");}
        else if(id==24){addFloat("FOV","Вертикальное поле зрения",&client_gui::fov::degrees,30,150,"%.0f°");}
        else if(id==22){addFloat("Насыщенность","0 — чёрно-белое, 1 — исходные цвета",&client_gui::saturation::strength,0,2.5f,"%.2f");}
        else if(id==23){addFloat("Соотношение сторон","4:3 = 1.33, 16:9 = 1.78",&client_gui::aspect::ratio,.8f,3.f,"%.2f");}
        else if(id==19){addFloat("Множитель","Скорость клиентских тиков",&client_gui::timer::multiplier,1.f,1.25f,"%.2fx");}
        else if(id==18){namespace fl=client_gui::fastloot;
            addBool("Без задержки","Переносить следующий предмет сразу после подтверждения",&fl::instant);
            addFloat("Скорость","Переносов в секунду",&fl::rate,2,40,"%.0f");
            addBool("Забрать всё","Обойти заполненные слоты контейнера",&fl::all_slots);
            addEnum("Активация","Автоматически при открытии контейнера либо по кнопке",&fl::activation,{"Alt","ПКМ","Автоматически"});
            addBool("С шифтом","Держать Shift, чтобы игра переносила стак целиком",&fl::hold_shift);}
        else if(id==17){namespace pt=client_gui::particles;
            addBool("При ходьбе","Частицы под ногами при движении",&pt::on_walk);
            addBool("В мире","Облако частиц вокруг камеры как в weaver.tech",&pt::on_idle);
            addEnum("Цвет","Цвет частиц",&pt::color_mode,{"От темы","Радужные"});
            addEnum("Элементы","Форма частиц",&pt::shape,{"Орбиз","Звёзды","Сердечки","Доллары","Снежинки","Короны","Молнии","Линии","Кругляши","Ромбы","Искры"});
            addFloat("Спавнить в мире","Число порций по 10 частиц каждые 15 тиков",&pt::rate,3,50,"%.0f");
            addBool("Свечение","Мягкое свечение под частицей",&pt::glow);}
        else if(id==16){namespace vm=client_gui::viewmodel;
            addFloat("Вправо","Сдвиг модели по горизонтали",&vm::offset_x,-1,1,"%.2f");
            addFloat("Вверх","Сдвиг модели по вертикали",&vm::offset_y,-1,1,"%.2f");
            addFloat("Вперёд","Сдвиг модели от камеры",&vm::offset_z,-1,1,"%.2f");
            addFloat("Масштаб","Размер модели в руках",&vm::scale,.3f,3,"%.2f");
            addFloat("Наклон","Поворот вокруг горизонтальной оси",&vm::pitch,-180,180,"%.0f");
            addFloat("Разворот","Поворот вокруг вертикальной оси",&vm::yaw,-180,180,"%.0f");
            addFloat("Крен","Поворот вокруг оси взгляда",&vm::roll,-180,180,"%.0f");}
        else if(id==12){}
        else if(id==13){addBool("Только гуи","Движение только в ClickGui weaver; выключите для контейнеров",&screen_walk_only_gui);}
        else if(id>=6&&id<=9){addEnum("Размер","Размер HUD",&hud_sizes[id-6],{"S","M","L","XL"});if(id==7)addBool("Только активные","Список включённых модулей",&keys_only_active);if(id==8){addFloat("Холод ниже","Показывать холод при температуре ниже этого значения",&status_cold,-30,20,"%.0f°C");addFloat("Жара выше","Показывать жару при температуре выше этого значения",&status_hot,20,60,"%.0f°C");}}
        else if(id==4) {
            addFloat("FOV","Поле выбора цели",&aim_fov,1,180,"%.0f");
            addEnum("Место наводки","Точка на теле игрока",&aim_part,{"Голова","Грудь","Ноги"});
            addEnum("Приоритет цели","Как выбирать игрока внутри FOV",&aim_priority,{"Дистанция","Ближе к прицелу","Баланс"});
            addBool("Multipoint","Искать видимую точку; в Silent использовать запасную зону, если основная закрыта",&aim_multipoints);
            addFloat("Smooth","1 — сразу на цель; больше — плавнее",&aim_smooth,1,10,"%.1f");
            addBool("Рисовать FOV","Круг поля выбора цели",&aim_draw_fov);
            addBool("Работать всегда","Наводиться без удержания ПКМ",&aim_always);
            addBool("Предикт","Упреждение по скорости движения цели",&aim_predict);
            addEnum("Режим предикта","Авто: дистанция и баллистика оружия; ручной: дополнительная поправка времени",&aim_predict_mode,{"Авто","Ручная поправка"});
            addFloat("Поправка времени","Ручной режим: добавить время к расчёту баллистики",&aim_predict_ms,0,1000,"%.0f мс");
        }
    }
    int id()const{return id_;}
    const char* status()const override{if(id_==31&&client_gui::nofall::enabled)return client_gui::nofall::ready.load()?"Эксперимент: локальный сброс":"Ожидание мира";if(id_==18&&client_gui::fastloot::enabled)return client_gui::fastloot::available.load()?"Слоты найдены":"Нет предметов контейнера";if(id_==19&&client_gui::timer::enabled)return client_gui::timer::active.load()?"Применён":"Ожидание мира";if(id_==15&&client_gui::freecam::enabled)return client_gui::freecam::active.load()?"Полёт":"Ожидание камеры";if(id_==16&&client_gui::viewmodel::enabled)return client_gui::viewmodel::active.load()?"Применён":"Ожидание рук";return nullptr;}
    bool holdBind()const override {return id_==5;}
    bool enabled()const override {if(id_==33)return client_gui::autoarmor::enabled;if(id_==32)return client_gui::fastshoot::enabled;if(id_==31)return client_gui::nofall::enabled;if(id_==30)return client_gui::native_skins::enabled;if(id_==29)return client_gui::chams::enabled;if(id_==28)return client_gui::crosshair::enabled;if(id_==27)return client_gui::hit_feedback::sound_enabled;if(id_==26)return client_gui::friends::filter;if(id_==25)return client_gui::world_esp::enabled;
        if(id_==20)return client_gui::ambience::enabled;if(id_==24)return client_gui::fov::enabled;if(id_==21)return client_gui::movement_assist::auto_sprint;if(id_==22)return client_gui::saturation::enabled;if(id_==23)return client_gui::aspect::enabled;
        if(id_==19)return client_gui::timer::enabled;
        if(id_==15)return client_gui::freecam::enabled;
        if(id_==16)return client_gui::viewmodel::enabled;
        if(id_==17)return client_gui::particles::enabled;
        if(id_==18)return client_gui::fastloot::enabled;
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
    void setEnabled(bool value)override {if(id_==33)client_gui::autoarmor::enabled=value;if(id_==32)client_gui::fastshoot::enabled=false;if(id_==31)client_gui::nofall::enabled=value;if(id_==30){client_gui::native_skins::enabled=value;}if(id_==29){client_gui::chams::enabled=value;if(!value)client_gui::chams::cancel();}if(id_==28)client_gui::crosshair::enabled=value;if(id_==27)client_gui::hit_feedback::sound_enabled=value;if(id_==26)client_gui::friends::filter=value;if(id_==25)client_gui::world_esp::enabled=value;
        if(id_==20)client_gui::ambience::enabled=value;if(id_==24)client_gui::fov::enabled=value;if(id_==21)client_gui::movement_assist::auto_sprint=value;if(id_==22)client_gui::saturation::enabled=value;if(id_==23)client_gui::aspect::enabled=value;
        if(id_==19)client_gui::timer::enabled=value;
        if(id_==15)client_gui::freecam::enabled=value;if(id_==16)client_gui::viewmodel::enabled=value;if(id_==17){client_gui::particles::enabled=value;if(!value)client_gui::particles::clear();}if(id_==18){client_gui::fastloot::enabled=value;if(!value)client_gui::fastloot::release();}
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
    void drawExtra()override {if(id_==29&&!client_gui::chams::error().empty())ImGui::TextWrapped("%s",client_gui::chams::error().c_str());if(id_==27){if(ImGui::Button("Тест Notification"))client_gui::hit_notification::push(true);if(ImGui::Button("Прослушать"))client_gui::hit_feedback::preview();ImGui::TextWrapped(client_gui::hit_feedback::source_ready.load()?"Событие HitMarker подключено":"Ожидание события HitMarker");}if(id_==26){
 static char nickname[64]{};ImGui::PushItemWidth(150);ImGui::InputText("Ник",nickname,sizeof(nickname));ImGui::PopItemWidth();
 if(ImGui::Button("Добавить")){if(client_gui::friends::add(nickname)){nickname[0]=0;save_config();}}
 for(size_t i=0;i<client_gui::friends::names.size();++i){ImGui::PushID(static_cast<int>(i));ImGui::TextUnformatted(client_gui::friends::names[i].c_str());ImGui::SameLine();if(ImGui::SmallButton("Удалить")){client_gui::friends::names.erase(client_gui::friends::names.begin()+i);save_config();ImGui::PopID();break;}ImGui::PopID();}
 }
if(id_==20&&!client_gui::ambience::error().empty())ImGui::TextWrapped("%s",client_gui::ambience::error().c_str());if(id_==22&&!client_gui::saturation::error().empty())ImGui::TextWrapped("%s",client_gui::saturation::error().c_str());if(id_==10&&!client_gui::hands::error().empty())ImGui::TextWrapped("%s",client_gui::hands::error().c_str());if(id_==4){bool silentOn=client_gui::aim::silent::enabled.load();if(ImGui::Checkbox("Silent",&silentOn))client_gui::aim::silent::set_enabled(silentOn);ImGui::TextWrapped("%s",client_gui::aim::silent::status_text());ImGui::TextDisabled(aim_always?"Наведение без ПКМ":"Удерживайте ПКМ");if(aim_predict)ImGui::TextWrapped("%s",client_gui::prediction::status_text());}if(id_==12)ImGui::TextDisabled(recoil_ready.load()?"Профиль отдачи обработан":"Ожидается активный профиль оружия");}
};
std::vector<std::unique_ptr<Adapter>> adapters;
std::string last_config;
int last_color=-1;
}
void initialize() {
    using weaver::Category;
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
        adapters.emplace_back(std::make_unique<Adapter>("ViewModel","Положение, размер и наклон модели в руках",Category::Visuals,16));
        adapters.emplace_back(std::make_unique<Adapter>("Particles","Частицы у игроков и вокруг камеры",Category::Visuals,17));
        adapters.emplace_back(std::make_unique<Adapter>("Timer","Ускорение клиентских тиков",Category::Movement,19));
        adapters.emplace_back(std::make_unique<Adapter>("FastLoot","Быстрый перенос из контейнера без движения мыши",Category::Misc,18));
        adapters.emplace_back(std::make_unique<Adapter>("FreeCum","Свободная камера: WASD, Space/Ctrl, Shift — ускорение",Category::Movement,15));
        adapters.emplace_back(std::make_unique<Adapter>("Ambience","Небо из weaver.tech",Category::Visuals,20));
        adapters.emplace_back(std::make_unique<Adapter>("FovChanger","Настройка поля зрения",Category::Visuals,24));
        adapters.emplace_back(std::make_unique<Adapter>("AutoSprint","Автоматический спринт при движении вперёд",Category::Movement,21));
        adapters.emplace_back(std::make_unique<Adapter>("Saturation","Насыщенность цветов изображения",Category::Visuals,22));
        adapters.emplace_back(std::make_unique<Adapter>("AspectRatio","Соотношение сторон мировой проекции",Category::Visuals,23));
        adapters.emplace_back(std::make_unique<Adapter>("WorldESP","Метки трупов, мешочков и хранилищ по NBT модели",Category::Visuals,25));
        adapters.emplace_back(std::make_unique<Adapter>("Friends","Добавление и удаление друзей по нику; настройки по ПКМ",Category::Friend,26));
        adapters.emplace_back(std::make_unique<Adapter>("HitSound","Звук при подтверждённом игровом HitMarker",Category::Combat,27));
        adapters.emplace_back(std::make_unique<Adapter>("Crosshair","Градиентные линии при прицеливании",Category::Visuals,28));
        adapters.emplace_back(std::make_unique<Adapter>("Chams","Цвет модели игрока от выбранной темы",Category::Visuals,29));
        adapters.emplace_back(std::make_unique<Adapter>("FastShoot","Серверный темп стрельбы; локальное ускорение отклоняется сервером",Category::Combat,32));
        adapters.emplace_back(std::make_unique<Adapter>("SkinChanger","Локальные раскраски оружия в руках; исходная геометрия сохраняется",Category::Visuals,30));
        adapters.emplace_back(std::make_unique<Adapter>("NoFall","Экспериментальный сброс дистанции падения; отмена серверного урона не подтверждена",Category::Player,31));
        adapters.emplace_back(std::make_unique<Adapter>("AutoArmor","При открытии трупа сначала надевать броню через Ctrl",Category::Player,33));
        for(auto& value:adapters)weaver::modules::add(value.get());
    }
    module_keys[0]=binding.load();
    for(unsigned i=0;i<adapters.size();++i)adapters[i]->setKey(module_keys[adapters[i]->id()]);
    weaver::theme::set(theme_index);
    last_config.clear();last_color=-1;
    reset_capture();
}
void before_frame(){weaver::binds::tick(client_gui::detail::menu_open.load());weaver::modules::tickAll();}
void commit() {
    for(unsigned i=0;i<adapters.size();++i)module_keys[adapters[i]->id()]=adapters[i]->key();
    binding.store(module_keys[0]);
    weaver::theme::set_accent(client_gui::umbrella::theme_accent());
    theme_index=weaver::theme::current();blue=weaver::theme::p().accent.u32();
    std::ostringstream out;
    auto guiAccent=client_gui::umbrella::custom_accent();out<<client_gui::umbrella::selected_theme()<<' '<<guiAccent.x<<' '<<guiAccent.y<<' '<<guiAccent.z<<' ';
    for(int selected:client_gui::native_skins::selected)out<<selected<<' ';
    out<<client_gui::native_skins::enabled<<' ';
    out<<client_gui::fastshoot::multiplier<<' ';
    out<<client_gui::world_esp::items<<' '<<client_gui::world_esp::enabled<<' '<<client_gui::world_esp::corpses<<' '<<client_gui::world_esp::bags<<' '<<client_gui::world_esp::cupboards<<' '<<client_gui::world_esp::chests<<' '<<client_gui::world_esp::distance;
    out<<client_gui::friends::filter;for(const auto& name:client_gui::friends::names)out<<' '<<name;
    out<<client_gui::hit_feedback::sound_enabled<<' '<<client_gui::hit_feedback::sound<<' '<<client_gui::hit_feedback::volume<<' '<<client_gui::hit_notification::enabled<<' '<<client_gui::hit_notification::duration<<' '<<client_gui::hit_notification::vertical;
    for(int key:module_keys)out<<key<<' ';
    {namespace c=client_gui::chams;out<<c::enabled<<' '<<c::through_walls<<' '<<c::style<<' '<<c::opacity<<' '<<c::speed<<' ';}
    {namespace c=client_gui::crosshair;out<<c::enabled<<' '<<c::length<<' '<<c::gap<<' '<<c::speed<<' '<<c::opacity<<' '<<c::color_mode<<' '<<c::red<<' '<<c::green<<' '<<c::blue<<' ';}
    out<<binding.load()<<' '<<client_gui::detail::enabled->load()<<' '<<hud<<' '<<array_list<<' '<<arrows<<' '<<arrow_size<<' '<<arrow_radius<<' '<<aim_fov<<' '<<theme_index<<' '<<line_width<<' '<<esp_lines<<' '<<color_choice;
    out<<' '<<aim_on<<' '<<aim_priority<<' '<<aim_multipoints<<' '<<client_gui::aim::silent::enabled.load()<<' '<<menu_blur;
    out<<' '<<esp_corners;
    out<<' '<<box_style<<' '<<esp_tags<<' '<<aim_part<<' '<<aim_smooth;
    out<<' '<<arrow_mode<<' '<<tracer_width<<' '<<zoom_mode<<' '<<zoom_strength<<' '<<zoom_smoothing<<' '<<watermark_on<<' '<<keybinds_on<<' '<<status_on<<' '<<targethud_on<<' '<<hud_size<<' '<<keys_only_active;
    out<<' '<<no_render<<' '<<cancel_hurt;
    namespace h=client_gui::hands;out<<' '<<h::enabled<<' '<<h::outline<<' '<<h::glow<<' '<<h::trail<<' '<<h::hide_original<<' '<<h::fill<<' '<<h::trail_mode<<' '<<h::trail_length<<' '<<h::opacity<<' '<<h::thickness<<' '<<h::radius<<' '<<h::brightness;
    out<<' '<<aim_draw_fov<<' '<<aim_always<<' '<<status_cold<<' '<<status_hot;
    for(int size:hud_sizes)out<<' '<<size;out<<' '<<screen_walk_on<<' '<<screen_walk_only_gui<<' '<<aim_predict<<' '<<aim_predict_mode<<' '<<aim_predict_ms;
    out<<' '<<no_recoil_on<<' '<<fullbright_on<<' '<<client_gui::freecam::enabled<<' '<<client_gui::freecam::speed;
    {namespace vm=client_gui::viewmodel;out<<' '<<vm::enabled<<' '<<vm::offset_x<<' '<<vm::offset_y<<' '<<vm::offset_z<<' '<<vm::scale<<' '<<vm::pitch<<' '<<vm::yaw<<' '<<vm::roll;}
    {namespace pt=client_gui::particles;out<<' '<<pt::enabled<<' '<<pt::on_walk<<' '<<pt::on_players<<' '<<pt::on_idle<<' '<<pt::color_mode<<' '<<pt::shape<<' '<<pt::rate<<' '<<pt::size<<' '<<pt::lifetime<<' '<<pt::gravity<<' '<<pt::glow;}
    {namespace fl=client_gui::fastloot;out<<' '<<fl::enabled<<' '<<fl::rate<<' '<<fl::hold_shift<<' '<<fl::all_slots<<' '<<fl::activation;}
    out<<' '<<client_gui::autoarmor::enabled<<' '<<client_gui::fastloot::instant<<' '<<client_gui::fastshoot::burst;
    out<<' '<<client_gui::timer::enabled<<' '<<client_gui::timer::multiplier;
    out<<' '<<client_gui::ambience::enabled<<' '<<client_gui::ambience::preset<<' '<<client_gui::ambience::brightness<<' '<<client_gui::ambience::rotation<<' '<<client_gui::ambience::time_preset<<' '<<client_gui::fov::enabled<<' '<<client_gui::fov::degrees<<' '<<client_gui::movement_assist::auto_sprint<<' '<<client_gui::saturation::enabled<<' '<<client_gui::saturation::strength<<' '<<client_gui::aspect::enabled<<' '<<client_gui::aspect::ratio;
    for(float value:esp_color)out<<' '<<value;
    out<<' '<<esp_item_icon<<' '<<esp_icon_size;
    if(out.str()!=last_config){last_config=out.str();client_gui::native_skins::save();save_config();}
}
void reset_capture(){weaver::binds::cancelCapture();weaver::binds::clearKeys();}
}
