// Fail closed: only display lists owned by the two player renderers and their
// armor layers are eligible. No renderer-wide depth override is used.
std::vector<Address> object_refs(Address object){
    std::vector<Address> out;Address type=klass(object);
    for(unsigned depth=0;type&&depth<32;++depth){
        auto it=references.find(type);if(it!=references.end())for(unsigned off:it->second){Address v=oop(object+off);if(v)out.push_back(v);}
        type=read<Address>(type+0x50);
    }
    return out;
}
std::vector<Address> map_values(Address map){
    if(!named_type(map,"java/util/HashMap"))throw std::runtime_error("invalid renderer map");
    Address table=ref(map,"table");std::vector<Address> out;if(!table)return out;
    unsigned count=read<uint32_t>(table+12);if(count>4096)throw std::runtime_error("renderer map too large");
    std::unordered_set<Address> visited;
    for(unsigned i=0;i<count;++i)for(Address node=oop(table+16+i*4);node;node=ref(node,"next")){
        if(!named_type(node,"java/util/HashMap$Node")||!visited.insert(node).second||visited.size()>4096)throw std::runtime_error("invalid renderer map node");
        Address v=ref(node,"value");if(v)out.push_back(v);
    }
    return out;
}
void model_lists(Address model,std::unordered_set<unsigned>& result){
    std::vector<Address> parts=object_refs(model);std::unordered_set<Address> seen;
    for(size_t i=0;i<parts.size();++i){
        Address part=parts[i];if(!named_type(part,"rustme/3220766063183")||!seen.insert(part).second)continue;
        if(seen.size()>256)throw std::runtime_error("too many player model parts");
        int id=value<int>(part,"else");if(id<0||id>0x1000000)throw std::runtime_error("invalid player model list");
        if(id)result.insert(static_cast<unsigned>(id));
        Address children=ref(part,"continue");if(children){auto list=read_list(children);if(list.size()>256)throw std::runtime_error("too many model children");parts.insert(parts.end(),list.begin(),list.end());}
    }
}
void player_geometry(Address mc,Frame& frame){
    if(!updated)return;
    Address manager=renderer(mc);std::unordered_set<unsigned> body,armor,excluded;
    auto players=map_values(ref(manager,"case"));players.push_back(ref(manager,"abstract"));
    std::unordered_set<Address> seen;
    for(Address player:players){
        if(!named_type(player,"rustme/406213015104"))throw std::runtime_error("unrecognized player renderer");
        if(!seen.insert(player).second)continue;
        Address model=ref(player,"char");if(!named_type(model,"rustme/2903722361480"))throw std::runtime_error("unrecognized player model");
        model_lists(model,body);
        for(Address layer:read_list(ref(player,"enum")))if(named_type(layer,"rustme/297996835438288")){
            for(const char* field:{"catch","char"}){Address a=ref(layer,field);if(!named_type(a,"rustme/5939703523465"))throw std::runtime_error("unrecognized armor model");model_lists(a,armor);}
        }
    }
    // Shared model parts must never make corpses or other entities eligible.
    for(Address other:map_values(ref(manager,"byte"))){
        if(named_type(other,"rustme/406213015104"))continue;
        for(Address model:object_refs(other)){
            if(model==manager)continue;
            // Only inspect direct model objects, never traverse back into the world.
            for(Address part:object_refs(model))if(named_type(part,"rustme/3220766063183")){
                int id=value<int>(part,"else");if(id>0)excluded.insert(static_cast<unsigned>(id));
            }
        }
    }
    for(unsigned id:excluded){body.erase(id);armor.erase(id);}
    frame.player_body_lists=static_cast<unsigned>(body.size());frame.player_armor_lists=static_cast<unsigned>(armor.size());
    body.insert(armor.begin(),armor.end());frame.player_model_lists.assign(body.begin(),body.end());
    std::sort(frame.player_model_lists.begin(),frame.player_model_lists.end());
}
