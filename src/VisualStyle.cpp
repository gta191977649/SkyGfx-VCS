#include "VisualStyle.h"
#include <cstring>

bool CVisualStyle::Attach(CCFOSelect& option,bool restored,ChangeFunc change) {
    if(native || !option.value || !option.change || !option.texts || option.count!=3 ||
       *option.value<Portable || *option.value>Desktop) return false;
    const char* keys[]={"FED_PSP","FED_PS2","FED_PC"};
    for(int i=0;i<3;i++) {
        if(!option.texts[i] || std::strcmp(keys[i],option.texts[i])) return false;
        names[i]=option.texts[i];
    }
    names[SkyGfx]="SGX_PS2";
    native=option.value;
    apply=option.change;
    current=restored ? int8_t(SkyGfx) : *native;
    if(restored) *native=Console;
    option.value=&current;
    option.displayed=option.saved=current;
    option.texts=names;
    option.count=4;
    option.category=option.name=nullptr;
    option.change=change;
    return true;
}

void CVisualStyle::Change(int8_t next) {
    if(!native || next<Portable || next>SkyGfx) return;
    const int8_t before=*native;
    current=next;
    *native=Selected() ? int8_t(Console) : current;
    // The original change handler also saves settings. Never call it
    // for a plugin-only switch between the two console styles.
    if(before!=*native) apply(before,*native);
}
