import fs from 'node:fs';import path from 'node:path';
const root='weaver',ref='lunaris-reference';
const files=['client/ui/Menu/clickgui.cpp','client/ui/Menu/clickgui.hpp','client/ui/Menu/widgets.cpp','client/ui/Menu/widgets.hpp','client/render/ttf_font.cpp','client/render/ttf_font.hpp','client/render/icon_font.hpp','client/render/assets.hpp','util/color/colorUtil.hpp','util/color/themeUtil.cpp','util/color/themeUtil.hpp','api/managers/modules/module.hpp','api/managers/modules/moduleManager.hpp','api/managers/binds/bindManager.cpp','api/managers/binds/bindManager.hpp','api/events/eventUtil.hpp','api/events/eventUtil.cpp'];
for(const file of files){const out=path.join(root,'src/lunaris',file);fs.mkdirSync(path.dirname(out),{recursive:true});fs.copyFileSync(path.join(ref,'src',file),out);}
fs.mkdirSync(root+'/assets/fonts/ttf',{recursive:true});
for(const file of ['Cabin-Italic-TTF.ttf','lunaris_icons.ttf','Sanomat SansBold.otf'])fs.copyFileSync(ref+'/assets/fonts/ttf/'+file,root+'/assets/fonts/ttf/'+file);
fs.mkdirSync(root+'/assets/icons',{recursive:true});fs.cpSync(ref+'/assets/icons',root+'/assets/icons',{recursive:true});
const moduleFile=root+'/src/lunaris/api/managers/modules/module.hpp';
let module=fs.readFileSync(moduleFile,'utf8').replace('bool enabled() const','virtual bool enabled() const').replace('void setEnabled(bool v)','virtual void setEnabled(bool v)').replace('int key() const { return key_; }','int key() const { return key_.load(); }').replace('int key_ = 0;','std::atomic<int> key_{0};').replace('    void bindEnabled(bool* storage)', '    std::atomic<int>* keyRef() { return &key_; }\n    void bindEnabled(bool* storage)');fs.writeFileSync(moduleFile,module);
let click=fs.readFileSync(root+'/src/lunaris/client/ui/Menu/clickgui.cpp','utf8').replace('"модулей пока нет"','"Модулей нету"');
fs.writeFileSync(root+'/src/lunaris/client/ui/Menu/clickgui.cpp',click);
let binds=fs.readFileSync(root+'/src/lunaris/api/managers/binds/bindManager.cpp','utf8').replace('"client/render/renderer.hpp"','"client/render/menu_keys.hpp"');
binds=binds.replace('bool g_prev[256] = {};','bool g_prev[256] = {};\nbool g_known[256] = {}, g_down[256] = {};\nbool downNow(int vk) {return g_known[vk]?g_down[vk]:(GetAsyncKeyState(vk)&0x8000)!=0;}');
binds=binds.replaceAll('(GetAsyncKeyState(vk) & 0x8000) != 0','downNow(vk)');
const at=binds.indexOf('std::string keyName(');
binds=binds.slice(0,at)+`void keyEvent(int vk,bool down) {if(vk>0&&vk<256){g_known[vk]=true;g_down[vk]=down;}}
void clearKeys() {for(int vk=0;vk<256;++vk){g_known[vk]=false;g_down[vk]=false;g_prev[vk]=false;}}
void mouseBind(int key,bool menuOpen) {
 if(auto* setting=g_settingCapture.load()) {if(setting->ref)*setting->ref=key;cancelCapture();return;}
 if(key<0&&g_capture.load()){g_capture.load()->setKey(key);cancelCapture();return;}
 if(key<0&&!menuOpen&&gameFocused()) {
  CURSORINFO cursor{sizeof(CURSORINFO)};
  if(!GetCursorInfo(&cursor)||(cursor.flags&CURSOR_SHOWING))return;
  for(auto* module:modules::all())if(module->key()==key)module->toggle();
 }
}
`+binds.slice(at);
binds=binds.replace('case 0: return "нет";','case 0: return "нет";\n        case -1: return "Колесо ↑";\n        case -2: return "Колесо ↓";');
fs.writeFileSync(root+'/src/lunaris/api/managers/binds/bindManager.cpp',binds);
const bindHeader=root+'/src/lunaris/api/managers/binds/bindManager.hpp';
fs.appendFileSync(bindHeader,'\nnamespace lunaris::binds {void keyEvent(int,bool);void clearKeys();void mouseBind(int,bool);}\n');
console.log('Imported Lunaris menu/widgets/DirectWrite fonts/icons/themes/binding code; Arrows absent in archive');
