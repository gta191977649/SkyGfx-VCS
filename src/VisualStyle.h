#pragma once
#include <cstdint>

using ChangeFunc = void (*)(int8_t,int8_t);
struct CCFOSelect {
    int8_t* value;
    const char *category,*name;
    const char* const* texts;
    int8_t count,applyOnEnter,displayed,saved;
    ChangeFunc change;
    bool disableInGame;
};

// Only the menu sees the fourth row value. The engine and its settings
// serializer always see a valid native visual style.
class CVisualStyle {
public:
    enum : int8_t { Portable, Console, Desktop, SkyGfx };
    bool Attach(CCFOSelect&,bool,ChangeFunc);
    void Change(int8_t next);
    bool Selected() const { return current==SkyGfx; }
private:
    int8_t current=Console;
    int8_t* native=nullptr;
    ChangeFunc apply=nullptr;
    const char* names[4]{};
};
