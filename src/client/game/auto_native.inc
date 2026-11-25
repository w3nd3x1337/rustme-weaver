namespace auto_native {
struct Step{unsigned offset;Address type;};
bool active=false;
bool requires_axis_vote=false;
std::unordered_map<std::string,std::vector<Step>> paths;
std::array<unsigned,6> bound_offsets{},origin_offsets{};
std::vector<unsigned> camera_slots;
unsigned root_offset{},players_offset{},screen_offset{},timer_offset{},hit_begin{},hit_end{};
Address root{},root_owner{},hit_object{};

std::vector<unsigned> numbers(const std::string& text){
 std::vector<unsigned> values;size_t begin=0;
 while(begin<text.size()){auto end=text.find(',',begin);if(end==std::string::npos)end=text.size();unsigned value=std::stoul(text.substr(begin,end-begin));if(value>0x100000)throw std::runtime_error("invalid semantic offset");values.push_back(value);begin=end+1;}
 return values;
}
void load(const std::string& json){
 active=false;paths.clear();if(property(json,"layoutVersion")!="auto-native-v1")return;
 auto number=[&](const char* name){try{return std::stoull(property(json,name),nullptr,0);}catch(...){return 0ULL;}};
 requires_axis_vote=number("autoRequiresRenderAxisVote")!=0;
 root=number("layoutRootKlass");root_owner=number("layoutRootOwnerKlass");root_offset=(unsigned)number("layoutRootStaticOffset");
 players_offset=(unsigned)number("autoPlayersField");screen_offset=(unsigned)number("autoScreenOffset");timer_offset=(unsigned)number("autoTimerField");
 hit_object=number("autoHitMarkerObject");hit_begin=(unsigned)number("autoHitBeginField");hit_end=(unsigned)number("autoHitEndField");
 for(const char* key:{"autoMinecraftPath","autoLocalPath","autoWorldPath","autoBoundsPath","autoRendererPath","autoNamePath","autoSettingsPath","autoMetabolismPath","autoControlsPath","autoTimerPath","autoHeldItemPath","autoItemMapPath","autoItemTagStringPath"}){
  std::string text;try{text=property(json,key);}catch(...){}
  size_t begin=0;auto& steps=paths[key];
  while(begin<text.size()){auto end=text.find(';',begin);if(end==std::string::npos)end=text.size();auto comma=text.find(',',begin);if(comma>=end)throw std::runtime_error("invalid semantic path");
   auto offset=std::stoul(text.substr(begin,comma-begin));auto type=std::stoull(text.substr(comma+1,end-comma-1));if(offset>0x100000||!type)throw std::runtime_error("invalid semantic step");steps.push_back({(unsigned)offset,type});begin=end+1;}
 }
 auto b=numbers(property(json,"autoBoundsOffsets")),o=numbers(property(json,"autoOriginOffsets"));if(b.size()!=6||o.size()!=6)throw std::runtime_error("incomplete coordinate decoder");
 std::copy(b.begin(),b.end(),bound_offsets.begin());std::copy(o.begin(),o.end(),origin_offsets.begin());camera_slots=numbers(property(json,"autoCameraSlots"));
 if(!root||!root_owner||paths["autoMinecraftPath"].empty()||paths["autoLocalPath"].empty()||paths["autoWorldPath"].empty()||paths["autoBoundsPath"].empty()||paths["autoRendererPath"].empty()||camera_slots.empty())throw std::runtime_error("incomplete semantic core profile");
 active=true;
}
Address path(Address obj,const char* key){
 auto found=paths.find(key);if(found==paths.end()||found->second.empty())throw std::runtime_error(std::string("semantic path unavailable: ")+key);
 for(const auto& step:found->second){obj=oop(obj+step.offset);require_type(obj,step.type);}return obj;
}
Address minecraft(){Address owner=oop(mirror(root)+root_offset);require_type(owner,root_owner);auto mc=path(owner,"autoMinecraftPath");require_type(mc,session.minecraft);return mc;}
std::array<double,6> bounds(Address player){
 Address box=path(player,"autoBoundsPath");require_type(box,session.bounds);std::array<double,6> values{};
 for(unsigned i=0;i<6;++i){values[i]=read<double>(box+bound_offsets[i]);if(!std::isfinite(values[i])||std::abs(values[i])>10000000)throw std::runtime_error("invalid semantic coordinate");}
 for(unsigned i=0;i<3;++i)if(values[i+3]<values[i]||values[i+3]-values[i]>100)throw std::runtime_error("invalid semantic bounds");
 if(path(player,"autoBoundsPath")!=box)throw std::runtime_error("semantic bounds changed");return values;
}
Address screen_object(Address mc){
 if(screen_offset){Address screen=oop(mc+screen_offset);return screen&&layout22::instance_of(screen,layout22::gui_screen)?screen:0;}
 auto found=layout22::references.find(klass(mc));if(found==layout22::references.end())return 0;
 for(unsigned offset:found->second){Address screen=oop(mc+offset);if(screen&&layout22::instance_of(screen,layout22::gui_screen))return screen;}return 0;
}
bool screen_open(Address mc){return screen_object(mc)!=0;}
void settings(Address mc,Frame& frame){
 using namespace layout22;Address data=path(mc,"autoSettingsPath"),general=ref(ref(data,"data"),"generalSettings");require_type(general,session.general_settings);
 auto option=[&](const char* name,Address expected){Address node=ref(general,name);unsigned temporary=value<unsigned char>(node,"tempState");if(temporary>1)throw std::runtime_error("invalid setting state");Address boxed=ref(node,temporary?"tempValue":"storedValue");require_type(boxed,expected);return boxed;};
 frame.mouse_sensitivity=value<float>(option("mouseSensitivity",session.boxed_float),"value");frame.base_fov=value<float>(option("fov",session.boxed_float),"value");frame.invert_mouse=value<unsigned char>(option("mouseInvert",session.boxed_boolean),"value")!=0;
 frame.input_valid=std::isfinite(frame.mouse_sensitivity)&&frame.mouse_sensitivity>=0&&frame.mouse_sensitivity<=1&&frame.base_fov>=30&&frame.base_fov<=170;
}
std::string item(Address stack){
 using namespace layout22;if(!stack||klass(stack)!=session.item_stack)return {};
 Address map=path(stack,"autoItemMapPath");require_type(map,session.nbt_map);Address keys=ref(map,"key"),values=ref(map,"value");unsigned count=read<unsigned>(keys+12);if(count>8192||read<unsigned>(values+12)!=count)return {};
 for(unsigned i=0;i<count;++i){Address key=oop(keys+16+i*4);if(!key||klass(key)!=session.string_class||java_string(key)!="element_name")continue;Address tag=oop(values+16+i*4);if(!tag)return {};std::string name=java_string(path(tag,"autoItemTagStringPath"));if(name.empty()||name.size()>64)return {};for(unsigned char c:name)if(!(c>='a'&&c<='z'||c>='0'&&c<='9'||c=='_'))return {};return name;}return {};
}
void camera(Frame& frame){
 frame.camera_valid=false;Address mc=minecraft(),local=path(mc,"autoLocalPath");if(path(local,"autoWorldPath")!=frame.world)throw std::runtime_error("semantic world changed");
 Address renderer=path(mc,"autoRendererPath"),camera=mirror(session.camera);require_type(renderer,session.renderer);
 bool projection=false,view=false,viewport=false;
 for(unsigned offset:camera_slots){
  Address buffer=oop(camera+offset);if(!buffer)continue;auto type=klass(buffer);
  if(type==session.direct_float&&read<unsigned>(buffer+32)==16){std::array<float,16> values{};if(!safe_copy(values.data(),reinterpret_cast<void*>(read<Address>(buffer+16)),sizeof(values)))continue;
   if(!std::all_of(values.begin(),values.end(),[](float value){return std::isfinite(value);}))continue;
   if(!projection&&std::abs(values[11]+1)<.01&&std::abs(values[15])<.01){std::copy(values.begin(),values.end(),frame.projection_matrix.begin());projection=true;}
   else if(!view&&std::abs(values[15]-1)<.01){std::copy(values.begin(),values.end(),frame.camera_matrix.begin());view=true;}
  }else if(type==session.direct_int&&read<unsigned>(buffer+32)>=4){std::array<int,4> values{};if(!safe_copy(values.data(),reinterpret_cast<void*>(read<Address>(buffer+16)),sizeof(values)))continue;if(values[0]==0&&values[1]==0&&values[2]>=100&&values[3]>=100&&values[2]<=32768&&values[3]<=32768){frame.viewport=values;viewport=true;}}
 }
 if(!projection||!view||!viewport)throw std::runtime_error("semantic camera buffers unavailable");
 for(unsigned group=0;group<2;++group){std::array<double,3> values{};for(unsigned i=0;i<3;++i){values[i]=read<double>(renderer+origin_offsets[group*3+i]);if(!std::isfinite(values[i])||std::abs(values[i])>1e7)throw std::runtime_error("invalid semantic origin");}frame.origins[group]={values[0],values[1],values[2]};}
 frame.camera_valid=true;
}
std::shared_ptr<const Frame> sample(){
 using namespace layout22;Address mc=minecraft(),local=path(mc,"autoLocalPath"),world=path(local,"autoWorldPath");if(!is_entity(local))throw std::runtime_error("semantic local player type mismatch");
 auto frame=std::make_shared<Frame>();frame->world=world;frame->sample_tick=GetTickCount64();frame->screen_open=screen_open(mc);
 auto box=bounds(local);int axis=requires_axis_vote?preferred_axis.load():0;
 frame->hud.position_x=axis==1?(box[2]+box[5])*.5:(box[0]+box[3])*.5;frame->hud.position_z=axis==1?(box[0]+box[3])*.5:(box[2]+box[5])*.5;frame->hud.position_valid=axis>=0;frame->hud.position_world=world;frame->hud.position_tick=frame->sample_tick;
 try{frame->hud.user=java_string(ref(path(local,"autoNamePath"),"name"));}catch(...){}
 try{settings(mc,*frame);}catch(...){}
 try{Address data=path(mc,"autoMetabolismPath");require_type(data,session.metabolism);auto& s=frame->hud.status;s.health=value<int>(data,"health");s.max_health=value<int>(data,"maxHealth");s.hydration=value<int>(data,"hydration");s.calories=value<int>(data,"calories");s.comfort=value<int>(data,"comfort");s.temperature=value<int>(data,"temperature");s.humidity=value<int>(data,"humidity");s.radiation=value<int>(data,"radiation");s.bleeding=value<int>(data,"bleeding");s.valid=s.max_health>0&&s.max_health<100000&&s.health>=0&&s.health<=s.max_health;}catch(...){}
 try{Address controls=path(local,"autoControlsPath");auto state=value<unsigned char>(controls,"aim");frame->aiming_valid=state<=1;frame->aiming=state==1&&!frame->screen_open;}catch(...){}
 auto players=read_list(oop(world+players_offset));if(std::find(players.begin(),players.end(),local)==players.end())throw std::runtime_error("semantic local missing from world");frame->total=(unsigned)players.size();
 for(Address player:players){if(!player||player==local)continue;try{if(!is_entity(player)||path(player,"autoWorldPath")!=world)throw std::runtime_error("semantic entity world mismatch");auto b=bounds(player);Entity entity{player,{b[0],b[1],b[2]},{b[3],b[4],b[5]}};try{entity.name=java_string(ref(path(player,"autoNamePath"),"name"));}catch(...){}try{entity.item=item(path(player,"autoHeldItemPath"));}catch(...){}frame->entities.push_back(std::move(entity));}catch(...){++frame->failed;}}
 auto ping=latency::current();if(ping.valid){frame->hud.ping_ms=ping.milliseconds;frame->ballistics.ping_valid=true;frame->ballistics.ping_ms=ping.milliseconds;frame->ballistics.measured_ping=true;}
 camera(*frame);if(path(mc,"autoLocalPath")!=local||path(local,"autoWorldPath")!=world)throw std::runtime_error("semantic world changed during sample");return frame;
}
bool camera_target(const float* pointer){
 try{Address object=mirror(session.camera);for(unsigned offset:camera_slots){Address buffer=oop(object+offset);if(buffer&&klass(buffer)==session.direct_float&&read<unsigned>(buffer+32)==16&&read<Address>(buffer+16)==reinterpret_cast<Address>(pointer))return true;}}catch(...){}return false;
}
Address key_category(Address mc){Address settings=path(mc,"autoSettingsPath");return layout22::ref(layout22::ref(settings,"data"),"keybindingSettings");}
Address key_object(Address category,const char* name){using namespace layout22;Address node=ref(category,name);require_type(node,session.key_node);unsigned temporary=value<unsigned char>(node,"tempState");if(temporary>1)throw std::runtime_error("invalid semantic key option");Address key=ref(node,temporary?"tempValue":"storedValue");require_type(key,session.key_binding);return key;}
bool screen_walk(bool menu,bool text,bool capture,bool focused){
 static bool owned=false;using namespace layout22;Address mc=minecraft(),category=key_category(mc);std::array<Address,7> objects{};std::array<int,7> keys{};const char* names[]{"keyForward","keyLeft","keyBack","keyRight","keyJump","keySneak","keySprint"};
 for(unsigned i=0;i<7;++i){objects[i]=key_object(category,names[i]);keys[i]=client_gui::screen_walk::virtual_key(value<int>(objects[i],"keyCode"));}client_gui::screen_walk::set_keys(keys);
 Address screen=screen_object(mc);bool container=screen&&instance_of(screen,session.gui_container),freecam=client_gui::freecam::active.load();
 bool allow=!freecam&&client_gui::screen_walk::allowed({client_gui::detail::screen_walk_on,client_gui::detail::screen_walk_only_gui,menu,container,focused,text,capture});if(!allow&&!owned&&!freecam)return false;
 bool handoff=focused&&!screen&&!menu&&!text&&!capture;
 for(unsigned i=0;i<7;++i){Address target=address(objects[i],"pressed");if(read<unsigned char>(target)>1)throw std::runtime_error("invalid semantic pressed state");unsigned char down=!freecam&&(allow||handoff)&&keys[i]&&(GetAsyncKeyState(keys[i])&0x8000)?1:0;if(!safe_copy(reinterpret_cast<void*>(target),&down,1))throw std::runtime_error("semantic key write failed");}
 owned=allow||freecam;return owned;
}
void effects(bool restore){
 namespace t=client_gui::timer;static Address owned{};static float original{},written{};t::active.store(false);
 auto release=[&]{if(owned){try{require_type(owned,session.timer);Address target=owned+timer_offset;if(read<float>(target)==written)safe_copy(reinterpret_cast<void*>(target),&original,4);}catch(...){}}owned=0;};
 try{if(restore||!t::enabled)release();else{Address mc=minecraft(),current=path(mc,"autoTimerPath");require_type(current,session.timer);float raw=read<float>(current+timer_offset);if(owned!=current){release();if(!std::isfinite(raw)||raw<40||raw>60)throw std::runtime_error("invalid semantic timer baseline");owned=current;original=written=raw;}if(raw!=written)release();else{float next=client_gui::timer::interval(original,t::multiplier);if(safe_copy(reinterpret_cast<void*>(current+timer_offset),&next,4)){written=next;t::active.store(true);}}}}catch(...){release();}
 namespace h=client_gui::hit_feedback;static h::EventCursor cursor;h::source_ready.store(false);
 try{if(restore){cursor.reset();return;}if(hit_object){require_type(hit_object,session.hit_marker);auto begin=read<uint64_t>(hit_object+hit_begin),end=read<uint64_t>(hit_object+hit_end);if(end>=begin&&end-begin<=2000000000ULL){h::source_ready.store(true);if(cursor.observe(begin,end)){h::events.fetch_add(1);client_gui::hit_notification::push(false);if(h::sound_enabled){if(h::preview())h::played.fetch_add(1);else h::play_failures.fetch_add(1);}}}}}catch(...){cursor.reset();}
 client_gui::detail::recoil_ready.store(false);client_gui::ambience::time_ready.store(false);client_gui::movement_assist::sprinting.store(false);
}
}
