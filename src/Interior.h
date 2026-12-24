#pragma once

// The map places a room and its fittings at the same transform. The sector
// list can reverse the two, so the shadow decals blend against the clear
// colour and then occlude the tiles. Resolve pairs from the map's swap
// groups and keep the original alpha and depth rules for both atomics.
class CInterior {
    struct Swap {
        int group,model,state;
        char dummy[64];
    };
    std::vector<std::pair<int,int>> pairs;
public:
    void ReadGroups(FILE* file) {
        pairs.clear();
        char line[512];
        Swap last{};
        while(fgets(line,sizeof line,file)) {
            Swap row{};
            if(sscanf(line,"%d, %*d, %63[^,], %d, %*[^,], %d",
                      &row.group,row.dummy,&row.model,&row.state)!=4) continue;
            // Paired interior placeholders have a common name and an 'a' suffix.
            const size_t n=strlen(last.dummy);
            if(n && row.group==last.group && row.state==last.state &&
               row.model!=last.model && strlen(row.dummy)==n+1 &&
               row.dummy[n]=='a' && !memcmp(row.dummy,last.dummy,n)) {
                auto pair=std::make_pair(last.model,row.model);
                if(std::find(pairs.begin(),pairs.end(),pair)==pairs.end()) pairs.push_back(pair);
            }
            last=row;
        }
    }
    void Load() {
        char path[MAX_PATH]{};
        if(!vcs_plugin_path_join(path,sizeof path,files.dir,"..\\Data\\maps\\swapgrp.ide")) return;
        FILE* file=fopen(path,"r");
        if(!file) return;
        ReadGroups(file);
        fclose(file);
    }
    template<class Submit> void Render(BYTE** list,int count,Submit submit) const {
        for(int i=0;i<count;i++) {
            auto prop=list[i];
            if(!prop || (prop[0x60]&7)!=1) continue;
            const int id=Field<short>(prop,0x6c);
            for(auto pair:pairs) {
                if(id!=pair.second) continue;
                for(int k=i+1;k<count;k++) {
                    auto room=list[k];
                    if(!room || (room[0x60]&7)!=1 || Field<short>(room,0x6c)!=pair.first) continue;
                    bool same=true;
                    for(int axis=0;axis<4;axis++)
                        if(memcmp(prop+8+16*axis,room+8+16*axis,12)) same=false;
                    if(!same) continue;
                    std::swap(list[i],list[k]);
                    submit();
                    std::swap(list[i],list[k]);
                    return;
                }
            }
        }
        submit();
    }
} interiors;
