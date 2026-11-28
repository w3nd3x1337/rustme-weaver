#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/skeet_native.hpp"
#include "../../../../extern/skeet_ui/26_3_icons.inc"
#include "../../../../extern/skeet_ui/menu_tab_atlas.inc"
#include "api/managers/binds/bindManager.hpp"
#include "api/managers/modules/moduleManager.hpp"
#include "client/modules/combat/friends.hpp"
#include "client/modules/combat/hit_feedback.hpp"
#include "client/modules/combat/silent_state.hpp"
#include "client/modules/combat/fastshoot.hpp"
#include "client/modules/combat/hit_notification.hpp"
#include "client/modules/combat/prediction.hpp"
#include "client/modules/visuals/ambience.hpp"
#include "client/modules/visuals/hands.hpp"
#include "client/modules/visuals/saturation.hpp"
#include "client/modules/visuals/native_skins.hpp"
#include "client/modules/visuals/skin_bundle.hpp"
#include "client/ui/Menu/guiState.hpp"
#include "client/render/assets.hpp"
#include "client/render/ttf_font.hpp"
#include "client/modules/visuals/item_icons.hpp"
#include <wincodec.h>
#include <wrl/client.h>
#include <cfloat>
#include "imgui.h"
#include "imgui_internal.h"
#include "util/color/themeUtil.hpp"
#include "skeet/button.hpp"
#include "skeet/combobox.hpp"
#include "skeet/menu/window_render.hpp"
#include "skeet/menu_window.hpp"
#include "skeet/textbox.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <gl/GL.h>
#include <memory>
#include <string>
#include <windows.h>
namespace client_gui::skeet_native {
namespace su = ::skeet::ui;
namespace {
ImFont *fonts[7]{};
su::GlyphCache caches[7]{};
su::FontBackend backend;
GLuint atlas{}, background{};
std::u16string wide(const char *s) {
  if (!s)
    return {};
  int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
  std::u16string r(n ? n : 1, 0);
  if (n)
    MultiByteToWideChar(CP_UTF8, 0, s, -1, (wchar_t *)r.data(), n);
  r.resize(n ? n - 1 : 0);
  return r;
}
std::string utf8(std::u16string_view s) {
  int n = WideCharToMultiByte(CP_UTF8, 0, (const wchar_t *)s.data(),
                              (int)s.size(), nullptr, 0, nullptr, nullptr);
  std::string r(n, 0);
  if (n)
    WideCharToMultiByte(CP_UTF8, 0, (const wchar_t *)s.data(), (int)s.size(),
                        r.data(), n, nullptr, nullptr);
  return r;
}
struct Binding {
  std::uint8_t bit{};
  std::int32_t number{};
  su::Widget *widget{};
  std::function<void(Binding &)> read, write;
  std::function<bool()> visible;
};
struct Page {
  std::unique_ptr<su::Tab> ownedTab;
  su::Tab *tab{};
  std::vector<std::unique_ptr<Page>> cards;
  std::unique_ptr<su::Category> modules, options;
  std::vector<std::unique_ptr<su::Widget>> left, right;
  std::vector<std::unique_ptr<Binding>> leftBindings, rightBindings;
  std::vector<weaver::Module *> list;
  std::int32_t choice{};
  int built = -1;
  bool themes{};
  su::ComboBox *selector{};
  int scrollOffset{}, maxScroll{};
};
struct State {
  su::MenuWindow window;
  su::WidgetIdentities ids;
  std::vector<std::unique_ptr<Page>> pages;
  std::vector<::skeet::MenuTab> navigation;
  float dpi{};
};
std::unique_ptr<State> state;
#include "client/ui/Menu/reference_26_3.hpp"
void callback(void *context, su::Widget &) {
  auto *b = (Binding *)context;
  if (b->write)
    b->write(*b);
}
void upload(GLuint &id, int w, int h, const void *pixels) {
  GLint old;
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &old);
  glGenTextures(1, &id);
  glBindTexture(GL_TEXTURE_2D, id);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
               pixels);
  glBindTexture(GL_TEXTURE_2D, old);
}
#include "client/ui/Menu/esp_preview.hpp"
#include "client/ui/Menu/skin_preview.hpp"
void textures() {
  if (!atlas)
    upload(atlas, 512, 64, reference_icons_pixels);
  if (!background) {
    constexpr unsigned pixels[] = {
        0xff141414, 0xff141414, 0xff0c0c0c, 0xff141414, 0xff0c0c0c, 0xff141414,
        0xff0c0c0c, 0xff141414, 0xff0c0c0c, 0xff141414, 0xff141414, 0xff141414,
        0xff0c0c0c, 0xff141414, 0xff0c0c0c, 0xff141414};
    upload(background, 4, 4, pixels);
  }
}
ImU32 rgba(unsigned c, float alpha = 1) {
  return IM_COL32(c & 255, (c >> 8) & 255, (c >> 16) & 255,
                  int((c >> 24) * alpha));
}
template <class T> T read(const std::byte *p) {
  T v;
  std::memcpy(&v, p, sizeof(v));
  return v;
}
void render(su::RenderQueue &queue) {
  auto *dl = ImGui::GetWindowDrawList();
  float alpha = 1;
  bool clipping = false;
  std::array<int, 4> bounds{};
  auto clip = [&](bool on) {
    if (clipping) {
      dl->PopClipRect();
      clipping = false;
    }
    if (on) {
      dl->PushClipRect(
          {(float)bounds[0], (float)bounds[1]},
          {float(bounds[0] + bounds[2]), float(bounds[1] + bounds[3])}, true);
      clipping = true;
    }
  };
  for (size_t offset = 0; offset + 4 <= queue.commands.size();) {
    auto h = read<unsigned>(queue.commands.data() + offset);
    size_t end = h & 0x7ffffff;
    unsigned op = h >> 27;
    if (end <= offset || end > queue.commands.size())
      break;
    auto *p = queue.commands.data() + offset + 4;
    if (op == 0) {
      auto c = read<su::RectangleCommand>(p);
      if (c.width > 0 && c.height > 0)
        dl->AddRectFilled({(float)c.x, (float)c.y},
                          {float(c.x + c.width), float(c.y + c.height)},
                          rgba(c.color, alpha));
    } else if (op == 2 || op == 3) {
      auto c = read<su::GradientCommand>(p);
      auto a = rgba(c.first_color, alpha), b = rgba(c.second_color, alpha);
      dl->AddRectFilledMultiColor({(float)c.x, (float)c.y},
                                  {float(c.x + c.width), float(c.y + c.height)},
                                  a, op == 3 ? b : a, b, op == 3 ? a : b);
    } else if (op == 4) {
      auto c = read<su::LineCommand>(p);
      dl->AddLine({(float)c.from_x, (float)c.from_y},
                  {(float)c.to_x, (float)c.to_y}, rgba(c.color, alpha));
    } else if (op == 6) {
      auto c = read<su::TriangleCommand>(p);
      dl->AddTriangleFilled({(float)c.first_x, (float)c.first_y},
                            {(float)c.second_x, (float)c.second_y},
                            {(float)c.third_x, (float)c.third_y},
                            rgba(c.color, alpha));
    } else if (op == 10) {
      int x = read<int>(p), y = read<int>(p + 4), max = read<int>(p + 16);
      unsigned color = read<unsigned>(p + 8), flags = read<unsigned>(p + 12);
      auto n = read<unsigned short>(p + 20);
      if (22 + size_t(n) * 2 <= end - offset - 4) {
        auto text = utf8({(const char16_t *)(p + 22), n});
        auto *f = fonts[(flags & 2)   ? 2
                        : (flags & 1) ? 1
                        : (flags & 4) ? 4
                                      : 0];
        auto sz = f->CalcTextSizeA(f->FontSize, 10000, 0, text.c_str());
        if (flags & 0x10) {
          x -= (int)sz.x / 2;
          y -= (int)sz.y / 2;
        } else if (flags & 0x80)
          x -= (int)sz.x;
        bool limit = max > 0;
        if (limit)
          dl->PushClipRect({(float)x, (float)y - 2},
                           {float(x + max), float(y) + sz.y + 3}, true);
        auto add = [&](int dx, int dy, unsigned c) {
          dl->AddText(f, f->FontSize, {float(x + dx), float(y + dy)},
                      rgba(c, alpha), text.c_str());
        };
        if (flags & 8)
          add(1, 1, (std::min(color >> 24, 128u) << 24) | 0x010101);
        else if (flags & 0x20) {
          for (auto d :
               std::array<ImVec2, 4>{{{1, 1}, {-1, -1}, {-1, 1}, {1, -1}}})
            add((int)d.x, (int)d.y, (color & 0xff000000) | 0xc0c0c);
        }
        add(0, 0, color);
        if (limit)
          dl->PopClipRect();
      }
    } else if (op == 11) {
      auto c = read<su::TextureCommand>(p);
      bool bg = c.texture == 2;
      auto id = bg ? background : atlas;
      float w = float(c.source_width) * c.scale,
            hg = float(c.source_height) * c.scale;
      ImVec2 uv0{bg ? 0.f : c.source_x / 512.f, bg ? 0.f : c.source_y / 64.f},
          uv1{bg ? w / 4.f : (c.source_x + c.source_width) / 512.f,
              bg ? hg / 4.f : (c.source_y + c.source_height) / 64.f};
      dl->AddImage((ImTextureID)(intptr_t)id, {(float)c.x, (float)c.y},
                   {c.x + w, c.y + hg}, uv0, uv1, rgba(c.color, alpha));
    } else if (op == 12) {
      bounds = read<std::array<int, 4>>(p);
      clip(true);
    } else if (op == 13)
      clip(read<unsigned char>(p) != 0);
    else if (op == 14)
      alpha = read<float>(p);
    offset = end;
  }
  clip(false);
}
Binding &add(Page &page, bool right, std::unique_ptr<su::Widget> widget,
             std::unique_ptr<Binding> bind) {
  auto &widgets = right ? page.right : page.left;
  auto &bindings = right ? page.rightBindings : page.leftBindings;
  auto *cat = right ? page.options.get() : page.modules.get();
  auto *b = bind.get();
  b->widget = widget.get();
  widget->callbacks.push_back({b, callback});
  cat->elements.push_back(widget.get());
  widgets.push_back(std::move(widget));
  bindings.push_back(std::move(bind));
  return *b;
}
void checkbox(Page &page, bool right, const char *label,
              std::function<bool()> get, std::function<void(bool)> set) {
  auto b = std::make_unique<Binding>();
  b->read = [get](Binding &v) { v.bit = get(); };
  b->write = [set](Binding &v) { set(v.bit != 0); };
  b->read(*b);
  auto w = std::make_unique<ReferenceCheckbox>(
      right ? page.options.get() : page.modules.get(), wide(label), &b->bit,
      state->ids);
  add(page, right, std::move(w), std::move(b));
}
void combo(Page &page, const char *label, std::vector<const char *> options,
           std::function<int()> get, std::function<void(int)> set) {
  auto b = std::make_unique<Binding>();
  b->read = [get](Binding &v) { v.number = get(); };
  b->write = [set](Binding &v) { set(v.number); };
  b->read(*b);
  auto w = std::make_unique<ReferenceCombo>(page.options.get(), wide(label),
                                            &b->number, false, state->ids);
  std::vector<su::ComboBoxOption> entries;
  for (int i = 0; i < (int)options.size(); ++i)
    entries.push_back({wide(options[i]), (unsigned)i});
  w->set_options(std::move(entries));
  add(page, true, std::move(w), std::move(b));
}
void button(Page &page, const char *label, std::function<void()> action) {
  auto b = std::make_unique<Binding>();
  b->write = [action](Binding &) { action(); };
  auto w = std::make_unique<ReferenceButton>(
      page.options.get(), wide(label), ::skeet::Point{158, 20},
      su::WidgetCallback{nullptr, nullptr}, state->ids);
  w->callbacks.clear();
  add(page, true, std::move(w), std::move(b));
}
void label(Page &page, const char *text,
           std::function<std::string()> dynamic = {}) {
  auto b = std::make_unique<Binding>();
  if (dynamic)
    b->read = [dynamic](Binding &b) {
      b.widget->name = wide(dynamic().c_str());
    };
  auto w =
      std::make_unique<su::Label>(page.options.get(), wide(text), state->ids);
  add(page, true, std::move(w), std::move(b));
}
// Uses native inline-widget placement and Button input, with a text-only bind
// label.
class InlineKeybind final : public su::Button {
public:
  using su::Button::Button;
  void resize(const su::SliderMetrics &) override {}
  void draw(su::RenderQueue &queue, ::skeet::Point origin,
            std::uint32_t accent) const override {
    const auto &b = geometry.bounds;
    queue.text(origin.x + b.x + b.width, origin.y + b.y,
               hovered ? accent : refText, 0x88, b.width, name);
  }
};
void build_options(Page &page) {
  page.tab->focus_widget(nullptr);
  page.options->elements.clear();
  page.right.clear();
  page.rightBindings.clear();
  page.options->scroll = {};
  page.built = page.choice;
  if(page.themes){
    std::vector<const char*> options;for(int i=0;i<weaver::theme::count();++i)options.push_back(weaver::theme::name(i));
    combo(page,"Theme",options,[]{return weaver::theme::current();},[](int n){detail::set_theme(n);detail::save_config();});
    label(page,"Colors apply immediately");
    return;
  }
  if (page.list.empty())
    return;
  auto *mod = page.list[page.choice];
  checkbox(
      page, true, "Enabled", [mod] { return mod->enabled(); },
      [mod](bool on) {
        if (mod->holdBind())
          weaver::binds::beginCapture(mod);
        else
          mod->setEnabled(on);
      });
  page.right.back()->geometry.default_size.x = 100;
  page.right.back()->geometry.bounds.width = 100;
  auto bind = std::make_unique<Binding>();
  bind->write = [mod](Binding &) {
    if (weaver::binds::captureTarget() == mod)
      weaver::binds::cancelCapture();
    else
      weaver::binds::beginCapture(mod);
  };
  auto key = std::make_unique<InlineKeybind>(
      page.options.get(), u"[-]", ::skeet::Point{40, 13},
      su::WidgetCallback{nullptr, nullptr}, state->ids);
  key->callbacks.clear();
  key->kind = 12;
  key->inline_element = true;
  key->geometry.horizontal_offset = 0;
  bind->read = [mod](Binding &b) {
    auto text = weaver::binds::captureTarget() == mod ? std::string("[...]")
                : mod->key()                           ? std::string("[") +
                                   weaver::binds::keyName(mod->key()) + "]"
                             : std::string("[-]");
    b.widget->name = wide(text.c_str());
    auto &r = b.widget->geometry.bounds;
    auto *cat = static_cast<su::Category *>(b.widget->parent);
    r.width = (int)std::ceil(fonts[0]
                                 ->CalcTextSizeA(fonts[0]->FontSize, 10000, 0,
                                                 text.c_str())
                                 .x) +
              4;
    r.x = cat->geometry.bounds.width - cat->padding * 2 - r.width;
  };
  add(page, true, std::move(key), std::move(bind));
  for (auto &ptr : mod->settings()) {
    auto *s = ptr.get();
    size_t first = page.rightBindings.size();
    if (s->type == weaver::SettingType::Bool) {
      auto *v = static_cast<weaver::BoolSetting *>(s);
      checkbox(
          page, true, s->name, [v] { return *v->ref; },
          [v](bool value) { *v->ref = value; });
    } else if (s->type == weaver::SettingType::Enum ||
               s->type == weaver::SettingType::Mode) {
      if (s->type == weaver::SettingType::Enum) {
        auto *v = static_cast<weaver::EnumSetting *>(s);
        combo(page, s->name, v->options, v->get, v->set);
      } else {
        auto *v = static_cast<weaver::ModeSetting *>(s);
        combo(page, s->name, v->options, v->get, v->set);
      }
    } else if (s->type == weaver::SettingType::Float ||
               s->type == weaver::SettingType::Int) {
      auto b = std::make_unique<Binding>();
      int low, high;
      float step;
      if (s->type == weaver::SettingType::Float) {
        auto *v = static_cast<weaver::FloatSetting *>(s);
        step = (v->max - v->min <= 10) ? 1000.f : 100.f;
        low = (int)std::lround(v->min * step);
        high = (int)std::lround(v->max * step);
        b->read = [v, step](Binding &b) {
          b.number = (int)std::lround(*v->ref * step);
        };
        b->write = [v, step](Binding &b) { *v->ref = b.number / step; };
      } else {
        auto *v = static_cast<weaver::IntSetting *>(s);
        step = 1;
        low = v->min;
        high = v->max;
        b->read = [v](Binding &b) { b.number = *v->ref; };
        b->write = [v](Binding &b) { *v->ref = b.number; };
      }
      b->read(*b);
      auto w = std::make_unique<ReferenceSlider>(
          page.options.get(), wide(s->name), low, high, &b->number, true, 0,
          1.f / step, state->ids);
      w->maximum_width = 200;
      w->update_value_text();
      add(page, true, std::move(w), std::move(b));
    } else if (s->type == weaver::SettingType::List) {
      auto *list = static_cast<weaver::ListSetting *>(s);
      for (int n = 0; n < (int)std::min<size_t>(32, list->options.size()); ++n)
        checkbox(
            page, true, list->options[n], [list, n] { return list->has(n); },
            [list, n](bool v) {
              if (v != list->has(n))
                list->flip(n);
            });
    }
    for (size_t i = first; i < page.rightBindings.size(); ++i)
      page.rightBindings[i]->visible = s->visible;
  }
  const std::string name = mod->name();
  if(name=="FastShoot"){
    label(page,"Эксперимент: серверные выстрелы не подтверждены");
    label(page,"",[]{return fastshoot::active.load()?"Локальный профиль изменён":"Ожидание подходящего оружия";});
  } else if (name == "SkinChanger") {
    label(page,"Раскраски оружия от первого лица");
    label(page,"",[]{return native_skins::ready.load()?"Текстуры подтверждены":"Ожидание оружия и выбранного скина";});
    label(page,"Калаш: раскраска на штатной геометрии");
  } else if (name == "HitSound") {
    button(page, "Test Notification", [] { hit_notification::push(true); });
    button(page, "Preview sound", [] { hit_feedback::preview(); });
    label(page, "", [] {
      return hit_feedback::source_ready.load() ? "HitMarker event connected"
                                               : "Waiting for HitMarker event";
    });
  } else if (name == "Friends") {
    label(page, "Nickname");
    auto b = std::make_unique<Binding>();
    auto w = std::make_unique<su::Textbox>(page.options.get(), state->ids);
    auto *text = w.get();
    text->name = u"##nickname";
    add(page, true, std::move(w), std::move(b));
    button(page, "Add friend", [text, &page] {
      std::array<char16_t, 65> out{};
      auto n = text->copy_text(out);
      if (friends::add(utf8({out.data(), n}))) {
        detail::save_config();
        page.built = -1;
      }
    });
    for (const auto &user : friends::names) {
      auto caption = std::string("Remove: ") + user;
      button(page, caption.c_str(), [user, &page] {
        auto &names = friends::names;
        names.erase(std::remove(names.begin(), names.end(), user), names.end());
        detail::save_config();
        page.built = -1;
      });
    }
  } else if (name == "AimBot") {
    checkbox(page, true, "Silent", [] { return aim::silent::enabled.load(); }, [](bool on) { aim::silent::set_enabled(on); });
    label(page,"",[]{return std::string(aim::silent::status_text());});
    label(page, "", [] {
      return detail::aim_always ? "Aim is always active" : "Hold RMB to aim";
    });
    label(page, "", [] {
      return detail::aim_predict ? std::string(prediction::status_text())
                                 : std::string{};
    });
  } else if (name == "Ambience")
    label(page, "", [] { return ambience::error(); });
  else if (name == "Saturation")
    label(page, "", [] { return saturation::error(); });
  else if (name == "Hands")
    label(page, "", [] { return hands::error(); });
  else if (name == "NoRecoil")
    label(page, "", [] {
      return detail::recoil_ready.load() ? "Weapon profile processed"
                                         : "Waiting for weapon profile";
    });
}
int sidebar(float dpi) { return (int)std::lround(82 * dpi); }
::skeet::Rectangle viewport() {
  auto &w = state->window;
  return {rp(107), rp(30), rp(607), w.geometry.size.y - rp(55)};
}
void layout_cards(Page &page, float dpi) {
  auto area = viewport();
  int gap = rp(25), width = rp(291);
  std::vector<int> heights;
  int total = 0;
  for (auto &card : page.cards) {
    auto &cat = *card->options;
    cat.padding = rp(20);
    cat.geometry.bounds.width = width;
    int row = rp(29), enabledY = row;
    for (auto *widget : cat.elements) {
      if (!widget->visible)
        continue;
      auto &b = widget->geometry.bounds;
      if (widget->inline_element) {
        b.x = width - rp(26) - b.width;
        b.y = enabledY - rp(4);
        b.height = rp(14);
        continue;
      }
      if (auto *check = dynamic_cast<ReferenceCheckbox *>(widget)) {
        b = {rp(27), row, rp(180), rp(13)};
        check->box_size = {rp(8), rp(8)};
        row += rp(21);
      } else if (auto *slider = dynamic_cast<ReferenceSlider *>(widget)) {
        b = {rp(52), row - rp(4), rp(210), rp(32)};
        slider->track_size = {rp(210), rp(7)};
        row += rp(36);
      } else if (auto *combo = dynamic_cast<ReferenceCombo *>(widget)) {
        b = {rp(52), row - rp(4), rp(210), rp(46)};
        combo->row_height = rp(18);
        combo->interaction_offset = rp(20);
        combo->scale = dpi;
        combo->update_scroll();
        row += rp(49);
      } else if (dynamic_cast<ReferenceButton *>(widget)) {
        b = {rp(52), row, rp(210), rp(26)};
        row += rp(32);
      } else if (dynamic_cast<su::Textbox *>(widget)) {
        b = {rp(52), row, rp(210), rp(24)};
        row += rp(32);
      } else {
        b = {rp(52), row - rp(4), rp(210), rp(12)};
        row += rp(17);
      }
    }
    int height = std::max(rp(40), row + rp(4));
    cat.geometry.bounds.height = height;
    cat.scroll = {};
    heights.push_back(height);
    total += height + gap;
  }
  int rowY=area.y;
  for(size_t n=0;n<page.cards.size();n+=2){
    int rowHeight=heights[n];
    if(n+1<page.cards.size())rowHeight=std::max(rowHeight,heights[n+1]);
    for(size_t col=0;col<2&&n+col<page.cards.size();++col){auto& b=page.cards[n+col]->options->geometry.bounds;b={area.x+(int)col*(width+gap),rowY,width,rowHeight};}
    rowY+=rowHeight+gap;
  }
  page.maxScroll=std::max(0,rowY-gap-(area.y+area.height));
  page.scrollOffset = std::clamp(page.scrollOffset, 0, page.maxScroll);
  for (auto &card : page.cards)
    card->options->geometry.bounds.y -= page.scrollOffset;
}
void layout(float dpi) {
  auto &w = state->window;
  state->dpi = dpi;
  w.input.scale = dpi;
  w.geometry.size = {rp(740), rp(613)};
  w.input.slider_metrics = {rp(100), rp(210), rp(60)};
  for (int i = 0; i < (int)state->pages.size(); ++i) {
    auto &page = *state->pages[i];
    page.tab->geometry.bounds = {rp(8), rp(12 + 79 * i), rp(75), rp(75)};
    for (auto &card : page.cards)
      for (auto *child : card->options->elements)
        child->dpi_changed(dpi, w.input.slider_metrics);
    layout_cards(page, dpi);
  }
}
void create(float dpi) {
  state = std::make_unique<State>();
  auto &w = state->window;
  auto display = ImGui::GetIO().DisplaySize;
  w.position = {(int)(display.x / 2 - 330 * dpi),
                (int)(display.y / 2 - 280 * dpi)};
  w.input.mouse_flags = 1;
  w.transition_state = 0;
  w.background_texture = 2;
  w.event_services.client_bounds = [](void *, uintptr_t,
                                      su::WindowClientBounds &b) {
    auto s = ImGui::GetIO().DisplaySize;
    b = {0, 0, (int)s.x, (int)s.y};
    return true;
  };
  w.event_services.screen_to_client = [](void *, uintptr_t, ::skeet::Point &) {
    return true;
  };
  ::skeet::Point next{6, 10};
  int index = 0;
  constexpr int icons[] = {128, 192, 320, 384, 0, 64, 320};
  const char *names[] = {"Combat", "Movement", "Player", "Visuals",
                         "Misc",   "Display",  "Friend"};
  for (int i = 0; i < (int)weaver::Category::Count; ++i) {
    auto p = std::make_unique<Page>();
    p->list = weaver::modules::inCategory((weaver::Category)i);
    std::stable_sort(p->list.begin(), p->list.end(), [](auto *a, auto *b) {
      return friends::normalize(a->name()) < friends::normalize(b->name());
    });
    p->ownedTab = std::make_unique<su::Tab>(w.navigation, w.input, w.geometry,
                                            wide(names[i]), next, state->ids);
    p->tab = p->ownedTab.get();
    p->tab->identity = i;
    p->tab->icon = 1;
    p->tab->icon_source = {icons[i], 0, 64, 64};
    for (auto *mod : p->list) {
      auto card = std::make_unique<Page>();
      card->tab = p->tab;
      card->list = {mod};
      card->options = std::make_unique<ReferenceCategory>(
          p->tab, wide(mod->name()), su::GridPosition{0, 12, 0, 24}, 64, false,
          state->ids);
      p->tab->categories.push_back(card->options.get());
      p->cards.push_back(std::move(card));
    }
    if(i==(int)weaver::Category::Display){
      auto card=std::make_unique<Page>();card->tab=p->tab;card->themes=true;
      card->options=std::make_unique<ReferenceCategory>(p->tab,u"Themes",su::GridPosition{0,12,0,24},8,false,state->ids);
      p->tab->categories.insert(p->tab->categories.begin(),card->options.get());p->cards.insert(p->cards.begin(),std::move(card));
    }
    w.tabs.push_back(p->tab);
    state->navigation.push_back({p->tab,
                                 [](void *p) { ((su::Tab *)p)->reset_input(); },
                                 [](void *p) { ((su::Tab *)p)->activate(); }});
    state->pages.push_back(std::move(p));
    ++index;
  }
  w.navigation.tabs = state->navigation;
  w.navigation.active_tab = 0;
  for (auto &p : state->pages)
    for (auto &card : p->cards)
      build_options(*card);
  layout(dpi);
  w.position = {(int)((display.x - w.geometry.size.x) / 2),
                (int)((display.y - w.geometry.size.y) / 2)};
}
void event(unsigned message, unsigned parameter = 0) {
  auto &io = ImGui::GetIO();
  su::WindowMessage m{};
  m.input = {message, parameter,
             (unsigned short)(short)io.MousePos.x |
                 ((unsigned)(unsigned short)(short)io.MousePos.y << 16)};
  auto &w = state->window;
  auto area = viewport();
  auto mouse = ImGui::GetIO().MousePos;
  bool content = mouse.x >= w.position.x + area.x &&
                 mouse.x < w.position.x + area.x + area.width &&
                 mouse.y >= w.position.y + area.y &&
                 mouse.y < w.position.y + area.y + area.height;
  auto &page = *state->pages[w.navigation.active_tab];
  bool mouseEvent = message >= WM_MOUSEFIRST && message <= WM_MOUSELAST;
  if (mouseEvent && !content)
    for (auto &card : page.cards)
      card->options->visible = false;
  switch (message) {
  case WM_MOUSEMOVE:
    su::window_mouse_move(w, m);
    break;
  case WM_LBUTTONDOWN:
    su::window_left_down(w, m);
    break;
  case WM_LBUTTONUP:
    su::window_left_up(w, m);
    break;
  case WM_RBUTTONDOWN:
    su::window_right_down(w, m);
    break;
  case WM_RBUTTONUP:
    su::window_right_up(w, m);
    break;
  case WM_MOUSEWHEEL:
    su::window_wheel(w, m);
    break;
  case WM_KEYDOWN:
    su::window_key_down(w, m);
    break;
  case WM_CHAR:
    su::window_character(w, m);
    break;
  }
  if (mouseEvent && !content)
    for (auto &card : page.cards)
      card->options->visible = true;
}
} // namespace
void load_assets(ImGuiIO &io, float dpi) {
  const char *files[] = {"verdana.ttf",  "verdanab.ttf", "calibrib.ttf",
                         "seguisym.ttf", "verdana.ttf",  "seguisym.ttf",
                         "malgun.ttf"};
  float sizes[] = {13, 12, 32, 16, 9.333f, 32, 13.333f};
  for (int i = 0; i < 7; ++i) {
    ImFontConfig cfg;
    cfg.PixelSnapH = true;
    cfg.OversampleH = cfg.OversampleV = 1;
    cfg.SizePixels = std::round(sizes[i] * dpi);
    std::string face = files[i];
    face.resize(face.size()-4);
    fonts[i] = weaver::ttf::add(io, face.c_str(), cfg.SizePixels);
    if (!fonts[i])
      fonts[i] = io.Fonts->AddFontDefault(&cfg);
    caches[i].context = fonts[i];
    caches[i].prepare = [](void *p, char16_t c) {
      return ((ImFont *)p)->FindGlyphNoFallback(c) != nullptr;
    };
    caches[i].height = [](void *p) {
      return (int)std::lround(((ImFont *)p)->FontSize);
    };
    caches[i].metrics = [](void *p, char16_t c, su::GlyphMetrics &v) {
      auto *g = ((ImFont *)p)->FindGlyph(c);
      v = {0, (int)std::lround(g->AdvanceX)};
      return true;
    };
    backend.default_fonts[i].cache = backend.scaled_fonts[i].cache = &caches[i];
  }
  backend.scale = dpi;
}
void draw(float dpi) {
  if (!state)
    create(dpi);
  if (state->dpi != dpi)
    layout(dpi);
  textures();
  auto &w = state->window;
  bool rebuilt = false;
  for (auto &page : state->pages)
    for (auto &card : page->cards)
      if (card->built != card->choice) {
        build_options(*card);
        rebuilt = true;
      }
  if (rebuilt)
    layout(dpi);
  for (auto &page : state->pages)
    for (auto &p : page->cards) {
      for (auto &b : p->rightBindings) {
        if (b->visible)
          b->widget->set_visible(b->visible());
        if (b->read) {
          b->read(*b);
          if (auto *slider = dynamic_cast<su::Slider *>(b->widget))
            slider->update_value_text();
          if (auto *combo = dynamic_cast<su::ComboBox *>(b->widget))
            combo->config_loaded();
        }
      }
    }
  for (auto &page : state->pages)
    layout_cards(*page, dpi);
  auto &io = ImGui::GetIO();
  ImGui::SetNextWindowPos({0, 0});
  ImGui::SetNextWindowSize(io.DisplaySize);
  ImGui::PushStyleColor(ImGuiCol_WindowBg, {0, 0, 0, 0});
  ImGui::Begin("##skeet_native_surface", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                   ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoBackground);
  w.button_flags =
      (w.button_flags & 3u) | (io.KeyShift ? 4u : 0u) | (io.KeyCtrl ? 8u : 0u);
  event(WM_MOUSEMOVE, w.button_flags);
  if (ImGui::IsMouseClicked(0))
    event(WM_LBUTTONDOWN);
  if (ImGui::IsMouseReleased(0))
    event(WM_LBUTTONUP);
  if (ImGui::IsMouseClicked(1))
    event(WM_RBUTTONDOWN);
  if (ImGui::IsMouseReleased(1))
    event(WM_RBUTTONUP);
  if (io.MouseWheel) {
    auto &page = *state->pages[w.navigation.active_tab];
    auto area = viewport();
    bool inside = io.MousePos.x >= w.position.x + area.x &&
                  io.MousePos.x < w.position.x + area.x + area.width &&
                  io.MousePos.y >= w.position.y + area.y &&
                  io.MousePos.y < w.position.y + area.y + area.height;
    bool popup = false;
    for (auto &card : page.cards)
      for (auto *widget : card->options->elements)
        if (auto *combo = dynamic_cast<su::ComboBox *>(widget))
          popup |= combo->open;
    if (popup)
      event(WM_MOUSEWHEEL, (unsigned)(short)(io.MouseWheel * 120) << 16);
    else if (inside) {
      page.scrollOffset = std::clamp(
          page.scrollOffset - (int)std::lround(io.MouseWheel * 56 * dpi), 0,
          page.maxScroll);
      layout_cards(page, dpi);
    }
  }
  if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
    event(WM_KEYDOWN, VK_LEFT);
  if (ImGui::IsKeyPressed(ImGuiKey_RightArrow))
    event(WM_KEYDOWN, VK_RIGHT);
  if (ImGui::IsKeyPressed(ImGuiKey_Backspace))
    event(WM_KEYDOWN, VK_BACK);
  for (auto c : io.InputQueueCharacters)
    event(WM_CHAR, c);
  su::RenderQueue queue;
  queue.fonts = &backend;
  int x = w.position.x, y = w.position.y, width = w.geometry.size.x,
      height = w.geometry.size.y;
  queue.rectangle({x, y, width, height, gs(22, 22, 22)});
  const int border[] = {22, 60, 40, 40, 40, 60, 22};
  for (int n = 0; n <= 6; ++n)
    queue.rectangle_outline({x - rp(n), y - rp(n), width + rp(2 * n + 1),
                             height + rp(2 * n + 1),
                             gs(border[n], border[n], border[n])},
                            rp(1));
  queue.horizontal_gradient({x + rp(1), y + rp(1), width / 2 - rp(2), rp(2),
                             weaver::theme::accentA(weaver::theme::current()).u32(), weaver::theme::accent(.5f).u32()});
  queue.horizontal_gradient({x + width / 2 - rp(1), y + rp(1),
                             width / 2 + rp(1), rp(2), weaver::theme::accent(.5f).u32(),
                             weaver::theme::accentB(weaver::theme::current()).u32()});
  queue.rectangle({x + rp(1), y + rp(2), width, rp(1), 0x96020202});
  queue.rectangle({x, y + rp(3), rp(82), height - rp(3), gs(15, 15, 15)});
  queue.rectangle(
      {x + rp(82), y + rp(3), width - rp(82), height - rp(3), gs(22, 22, 22)});
  queue.rectangle({x + rp(82), y + rp(3), rp(1), rp(11), gs(48, 48, 48)});
  int tabsEnd = rp(12 + 79 * (int)w.tabs.size());
  queue.rectangle({x + rp(82), y + tabsEnd, rp(1), height - tabsEnd - rp(1),
                   gs(48, 48, 48)});
  for (auto *tab : w.tabs) {
    auto b = tab->geometry.bounds;
    bool selected = tab->identity == w.navigation.active_tab;
    int top = y + b.y;
    if (selected) {
      queue.rectangle({x, top, rp(83), rp(75), gs(22, 22, 22)});
      queue.rectangle({x, top, rp(83), rp(1), gs(48, 48, 48)});
      queue.rectangle({x, top + rp(74), rp(83), rp(1), gs(48, 48, 48)});
    } else
      queue.rectangle({x + rp(82), top - rp(4), rp(1), rp(83), gs(48, 48, 48)});
    unsigned tint = selected       ? 0xffffffff
                    : tab->hovered ? 0xff969696
                                   : 0xff505050;
    queue.texture({x + rp(41 - 32), top + rp(37.5f - 32), 1, tint,
                   tab->icon_source.x, 0, 64, 64, 0, dpi});
  }
  render(queue);
  auto area = viewport();
  auto *dl = ImGui::GetWindowDrawList();
  dl->PushClipRect({float(w.position.x + area.x - 1),
                    float(w.position.y + area.y - 8 * dpi)},
                   {float(w.position.x + area.x + area.width + 2),
                    float(w.position.y + area.y + area.height + 1)},
                   true);
  su::RenderQueue cards;
  cards.fonts = &backend;
  auto *tab = w.tabs[w.navigation.active_tab];
  auto *focused = su::owning_category(tab->focused_widget());
  for (auto *cat : tab->categories)
    if (cat != focused)
      cat->draw(cards, w.position, refAccent());
  if (focused)
    focused->draw(cards, w.position, refAccent());
  render(cards);
  dl->PopClipRect();
  if(w.navigation.active_tab==(int)weaver::Category::Visuals){
    float previewWidth=220*dpi,gap=14*dpi;
    float px=w.position.x+w.geometry.size.x+gap;
    if(px+previewWidth>io.DisplaySize.x-8 && w.geometry.size.x+previewWidth+gap+16<=io.DisplaySize.x){
      w.position.x=int(io.DisplaySize.x-previewWidth-gap-w.geometry.size.x-8);
      px=w.position.x+w.geometry.size.x+gap;
    }
    float py=w.position.y+(w.geometry.size.y-422*dpi)*.5f;
    if(native_skins::enabled)draw_skin_preview(px,std::clamp(float(w.position.y+(w.geometry.size.y-260*dpi)*.5f),8.f,std::max(8.f,io.DisplaySize.y-260*dpi-8)),dpi);
    else draw_esp_preview(px,std::clamp(py,8.f,std::max(8.f,io.DisplaySize.y-422*dpi-8)),dpi);
  }
  ImGui::End();
  ImGui::PopStyleColor();
}
void release() {
  state.reset();
  if (atlas)
    glDeleteTextures(1, &atlas);
  if (background)
    glDeleteTextures(1, &background);
  if(preview_texture)glDeleteTextures(1,&preview_texture);
  preview_texture=0;preview_attempted=false;
  if(skin_preview_texture)glDeleteTextures(1,&skin_preview_texture);skin_preview_texture=0;skin_preview_attempted=false;skin_preview_key.clear();
  atlas = background = 0;
}
bool control_bounds(const char *name, int scope, float out[4]) {
  if (!state)
    return false;
  auto &w = state->window;
  auto *tab = w.tabs[w.navigation.active_tab];
  ::skeet::Rectangle r{};
  bool found = false;
  if (scope == 3) {
    r = {0, 0, w.geometry.size.x, w.geometry.size.y};
    found = true;
  } else if (scope == 5) {
    auto &page = *state->pages[w.navigation.active_tab];
    for (auto &card : page.cards)
      if (card->options->name == wide(name)) {
        r = card->options->geometry.bounds;
        found = true;
        break;
      }
  } else if (scope == 2) {
    for (auto *t : w.tabs)
      if (t->name == wide(name)) {
        r = t->geometry.bounds;
        found = true;
        break;
      }
  } else {
    auto &p = *state->pages[w.navigation.active_tab];
    su::Category *cat = nullptr;
    if (scope == 0) {
      for (auto &card : p.cards)
        if (!card->list.empty()&&card->list.front()->name() == std::string(name)) {
          cat = card->options.get();
          break;
        }
    } else if (!p.cards.empty())
      cat = p.cards[std::clamp(p.choice, 0, (int)p.cards.size() - 1)]
                ->options.get();
    if (!cat)
      return false;
    for (auto *c : cat->elements)
      if (c->visible && c->name == wide(scope == 0 ? "Enabled" : name)) {
        r = c->geometry.bounds;
        r.x += cat->geometry.bounds.x;
        r.y += cat->geometry.bounds.y -
               (cat->scroll.enabled ? cat->scroll.position : 0);
        found = true;
        break;
      }
  }
  if (found) {
    out[0] = (float)(w.position.x + r.x);
    out[1] = (float)(w.position.y + r.y);
    out[2] = (float)r.width;
    out[3] = (float)r.height;
  }
  return found;
}
bool cards_fit_content() {
  if (!state)
    return false;
  for (auto &page : state->pages)
    for (size_t i = 0; i < page->cards.size(); ++i) {
      auto &c = *page->cards[i]->options;
      if (c.scroll.enabled)
        return false;
      for (auto *widget : c.elements)
        if (widget->visible &&
            widget->geometry.bounds.y + widget->geometry.bounds.height >
                c.geometry.bounds.height)
          return false;
      for (size_t j = i + 1; j < page->cards.size(); ++j) {
        auto a = c.geometry.bounds,
             b = page->cards[j]->options->geometry.bounds;
        if (a.x < b.x + b.width && b.x < a.x + a.width &&
            a.y < b.y + b.height && b.y < a.y + a.height)
          return false;
      }
    }
  return true;
}
void draw_player_preview(float x,float y,float dpi){draw_esp_preview(x,y,dpi);}
void draw_item_preview(float x,float y,float dpi){draw_skin_preview(x,y,dpi);}
bool item_preview_ready(){return skin_preview_texture&&glIsTexture(skin_preview_texture);}
void select_category(int n) {
  if (state)
    su::select_window_tab(state->window,
                          std::clamp(n, 0, (int)state->pages.size() - 1));
}
void select_module(int cat, int n) {
  if (state && cat >= 0 && cat < (int)state->pages.size()) {
    auto &p = *state->pages[cat];
    p.choice = std::clamp(n, 0, std::max(0, (int)p.list.size() - 1));
  }
}
} // namespace client_gui::skeet_native
namespace skeet::ui {
::skeet::Point RenderQueue::screen() const {
  auto s = ImGui::GetIO().DisplaySize;
  return {(int)s.x, (int)s.y};
}
} // namespace skeet::ui
