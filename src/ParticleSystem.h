#pragma once
#include "Game.h"

// The first 90 definitions share their order and field widths with the
// 0x84-byte records in GAME.DTZ. Only import value fields. Neither runtime's
// linked lists, nor the host's additional rotation parameters, are portable.
class CParticleSystemMgr {
    struct Definition {
        uint32_t type;
        char name[20];
        float rangeSquared, radius, expansion;
        BYTE fadeToWind[88];
    };
    struct System {
        uint32_t type;
        char name[20];
        float rangeSquared, radius, expansion;
        BYTE rotation[16];
        BYTE fadeToWind[88];
        BYTE padding[4];
        void** rasters;
        void* particles;
    };
    static_assert(sizeof(Definition)==124 && sizeof(System)==160);
    static_assert(offsetof(System,fadeToWind)==52 && offsetof(System,rasters)==144);
    static constexpr int count=90;
    static constexpr int smoke=20, splash=44, spark=2, drop=78, balloon=79, flash=80;
    Definition reference[count]{},saved[count]{};
    void** previous[3]{};
    void* frames[4]{};
    bool loaded=false,active=false;

    static System* Systems() { return reinterpret_cast<System*>(game+0x24ea390); }
    static void CopyValues(System& dst,const Definition& src) {
        dst.rangeSquared=src.rangeSquared;
        dst.radius=src.radius;
        dst.expansion=src.expansion;
        memcpy(dst.fadeToWind,src.fadeToWind,sizeof dst.fadeToWind);
    }
    static bool Ready(const System* table) {
        return table[smoke].rasters==reinterpret_cast<void**>(game+0x24d4788) &&
               table[splash].rasters==reinterpret_cast<void**>(game+0x24d4528) &&
               table[spark].rasters==reinterpret_cast<void**>(game+0x24d49d0) &&
               table[smoke].rasters[4] && table[splash].rasters[3] && *table[spark].rasters;
    }
public:
    void Initialise() {
        char path[MAX_PATH]{};
        if(!vcs_plugin_path_join(path,sizeof path,files.dir,"SkyGfx.particles")) return;
        FILE* f=fopen(path,"rb");
        if(!f) return;
        const bool complete=fread(reference,1,sizeof reference,f)==sizeof reference &&
                            fgetc(f)==EOF && !ferror(f);
        fclose(f);
        // Only accept the verified SLUS_215.90 value table. In particular,
        // arbitrary animation indices could exceed a native raster array.
        uint64_t hash=14695981039346656037ULL;
        for(auto& entry:reference)
            for(size_t i=0;i<sizeof entry;++i)
                hash=(hash^reinterpret_cast<const BYTE*>(&entry)[i])*1099511628211ULL;
        loaded=complete && hash==0x9d9da746bf6c1da6ULL;
        if(!loaded) Log("Unrecognized SkyGfx.particles. Keeping native particle systems.");
    }
    void Update(bool selected) {
        if(!loaded) return;
        System* table=Systems();
        // A level restart rebuilds the native table, including its raster slots.
        if(active && table[flash].rasters!=frames) active=false;
        if(selected==active || !Ready(table)) return;
        if(!selected) {
            for(int i=0;i<count;++i) CopyValues(table[i],saved[i]);
            table[drop].rasters=previous[0];
            table[balloon].rasters=previous[1];
            table[flash].rasters=previous[2];
            active=false;
            Log("Restored native particle systems.");
            return;
        }
        for(int i=0;i<count;++i)
            if(table[i].type!=reference[i].type ||
               strncmp(table[i].name,reference[i].name,sizeof table[i].name)) return;
        auto halo=Read<void*>(0x1da6b10+8);
        auto ring=Read<void*>(0x1da6b10+6*8);
        if(!halo || !ring) return;
        // CParticle::Initialise, EE 0x1e81c8. The fourth flash slot is
        // untextured. Never index past the host's single spark slot.
        frames[0]=*table[spark].rasters;
        frames[1]=Call<void*>(0x3ad609,halo);
        frames[2]=Call<void*>(0x3ad609,ring);
        if(!frames[1] || !frames[2]) return;
        previous[0]=table[drop].rasters;
        previous[1]=table[balloon].rasters;
        previous[2]=table[flash].rasters;
        table[drop].rasters=table[smoke].rasters+4;
        table[balloon].rasters=table[splash].rasters;
        table[flash].rasters=frames;
        for(int i=0;i<count;++i) {
            const auto& s=table[i];
            auto& old=saved[i];
            old.rangeSquared=s.rangeSquared;
            old.radius=s.radius;
            old.expansion=s.expansion;
            memcpy(old.fadeToWind,s.fadeToWind,sizeof old.fadeToWind);
            CopyValues(table[i],reference[i]);
        }
        active=true;
        Log("Applied 90 particle systems from SkyGfx.particles.");
    }
};
