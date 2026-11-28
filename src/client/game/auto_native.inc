namespace auto_native {
struct Step{unsigned offset;Address type;};
struct Scalar{unsigned low,high,rotation,width;};
std::vector<Scalar> bounds_decoders,origin_decoders,hit_decoders;
bool active=false;
bool requires_axis_vote=false;
bool hit_clock_unordered=false;
bool fire_heap_signature=false;
std::filesystem::path settings_file;
std::unordered_map<std::string,std::vector<Step>> paths;
std::array<unsigned,6> bound_offsets{},origin_offsets{};
std::vector<unsigned> camera_slots;
std::vector<unsigned> item_mutable_roots,item_component_roots;
std::vector<Step> fire_roots;
unsigned root_offset{},players_offset{},screen_offset{},timer_offset{},hit_begin{},hit_end{};
unsigned entities_offset{};
unsigned key_map_offset{};
unsigned skin_cache_offset{},skin_name_offset{},skin_textures_offset{};
unsigned skin_cache_depth=2;
Address skin_model{};
Address recoil_curve_type{},recoil_frame_type{};
std::unordered_set<Address> map_types;
std::unordered_map<Address,std::unordered_set<unsigned>> array_fields;
Address root{},root_owner{},hit_object{};

std::vector<unsigned> numbers(const std::string& text){
 std::vector<unsigned> values;size_t begin=0;
 while(begin<text.size()){auto end=text.find(',',begin);if(end==std::string::npos)end=text.size();unsigned value=std::stoul(text.substr(begin,end-begin));if(value>0x100000)throw std::runtime_error("invalid semantic offset");values.push_back(value);begin=end+1;}
 return values;
}
void load(const std::string& json){
 active=false;paths.clear();if(property(json,"layoutVersion")!="auto-native-v1")return;
 auto number=[&](const char* name){try{return std::stoull(property(json,name),nullptr,0);}catch(...){return 0ULL;}};
 auto scalar_rows=[&](const char* key,std::vector<Scalar>& result,unsigned expected){result.clear();std::string text;try{text=property(json,key);}catch(...){return;}if(text.empty())return;size_t begin=0;while(begin<text.size()){auto end=text.find(';',begin);if(end==std::string::npos)end=text.size();auto row=numbers(text.substr(begin,end-begin));if(row.size()!=4||row[0]<12||row[2]>=64||(row[3]!=32&&row[3]!=64)||(row[3]==32&&row[1]<12))throw std::runtime_error("invalid boxed scalar decoder");result.push_back({row[0],row[1],row[2],row[3]});begin=end+1;}if(result.size()!=expected)throw std::runtime_error("incomplete boxed scalar decoder");};
 scalar_rows("autoBoundsDecoders",bounds_decoders,6);scalar_rows("autoOriginDecoders",origin_decoders,6);scalar_rows("autoHitDecoders",hit_decoders,2);
 requires_axis_vote=number("autoRequiresRenderAxisVote")!=0;
 hit_clock_unordered=number("autoHitClockUnordered")!=0;
 fire_heap_signature=number("autoFireHeapSignature")!=0;
 recoil_curve_type=number("recoilCurveKlass");recoil_frame_type=number("recoilFrameKlass");
 settings_file.clear();try{settings_file=std::filesystem::u8path(property(json,"autoSettingsFile"));}catch(...){}
 entities_offset=(unsigned)number("autoEntitiesField");array_fields.clear();
 key_map_offset=(unsigned)number("autoKeyMapField");
 skin_cache_offset=(unsigned)number("autoSkinCacheField");skin_name_offset=(unsigned)number("autoSkinNameField");skin_textures_offset=(unsigned)number("autoSkinTexturesField");skin_model=number("skinModelKlass");
 skin_cache_depth=number("autoSkinCacheDepth")==1?1:2;
 item_mutable_roots.clear();item_component_roots.clear();
 try{item_mutable_roots=numbers(property(json,"autoItemMutableRoots"));}catch(...){}
 try{item_component_roots=numbers(property(json,"autoItemComponentRoots"));}catch(...){}
 map_types.clear();try{auto text=property(json,"autoMapKlasses");size_t begin=0;while(begin<text.size()){auto end=text.find(',',begin);if(end==std::string::npos)end=text.size();map_types.insert(std::stoull(text.substr(begin,end-begin)));begin=end+1;}}catch(...){}
 fire_roots.clear();try{auto text=property(json,"autoFireRoots");size_t begin=0;while(begin<text.size()){auto end=text.find(';',begin);if(end==std::string::npos)end=text.size();auto comma=text.find(',',begin);if(comma>=end)break;auto owner=std::stoull(text.substr(begin,comma-begin)),offset=std::stoull(text.substr(comma+1,end-comma-1));if(owner>=0x10000&&offset<=0x100000)fire_roots.push_back({(unsigned)offset,owner});begin=end+1;}}catch(...){}

 try{auto text=property(json,"liveArrays");size_t begin=0;while(begin<text.size()){auto end=text.find(';',begin);if(end==std::string::npos)end=text.size();auto comma=text.find(',',begin);if(comma>=end)throw std::runtime_error("invalid array field");auto owner=std::stoull(text.substr(begin,comma-begin));auto offset=std::stoul(text.substr(comma+1,end-comma-1));if(offset>0x100000)throw std::runtime_error("invalid array offset");array_fields[owner].insert((unsigned)offset);begin=end+1;}}catch(...){}
 root=number("layoutRootKlass");root_owner=number("layoutRootOwnerKlass");root_offset=(unsigned)number("layoutRootStaticOffset");
 players_offset=(unsigned)number("autoPlayersField");screen_offset=(unsigned)number("autoScreenOffset");timer_offset=(unsigned)number("autoTimerField");
 hit_object=number("autoHitMarkerObject");hit_begin=(unsigned)number("autoHitBeginField");hit_end=(unsigned)number("autoHitEndField");
 for(const char* key:{"autoMinecraftPath","autoLocalPath","autoWorldPath","autoBoundsPath","autoRendererPath","autoNamePath","autoSettingsPath","autoSettingsGlobalPath","autoFirePath","autoFireMinecraftPath","autoMetabolismPath","autoControlsPath","autoTimerPath","autoLocalHeldItemPath","autoLocalItemMapPath","autoLocalItemTagStringPath","autoHeldItemPath","autoItemMapPath","autoItemTagStringPath","autoHitMarkerPath"}){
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
Address map_value(Address map,Address expected){
 using namespace layout22;std::unordered_set<Address> matches;
 auto accept=[&](Address value){if(value&&klass(value)==expected)matches.insert(value);};
 if(session.nbt_map&&klass(map)==session.nbt_map){Address values=ref(map,"value");unsigned count=read<unsigned>(values+12);if(count>8192)throw std::runtime_error("invalid map capacity");for(unsigned i=0;i<count;++i)accept(oop(values+16+i*4));}
 else{Address table=ref(map,"table");if(table){unsigned count=read<unsigned>(table+12);if(count>8192)throw std::runtime_error("invalid map capacity");for(unsigned i=0;i<count;++i){Address node=oop(table+16+i*4);for(unsigned depth=0;node&&depth<64;++depth){Address value=0;try{value=ref(node,"value");}catch(...){value=ref(node,"val");}accept(value);node=ref(node,"next");}}}}
 if(matches.size()!=1)throw std::runtime_error("ambiguous semantic map value");return *matches.begin();
}
Address list_value(Address list,Address expected){std::unordered_set<Address> matches;for(Address value:read_list(list))if(value&&klass(value)==expected)matches.insert(value);if(matches.size()!=1)throw std::runtime_error("ambiguous semantic list value");return *matches.begin();}
Address path(Address obj,const char* key){
 auto found=paths.find(key);if(found==paths.end()||found->second.empty())throw std::runtime_error(std::string("semantic path unavailable: ")+key);
 for(const auto& step:found->second){obj=step.offset==0xffff0?map_value(obj,step.type):step.offset==0xffff1?list_value(obj,step.type):oop(obj+step.offset);require_type(obj,step.type);}return obj;
}
Address minecraft(){Address owner=oop(mirror(root)+root_offset);require_type(owner,root_owner);auto mc=path(owner,"autoMinecraftPath");require_type(mc,session.minecraft);return mc;}
uint64_t decoded_bits(Address object,const Scalar& decoder){
 Address low=oop(object+decoder.low);require_type(low,decoder.width==64?session.boxed_long:session.boxed_integer);
 uint64_t bits=decoder.width==64?read<uint64_t>(low+16):read<uint32_t>(low+12);
 if(decoder.width==32){Address high=oop(object+decoder.high);require_type(high,session.boxed_integer);bits|=uint64_t(read<uint32_t>(high+12))<<32;if(oop(object+decoder.high)!=high)throw std::runtime_error("boxed coordinate changed");}
 if(oop(object+decoder.low)!=low)throw std::runtime_error("boxed coordinate changed");
 return encoded_numbers::rotate_right(bits,decoder.rotation);
}
double decoded_scalar(Address object,const Scalar& decoder){uint64_t bits=decoded_bits(object,decoder);double result{};std::memcpy(&result,&bits,8);return result;}
std::array<double,6> bounds(Address player){
 Address box=path(player,"autoBoundsPath");require_type(box,session.bounds);std::array<double,6> values{};
 for(unsigned i=0;i<6;++i){values[i]=bounds_decoders.empty()?read<double>(box+bound_offsets[i]):decoded_scalar(box,bounds_decoders[i]);if(!std::isfinite(values[i])||std::abs(values[i])>10000000)throw std::runtime_error("invalid semantic coordinate");}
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
 if(!settings_file.empty()){
  static ULONGLONG next=0;static float sensitivity=.5f,fov=90;static bool invert=false,valid=false;
  if(GetTickCount64()>=next){next=GetTickCount64()+1000;valid=false;std::ifstream file(settings_file);std::string text((std::istreambuf_iterator<char>(file)),{});
   auto section=text.find("\"general_settings\"");if(section!=std::string::npos){auto start=text.find('{',section),end=text.find('}',start);if(start!=std::string::npos&&end!=std::string::npos){auto general=text.substr(start,end-start+1);sensitivity=std::stof(property(general,"mouse_sensitivity"));fov=std::stof(property(general,"fov"));invert=property(general,"mouse_invert")=="true";valid=std::isfinite(sensitivity)&&sensitivity>=0&&sensitivity<=1&&std::isfinite(fov)&&fov>=30&&fov<=170;}}
  }
  frame.mouse_sensitivity=sensitivity;frame.base_fov=fov;frame.invert_mouse=invert;frame.input_valid=valid;return;
 }
 using namespace layout22;Address data=paths["autoSettingsPath"].empty()?path(mirror(root),"autoSettingsGlobalPath"):path(mc,"autoSettingsPath"),general=ref(ref(data,"data"),"generalSettings");require_type(general,session.general_settings);
 auto option=[&](const char* name,Address expected){Address node=ref(general,name);unsigned temporary=value<unsigned char>(node,"tempState");if(temporary>1)throw std::runtime_error("invalid setting state");Address boxed=ref(node,temporary?"tempValue":"storedValue");require_type(boxed,expected);return boxed;};
 frame.mouse_sensitivity=value<float>(option("mouseSensitivity",session.boxed_float),"value");frame.base_fov=value<float>(option("fov",session.boxed_float),"value");frame.invert_mouse=value<unsigned char>(option("mouseInvert",session.boxed_boolean),"value")!=0;
 frame.input_valid=std::isfinite(frame.mouse_sensitivity)&&frame.mouse_sensitivity>=0&&frame.mouse_sensitivity<=1&&frame.base_fov>=30&&frame.base_fov<=170;
}
std::string item_identifier(Address map,bool local_item=false){
 using namespace layout22;require_type(map,session.nbt_map);
 Address keys=ref(map,"key"),values=ref(map,"value");unsigned count=read<unsigned>(keys+12);if(count>8192||read<unsigned>(values+12)!=count)return {};
 auto legal=[](const std::string& name){if(name.empty()||name.size()>64)return false;for(unsigned char c:name)if(!(c>='a'&&c<='z'||c>='0'&&c<='9'||c=='_'))return false;return true;};
 for(unsigned i=0;i<count;++i){Address key=oop(keys+16+i*4);if(!key||klass(key)!=session.string_class||java_string(key)!="element_name")continue;
  Address tag=oop(values+16+i*4);if(!tag)return {};
  try{auto name=java_string(path(tag,local_item&&!paths["autoLocalItemTagStringPath"].empty()?"autoLocalItemTagStringPath":"autoItemTagStringPath"));if(legal(name))return name;}catch(...){}
  // StringTag wrappers can differ between raw and lazily cached NBT values.
  std::vector<std::pair<Address,unsigned>> queue{{tag,0}};std::unordered_set<Address> seen;std::unordered_set<std::string> names;
  for(size_t pos=0;pos<queue.size()&&pos<64;++pos){auto [obj,depth]=queue[pos];if(!obj||!seen.insert(obj).second)continue;
   try{if(klass(obj)==session.string_class){auto name=java_string(obj);if(legal(name))names.insert(name);continue;}
    if(depth>=3)continue;auto refs=references.find(klass(obj));if(refs!=references.end())for(unsigned offset:refs->second)if(queue.size()<64)queue.push_back({oop(obj+offset),depth+1});
   }catch(...){}
  }
  return names.size()==1?*names.begin():std::string{};
 }return {};
}
std::string item(Address stack,bool local_item=false){
 using namespace layout22;if(!instance_of(stack,session.item_stack))return {};
 auto search=[&](const std::vector<unsigned>& roots){
  std::vector<std::pair<Address,unsigned>> queue;std::unordered_set<Address> seen{stack};std::unordered_set<std::string> names;
  for(unsigned offset:roots)try{queue.push_back({oop(stack+offset),0});}catch(...){}
  for(size_t pos=0;pos<queue.size()&&pos<192;++pos){auto [obj,depth]=queue[pos];if(!obj||!seen.insert(obj).second)continue;
   try{Address type=klass(obj);if(type==session.nbt_map){auto name=item_identifier(obj,local_item);if(!name.empty())names.insert(name);continue;}
    if(depth>=5||is_entity(obj)||type==session.minecraft||type==session.array_list||map_types.count(type))continue;
    auto refs=references.find(type);if(refs!=references.end())for(unsigned offset:refs->second)if(queue.size()<192)queue.push_back({oop(obj+offset),depth+1});
   }catch(...){}
  }
  return names.size()==1?*names.begin():std::string{};
 };
 if(auto name=search(item_mutable_roots);!name.empty())return name;
 try{auto name=item_identifier(path(stack,local_item&&!paths["autoLocalItemMapPath"].empty()?"autoLocalItemMapPath":"autoItemMapPath"),local_item);if(!name.empty())return name;}catch(...){}
 return search(item_component_roots);
}
Address held_stack(Address mc,Address local,bool* from_local=nullptr){
 Address shared{},own{};if(from_local)*from_local=false;
 try{shared=path(local,"autoHeldItemPath");if(!item(shared,false).empty())return shared;}catch(...){}
 if(!paths["autoLocalHeldItemPath"].empty())try{own=path(mc,"autoLocalHeldItemPath");if(!item(own,true).empty()){if(from_local)*from_local=true;return own;}}catch(...){}
 return shared?shared:own;
}
Address fire_profile();
std::vector<Address> known_fire_profiles;
std::string recoil_identity(Address object){using namespace layout22;require_type(object,session.fire_profile);auto uuid=ref(object,"weaponUuid");return java_string(ref(object,"weaponId"))+":"+(uuid?java_string(uuid):std::string{})+":"+std::to_string(value<uint64_t>(object,"revision"));}
std::vector<Address> recoil_frames(Address list){
 using namespace layout22;if(!list)return {};
 if(klass(list)==session.array_list)return read_list(list);
 if(named_type(list,"java/util/Collections$SingletonList"))return {ref(list,"element")};
 if(named_type(list,"kotlin/collections/EmptyList")||named_type(list,"java/util/Collections$EmptyList"))return {};
 if(named_type(list,"java/util/Arrays$ArrayList")){
  Address array=ref(list,"a");unsigned count=read<unsigned>(array+12);if(count>512)throw std::runtime_error("recoil frame array too large");std::vector<Address> frames;for(unsigned i=0;i<count;++i)frames.push_back(oop(array+16+i*4));return frames;
 }
 throw std::runtime_error("unsupported recoil keyframe list");
}
bool recoil_curves(Address profile,bool restore){
 using namespace layout22;using client_gui::recoil_curve::Keyframe;
 struct CurvePatch{Address owner{},curve{},list{};std::string identity;Keyframe original;ULONGLONG seen{};};static std::unordered_map<Address,CurvePatch> patches;
 auto current=[](Address frame){require_type(frame,recoil_frame_type);return Keyframe{value<float>(frame,"time"),value<float>(frame,"min"),value<float>(frame,"max")};};
 auto release=[&](Address frame,const CurvePatch& patch){try{
  if(recoil_identity(patch.owner)!=patch.identity||ref(patch.owner,"recoil")!=patch.curve)return;
  require_type(patch.curve,recoil_curve_type);if(ref(patch.curve,"pitch")!=patch.list&&ref(patch.curve,"yaw")!=patch.list)return;
  auto frames=recoil_frames(patch.list);if(std::find(frames.begin(),frames.end(),frame)==frames.end())return;
  auto now=current(frame);auto previous=client_gui::recoil_curve::restore(patch.original,now);if(!previous)return;
  if(now.minimum==0)safe_copy(reinterpret_cast<void*>(address(frame,"min")),&previous->minimum,4);
  if(now.maximum==0)safe_copy(reinterpret_cast<void*>(address(frame,"max")),&previous->maximum,4);
 }catch(...){}};
 if(restore){for(const auto& entry:patches)release(entry.first,entry.second);patches.clear();return false;}
 if(!recoil_curve_type||!recoil_frame_type)return false;
 Address curve=ref(profile,"recoil");if(!curve)return true;require_type(curve,recoil_curve_type);auto identity=recoil_identity(profile);
 struct Target{Address frame{},list{};Keyframe state;};std::vector<Target> targets;
 for(const char* axis:{"pitch","yaw"}){Address list=ref(curve,axis);auto frames=recoil_frames(list);if(frames.size()>512)return false;
  for(Address frame:frames){auto state=current(frame);if(!client_gui::recoil_curve::valid(state))return false;targets.push_back({frame,list,state});}}
 if(recoil_identity(profile)!=identity||ref(profile,"recoil")!=curve)return false;
 for(const auto& target:targets){
  auto found=patches.find(target.frame);
  if(found!=patches.end()&&found->second.original.time!=target.state.time){patches.erase(found);found=patches.end();}
  if(found==patches.end()){
   if(patches.size()>=8192){auto oldest=std::min_element(patches.begin(),patches.end(),[](const auto& a,const auto& b){return a.second.seen<b.second.seen;});release(oldest->first,oldest->second);patches.erase(oldest);}
   found=patches.emplace(target.frame,CurvePatch{profile,curve,target.list,identity,target.state,GetTickCount64()}).first;
  }
  auto& patch=found->second;patch.owner=profile;patch.curve=curve;patch.list=target.list;patch.identity=identity;patch.seen=GetTickCount64();
  if(target.state.minimum!=0)patch.original.minimum=target.state.minimum;if(target.state.maximum!=0)patch.original.maximum=target.state.maximum;
  float zero=0;if((target.state.minimum!=0&&!safe_copy(reinterpret_cast<void*>(address(target.frame,"min")),&zero,4))||(target.state.maximum!=0&&!safe_copy(reinterpret_cast<void*>(address(target.frame,"max")),&zero,4)))return false;
 }
 client_gui::detail::recoil_curve_frames.store(static_cast<unsigned>(targets.size()));return true;
}
void recoil(Address profile,bool restore){
 using namespace layout22;
 struct Patch{Address object;std::array<float,6> original;ULONGLONG seen{};};static std::unordered_map<std::string,Patch> patches;
 const char* names[]{"hipPitchModifier","hipYawModifier","hipKick","adsPitchModifier","adsYawModifier","adsKick"};
 auto identity=recoil_identity;
 if(restore||!weapon_recoil_requested.load()){recoil_curves(0,true);for(auto& pair:patches)try{if(identity(pair.second.object)!=pair.first)continue;for(unsigned i=0;i<6;++i){Address target=address(pair.second.object,names[i]);if(read<float>(target)==0)safe_copy(reinterpret_cast<void*>(target),&pair.second.original[i],4);}}catch(...){}patches.clear();return;}
 if(!profile)return;auto key=identity(profile);auto found=patches.find(key);
 if(found==patches.end()){
  if(patches.size()>=256){auto oldest=std::min_element(patches.begin(),patches.end(),[](const auto& a,const auto& b){return a.second.seen<b.second.seen;});
   try{if(identity(oldest->second.object)==oldest->first)for(unsigned i=0;i<6;++i){Address target=address(oldest->second.object,names[i]);if(read<float>(target)==0)safe_copy(reinterpret_cast<void*>(target),&oldest->second.original[i],4);}}catch(...){}patches.erase(oldest);
  }
  Patch patch{profile,{}};for(unsigned i=0;i<6;++i){patch.original[i]=value<float>(profile,names[i]);if(!std::isfinite(patch.original[i])||std::abs(patch.original[i])>1000)return;}found=patches.emplace(key,patch).first;
 }
 found->second.object=profile;found->second.seen=GetTickCount64();if(identity(profile)!=key)return;
 for(unsigned i=0;i<6;++i){float current=value<float>(profile,names[i]);if(!std::isfinite(current)||std::abs(current)>1000)return;if(current!=0)found->second.original[i]=current;}
 float zero=0;for(auto* name:names){Address target=address(profile,name);if(read<float>(target)!=0&&!safe_copy(reinterpret_cast<void*>(target),&zero,4))return;}
 bool curves=recoil_curves(profile,false);client_gui::detail::recoil_curve_ready.store(curves);client_gui::detail::recoil_ready.store(curves);
}
template<class Visit>void walk(Address root,Address world,Address mc,Visit visit,unsigned limit=768,unsigned max_depth=10){
 struct Node{Address object;unsigned depth;};std::vector<Node> pending{{root,0}};std::unordered_set<Address> seen;
 for(size_t index=0;index<pending.size()&&seen.size()<limit;++index){auto node=pending[index];Address object=node.object;if(!object||!seen.insert(object).second||object==world||(object==mc&&object!=root))continue;
  try{if(object!=root&&is_entity(object))continue;if(!visit(object)||node.depth>=max_depth)continue;
   if(klass(object)==session.array_list){for(Address child:read_list(object))if(pending.size()<limit*2)pending.push_back({child,node.depth+1});continue;}
   if(klass(object)==session.nbt_map){Address values=layout22::ref(object,"value");unsigned count=read<unsigned>(values+12);if(count<=8192)for(unsigned i=0;i<count&&pending.size()<limit*2;++i)pending.push_back({oop(values+16+i*4),node.depth+1});continue;}
   if(map_types.count(klass(object))){Address table=layout22::ref(object,"table");if(!table)continue;unsigned count=read<unsigned>(table+12);if(count>8192)continue;
    for(unsigned i=0;i<count&&pending.size()<limit*2;++i){Address entry=oop(table+16+i*4);for(unsigned depth=0;entry&&depth<64;++depth){Address child{};try{child=layout22::ref(entry,"value");}catch(...){child=layout22::ref(entry,"val");}if(pending.size()<limit*2)pending.push_back({child,node.depth+1});entry=layout22::ref(entry,"next");}}continue;}
   Address type=klass(object);for(unsigned depth=0;type&&depth<24;++depth){auto found=layout22::references.find(type);if(found!=layout22::references.end())for(unsigned offset:found->second){Address child=oop(object+offset);if(!child)continue;
    auto arrays=array_fields.find(type);if(arrays!=array_fields.end()&&arrays->second.count(offset)){unsigned count=read<unsigned>(child+12);if(count>512)continue;for(unsigned i=0;i<count&&pending.size()<limit*2;++i)pending.push_back({oop(child+16+i*4),node.depth+1});}
    else if(pending.size()<limit*2)pending.push_back({child,node.depth+1});
   }type=read<Address>(type+session.super_offset);}
  }catch(...){}
 }
}
struct ProfileScan {std::string identity;Address type{},cursor=0x10000;DWORD pid{};ULONGLONG next{};std::vector<Address> candidates;std::vector<unsigned char> block;};
ProfileScan profile_scan;
template<class Match>Address heap_fire_profile(const std::string& identity,Match matches,bool unique_identity=false){
 auto& scan=profile_scan;
 if(scan.type!=session.fire_profile||scan.pid!=session.pid){scan={};scan.type=session.fire_profile;scan.pid=session.pid;scan.cursor=0x10000;scan.block.resize(1024*1024);}
 auto valid=[&](Address object){
  require_type(object,session.fire_profile);
  auto speed=layout22::value<float>(object,"bulletSpeed"),gravity=layout22::value<float>(object,"bulletGravity"),friction=layout22::value<float>(object,"bulletFriction");
  if(!std::isfinite(speed)||speed<=.001||speed>=10000||!std::isfinite(gravity)||gravity<0||gravity>100||!std::isfinite(friction)||friction<0||friction>=1)return false;
  for(const char* name:{"hipPitchModifier","hipYawModifier","hipKick","adsPitchModifier","adsYawModifier","adsKick"}){auto value=layout22::value<float>(object,name);if(!std::isfinite(value)||std::abs(value)>1000)return false;}
  return true;
 };
 auto now=GetTickCount64();
 if(now>=scan.next){
  scan.next=now+20;auto deadline=now+3;size_t budget=16*1024*1024;
  Address limit=(Address{1}<<32)<<session.oop_shift;
  uint32_t marker=static_cast<uint32_t>((session.fire_profile-session.klass_base)>>session.klass_shift);
  while(budget&&GetTickCount64()<=deadline){
   MEMORY_BASIC_INFORMATION region{};SIZE_T queried=0;
#ifdef WEAVER_LIVE_READ_TEST
   if(read_only_process)queried=VirtualQueryEx(read_only_process,reinterpret_cast<void*>(scan.cursor),&region,sizeof(region));else
#endif
   queried=VirtualQuery(reinterpret_cast<void*>(scan.cursor),&region,sizeof(region));
   if(!queried||scan.cursor>=limit){scan.cursor=0x10000;scan.next=GetTickCount64()+250;break;}
   Address end=reinterpret_cast<Address>(region.BaseAddress)+region.RegionSize;if(end<=scan.cursor){scan.cursor=0x10000;break;}
   DWORD protection=region.Protect&0xff;
   if(region.State!=MEM_COMMIT||region.Type!=MEM_PRIVATE||region.Protect&PAGE_GUARD||(protection!=PAGE_READWRITE&&protection!=PAGE_WRITECOPY)){scan.cursor=std::min(end,limit);continue;}
   size_t amount=static_cast<size_t>(std::min<Address>({end-scan.cursor,scan.block.size(),limit-scan.cursor}));
   if(!amount){scan.cursor=limit;continue;}
   if(safe_copy(scan.block.data(),reinterpret_cast<void*>(scan.cursor),amount))for(size_t pos=0;pos+4<=amount;){
    auto* hit=static_cast<const unsigned char*>(std::memchr(scan.block.data()+pos,marker&255,amount-pos));if(!hit)break;
    auto at=static_cast<size_t>(hit-scan.block.data());pos=at+1;if((scan.cursor+at)%8||at<8||at+4>amount)continue;
    uint32_t word{};std::memcpy(&word,hit,4);if(word!=marker)continue;Address candidate=scan.cursor+at-8;
    try{if(valid(candidate)&&std::find(scan.candidates.begin(),scan.candidates.end(),candidate)==scan.candidates.end()){if(scan.candidates.size()>=512)scan.candidates.erase(scan.candidates.begin());scan.candidates.push_back(candidate);}}catch(...){}
   }
   scan.cursor+=amount;budget=budget>amount?budget-amount:0;
  }
 }
 Address best{};uint64_t revision{};std::unordered_set<std::string> identities;
 known_fire_profiles.clear();weapon_profile_scan_cursor.store(scan.cursor);
 for(auto it=scan.candidates.begin();it!=scan.candidates.end();){try{if(!valid(*it)){it=scan.candidates.erase(it);continue;}known_fire_profiles.push_back(*it);if(matches(*it)){if(unique_identity)identities.insert(recoil_identity(*it));auto current=layout22::value<uint64_t>(*it,"revision");if(!best||current>revision){best=*it;revision=current;}}}catch(...){it=scan.candidates.erase(it);continue;}++it;}
 weapon_profile_count.store(static_cast<unsigned>(known_fire_profiles.size()));return unique_identity&&identities.size()!=1?Address{}:best;
}
Address fire_profile(){
 static std::mutex profile_mutex;std::lock_guard<std::mutex> profile_lock(profile_mutex);
 // Discovery is independent from held-item NBT and the last shot revision.
 // New weapon profiles can arrive before either source becomes available.
 for(auto& event:client_gui::aim::silent::received_profiles){Address object=event.load(std::memory_order_acquire);if(!object)continue;
  try{require_type(object,session.fire_profile);auto speed=layout22::value<float>(object,"bulletSpeed");if(!std::isfinite(speed)||speed<=.001||speed>=10000)continue;
   if(std::find(profile_scan.candidates.begin(),profile_scan.candidates.end(),object)==profile_scan.candidates.end()){if(profile_scan.candidates.size()>=512)profile_scan.candidates.erase(profile_scan.candidates.begin());profile_scan.candidates.push_back(object);}
  }catch(...){}
 }
 if(weapon_recoil_requested.load()&&fire_heap_signature)heap_fire_profile("recoil-discovery",[](Address){return false;});
 Address mc=minecraft(),local=path(mc,"autoLocalPath"),world=path(local,"autoWorldPath"),stack=0;std::string held;std::unordered_set<std::string> identities;bool from_local=false;
 try{stack=held_stack(mc,local,&from_local);held=item(stack,from_local);
  Address map=path(stack,!from_local||paths["autoLocalItemMapPath"].empty()?"autoItemMapPath":"autoLocalItemMapPath"),values=layout22::ref(map,"value");unsigned count=read<unsigned>(values+12);if(count<=8192)for(unsigned i=0;i<count;++i){Address tag=oop(values+16+i*4);if(!tag)continue;try{auto text=java_string(path(tag,!from_local||paths["autoLocalItemTagStringPath"].empty()?"autoItemTagStringPath":"autoLocalItemTagStringPath"));if(text.size()==36&&text[8]=='-'&&text[13]=='-'&&text[18]=='-'&&text[23]=='-'&&std::all_of(text.begin(),text.end(),[](unsigned char c){return c=='-'||std::isxdigit(c);})){std::transform(text.begin(),text.end(),text.begin(),[](unsigned char c){return char(std::tolower(c));});identities.insert(text);}}catch(...){}}
 }catch(...){}
 namespace shot=client_gui::aim::silent;
 auto shot_tick=shot::weapon_revision_tick.load(std::memory_order_acquire);
 bool shot_known=shot_tick&&(held.empty()||GetTickCount64()-shot_tick<250)&&identities.empty();
 auto shot_revision=shot::weapon_revision.load(std::memory_order_relaxed),shot_stream=shot::weapon_stream.load(std::memory_order_relaxed);
 if((held.empty()&&identities.empty()&&!shot_known)||held=="rock"||held=="torch"||held=="sleeping_bag")return 0;
 auto matches=[&](Address profile){require_type(profile,session.fire_profile);if(shot_known&&layout22::value<uint64_t>(profile,"revision")!=shot_revision)return false;if(!held.empty()&&java_string(layout22::ref(profile,"weaponId"))!=held)return false;if(identities.empty())return true;Address uuid=layout22::ref(profile,"weaponUuid");if(!uuid)return false;auto id=java_string(uuid);std::transform(id.begin(),id.end(),id.begin(),[](unsigned char c){return char(std::tolower(c));});return identities.count(id)!=0;};
 auto validate=[&](Address profile){return profile&&matches(profile)?profile:Address{};};
 try{if(!paths["autoFireMinecraftPath"].empty())if(Address profile=validate(path(mc,"autoFireMinecraftPath")))return profile;}catch(...){}
 try{if(session.fire_holder){Address profile=paths["autoFirePath"].empty()?(layout22::fire_field.empty()?0:oop(mirror(session.fire_holder)+layout22::offset(session.fire_holder,layout22::fire_field.c_str()))):path(mirror(session.fire_holder),"autoFirePath");if(profile)if(Address matched=validate(profile))return matched;}}catch(...){}
 if(!session.fire_profile||fire_roots.empty()&&!fire_heap_signature)return 0;
 static Address cached{};static std::string previous;static ULONGLONG next{};
 std::vector<std::string> sorted(identities.begin(),identities.end());std::sort(sorted.begin(),sorted.end());std::string identity_key=shot_known?"shot:"+std::to_string(shot_stream)+":"+std::to_string(shot_revision):held;identity_key+=':'+held;for(const auto& id:sorted)identity_key+=':'+id;
 auto heap=[&](){return fire_heap_signature?heap_fire_profile(identity_key,matches,held.empty()&&identities.empty()):Address{};};
 if(previous==identity_key&&GetTickCount64()<next){if(cached){try{if(matches(cached))return cached;}catch(...){}}else return heap();}
 previous=identity_key;cached=0;std::unordered_set<Address> candidates;
 // The verified heap signature already supplies bounded discovery and cached
 // candidates. Walking thousands of unrelated objects here stalls the worker
 // and delays applying recoil to profiles received during a weapon switch.
 if(fire_heap_signature){cached=heap();next=GetTickCount64()+1000;return cached;}
 auto visit=[&](Address object){if(klass(object)==session.fire_profile){try{if(matches(object))candidates.insert(object);}catch(...){}return false;}return true;};
 walk(local,world,mc,visit,1500,8);walk(mc,world,mc,visit,2500,8);
 for(auto entry:fire_roots){try{Address object=oop(mirror(entry.type)+entry.offset);walk(object,world,mc,visit,256,5);}catch(...){}}
 if(candidates.size()==1)cached=*candidates.begin();if(!cached)cached=heap();next=GetTickCount64()+1000;return cached;
}
void world_markers(Address mc,Address world,Address local,Frame& frame){
 namespace w=client_gui::world_esp;if(!w::enabled||!entities_offset)return;
 auto players=read_list(oop(world+players_offset));std::unordered_set<Address> player_set(players.begin(),players.end());auto local_box=bounds(local);
 for(Address object:read_list(oop(world+entities_offset))){if(!object||player_set.count(object))continue;
  try{if(!is_entity(object)||path(object,"autoWorldPath")!=world)continue;auto b=bounds(object);Vec3 point{(b[0]+b[3])*.5,b[4]+.15,(b[2]+b[5])*.5};
   if(std::hypot(point.x-(local_box[0]+local_box[3])*.5,point.y-local_box[1],point.z-(local_box[2]+local_box[5])*.5)>w::distance+4)continue;
   auto kind=w::Kind::Unknown;std::string identifier;
   walk(object,world,mc,[&](Address child){
    if(klass(child)==session.item_stack){try{auto id=item(child);if(!id.empty()){auto next=w::classify(id);if(next==w::Kind::Unknown)next=w::Kind::Item;if(kind==w::Kind::Unknown||kind==w::Kind::Item){kind=next;identifier=id;}}}catch(...){}return false;}
    if(klass(child)==session.string_class){auto text=java_string(child);if(text=="icon_player-dead"){kind=w::Kind::Corpse;identifier="player_corpse";}else if(text=="models/backpack.glb"||text=="backpack.glb"){kind=w::Kind::LootBag;identifier="loot_bag";}
     else{auto id=text;auto slash=id.find_last_of('/');if(slash!=std::string::npos)id=id.substr(slash+1);if(id.size()>4&&id.compare(id.size()-4,4,".glb")==0)id.resize(id.size()-4);auto classified=w::classify(id);if(classified!=w::Kind::Unknown&&(kind==w::Kind::Unknown||kind==w::Kind::Item)){kind=classified;identifier=id;}}return false;}
    return true;
   });
   if(w::visible(kind))frame.markers.push_back({object,point,kind,identifier});
  }catch(...){}
 }
}
void skin_materials(Frame& frame){
 if(!client_gui::native_skins::enabled||frame.local_item.empty()||!layout22::skin_loader||!skin_model||!skin_cache_offset||!skin_name_offset||!skin_textures_offset)return;
 using namespace layout22;Address cache=oop(mirror(skin_loader)+skin_cache_offset),model{};std::string expected=frame.local_item+"/default";
 auto accept=[&](Address value){
  if(!value||klass(value)!=skin_model)return;
  if(java_string(oop(value+skin_name_offset))!=expected)return;
  if(model&&model!=value)throw std::runtime_error("ambiguous semantic weapon model");model=value;
 };
 skin_map(cache,[&](Address,Address inner){if(!inner)return;if(skin_cache_depth==1)accept(inner);else skin_map(inner,[&](Address key,Address value){if(key_is(key,"default",7))accept(value);});});if(!model)return;
 Address array=oop(model+skin_textures_offset);unsigned count=read<unsigned>(array+12);if(!count||count>16)return;
 std::vector<unsigned> ids;for(unsigned i=0;i<count;++i){unsigned id=read<unsigned>(array+16+i*4);if(id>=0x1000000)return;ids.push_back(id);}
 if(oop(model+skin_textures_offset)!=array||java_string(oop(model+skin_name_offset))!=expected)return;
 frame.skin_weapon=frame.local_item;frame.skin_textures=std::move(ids);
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
 for(unsigned group=0;group<2;++group){std::array<double,3> values{};for(unsigned i=0;i<3;++i){unsigned index=group*3+i;values[i]=origin_decoders.empty()?read<double>(renderer+origin_offsets[index]):decoded_scalar(renderer,origin_decoders[index]);if(!std::isfinite(values[i])||std::abs(values[i])>1e7)throw std::runtime_error("invalid semantic origin");}frame.origins[group]={values[0],values[1],values[2]};}
 frame.camera_valid=true;
}
std::shared_ptr<const Frame> sample(){
 using namespace layout22;Address mc=minecraft(),local=path(mc,"autoLocalPath"),world=path(local,"autoWorldPath");if(!is_entity(local))throw std::runtime_error("semantic local player type mismatch");
 auto frame=std::make_shared<Frame>();frame->world=world;frame->sample_tick=GetTickCount64();frame->screen_open=screen_open(mc);
 auto box=bounds(local);int axis=requires_axis_vote?preferred_axis.load():0;
 frame->hud.position_x=axis==1?(box[2]+box[5])*.5:(box[0]+box[3])*.5;frame->hud.position_z=axis==1?(box[0]+box[3])*.5:(box[2]+box[5])*.5;frame->hud.position_valid=axis>=0;frame->hud.position_world=world;frame->hud.position_tick=frame->sample_tick;
 try{bool from_local=false;Address stack=held_stack(mc,local,&from_local);frame->local_item=item(stack,from_local);}catch(...){}
 try{frame->hud.user=java_string(ref(path(local,"autoNamePath"),"name"));}catch(...){}
 try{settings(mc,*frame);}catch(...){}
 try{Address data=path(mc,"autoMetabolismPath");require_type(data,session.metabolism);auto& s=frame->hud.status;s.health=value<int>(data,"health");s.max_health=value<int>(data,"maxHealth");s.hydration=value<int>(data,"hydration");s.calories=value<int>(data,"calories");s.comfort=value<int>(data,"comfort");s.temperature=value<int>(data,"temperature");s.humidity=value<int>(data,"humidity");s.radiation=value<int>(data,"radiation");s.bleeding=value<int>(data,"bleeding");s.valid=s.max_health>0&&s.max_health<100000&&s.health>=0&&s.health<=s.max_health;}catch(...){}
 try{Address controls=path(local,"autoControlsPath");auto state=value<unsigned char>(controls,"aim");frame->aiming_valid=state<=1;frame->aiming=state==1&&!frame->screen_open;}catch(...){}
 auto players=read_list(oop(world+players_offset));if(std::find(players.begin(),players.end(),local)==players.end())throw std::runtime_error("semantic local missing from world");frame->total=(unsigned)players.size();
 for(Address player:players){if(!player||player==local)continue;try{if(!is_entity(player)||path(player,"autoWorldPath")!=world)throw std::runtime_error("semantic entity world mismatch");auto b=bounds(player);Entity entity{player,{b[0],b[1],b[2]},{b[3],b[4],b[5]}};try{entity.name=java_string(ref(path(player,"autoNamePath"),"name"));}catch(...){}try{entity.item=item(path(player,"autoHeldItemPath"));}catch(...){}frame->entities.push_back(std::move(entity));}catch(...){++frame->failed;}}
 auto ping=latency::current();if(ping.valid){frame->hud.ping_ms=ping.milliseconds;frame->ballistics.ping_valid=true;frame->ballistics.ping_ms=ping.milliseconds;frame->ballistics.measured_ping=true;}
 try{if(Address profile=fire_profile()){frame->weapon_profile=profile;auto& b=frame->ballistics;b.speed_per_tick=value<float>(profile,"bulletSpeed");b.gravity_per_tick=value<float>(profile,"bulletGravity");b.friction=value<float>(profile,"bulletFriction");b.max_distance=value<float>(profile,"maxDistance");b.valid=std::isfinite(b.speed_per_tick)&&b.speed_per_tick>.001&&b.speed_per_tick<10000&&std::isfinite(b.gravity_per_tick)&&std::isfinite(b.friction)&&b.friction>=0&&b.friction<1&&std::isfinite(b.max_distance)&&b.max_distance>0;}}catch(...){}
 try{world_markers(mc,world,local,*frame);}catch(...){}
 try{skin_materials(*frame);}catch(...){frame->skin_weapon.clear();frame->skin_textures.clear();}
 camera(*frame);if(path(mc,"autoLocalPath")!=local||path(local,"autoWorldPath")!=world)throw std::runtime_error("semantic world changed during sample");return frame;
}
bool camera_target(const float* pointer){
 try{Address object=mirror(session.camera);for(unsigned offset:camera_slots){Address buffer=oop(object+offset);if(buffer&&klass(buffer)==session.direct_float&&read<unsigned>(buffer+32)==16&&read<Address>(buffer+16)==reinterpret_cast<Address>(pointer))return true;}}catch(...){}return false;
}
Address key_category(Address mc){if(key_map_offset)return oop(mirror(session.key_binding)+key_map_offset);Address settings=paths["autoSettingsPath"].empty()?path(mirror(root),"autoSettingsGlobalPath"):path(mc,"autoSettingsPath");return layout22::ref(layout22::ref(settings,"data"),"keybindingSettings");}
Address key_object(Address category,const char* name){using namespace layout22;
 if(key_map_offset){
  std::string wanted=name;if(wanted.rfind("key",0)==0&&wanted.size()>3){wanted[3]=char(std::tolower((unsigned char)wanted[3]));wanted="key."+wanted.substr(3);}
  Address table=ref(category,"table"),found=0;if(!table)throw std::runtime_error("empty key map");unsigned count=read<unsigned>(table+12);if(count>8192)throw std::runtime_error("invalid key map");
  for(unsigned i=0;i<count;++i){Address node=oop(table+16+i*4);for(unsigned depth=0;node&&depth<64;++depth){Address key=ref(node,"key");Address candidate=ref(node,"value");if(candidate&&klass(candidate)==session.key_binding){auto description=java_string(ref(candidate,"keyDescription"));auto suffix=description.rfind('.');if((description.rfind("key.",0)==0||description.rfind("rustme.menu.settings.node.keybinding.",0)==0)&&suffix!=std::string::npos&&description.substr(suffix+1)==wanted.substr(4)){if(found&&found!=candidate)throw std::runtime_error("ambiguous key binding");found=candidate;}}node=ref(node,"next");}}
  if(!found)throw std::runtime_error("key binding unavailable");return found;
 }
 Address node=ref(category,name);require_type(node,session.key_node);unsigned temporary=value<unsigned char>(node,"tempState");if(temporary>1)throw std::runtime_error("invalid semantic key option");Address key=ref(node,temporary?"tempValue":"storedValue");require_type(key,session.key_binding);return key;}
bool screen_walk(bool menu,bool text,bool capture,bool focused){
 static bool owned=false;using namespace layout22;Address mc=minecraft(),category=key_category(mc);std::array<Address,7> objects{};std::array<int,7> keys{};const char* names[]{"keyForward","keyLeft","keyBack","keyRight","keyJump","keySneak","keySprint"};
 for(unsigned i=0;i<7;++i){objects[i]=key_object(category,names[i]);keys[i]=client_gui::screen_walk::virtual_key(value<int>(objects[i],"keyCode"));}client_gui::screen_walk::set_keys(keys);
 Address screen=screen_object(mc);bool container=screen&&instance_of(screen,session.gui_container),freecam=client_gui::freecam::active.load();
 bool allow=!freecam&&client_gui::screen_walk::allowed({client_gui::detail::screen_walk_on,client_gui::detail::screen_walk_only_gui,menu,container,focused,text,capture});if(!allow&&!owned&&!freecam)return false;
 bool handoff=focused&&!screen&&!menu&&!text&&!capture;
 for(unsigned i=0;i<7;++i){Address target=address(objects[i],"pressed");if(read<unsigned char>(target)>1)throw std::runtime_error("invalid semantic pressed state");unsigned char down=!freecam&&(allow||handoff)&&keys[i]&&(GetAsyncKeyState(keys[i])&0x8000)?1:0;if(!safe_copy(reinterpret_cast<void*>(target),&down,1))throw std::runtime_error("semantic key write failed");}
 owned=allow||freecam;return owned;
}
void auto_sprint(bool restore){
 namespace a=client_gui::movement_assist;using namespace layout22;static Address owned{};
 auto release=[&]{if(owned){try{Address target=address(owned,"pressed");int vk=client_gui::screen_walk::virtual_key(value<int>(owned,"keyCode"));unsigned char down=vk&&(GetAsyncKeyState(vk)&0x8000)?1:0;safe_copy(reinterpret_cast<void*>(target),&down,1);}catch(...){}}owned=0;a::sprinting.store(false);};
 if(restore||!a::auto_sprint){release();return;}
 try{Address mc=minecraft();if(GetForegroundWindow()!=client_gui::detail::game_window||client_gui::detail::menu_open.load()||screen_open(mc)||client_gui::freecam::active.load()){release();return;}
  Address category=key_category(mc),forward=key_object(category,"keyForward"),sprint=key_object(category,"keySprint");int key=client_gui::screen_walk::virtual_key(value<int>(forward,"keyCode"));
  Address back=key_object(category,"keyBack"),sneak=key_object(category,"keySneak");
  auto held=[&](Address binding){int vk=client_gui::screen_walk::virtual_key(value<int>(binding,"keyCode"));return vk&&(GetAsyncKeyState(vk)&0x8000);};
  if(!key||!(GetAsyncKeyState(key)&0x8000)||held(back)||held(sneak)){release();return;}
  if(owned&&owned!=sprint)release();
  Address target=address(sprint,"pressed");if(read<unsigned char>(target)>1){release();return;}unsigned char down=1;if(safe_copy(reinterpret_cast<void*>(target),&down,1)){owned=sprint;a::sprinting.store(true);}
 }catch(...){release();}
}
void perspective_toggle(bool restore){
 namespace p=client_gui::perspective;using namespace layout22;
 unsigned pending=p::requests.exchange(0);p::ready.store(false);
 if(restore)return;
 try{
  Address mc=minecraft();
  if(GetForegroundWindow()!=client_gui::detail::game_window||client_gui::detail::menu_open.load()||screen_open(mc)||client_gui::freecam::active.load())return;
  Address category=key_category(mc),key=key_object(category,"keyTogglePerspective");
  Address target=address(key,"pressTime");int raw=read<int>(target);
  if(raw<0||raw>16||pending>8)return;
  p::ready.store(true);if(!pending)return;
  int next=std::min(16,raw+int(pending));
  if(key_object(key_category(mc),"keyTogglePerspective")!=key||read<int>(target)!=raw)return;
  if(safe_copy(reinterpret_cast<void*>(target),&next,sizeof(next)))p::sent.fetch_add(unsigned(next-raw));
 }catch(...){p::ready.store(false);}
}
void fast_shoot(Address current,bool restore){
 namespace f=client_gui::fastshoot;using namespace layout22;
 // The server rejected client-only cadence/burst edits. Observe the nominal
 // profile without changing it; disabling the old backend prevents ghost shots.
 f::enabled.store(false);f::active.store(false);weapon_fast_requested.store(false);
 if(restore){f::original_rate.store(0);f::local_rate.store(0);return;}
 try{if(current){require_type(current,session.fire_profile);auto rate=value<int64_t>(current,"rpmMicros");f::original_rate.store(rate);f::local_rate.store(rate);}}catch(...){}
}

void effects(bool restore){
 if(restore)weapon_recoil_requested.store(false);
 if(restore)weapon_fast_requested.store(false);
 weapon_fast_multiplier.store(client_gui::fastshoot::multiplier);
 weapon_fast_burst.store(client_gui::fastshoot::burst);
 namespace t=client_gui::timer;static Address owned{};static float original{},written{};t::active.store(false);
 auto release=[&]{if(owned){try{require_type(owned,session.timer);Address target=owned+timer_offset;if(read<float>(target)==written)safe_copy(reinterpret_cast<void*>(target),&original,4);}catch(...){}}owned=0;};
 try{if(restore||!t::enabled)release();else{Address mc=minecraft(),current=path(mc,"autoTimerPath");require_type(current,session.timer);float raw=read<float>(current+timer_offset);if(owned!=current){release();if(!std::isfinite(raw)||raw<40||raw>60)throw std::runtime_error("invalid semantic timer baseline");owned=current;original=written=raw;}if(raw!=written)release();else{float next=client_gui::timer::interval(original,t::multiplier);if(safe_copy(reinterpret_cast<void*>(current+timer_offset),&next,4)){written=next;t::active.store(true);}}}}catch(...){release();}
 namespace h=client_gui::hit_feedback;static h::EventCursor cursor;h::source_ready.store(false);
 try{
  static Address previous{};
  if(restore){cursor.reset();previous=0;}
  else{
   Address marker=paths["autoHitMarkerPath"].empty()?hit_object:path(minecraft(),"autoHitMarkerPath");
   if(marker!=previous){cursor.reset();previous=marker;}
   if(marker){require_type(marker,session.hit_marker);auto begin=hit_decoders.empty()?read<uint64_t>(marker+hit_begin):decoded_bits(marker,hit_decoders[0]),end=hit_decoders.empty()?read<uint64_t>(marker+hit_end):decoded_bits(marker,hit_decoders[1]);
    if(hit_clock_unordered&&end<begin)std::swap(begin,end);
    if(end>=begin&&end-begin<=2000000000ULL){h::source_ready.store(true);if(cursor.observe(begin,end)){h::events.fetch_add(1);client_gui::hit_notification::push(false);if(h::sound_enabled){if(h::preview())h::played.fetch_add(1);else h::play_failures.fetch_add(1);}}}
   }
  }
 }catch(...){cursor.reset();}
 auto_sprint(restore);
 perspective_toggle(restore);
 client_gui::ambience::time_ready.store(false);
}
void weapon_effects(Address profile,bool restore){
 client_gui::detail::recoil_ready.store(false);client_gui::detail::recoil_curve_ready.store(false);client_gui::detail::recoil_curve_frames.store(0);
 if(restore||!weapon_recoil_requested.load()){
  try{recoil(0,true);}catch(...){}
 }else{
  auto profiles=known_fire_profiles;if(profile&&std::find(profiles.begin(),profiles.end(),profile)==profiles.end())profiles.push_back(profile);
  for(Address candidate:profiles)try{recoil(candidate,false);}catch(...){}
 }
 if(!profile&&weapon_fast_requested.load()){
  uint64_t latest=0;for(Address candidate:known_fire_profiles)try{auto revision=layout22::value<uint64_t>(candidate,"revision");if(!profile||revision>latest){profile=candidate;latest=revision;}}catch(...){}
 }
 try{fast_shoot(profile,restore);}catch(...){}
}
}
