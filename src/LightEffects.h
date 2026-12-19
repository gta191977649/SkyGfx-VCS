#pragma once
#include <array>

// Optional local matches generated from the player's two sets of map data.
// A different model, local position, type, radius or colour is left alone.
class CLightEffects {
    struct Effect {
        float pos[3];
        BYTE rgb[3],alpha,type,padding[11];
        float radius;
        BYTE other[32];
    };
    static_assert(sizeof(Effect)==0x40 && offsetof(Effect,radius)==0x1c);
    struct Entry {
        int model;
        float pos[3],radius;
        unsigned from,to;
        Effect copy;
        bool seen;
    };
    std::array<Entry,32> entries{};
    size_t count=0;
public:
    void Load() {
        char path[MAX_PATH]{};
        if(!vcs_plugin_path_join(path,sizeof path,files.dir,"SkyGfx.lights")) return;
        FILE* input=fopen(path,"r");
        if(!input) return;
        count=0;
        char line[256];
        while(count<entries.size() && fgets(line,sizeof line,input)) {
            Entry e{};
            if(sscanf(line,"%d %f %f %f %f %x %x",&e.model,&e.pos[0],&e.pos[1],&e.pos[2],
                      &e.radius,&e.from,&e.to)!=7 || e.from>0xffffff || e.to>0xffffff) continue;
            entries[count++]=e;
        }
        fclose(input);
        Log("Loaded %zu matched map light colours.",count);
    }
    void* Get(int model,void* source) {
        if(!count || !source) return source;
        auto fx=static_cast<Effect*>(source);
        if(fx->type) return source;
        for(size_t i=0;i<count;i++) {
            auto& e=entries[i];
            if(e.model!=model || e.radius!=fx->radius || memcmp(e.pos,fx->pos,sizeof e.pos)) continue;
            if(e.from!=unsigned(fx->rgb[0]<<16 | fx->rgb[1]<<8 | fx->rgb[2])) continue;
            e.copy=*fx;
            for(int j=0;j<3;j++) e.copy.rgb[j]=BYTE(e.to>>(16-8*j));
            if(!e.seen) Log("Matched light on model %d, %06x to %06x",model,e.from,e.to);
            e.seen=true;
            return &e.copy;
        }
        return source;
    }
};
