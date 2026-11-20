// Чтение предмета в руке из снапшота игры (из game.cpp).
// Зависит от хелперов проекта: read<T>, oop, klass, require_type, java_string, safe_copy.
// Смещения — под сборку клиента RustMe от 2026-11-20, см. README.

// Ключи NBT сравниваем побайтово: имя предмета читается каждый кадр для каждой сущности,
// и лишние выделения памяти тут не нужны.
bool key_is(Address name,const char* text,unsigned length) {
    if(!name||klass(name)!=session.string_class)return false;
    if(read<unsigned char>(name+0x10))return false;
    Address bytes=oop(name+0x14);
    if(read<uint32_t>(bytes+12)!=length)return false;
    for(unsigned i=0;i<length;++i)if(read<unsigned char>(bytes+16+i)!=static_cast<unsigned char>(text[i]))return false;
    return true;
}

// Предмет в руке: ItemStack лежит в самой сущности, а рустовый тип и патроны — в его NBT.
// Ванильное описание предмета для всех рустовых вещей одно и то же, поэтому идёт только NBT.
void read_held_item(Address object,Entity& entity) {
    Address stack=oop(object+0x2D0);
    if(!stack)return;
    require_type(stack,session.item_stack);
    Address compound=oop(stack+0x24);
    if(!compound)return;
    require_type(compound,session.nbt_compound);
    Address map=oop(compound+0xC);
    require_type(map,session.nbt_map);
    Address keys=oop(map+0x28),values=oop(map+0x2C);
    if(!keys||!values)return;
    unsigned length=read<uint32_t>(keys+12);
    if(length!=read<uint32_t>(values+12)||length>4096)return;
    for(unsigned i=0;i<length&&(entity.item.empty()||entity.ammo<0);++i) {
        Address key=static_cast<Address>(read<uint32_t>(keys+16+i*4))<<session.oop_shift;
        if(!key)continue;
        Address value=static_cast<Address>(read<uint32_t>(values+16+i*4))<<session.oop_shift;
        if(!value)continue;
        if(entity.item.empty()&&key_is(key,"element_name",12)) {
            if(klass(value)!=session.nbt_string)continue;
            Address text=oop(value+0xC);
            if(text)entity.item=java_string(text);
        } else if(entity.ammo<0&&key_is(key,"ammo",4)) {
            if(klass(value)!=session.nbt_int)continue;
            int ammo=read<int>(value+0xC);
            if(ammo>=0&&ammo<10000)entity.ammo=ammo;
        }
    }
}

