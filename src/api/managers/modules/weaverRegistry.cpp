#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "client/ui/Menu/guiState.hpp"
#include <algorithm>
#include "api/managers/modules/moduleManager.hpp"
#include "util/color/themeUtil.hpp"
namespace client_gui::detail {
Panel panels[] = {
 {"Combat",{16,27},"AimBot\0"},
 {"Movement",{305,73},""},
 {"Visual",{537,72},"PlayerESP\0Arrows\0"},
 {"Player",{766,122},""},
 {"Display",{1008,39},"ClickGui\0ArrayList\0"},
 {"World",{1023,205},""},
 {"Misc",{0,422},""}
};
bool available(const std::string& name){for(auto* m:lunaris::modules::all())if(name==m->name())return true;return false;}
bool active(const std::string& name){for(auto* m:lunaris::modules::all())if(name==m->name())return m->enabled();return false;}
void toggle(const std::string& name){for(auto* m:lunaris::modules::all())if(name==m->name())m->setEnabled(!m->enabled());save_config();}
std::vector<std::string> active_modules(){std::vector<std::string> out;for(auto* m:lunaris::modules::all())if(m->enabled())out.emplace_back(m->name());return out;}
void set_theme(int index){lunaris::theme::set(index);theme_index=lunaris::theme::current();blue=lunaris::theme::p().accent.u32();}
}
