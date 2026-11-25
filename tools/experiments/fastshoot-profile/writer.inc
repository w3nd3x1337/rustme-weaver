void fastshoot(bool restore){
 namespace f=client_gui::fastshoot;
 struct Patch {Address object{};std::string uuid;uint64_t revision{};int64_t original{},written{};};
 static Patch patch;
 f::active.store(false);f::original_rate.store(0);f::local_rate.store(0);
 auto reset=[&]{
  if(patch.object){try{
   require_type(patch.object,session.fire_profile);
   if(value<uint64_t>(patch.object,"revision")==patch.revision&&java_string(ref(patch.object,"weaponUuid"))==patch.uuid){
    Address target=address(patch.object,"rpmMicros");if(read<int64_t>(target)==patch.written)safe_copy(reinterpret_cast<void*>(target),&patch.original,sizeof(patch.original));
   }
  }catch(...){}}
  patch={};
 };
 if(restore||!f::enabled||!updated){reset();return;}
 try{
  Address mc=minecraft(),local=ref(mc,"double"),current_world=world(mc);
  if(!local||!current_world||entity_world(local)!=current_world||screen_open(mc)||client_gui::detail::menu_open.load()||GetForegroundWindow()!=client_gui::detail::game_window){reset();return;}
  if(!session.fire_holder||fire_field.empty()){reset();return;}
  Address owner=mirror(session.fire_holder)+offset(session.fire_holder,fire_field.c_str());Address profile=oop(owner);require_type(profile,session.fire_profile);
  auto uuid=java_string(ref(profile,"weaponUuid"));auto weapon=java_string(ref(profile,"weaponId"));auto revision=value<uint64_t>(profile,"revision");
  if(uuid.empty()||weapon.empty()||weapon!=held_item(local)){reset();return;}
  // Multi-projectile, burst and charge weapons are outside this experiment.
  if(value<int>(profile,"pellets")!=1||value<int>(profile,"burstCount")!=1||value<int>(profile,"ammoPerShot")!=1||value<int>(profile,"ammoPerShotMax")!=1||value<int64_t>(profile,"windupNanos")!=0){reset();return;}
  if(patch.object!=profile||patch.revision!=revision||patch.uuid!=uuid){reset();int64_t original=value<int64_t>(profile,"rpmMicros");if(!f::scaled_rate(original,f::multiplier))return;patch={profile,uuid,revision,original,original};}
  Address target=address(profile,"rpmMicros");
  if(oop(owner)!=profile||value<uint64_t>(profile,"revision")!=revision||read<int64_t>(target)!=patch.written){reset();return;}
  int64_t desired=f::scaled_rate(patch.original,f::multiplier);if(!desired){reset();return;}
  if(desired!=patch.written&&!safe_copy(reinterpret_cast<void*>(target),&desired,sizeof(desired))){reset();return;}
  patch.written=desired;f::original_rate.store(patch.original);f::local_rate.store(desired);f::active.store(true);
 }catch(...){reset();}
}
