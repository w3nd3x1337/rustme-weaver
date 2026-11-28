namespace loot_native {
struct Layout {
 Address slot_base{};unsigned slot_index{};
 Address screen{},widget_base{},widget{},model{},source{},callback{},property{},position{},extent{},anchor{};
 unsigned screen_nodes{},screen_model{},model_source{},source_id{},widget_children{},widget_scale{},widget_parent{},widget_stack{},widget_slot{},property_value{},callback_slot{},slot_owner{},widget_offset{},widget_size{},pair_value{},pair_cache{},widget_anchor{},widget_pivot{},vector_x{},vector_y{};
 bool ready=false;
} layout;
void load(){
 layout={};std::ifstream file(directory/L"loot-layout.json",std::ios::binary);std::string json((std::istreambuf_iterator<char>(file)),{});if(!file)return;
 try{
  auto number=[&](const char* key){return std::stoull(property(json,key),nullptr,0);};
  if(number("processId")!=session.pid)return;
  FILETIME creation{},exit{},kernel{},user{};if(!GetProcessTimes(GetCurrentProcess(),&creation,&exit,&kernel,&user))return;
#ifdef WEAVER_LIVE_READ_TEST
  if(read_only_process&&!GetProcessTimes(read_only_process,&creation,&exit,&kernel,&user))return;
#endif
  ULARGE_INTEGER ticks{};ticks.LowPart=creation.dwLowDateTime;ticks.HighPart=creation.dwHighDateTime;if(ticks.QuadPart+504911232000000000ULL!=number("processStartUtcTicks"))return;
  auto type=[&](const char* key){auto value=number(key);if(value<65536)throw std::runtime_error("invalid loot role");return Address(value);};
  auto offset=[&](const char* key){auto value=number(key);if(value<12||value>4096)throw std::runtime_error("invalid loot field");return unsigned(value);};
  layout.slot_base=type("slotBaseKlass");layout.slot_index=offset("slotIndex");layout.screen=type("screenKlass");layout.widget_base=type("widgetBaseKlass");layout.widget=type("slotWidgetKlass");layout.model=type("containerModelKlass");layout.source=type("sourceInventoryKlass");layout.callback=type("slotCallbackKlass");layout.property=type("propertyKlass");layout.position=type("positionKlass");layout.extent=type("extentKlass");layout.anchor=type("anchorKlass");
  layout.screen_nodes=offset("screenNodes");layout.screen_model=offset("screenModel");layout.model_source=offset("modelSource");layout.source_id=offset("sourceIdentifier");layout.widget_children=offset("widgetChildren");layout.widget_scale=offset("widgetScale");layout.widget_parent=offset("widgetParent");layout.widget_stack=offset("widgetStack");layout.widget_slot=offset("widgetSlot");layout.property_value=offset("propertyValue");layout.callback_slot=offset("callbackSlot");layout.slot_owner=offset("slotOwner");layout.widget_offset=offset("widgetOffset");layout.widget_size=offset("widgetSize");layout.pair_value=offset("pairValue");layout.pair_cache=offset("pairCache");layout.widget_anchor=offset("widgetAnchor");layout.widget_pivot=offset("widgetPivot");layout.vector_x=offset("vectorX");layout.vector_y=offset("vectorY");layout.ready=true;
 }catch(...){layout={};}
}
struct Rectangle {double x{},y{},width{},height{};};
std::array<double,2> vector(Address object,Address expected){require_type(object,expected);auto x=read<float>(object+layout.vector_x),y=read<float>(object+layout.vector_y);if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>100000||std::abs(y)>100000)throw std::runtime_error("invalid loot vector");return {x,y};}
Rectangle bounds(Address object,Address screen,std::unordered_map<Address,Rectangle>& cache,unsigned depth=0){
 auto saved=cache.find(object);if(saved!=cache.end())return saved->second;if(depth>24||!layout22::instance_of(object,layout.widget_base))throw std::runtime_error("invalid widget hierarchy");
 auto ref=[](Address owner,unsigned offset){return oop(owner+offset);};
 Address parent=ref(ref(object,layout.widget_parent),layout.property_value);auto p=bounds(parent,screen,cache,depth+1);
 auto anchor=vector(ref(ref(object,layout.widget_anchor),layout.property_value),layout.anchor),pivot=vector(ref(ref(object,layout.widget_pivot),layout.property_value),layout.anchor);
 auto offset=vector(ref(ref(ref(object,layout.widget_offset),layout.pair_cache),layout.pair_value),layout.position),size=vector(ref(ref(ref(object,layout.widget_size),layout.pair_cache),layout.pair_value),layout.extent);
 double scale=read<float>(object+layout.widget_scale);if(!std::isfinite(scale)||scale<.1||scale>8)throw std::runtime_error("invalid loot scale");
 Rectangle r;r.width=size[0]*scale;r.height=size[1]*scale;r.x=p.x+p.width*anchor[0]+offset[0]*scale-r.width*pivot[0];r.y=p.y+p.height*anchor[1]+offset[1]*scale-r.height*pivot[1];cache.emplace(object,r);return r;
}
client_gui::fastloot::Context context(){
 client_gui::fastloot::Context result;if(!layout.ready||!auto_native::active)return result;
 try{
  Address mc=auto_native::minecraft(),screen=auto_native::screen_object(mc);if(!screen||!layout22::instance_of(screen,layout.screen))return result;
  Address model=oop(screen+layout.screen_model);require_type(model,layout.model);Address source=oop(model+layout.model_source);require_type(source,layout.source);
  auto identifier=java_string(oop(source+layout.source_id));if(identifier.rfind("rustme:",0)!=0)return result;
  RECT client{};if(!GetClientRect(client_gui::detail::game_window,&client)||client.right<=0||client.bottom<=0)return result;
  std::unordered_map<Address,Rectangle> cache{{screen,{0,0,double(client.right),double(client.bottom)}}};auto nodes=read_list(oop(screen+layout.screen_nodes));std::unordered_set<Address> seen;
  for(size_t i=0;i<nodes.size()&&i<800;++i){Address widget=nodes[i];if(!widget||!seen.insert(widget).second||!layout22::instance_of(widget,layout.widget_base))continue;
   try{auto children=read_list(oop(widget+layout.widget_children));if(nodes.size()+children.size()<=800)nodes.insert(nodes.end(),children.begin(),children.end());}catch(...){}
   if(!layout22::instance_of(widget,layout.widget))continue;
   try{
    Address callback=oop(widget+layout.widget_slot);require_type(callback,layout.callback);Address slot=oop(callback+layout.callback_slot);if(!slot||!layout22::instance_of(slot,layout.slot_base)||oop(slot+layout.slot_owner)!=source)continue;
    Address holder=oop(widget+layout.widget_stack);require_type(holder,layout.property);Address stack=oop(holder+layout.property_value);if(!stack||klass(stack)!=session.item_stack)continue;
    auto item=auto_native::item(stack);if(item.empty())continue;auto r=bounds(widget,screen,cache);double x=r.x+r.width*.5,y=r.y+r.height*.5;if(r.width<4||r.height<4||x<0||y<0||x>=client.right||y>=client.bottom)continue;
    if(oop(holder+layout.property_value)!=stack||oop(slot+layout.slot_owner)!=source)continue;
    auto index=read<int>(slot+layout.slot_index); // final source-slot index, checked by the bound role schema
    result.targets.push_back({slot,int(std::lround(x)),int(std::lround(y)),stack,std::move(item),index>=30&&index<=36});
   }catch(...){}
  }
  if(auto_native::screen_object(mc)!=screen||oop(screen+layout.screen_model)!=model||oop(model+layout.model_source)!=source)return {};
  result.screen=screen;result.corpse=identifier=="rustme:corpse"||identifier=="rustme:backpack"||identifier=="rustme:loot_bag";return result;
 }catch(...){return {};}
}
}
