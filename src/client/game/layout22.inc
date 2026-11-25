std::string java_string(Address);
bool key_is(Address,const char*,unsigned);
std::vector<Address> read_list(Address);
bool is_entity(Address);
namespace layout22 {
bool active=false;
bool updated=false;
bool boxed=false;
bool plain=false;
Address root_class{},root_owner{},gui_screen{},hit_owner{},skin_loader{};
unsigned root_offset{};
std::unordered_map<Address,std::unordered_map<std::string,unsigned>> fields;
std::unordered_map<Address,std::vector<unsigned>> references;
std::string fire_field,metabolism_field;

void load(const std::string& json) {
    active=false;boxed=false;plain=false;fields.clear();references.clear();
    try{auto version=property(json,"layoutVersion");boxed=version=="20261124";plain=version=="20261124r2";updated=boxed||plain||version=="20261123"||version=="auto-native-v1";if(!updated&&version!="20261122")return;}catch(...){return;}
    root_class=std::stoull(property(json,"layoutRootKlass"),nullptr,0);
    root_owner=std::stoull(property(json,"layoutRootOwnerKlass"),nullptr,0);
    try{gui_screen=std::stoull(property(json,"guiScreenKlass"),nullptr,0);}catch(...){gui_screen=0;}
    try{hit_owner=std::stoull(property(json,"hitOwnerKlass"),nullptr,0);}catch(...){hit_owner=0;}
    root_offset=std::stoul(property(json,"layoutRootStaticOffset"));
    try{skin_loader=std::stoull(property(json,"skinLoaderKlass"),nullptr,0);}catch(...){skin_loader=0;}
    auto parse=[&](const std::string& text,bool refs){
        size_t begin=0;
        while(begin<text.size()) {
            size_t end=text.find(';',begin);if(end==std::string::npos)end=text.size();
            size_t comma=text.find(',',begin);if(comma>=end)throw std::runtime_error("invalid live field row");
            Address type=std::stoull(text.substr(begin,comma-begin));
            size_t next=refs?end:text.find(',',comma+1);if(next>end)throw std::runtime_error("invalid live field name");
            unsigned offset=std::stoul(text.substr(comma+1,next-comma-1));
            if(!type||offset>0x100000)throw std::runtime_error("invalid live field offset");
            if(refs)references[type].push_back(offset);
            else fields[type][text.substr(next+1,end-next-1)]=offset;
            begin=end+1;
        }
    };
    parse(property(json,"liveFields"),false);parse(property(json,"liveRefs"),true);
    std::string generated_schema;
    try{generated_schema=property(json,"autoDumpSchema");}catch(...){}
    if(generated_schema==weaver_autodump::schema_id) {
        std::unordered_map<std::string,Address> owners;
        auto classes=property(json,"autoDumpClasses");
        size_t begin=0;
        while(begin<classes.size()) {
            size_t end=classes.find(';',begin);if(end==std::string::npos)end=classes.size();
            size_t comma=classes.find(',',begin);
            if(comma>=end)throw std::runtime_error("invalid generated class row");
            owners[classes.substr(comma+1,end-comma-1)]=std::stoull(classes.substr(begin,comma-begin));
            begin=end+1;
        }
        for(const auto& field:weaver_autodump::fields) {
            auto owner=owners.find(field.owner);
            if(owner==owners.end())throw std::runtime_error("generated class missing from session");
            fields[owner->second].emplace(field.name,field.offset);
        }
    }
    try{fire_field=property(json,"fireHolderKlassField");}catch(...){fire_field.clear();}
    try{metabolism_field=property(json,"metabolismHolderKlassField");}catch(...){metabolism_field.clear();}
    if(!root_class||!root_owner||(!gui_screen&&!updated)||fields.empty())throw std::runtime_error("incomplete live layout");
    active=true;
}
unsigned offset(Address type,const char* name) {
    for(unsigned depth=0;type&&depth<32;++depth) {
        auto owner=fields.find(type);
        if(owner!=fields.end()){auto field=owner->second.find(name);if(field!=owner->second.end())return field->second;}
        type=read<Address>(type+session.super_offset);
    }
    throw std::runtime_error(std::string("live field not found: ")+name);
}
Address address(Address object,const char* name){return object+offset(klass(object),name);}
Address ref(Address object,const char* name){return oop(address(object,name));}
template<class T>T value(Address object,const char* name){return read<T>(address(object,name));}
bool instance_of(Address object,Address expected) {
    if(!object||!expected)return false;
    Address type=klass(object);
    for(unsigned i=0;type&&i<32;++i){if(type==expected)return true;type=read<Address>(type+session.super_offset);}
    return false;
}
Address minecraft() {
    Address owner=oop(mirror(root_class)+root_offset);require_type(owner,root_owner);
    Address object=ref(owner,plain?"yV":boxed?"kjb":"implements");require_type(object,session.minecraft);return object;
}
Address world(Address mc){if(plain)return ref(ref(ref(mc,"MF"),"dmb"),"abstract");if(boxed)return ref(ref(ref(mc,"BJ"),"ICb"),"abstract");return updated?ref(ref(ref(mc,"double"),"$rm$refs$e5d0c951"),"$r$ab2d4512"):ref(ref(mc,"$rm$refs$f7d2ee46"),"$r$f5e94089");}
Address renderer(Address mc){Address object=plain?ref(ref(mc,"KF"),"short"):boxed?ref(ref(mc,"sJ"),"switch"):ref(ref(mc,"$rm$refs$f7d2ee46"),"$r$5f3e61eb");require_type(object,session.renderer);return object;}
Address entity_world(Address object){if(plain)return ref(ref(object,"dmb"),"abstract");return boxed?ref(ref(object,"ICb"),"abstract"):ref(ref(object,"$rm$refs$e5d0c951"),"$r$ab2d4512");}
Address bounds_object(Address object){Address box=plain?ref(ref(object,"dmb"),"char"):boxed?ref(ref(object,"SCb"),"byte"):ref(ref(object,"$rm$refs$b1199f0c"),"$r$51204d8b");require_type(box,session.bounds);return box;}
uint64_t boxed_bits(Address object,const char* name) {
    Address box=ref(object,name),type=klass(box);
    if(type==session.boxed_integer)return read<uint32_t>(box+12);
    if(type==session.boxed_long)return read<uint64_t>(box+16);
    throw std::runtime_error("unexpected boxed number type");
}
double boxed_double(Address object,const char* low,const char* high,unsigned rotation) {
    uint64_t bits=boxed_bits(object,low);
    if(high)bits|=boxed_bits(object,high)<<32;
    double value=encoded_numbers::decoded_double(bits,rotation);
    if(!std::isfinite(value)||std::abs(value)>10000000)throw std::runtime_error("invalid boxed coordinate");
    return value;
}
std::array<double,6> bounds(Address object) {
    Address box=bounds_object(object);
    if(plain){
        std::array<double,6> b{value<double>(box,"assert"),value<double>(box,"boolean"),value<double>(box,"abstract"),value<double>(box,"byte"),value<double>(box,"case"),value<double>(box,"break")};
        for(double v:b)if(!std::isfinite(v)||std::abs(v)>10000000)throw std::runtime_error("invalid plain coordinate");
        for(unsigned i=0;i<3;++i)if(b[i]>b[i+3]||b[i+3]-b[i]>100)throw std::runtime_error("invalid plain bounds extent");
        if(bounds_object(object)!=box)throw std::runtime_error("plain bounds changed");return b;
    }
    if(boxed){
        std::array<double,6> b{boxed_double(box,"AHc","tHc",0),boxed_double(box,"sHc","yHc",4),boxed_double(box,"qHc","wHc",37),
            boxed_double(box,"uHc","xHc",53),boxed_double(box,"zHc",nullptr,52),boxed_double(box,"vHc","rHc",14)};
        for(unsigned i=0;i<3;++i)if(b[i]>b[i+3]||b[i+3]-b[i]>100)throw std::runtime_error("invalid boxed bounds extent");
        if(bounds_object(object)!=box)throw std::runtime_error("boxed bounds changed");
        return b;
    }
    if(updated){
        std::array<double,6> b{};constexpr unsigned rotations[]{58,61,35,42,19,34};
        for(unsigned i=0;i<6;++i){std::string name="$rm$number$"+std::to_string(237+i);uint64_t raw;
            if(i==0||i==1||i==2||i==4)raw=value<uint32_t>(box,name.c_str())|(uint64_t(value<uint32_t>(box,(name+"h").c_str()))<<32);
            else raw=value<uint64_t>(box,name.c_str());
            b[i]=encoded_numbers::decoded_double(raw,rotations[i]);
        }
        for(double v:b)if(!std::isfinite(v)||std::abs(v)>10000000)throw std::runtime_error("invalid updated bounds");
        for(unsigned i=0;i<3;++i)if(b[i]>b[i+3]||b[i+3]-b[i]>100)throw std::runtime_error("invalid updated bounds extent");
        if(bounds_object(object)!=box)throw std::runtime_error("updated bounds changed");return b;
    }
    auto b=encoded_numbers::bounds_20261122(value<uint32_t>(box,"$rm$number$237"),value<uint32_t>(box,"$rm$number$237h"),
        value<uint64_t>(box,"$rm$number$238"),value<uint64_t>(box,"$rm$number$239"),value<uint64_t>(box,"$rm$number$240"),
        value<uint32_t>(box,"$rm$number$241"),value<uint32_t>(box,"$rm$number$241h"),value<uint64_t>(box,"$rm$number$242"));
    for(double v:b)if(!std::isfinite(v))throw std::runtime_error("nonfinite live AABB");
    for(unsigned i=0;i<3;++i)if(b[i]>b[i+3]||b[i+3]-b[i]>100)throw std::runtime_error("invalid live AABB");
    if(bounds_object(object)!=box)throw std::runtime_error("live AABB changed");
    return b;
}
void origins(Address object,Frame& frame) {
    if(plain){frame.origins[0]={value<double>(object,"abstract"),value<double>(object,"do"),value<double>(object,"double")};frame.origins[1]={value<double>(object,"char"),value<double>(object,"class"),value<double>(object,"enum")};return;}
    if(boxed){
        frame.origins[0]={boxed_double(object,"Nbb",nullptr,37),boxed_double(object,"Ebb",nullptr,9),boxed_double(object,"lRg",nullptr,23)};
        frame.origins[1]={boxed_double(object,"Fbb",nullptr,14),boxed_double(object,"hRg",nullptr,12),boxed_double(object,"kRg",nullptr,4)};
        return;
    }
    auto decode=[&](const char* name,unsigned rotation){return encoded_numbers::decoded_double(value<uint64_t>(object,name),rotation);};
    if(updated){frame.origins[0]={decode("$rm$number$46",5),decode("$rm$number$47",19),decode("$rm$number$48",50)};
        frame.origins[1]={decode("$rm$number$51",2),decode("$rm$number$52",59),decode("$rm$number$53",51)};return;}
    frame.origins[0]={decode("$rm$number$46",36),decode("$rm$number$47",47),decode("$rm$number$48",33)};
    frame.origins[1]={decode("$rm$number$51",38),decode("$rm$number$52",37),decode("$rm$number$53",25)};
}
std::string name(Address player) {
    Address profile=ref(player,plain?"fsb":boxed?"aMb":"finally");require_type(profile,session.profile_class);
    return java_string(ref(profile,"name"));
}
std::string item_identifier(Address stack) {
    if(plain){
        if(!stack||klass(stack)!=session.item_stack)return {};
        Address holder=ref(stack,"ASb");if(!holder)return {};
        Address compound=ref(holder,"abstract");if(!compound)return {};
        Address map=ref(ref(compound,"SSb"),"BId");require_type(map,session.nbt_map);
        Address keys=ref(map,"key"),values=ref(map,"value");if(!keys||!values)return {};
        unsigned n=read<uint32_t>(keys+12);if(n>8192||n!=read<uint32_t>(values+12))return {};
        for(unsigned i=0;i<n;++i){
            if(!key_is(oop(keys+16+i*4),"element_name",12))continue;
            Address tag=oop(values+16+i*4);if(!tag)return {};
            auto id=java_string(ref(ref(tag,"ZSb"),"assert"));if(id.empty()||id.size()>64)return {};
            for(unsigned char c:id)if(!(c>='a'&&c<='z'||c>='0'&&c<='9'||c=='_'))return {};
            if(ref(holder,"abstract")!=compound)return {};return id;
        }
        return {};
    }
    if(boxed){
        if(!stack||klass(stack)!=session.item_stack)return {};
        Address holder=ref(stack,"Hnc");if(!holder)return {};
        Address compound=ref(holder,"break");if(!compound)return {};
        Address map=ref(compound,"hoc");require_type(map,session.nbt_map);
        Address keys=ref(map,"key"),values=ref(map,"value");if(!keys||!values)return {};
        unsigned n=read<uint32_t>(keys+12);if(n>8192||n!=read<uint32_t>(values+12))return {};
        for(unsigned i=0;i<n;++i){
            if(!key_is(oop(keys+16+i*4),"element_name",12))continue;
            Address tag=oop(values+16+i*4);if(!tag)return {};
            Address text=ref(ref(tag,"moc"),"abstract");if(!text)return {};
            auto id=java_string(text);if(id.empty()||id.size()>64)return {};
            for(unsigned char c:id)if(!(c>='a'&&c<='z'||c>='0'&&c<='9'||c=='_'))return {};
            if(ref(holder,"break")!=compound||ref(compound,"hoc")!=map)return {};
            return id;
        }
        return {};
    }
    if(!stack)return {};
    require_type(stack,session.item_stack);
    if(stack==oop(mirror(session.item_stack)+offset(session.item_stack,"assert")))return {};
    Address compound=0;
    std::vector<Address> holders;
    if(updated){auto stack_refs=references.find(klass(stack));if(stack_refs!=references.end())for(unsigned off:stack_refs->second){Address holder=oop(stack+off);if(holder)holders.push_back(holder);}}
    else for(const char* holder_name:{"$rm$refs$dce28af","$rm$refs$87e34baf","$rm$refs$656826e0"}){Address holder=ref(stack,holder_name);if(holder)holders.push_back(holder);}
    for(Address holder:holders){
        if(klass(holder)==session.nbt_compound){if(compound&&compound!=holder)return {};compound=holder;continue;}
        auto found=references.find(klass(holder));if(found==references.end())continue;
        for(unsigned off:found->second){Address child=oop(holder+off);if(child&&klass(child)==session.nbt_compound){if(compound&&compound!=child)return {};compound=child;}}
    }
    if(!compound)return {};
    Address map=ref(compound,"boolean");if(updated&&map&&klass(map)!=session.nbt_map)map=ref(map,"boolean");require_type(map,session.nbt_map);
    Address keys=ref(map,"key"),values=ref(map,"value");
    if(!keys||!values)return {};
    unsigned size=read<uint32_t>(keys+12);if(size>8192||size!=read<uint32_t>(values+12))return {};
    for(unsigned i=0;i<size;++i){
        Address key=oop(keys+16+i*4);if(!key_is(key,"element_name",12))continue;
        Address tag=oop(values+16+i*4);if(!tag)return {};
        Address text=0,type=klass(tag);
        for(unsigned depth=0;type&&depth<32;++depth){auto refs=references.find(type);if(refs!=references.end())for(unsigned off:refs->second){
            Address child=oop(tag+off);if(child&&klass(child)==session.string_class){if(text&&text!=child)return {};text=child;}}
            type=read<Address>(type+session.super_offset);
        }
        if(!text)return {};
        std::string identifier=java_string(text);
        if(identifier.empty()||identifier.size()>64)return {};
        for(unsigned char c:identifier)if(!(c>='a'&&c<='z'||c>='0'&&c<='9'||c=='_'))return {};
        return identifier;
    }
    return {};
}
std::string held_item(Address player) {
    Address owner=ref(player,plain?"esb":boxed?"QLb":"$rm$refs$7330a31"),stack=ref(owner,plain?"assert":boxed?"case":"$r$a942e25e");
    auto id=item_identifier(stack);
    return ref(owner,plain?"assert":boxed?"case":"$r$a942e25e")==stack?id:std::string{};
}
bool named_type(Address object,const char* expected){
    if(!object)return false;
    Address type=klass(object),pool=read<Address>(type+session.pool_offset);
    unsigned index=read<uint16_t>(type+session.name_index_offset);
    unsigned name_index=static_cast<unsigned>((read<uint64_t>(pool+72+index*8)>>16)&65535);
    Address symbol=read<Address>(pool+72+name_index*8);
    size_t size=std::strlen(expected);if(read<uint16_t>(symbol+4)!=size||size>128)return false;
    std::array<char,128> name{};
    return safe_copy(name.data(),reinterpret_cast<void*>(symbol+6),size)&&!std::memcmp(name.data(),expected,size);
}
template<class Visitor>void skin_map(Address map,Visitor visit){
 if(!named_type(map,"java/util/LinkedHashMap")&&!named_type(map,"java/util/HashMap"))throw std::runtime_error("invalid model cache map");
 Address table=ref(map,"table");if(!table)return;unsigned n=read<uint32_t>(table+12);if(n>4096)throw std::runtime_error("model cache too large");
 for(unsigned i=0;i<n;++i){Address node=oop(table+16+i*4);for(unsigned depth=0;node;++depth){if(depth>=64)throw std::runtime_error("model cache chain too long");visit(ref(node,"key"),ref(node,"value"));node=ref(node,"next");}}
 if(ref(map,"table")!=table)throw std::runtime_error("model cache changed");
}
void skin_materials(Address local,Frame& frame){
 if(!updated)return;auto weapon=held_item(local);
 if(std::none_of(client_gui::native_skins::catalog.begin(),client_gui::native_skins::catalog.end(),[&](const auto& w){return w.name==weapon;}))return;
 Address loader=(plain||boxed)?skin_loader:0;if(!plain&&!boxed)for(const auto& pair:fields){auto f=pair.second.find("ubrrZe");if(f!=pair.second.end()){loader=pair.first;break;}}
 if(!loader)return;Address map=oop(mirror(loader)+offset(loader,plain?"EPc":boxed?"VTd":"break"));Address model=0;
 skin_map(map,[&](Address,Address inner){if(!inner)return;skin_map(inner,[&](Address key,Address candidate){
  if(!candidate||!key_is(key,"default",7)||!named_type(candidate,plain?"rustme/6251746254":boxed?"rustme/86334575516":"rustme/444766766648"))return;
  if(java_string(ref(candidate,plain?"APc":boxed?"RTd":"case"))!=weapon+"/default")return;
  if(plain&&java_string(ref(candidate,"zPc"))!=weapon+"/default")return;
  if(boxed&&java_string(ref(candidate,"STd"))!=weapon+"/default")return;
  if(model&&model!=candidate)throw std::runtime_error("ambiguous weapon model");model=candidate;
 });});
 if(!model)return;
 Address array=ref(model,plain?"CPc":boxed?"MTd":"boolean");if(!array)return;unsigned n=read<uint32_t>(array+12);if(!n||n>16)return;
 std::vector<unsigned> ids;for(unsigned i=0;i<n;++i){unsigned id=read<uint32_t>(array+16+i*4);if(id>0x1000000)return;ids.push_back(id);}
 if(ref(model,plain?"CPc":boxed?"MTd":"boolean")!=array||java_string(ref(model,plain?"APc":boxed?"RTd":"case"))!=weapon+"/default"||held_item(local)!=weapon)return;
 frame.skin_weapon=weapon;frame.skin_textures=std::move(ids);
}
std::unordered_map<int,Address> metadata(Address object){
    Address watcher=plain?ref(ref(object,"dmb"),"case"):boxed?ref(ref(object,"SCb"),"break"):ref(ref(object,updated?"$rm$refs$e5d0c951":"$rm$refs$910f0f5c"),"$r$8abe2151");
    Address map=ref(watcher,plain?"xTb":boxed?"Ooc":"boolean");
    if(!named_type(map,"java/util/HashMap"))throw std::runtime_error("invalid world metadata map");
    Address table=ref(map,"table");std::unordered_map<int,Address> result;if(!table)return result;
    unsigned count=read<uint32_t>(table+12);if(count>2048)throw std::runtime_error("world metadata too large");
    for(unsigned i=0;i<count;++i){
        Address node=oop(table+16+i*4);
        for(unsigned depth=0;node&&depth<32;++depth){
            if(!named_type(node,"java/util/HashMap$Node"))break;
            Address key=ref(node,"key"),entry=ref(node,"value");
            if(named_type(key,"java/lang/Integer")){
                int index=value<int>(key,"value");if(index>=0&&index<256)result[index]=plain?ref(ref(entry,"sTb"),"assert"):boxed?ref(ref(entry,"Goc"),"assert"):ref(entry,"assert");
            }
            node=ref(node,"next");
        }
    }
    return result;
}
void world_markers(Address world,Address local,Frame& frame){
    namespace w=client_gui::world_esp;if(!w::enabled)return;
    auto local_bounds=bounds(local);
    for(Address object:read_list(ref(world,plain?"Mmc":boxed?"GTc":"new"))){
        if(!object||object==local)continue;
        try{
            if(!is_entity(object)||entity_world(object)!=world)continue;
            auto b=bounds(object);
            Vec3 point{(b[0]+b[3])*.5,b[4]+.15,(b[2]+b[5])*.5};
            if(std::hypot(point.x-(local_bounds[0]+local_bounds[3])*.5,point.y-local_bounds[1],point.z-(local_bounds[2]+local_bounds[5])*.5)>w::distance+4)continue;
            w::Kind kind=w::Kind::Unknown;std::string id,owner;
            // This entity's registered renderer uses models/backpack.glb.
            // Its watcher contains flags, not an ItemStack or element_name.
            if(plain){
                if(named_type(object,"rustme/13704988153")){kind=w::Kind::LootBag;id="loot_bag";}
                else{
                    auto data=metadata(object);auto selected=data.find(6),icon=data.find(8);
                    if(selected!=data.end()&&selected->second&&klass(selected->second)==session.item_stack){id=item_identifier(selected->second);if(!id.empty()){kind=w::classify(id);if(kind==w::Kind::Unknown)kind=w::Kind::Item;}}
                    else if(icon!=data.end()&&icon->second&&klass(icon->second)==session.string_class&&java_string(icon->second)=="icon_player-dead"){
                        kind=w::Kind::Corpse;id="player_corpse";auto who=data.find(7);if(who!=data.end()&&who->second&&klass(who->second)==session.string_class)owner=java_string(who->second);
                    }
                }
            }else if(boxed){
                if(named_type(object,"rustme/2506011479229")){kind=w::Kind::LootBag;id="loot_bag";}
                else {
                    auto data=metadata(object);
                    if(named_type(object,"rustme/796051999815")){
                        auto selected=data.find(6);if(selected!=data.end())id=item_identifier(selected->second);
                        if(!id.empty()){kind=w::classify(id);if(kind==w::Kind::Unknown)kind=w::Kind::Item;}
                    }else {
                        auto icon=data.find(8);
                        if(icon!=data.end()&&icon->second&&klass(icon->second)==session.string_class&&java_string(icon->second)=="icon_player-dead"){
                            kind=w::Kind::Corpse;id="player_corpse";
                            auto who=data.find(7);if(who!=data.end()&&who->second&&klass(who->second)==session.string_class)owner=java_string(who->second);
                        }
                    }
                }
            }else if(named_type(object,updated?"rustme/66442736962715":"rustme/87094578493")){
                kind=w::Kind::LootBag;id="loot_bag";
            }else if(named_type(object,updated?"rustme/182527848769205":"rustme/95470559354436")){
                auto data=metadata(object);auto selected=data.find(6);
                if(selected!=data.end())id=item_identifier(selected->second);
                if(!id.empty()){kind=w::classify(id);if(kind==w::Kind::Unknown)kind=w::Kind::Item;}
            }else if(named_type(object,updated?"rustme/4266993021":"rustme/500027639988")){
                auto data=metadata(object);auto icon=data.find(8);
                if(icon!=data.end()&&klass(icon->second)==session.string_class&&java_string(icon->second)=="icon_player-dead"){
                    kind=w::Kind::Corpse;id="player_corpse";
                    auto who=data.find(7);if(who!=data.end()&&klass(who->second)==session.string_class)owner=java_string(who->second);
                }
            }else if(named_type(object,updated?"rustme/635026934265148":"rustme/9887120642279")){
                Address list=ref(ref(object,updated?"gb":"q"),"abstract");
                if(!named_type(list,"java/util/Arrays$ArrayList"))continue;
                Address array=ref(list,"a");unsigned count=read<uint32_t>(array+12);if(count>16)continue;
                for(unsigned i=0;i<count;++i){
                    Address stack=oop(array+16+i*4);if(!stack||klass(stack)!=session.item_stack)continue;
                    auto candidate=item_identifier(stack);auto classified=w::classify(candidate);
                    if(classified!=w::Kind::Unknown){id=candidate;kind=classified;break;}
                }
            }
            if(!w::visible(kind)||entity_world(object)!=world)continue;
            frame.markers.push_back({object,point,kind,std::move(id),std::move(owner)});
        }catch(...){}
    }
}
bool container_screen(Address object) {
    if(plain)return instance_of(object,session.gui_container);
    Address type=klass(object);
    for(unsigned depth=0;type&&depth<32;++depth){
        Address pool=read<Address>(type+session.pool_offset);
        unsigned index=read<uint16_t>(type+session.name_index_offset);
        unsigned name_index=static_cast<unsigned>((read<uint64_t>(pool+72+index*8)>>16)&65535);
        Address symbol=read<Address>(pool+72+name_index*8);unsigned size=read<uint16_t>(symbol+4);
        constexpr char wanted[]="rustme/636584865113937";
        if(size==sizeof(wanted)-1){std::array<char,sizeof(wanted)-1> name{};if(safe_copy(name.data(),reinterpret_cast<void*>(symbol+6),name.size())&&std::memcmp(name.data(),wanted,name.size())==0)return true;}
        type=read<Address>(type+session.super_offset);
    }
    return false;
}
bool screen_open(Address mc,bool only_container=false) {
    if(plain){Address screen=ref(mc,"ZF");return screen&&instance_of(screen,gui_screen)&&(!only_container||container_screen(screen));}
    auto scan=[&](Address object,bool holders){
        Address type=klass(object);
        for(unsigned depth=0;type&&depth<32;++depth) {
            auto found=references.find(type);
            if(found!=references.end())for(unsigned off:found->second){
                try{
                    Address child=oop(object+off);if(!child)continue;
                    if(instance_of(child,gui_screen)&&(!only_container||container_screen(child)))return true;
                    if(holders){auto own=fields.find(type);if(own!=fields.end())for(const auto& f:own->second)
                        if(f.second==off&&f.first.rfind("$rm$refs$",0)==0){
                            auto refs=references.find(klass(child));if(refs!=references.end())for(unsigned sub:refs->second)
                                if(instance_of(oop(child+sub),gui_screen)&&(!only_container||container_screen(oop(child+sub))))return true;
                        }
                    }
                }catch(...){}
            }
            type=read<Address>(type+session.super_offset);
        }
        return false;
    };
    return scan(mc,true);
}
void settings(Address mc,Frame& frame) {
    Address settings=0;
    if(plain)settings=ref(ref(ref(ref(mc,"dG"),"d"),"Ybb"),"assert");
    else {Address app=ref(ref(mc,"$rm$refs$ac5992ee"),"$r$681a09d5");require_type(app,session.app);settings=ref(app,"for");}
    require_type(settings,session.settings);
    Address general=ref(ref(settings,"data"),"generalSettings");require_type(general,session.general_settings);
    auto option=[&](const char* field,Address node_type,Address boxed_type){
        Address node=ref(general,field);require_type(node,node_type);
        unsigned temporary=value<unsigned char>(node,"tempState");if(temporary>1)throw std::runtime_error("invalid live option");
        Address boxed=ref(node,temporary?"tempValue":"storedValue");require_type(boxed,boxed_type);return boxed;
    };
    frame.mouse_sensitivity=value<float>(option("mouseSensitivity",session.float_node,session.boxed_float),"value");
    frame.base_fov=value<float>(option("fov",session.float_node,session.boxed_float),"value");
    frame.invert_mouse=value<unsigned char>(option("mouseInvert",session.boolean_node,session.boxed_boolean),"value")!=0;
    frame.input_valid=std::isfinite(frame.mouse_sensitivity)&&frame.mouse_sensitivity>=0&&frame.mouse_sensitivity<=1&&frame.base_fov>=30&&frame.base_fov<=170;
}
Address key_category(Address mc) {
    Address settings=0;
    if(plain)settings=ref(ref(ref(ref(mc,"dG"),"d"),"Ybb"),"assert");
    else {Address app=ref(ref(mc,"$rm$refs$ac5992ee"),"$r$681a09d5");require_type(app,session.app);settings=ref(app,"for");}
    require_type(settings,session.settings);
    Address category=ref(ref(settings,"data"),"keybindingSettings");require_type(category,session.key_category);return category;
}
Address key_object(Address category,const char* name) {
    Address node=ref(category,name);require_type(node,session.key_node);
    unsigned temporary=value<unsigned char>(node,"tempState");if(temporary>1)throw std::runtime_error("invalid key option");
    Address key=ref(node,temporary?"tempValue":"storedValue");require_type(key,session.key_binding);return key;
}
int key_code(Address key) {
    require_type(key,session.key_binding);
    if(plain)return client_gui::screen_walk::virtual_key(value<int>(key,"keyCode"));
    return client_gui::screen_walk::virtual_key(updated?encoded_numbers::rotate_right32(value<uint32_t>(key,"$rm$number$122"),25):encoded_numbers::key_code_20261122(value<uint32_t>(key,"$rm$number$122")));
}
void pressed(Address key,unsigned char state) {
    require_type(key,session.key_binding);
    Address target=address(key,plain?"pressed":"byte");if(read<unsigned char>(target)>1)throw std::runtime_error("invalid key pressed flag");
    if(!safe_copy(reinterpret_cast<void*>(target),&state,1))throw std::runtime_error("cannot update live key");
}
bool screen_walk(bool menu,bool text,bool capture,bool focused) {
    static bool owned=false;
    Address mc=minecraft(),local=ref(mc,plain?"MF":"double"),current_world=world(mc);
    bool in_world=local&&current_world&&entity_world(local)==current_world;
    Address category=key_category(mc);
    constexpr const char* names[]{"keyForward","keyLeft","keyBack","keyRight","keyJump","keySneak","keySprint"};
    std::array<Address,7> objects{};std::array<int,7> keys{};
    for(unsigned i=0;i<7;++i){objects[i]=key_object(category,names[i]);keys[i]=key_code(objects[i]);}
    client_gui::screen_walk::set_keys(keys);
    bool native_screen=screen_open(mc),free_camera=client_gui::freecam::active.load();
    bool container=in_world&&!client_gui::detail::screen_walk_only_gui&&screen_open(mc,true);
    bool allow=client_gui::screen_walk::allowed({client_gui::detail::screen_walk_on,client_gui::detail::screen_walk_only_gui,menu&&in_world,container,focused,text,capture});
    if(free_camera)allow=false;
    if(!allow&&!owned&&!free_camera)return false;
    bool handoff=in_world&&focused&&!native_screen&&!menu&&!text&&!capture;
    for(unsigned i=0;i<7;++i)pressed(objects[i],!free_camera&&(allow||handoff)&&keys[i]&&(GetAsyncKeyState(keys[i])&0x8000)?1:0);
    owned=allow||free_camera;
    return owned;
}
struct LiveRecoil {Address object{};std::array<float,6> original{};};
std::unordered_map<std::string,LiveRecoil> recoil;
void hit_sound(bool restore) {
    namespace h=client_gui::hit_feedback;
    static h::EventCursor cursor;
    h::source_ready.store(false);
    if(restore){cursor.reset();return;}
    Address mc=minecraft();
    if(!world(mc)||!ref(mc,plain?"MF":boxed?"BJ":"double")){cursor.reset();return;}
    Address manager=plain?ref(ref(ref(mc,"OF"),"default"),"ZSe"):boxed?ref(ref(ref(mc,"sJ"),"import"),"iMg"):ref(ref(mc,updated?"$rm$refs$f7d2ee46":"$rm$refs$ac5992ee"),"$r$20138055");
    auto nodes=read_list(ref(manager,plain?"assert":boxed?"abstract":"boolean"));
    for(Address node:nodes){
        if(!node||klass(node)!=hit_owner)continue;
        Address marker=ref(node,plain?"UTc":boxed?"Uae":"char");require_type(marker,session.hit_marker);
        uint64_t begin=plain?value<uint64_t>(marker,"implements"):boxed?boxed_bits(marker,"Poh"):value<uint64_t>(marker,"throws"),end=plain?value<uint64_t>(marker,"import"):boxed?boxed_bits(marker,"Noh"):value<uint64_t>(marker,"c");
        if(end<begin||end-begin>2000000000ULL)return;
        h::source_ready.store(true);
        bool fresh=cursor.observe(begin,end);
        if(boxed||plain){
            if(!fresh)return;
            h::events.fetch_add(1);client_gui::hit_notification::push(false);
            if(h::sound_enabled){if(h::preview())h::played.fetch_add(1);else h::play_failures.fetch_add(1);}
            return;
        }
        Address kind=ref(marker,"throw");if(!fresh||!kind)return;
        Address type=klass(kind),pool=read<Address>(type+session.pool_offset);
        unsigned index=read<uint16_t>(type+session.name_index_offset),name_index=static_cast<unsigned>((read<uint64_t>(pool+72+index*8)>>16)&65535);
        Address symbol=read<Address>(pool+72+name_index*8);
        constexpr char expected[]="ru/rustme/network/damage/HitMarkerKind";
        if(read<uint16_t>(symbol+4)!=sizeof(expected)-1)return;
        std::array<char,sizeof(expected)-1> signature{};
        if(!safe_copy(signature.data(),reinterpret_cast<void*>(symbol+6),signature.size())||std::memcmp(signature.data(),expected,signature.size()))return;
        // Enum metadata can be absent when captured before the first hit.
        // Optional headshot styling must never suppress the confirmed hit sound.
        bool head=false;
        try{head=java_string(ref(kind,"name"))=="Head";}catch(...){}
        h::events.fetch_add(1);
        client_gui::hit_notification::push(head);
        if(h::sound_enabled){if(h::preview())h::played.fetch_add(1);else h::play_failures.fetch_add(1);}
        return;
    }
}
void world_time(bool restore) {
    namespace a=client_gui::ambience;
    static Address owned_world{},owned_info{};
    static uint64_t server_time{},server_stamp{},last_written{},last_stamp{};
    a::time_ready.store(false);
    auto ours=[&](uint64_t raw,uint64_t now){
        uint64_t elapsed=now>=last_stamp?now-last_stamp:0;
        uint64_t tolerance=std::min<uint64_t>(elapsed/40+4,20000);
        return raw>=last_written&&raw-last_written<=tolerance;
    };
    auto clock_address=[&](Address info)->Address{if(plain)return address(info,"catch");Address number=ref(info,"DSc");require_type(number,session.boxed_long);return number+16;};
    auto release=[&]{
        if(owned_world&&owned_info){try{
            Address mc=minecraft();
            if(world(mc)==owned_world&&ref(ref(owned_world,plain?"Imc":"jTc"),"assert")==owned_info){
                Address target_address=clock_address(owned_info);
                uint64_t raw=read<uint64_t>(target_address),now=GetTickCount64();
                uint64_t restored=server_time+(now-server_stamp)/50;
                if((plain||raw>127)&&ours(raw,now)&&clock_address(owned_info)==target_address&&read<uint64_t>(target_address)==raw)
                    safe_copy(reinterpret_cast<void*>(target_address),&restored,sizeof(restored));
            }
        }catch(...){}}
        owned_world=owned_info=0;
    };
    int64_t phase=a::selected_time(a::time_preset);
    if(restore||!a::enabled||phase<0){release();return;}
    if(!boxed&&!plain)return;
    Address mc=minecraft(),current_world=world(mc);
    if(!current_world){release();return;}
    Address info=ref(ref(current_world,plain?"Imc":"jTc"),"assert");
    if(!named_type(info,plain?"rustme/212775958324064":"rustme/38423821565578")){release();return;}
    Address target_address=clock_address(info);
    uint64_t raw=read<uint64_t>(target_address),now=GetTickCount64();
    if((!plain&&raw<=127)||raw>1000000000000ULL)return;
    if(current_world!=owned_world||info!=owned_info){
        owned_world=current_world;owned_info=info;server_time=raw;server_stamp=now;
    }else if(!ours(raw,now)){
        // A new authoritative time update replaces our locally selected phase.
        server_time=raw;server_stamp=now;
    }
    uint64_t real_time=server_time+(now-server_stamp)/50;
    uint64_t desired=(real_time/24000)*24000+static_cast<uint64_t>(phase);
    if(world(mc)!=current_world||ref(ref(current_world,plain?"Imc":"jTc"),"assert")!=info||clock_address(info)!=target_address||read<uint64_t>(target_address)!=raw)return;
    if(!safe_copy(reinterpret_cast<void*>(target_address),&desired,sizeof(desired)))return;
    last_written=desired;last_stamp=now;a::time_ready.store(true);
}
void timer_boxed(bool restore) {
    namespace t=client_gui::timer;
    static Address object{},box{};static uint32_t original{},written{};
    t::active.store(false);
    auto reset=[&]{
        if(object&&box){try{
            require_type(object,session.timer);require_type(box,session.boxed_integer);
            if(ref(object,"WJc")==box&&read<uint32_t>(box+12)==written)
                safe_copy(reinterpret_cast<void*>(box+12),&original,sizeof(original));
        }catch(...){}}
        object=box=0;
    };
    if(restore||!t::enabled){reset();return;}
    Address mc=minecraft(),local=ref(mc,"BJ"),current_world=world(mc);
    if(!local||!current_world||entity_world(local)!=current_world){reset();return;}
    Address current=ref(mc,"mK");require_type(current,session.timer);
    Address number=ref(current,"WJc");require_type(number,session.boxed_integer);
    uint32_t raw=read<uint32_t>(number+12);
    if(current!=object||number!=box){
        bool continued=object&&raw==written;uint32_t baseline=continued?original:raw;
        reset();float milliseconds=encoded_numbers::decoded_float(baseline,9);
        if(!std::isfinite(milliseconds)||milliseconds<40||milliseconds>60)return;
        // This protected value is outside Integer's shared small-value cache.
        int32_t signed_raw{};std::memcpy(&signed_raw,&raw,sizeof(raw));
        if(signed_raw>=-128&&signed_raw<=127)return;
        object=current;box=number;original=baseline;written=raw;
    }
    if(read<uint32_t>(box+12)!=written){reset();return;}
    float interval=client_gui::timer::interval(encoded_numbers::decoded_float(original,9),t::multiplier);
    uint32_t next=encoded_numbers::encoded_float(interval,9);
    if(ref(mc,"mK")!=object||ref(object,"WJc")!=box)return;
    if(!safe_copy(reinterpret_cast<void*>(box+12),&next,sizeof(next))){reset();return;}
    written=next;t::active.store(true);
}
void timer(bool restore) {
    if(boxed){timer_boxed(restore);return;}
    static Address object{};static uint32_t original{},written{};
    client_gui::timer::active.store(false);
    auto reset=[&]{if(object){try{require_type(object,session.timer);Address target=address(object,plain?"assert":"$rm$number$262");if(read<uint32_t>(target)==written)safe_copy(reinterpret_cast<void*>(target),&original,4);}catch(...){}}object=0;};
    if(restore||!client_gui::timer::enabled){reset();return;}
    Address mc=minecraft(),local=ref(mc,plain?"MF":"double"),current_world=world(mc);
    if(!local||!current_world||entity_world(local)!=current_world){reset();return;}
    Address current=ref(mc,plain?"WF":"finally");require_type(current,session.timer);
    Address target=address(current,plain?"assert":"$rm$number$262");
    if(object!=current){reset();uint32_t raw=read<uint32_t>(target);float baseline=encoded_numbers::decoded_float(raw,plain?0:updated?8:17);
        if(!std::isfinite(baseline)||baseline<40||baseline>60)return;object=current;original=written=raw;}
    if(read<uint32_t>(target)!=written){reset();return;}
    float interval=client_gui::timer::interval(encoded_numbers::decoded_float(original,plain?0:updated?8:17),client_gui::timer::multiplier);
    uint32_t next=encoded_numbers::encoded_float(interval,plain?0:updated?8:17);
    if(!safe_copy(reinterpret_cast<void*>(target),&next,4)){reset();return;}written=next;client_gui::timer::active.store(true);
}
void perspective_toggle(bool restore){
 namespace p=client_gui::perspective;unsigned pending=p::requests.exchange(0);p::ready.store(false);
 static Address owned{};static uint32_t before{},written{};
 auto release=[&]{if(owned){try{require_type(owned,session.key_binding);Address target=address(owned,"$rm$number$123");if(read<uint32_t>(target)==written)safe_copy(reinterpret_cast<void*>(target),&before,sizeof(before));}catch(...){}}owned=0;};
 if(restore||!updated){release();return;}
 try{
  Address mc=minecraft(),local=ref(mc,"double"),current_world=world(mc);
  if(!local||!current_world||entity_world(local)!=current_world||GetForegroundWindow()!=client_gui::detail::game_window||client_gui::detail::menu_open.load()||screen_open(mc)){release();return;}
  Address key=key_object(key_category(mc),"keyTogglePerspective");Address target=address(key,"$rm$number$123");uint32_t raw=read<uint32_t>(target);
  if(owned&&(owned!=key||raw!=written))owned=0;
  auto next=p::queue_counter(raw,pending);if(!next)return;p::ready.store(true);if(!pending)return;
  if(!owned){before=raw;owned=key;}
  if(key_object(key_category(mc),"keyTogglePerspective")!=key||read<uint32_t>(target)!=raw){release();return;}
  if(safe_copy(reinterpret_cast<void*>(target),&*next,sizeof(uint32_t))){written=*next;p::sent.fetch_add(pending);}else release();
 }catch(...){release();}
}
void nofall(bool restore){
 namespace n=client_gui::nofall;n::ready.store(false);
 if(restore||!updated||!n::enabled)return;
 Address mc=minecraft(),local=ref(mc,"double"),current_world=world(mc);
 if(!local||!current_world||!is_entity(local)||entity_world(local)!=current_world||GetForegroundWindow()!=client_gui::detail::game_window||client_gui::detail::menu_open.load()||screen_open(mc)||client_gui::freecam::active.load())return;
 Address target=address(local,"$rm$number$136");uint32_t raw=read<uint32_t>(target);float distance=n::decode(raw);
 if(!std::isfinite(distance)||distance<0||distance>128)return;
 n::ready.store(true);if(!n::eligible(raw))return;
 // Only the observed local fall accumulator; never modify ground flags or position.
 if(ref(mc,"double")!=local||read<uint32_t>(target)!=raw)return;
 uint32_t zero=0;if(safe_copy(reinterpret_cast<void*>(target),&zero,4))n::resets.fetch_add(1);
}
void update_auto_sprint(bool restore) {
    try{
    namespace movement=client_gui::movement_assist;
    static Address sprint{};static bool sprint_owned=false;
    movement::sprinting.store(false);
    auto release=[&]{if(sprint_owned&&sprint){int key=key_code(sprint);if(!key||!(GetAsyncKeyState(key)&0x8000))pressed(sprint,0);}sprint_owned=false;sprint=0;};
    if(restore||!movement::auto_sprint)release();
    else {
        Address mc=minecraft();
        Address local=ref(mc,plain?"MF":"double"),current_world=world(mc);
        if(!local||!current_world||entity_world(local)!=current_world||GetForegroundWindow()!=client_gui::detail::game_window||client_gui::detail::menu_open.load()||screen_open(mc)||client_gui::freecam::active.load())release();
        else {
            Address category=key_category(mc);
            auto down=[&](const char* name){int key=key_code(key_object(category,name));return key&&(GetAsyncKeyState(key)&0x8000);};
            if(down("keyForward")&&!down("keyBack")&&!down("keySneak")){
                Address current=key_object(category,"keySprint");if(sprint!=current)release();sprint=current;pressed(current,1);sprint_owned=true;movement::sprinting.store(true);
            }else release();
        }
    }
    }catch(...){client_gui::movement_assist::sprinting.store(false);}
}
void update_recoil(bool restore);
void update_effects(bool restore) {
    try{nofall(restore);}catch(...){client_gui::nofall::ready.store(false);}
    perspective_toggle(restore);
    try{hit_sound(restore);}catch(...){client_gui::hit_feedback::source_ready.store(false);}
    try{timer(restore);}catch(...){}
    update_auto_sprint(restore);
    update_recoil(restore);
}
void update_recoil(bool restore) {
    client_gui::detail::recoil_ready.store(false);
    constexpr const char* names[]{"hipPitchModifier","hipYawModifier","hipKick","adsPitchModifier","adsYawModifier","adsKick"};
    bool enabled=client_gui::detail::no_recoil_on&&!restore;
    if(!enabled){
        for(const auto& entry:recoil){try{
            Address object=entry.second.object;require_type(object,session.fire_profile);
            std::string current=java_string(ref(object,"weaponUuid"))+":"+std::to_string(value<uint64_t>(object,"revision"));
            if(current!=entry.first)continue;
            for(unsigned i=0;i<6;++i){Address target=address(object,names[i]);if(read<float>(target)==0)safe_copy(reinterpret_cast<void*>(target),&entry.second.original[i],4);}
        }catch(...){}}
        if(restore)recoil.clear();return;
    }
    if(!session.fire_holder||fire_field.empty())return;
    Address profile=oop(mirror(session.fire_holder)+offset(session.fire_holder,fire_field.c_str()));
    if(!profile)return;require_type(profile,session.fire_profile);
    if(boxed||plain){
        Address mc=minecraft(),local=ref(mc,plain?"MF":"BJ"),current_world=world(mc);
        if(!local||!current_world||entity_world(local)!=current_world||held_item(local)!=java_string(ref(profile,"weaponId")))return;
    }
    std::string identity=java_string(ref(profile,"weaponUuid"))+":"+std::to_string(value<uint64_t>(profile,"revision"));
    auto found=recoil.find(identity);
    if(found==recoil.end()){
        if(recoil.size()>256)return;LiveRecoil patch;patch.object=profile;
        for(unsigned i=0;i<6;++i){patch.original[i]=value<float>(profile,names[i]);if(!std::isfinite(patch.original[i])||std::abs(patch.original[i])>1000)return;}
        found=recoil.emplace(identity,patch).first;
    }
    found->second.object=profile;
    if(oop(mirror(session.fire_holder)+offset(session.fire_holder,fire_field.c_str()))!=profile)return;
    float zero=0;for(const char* name:names)if(!safe_copy(reinterpret_cast<void*>(address(profile,name)),&zero,4))return;
    client_gui::detail::recoil_ready.store(true);
}

}
