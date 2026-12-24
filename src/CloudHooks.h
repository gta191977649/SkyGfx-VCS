// The host still loads all five particle textures, updates CloudRotation
// and IndividualRotation with its normalized time step, and implements
// the original three buffered CSprite variants. Only the draw loop is absent.
class CClouds {
    using Colour=Clouds::Colour;
    using Point=TimeCycle::Direction;
    struct Sprite {
        Point screen;
        float xScale,yScale,reciprocal;
    };
    struct Highlight {
        Sprite sprite;
        Clouds::SunLight light;
    };
    void* rasters[5]{};
    Point camera{};
    Clouds::Weather weather{};
    Clouds::Projection scale{};
    float roll,rotation,individual;
    Point sunScreen{};
    bool sunProjected=false;

public:
    static bool GetProjection(Clouds::Projection& scale,bool cloudLayer=false) {
        const float width=float(Read<int>(0x2549958)),height=float(Read<int>(0x254995c));
        const float aspect=Call<float>(0x3b1d76);
        if(width<=0 || height<=0 || !(aspect>0) || !std::isfinite(aspect))
            return false;
        const float field=Read<float>(0xcb2844),adjusted=Read<float>(0xcb284c);
        if(!(field>0 && field<180 && adjusted>0 && adjusted<180)) return false;
        const float stock=Read<float>(0xb4b818);
        // Use the same camera mode as the host FOV setter (fast_fix2 0x7cca20).
        scale=cloudLayer
            ? Clouds::Projection::CloudScale(width,height,aspect,field,adjusted,stock,Call<bool>(0x3a6ade))
            : Clouds::Projection::ScreenScale(width,height,aspect,field,adjusted,stock);
        return scale.x>0 && scale.y>0 && std::isfinite(scale.x) && std::isfinite(scale.y);
    }
private:
    bool Initialise() {
        weather={Read<float>(0x2546e88),Read<float>(0x2546e8c),Read<float>(0x2546e84)};
        if(!weather.Valid() || !GetProjection(scale,true)) return false;
        for(int i=0;i<5;++i) {
            auto texture=Read<void*>(0x1da6778+sizeof(void*)*i);
            if(!texture || !(rasters[i]=Call<void*>(0x3ad609,texture))) return false;
        }
        camera=*Call<const Point*>(0x3adfdc,game+0x19a5f80);
        roll=Read<float>(0x1da6768);
        rotation=Read<float>(0x1da6760);
        individual=Clouds::GetRotation(Read<uint32_t>(0x1da6764),roll);
        // The corona cache may still contain the previous view. Reproject
        // its world point with the same matrix as the clouds, without
        // changing the host's corona coordinates or fade.
        const auto dir=*Call<const Point*>(0x3a954f);
        constexpr float distance=150.f; // fast_fix2 0x7c16da, original 0x7c168a
        Point world{camera.x+distance*dir.x,camera.y+distance*dir.y,camera.z+distance*dir.z};
        float sx,sy;
        sunProjected=Call<bool>(0x3ac9fc,&world,&sunScreen,&sx,&sy,true);
        return std::isfinite(roll) && std::isfinite(rotation);
    }

    static Colour GetColour(size_t address) {
        return {Read<BYTE>(address),Read<BYTE>(address+4),Read<BYTE>(address+8)};
    }
    bool Project(Point world,Sprite& s) const {
        float sx,sy;
        if(!Call<bool>(0x3ac9fc,&world,&s.screen,&sx,&sy,false)) return false;
        auto p=s.screen;
        if(!(p.z>0) || !std::isfinite(p.z) || !std::isfinite(p.x) || !std::isfinite(p.y))
            return false;
        // 0x39fc48 uses screen dimensions / depth without the PC sprite FOV multiplier.
        s.reciprocal=1.f/p.z;
        const auto extent=scale.SpriteScale(s.reciprocal);
        s.xScale=extent.x;
        s.yScale=extent.y;
        return true;
    }
    void RenderLowClouds() const {
        Colour c=GetColour(0x252e518).Scale(weather.LowCloudIntensity());
        if(!(c.r|c.g|c.b)) return;
        for(int type=0;type<3;++type) {
            Call(0x3b18e4,1,rasters[type]);
            for(int i=type;i<12;i+=3) {
                Point world{camera.x+800*Read<float>(0xcb2348+i*4),
                            camera.y+800*Read<float>(0xcb2378+i*4),
                            40+60*Read<float>(0xcb23a8+i*4)};
                Sprite s;
                if(Project(world,s))
                    Call(0x3ae216,s.screen.x,s.screen.y,s.screen.z,s.xScale*320,s.yScale*40,
                         c.r,c.g,c.b,short(255),s.reciprocal,roll,BYTE(255));
            }
            Call(0x3a3f5f);
        }
    }
    void RenderHighlights(const Highlight* list,int count) const {
        if(!count) return;
        Call(0x3b18e4,1,rasters[3]);
        for(int i=0;i<count;++i) {
            const auto& s=list[i].sprite;
            const auto& light=list[i].light;
            Call(0x3ac092,s.screen.x,s.screen.y,s.screen.z,s.xScale*30,s.yScale*30,
                 light.red,BYTE(0),BYTE(0),short(255),s.reciprocal,light.angle,BYTE(255));
        }
        Call(0x3a3f5f);
    }
    void RenderFluffyClouds() const {
        BYTE alpha=weather.FluffyCloudAlpha();
        if(!alpha) return;
        const auto top=GetColour(0x252e524),bottom=GetColour(0x252e530);
        float sn=std::sin(rotation),cs=std::cos(rotation);
        Highlight highlights[37];
        int count=0;
        Call(0x3b18e4,10,5); // SRCALPHA / INVSRCALPHA
        Call(0x3b18e4,11,6);
        Call(0x3b18e4,1,rasters[4]);
        for(int i=0;i<37;++i) {
            float x=2*Read<float>(0xcb23e0+i*4),y=2*Read<float>(0xcb2480+i*4);
            Point world{camera.x+cs*x+sn*y,camera.y+(sn*x-cs*y),40+40*Read<float>(0xcb2520+i*4)};
            Sprite s;
            if(!Project(world,s)) continue;
            auto p=s.screen;
            auto light=sunProjected
                ? Clouds::GetSunLight(weather,(p.x-sunScreen.x)*scale.x,(p.y-sunScreen.y)*scale.y,roll)
                : Clouds::SunLight{};
            if(light.blocked) game[0x1da6b64]=1; // Native corona 2 handles LOS and fading.
            // Keep each cloud's own distance and bearing across the additive pass.
            if(light.red) highlights[count++]={s,light};
            auto a=top.Illuminate(light.intensity),b=bottom.Illuminate(light.intensity);
            Call(0x3b1614,p.x,p.y,p.z,s.xScale*55,s.yScale*55,
                 a.r,a.g,a.b,b.r,b.g,b.b,0.f,-1.f,s.reciprocal,individual,alpha);
        }
        Call(0x3a3f5f);
        Call(0x3b18e4,10,2); // Restore ONE / ONE before highlights.
        Call(0x3b18e4,11,2);
        RenderHighlights(highlights,count);
    }
public:
    static bool ProjectCorona(BYTE* corona,BYTE* frame,float* sx,float* sy) {
        // The caller keeps the record in RCX and both extent pointers
        // in R8/R9. Its later depth bias must not resize the solar disk.
        auto* screen=reinterpret_cast<Point*>(frame+0x88);
        if(!Call<bool>(0x3ac9fc,corona,screen,sx,sy,true)) return false;
        const auto id=Field<unsigned>(corona,0xc);
        Clouds::Projection lens;
        if((id==1 || id==2) && sun && !pipeline.reflecting && visualStyle.Selected() &&
           FullPipeline() && screen->z>0 && GetProjection(lens)) {
            const auto extent=lens.SpriteScale(1.f/screen->z);
            *sx=extent.x;
            *sy=extent.y;
        }
        return true;
    }
    static void UpdatePosition(float increment) {
        // XMM0 already includes wind, camera heading and the normalized step.
        static Clouds::Drift drift;
        auto& angle=Field<float>(game,0x1da6760);
        if(visualStyle.Selected() && Read<int>(0xcaf9f0)==1 &&
           std::isfinite(angle) && std::isfinite(increment)) {
            angle=drift.Advance(angle,increment);
        } else {
            drift={};
            angle+=increment;
        }
    }
    static void Update(float increment) {
        // XMM0 is the wind and time increment calculated by the host.
        static Clouds::Rotation spin;
        auto& current=Field<uint32_t>(game,0x1da6764);
        if(visualStyle.Selected() && Read<int>(0xcaf9f0)==1) {
            float ticks=Call<float>(0x3a5157);
            const float wind=Read<float>(0x2546e90);
            if(std::isfinite(ticks) && ticks>=0 && std::isfinite(wind) && wind>=0) {
                current=spin.Advance(current,wind,ticks);
                return;
            }
        }
        spin={};
        current=uint32_t(int64_t(float(current)+increment));
    }
    static void Render() {
        // All outdoor paths join here, including daytime when stars are skipped.
        // The caller has already cleared SunBlockedByClouds and disabled depth.
        CClouds clouds;
        if(!pipeline.reflecting && visualStyle.Selected() && Read<int>(0xcaf9f0)==1 &&
           clouds.Initialise()) {
            void* raster=Call<void*>(0x3aee0a,0); // rw::GetRaster(0)
            clouds.RenderLowClouds();
            clouds.RenderFluffyClouds();
            Call(0x3b18e4,1,raster);
        }
        Call(0x3b18e4,12,0); // Displaced vertex alpha disable. Host restores depth and blend.
    }
};
