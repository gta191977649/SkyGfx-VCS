// The three screen bands in CWeather::AddRain each get an independent
// fractional count. No ground splash or unrelated particle is intercepted.
namespace RainHooks {
constexpr int rainDrop=0x55;
bool Active() {
    return visualStyle.Selected() && Read<int>(0xcaf9f0)==1 && !pipeline.reflecting;
}
template<int Band>
void AddRain(BYTE* frame,void*,void*,void* entity,float size,int rotationSpeed,
             int rotation,int variant,int lifetime) {
    static Rain::Emission emission;
    auto* origin=reinterpret_cast<Rain::Point*>(frame+0x68);
    auto velocity=Field<Rain::Point>(frame,0x98);
    int count=1;
    if(Active()) {
        count=emission.Advance(Call<float>(0x3a5157));
        velocity.y*=Read<int>(0x254995c)/448.f;
    } else {
        emission={};
    }
    for(int n=0;n<count;n++)
        Call<void*>(0x3aa3e6,rainDrop,origin,&velocity,entity,size,rotationSpeed,rotation,variant,lifetime);
}

void RenderParticle(BYTE* frame,float y,float halfWidth,float halfHeight,
                    const BYTE* colour,short intensity,BYTE alpha) {
    float x=*Field<float*>(frame,0xa8);
    if(Field<int>(frame,0x44)==rainDrop && Active()) {
        halfWidth*=Read<int>(0x2549958)/640.f;
        halfHeight*=Read<int>(0x254995c)/448.f;
        // Host 0x848c94 uses x + halfHeight for the right edge.
        // Reconstruct x +/- halfWidth as in EE 0x3a2ac0.
        x+=halfWidth-halfHeight;
        halfWidth=2*halfWidth-halfHeight;
    }
    Call(0x3a7bff,x,y,halfWidth,halfHeight,colour,intensity,alpha);
}

void* TransformRainStreaks() {
    auto* vertices=reinterpret_cast<Rain::Vertex*>(game+0x24f29f0);
    const int count=Read<int>(0x24ef1e8);
    if(Active() &&
       count>0 && count<=35*5 && count%5==0 && Read<int>(0x24ef1ec)==count/5*12) {
        const auto eye=*Call<const Rain::Point*>(0x3adfdc,game+0x19a5f80);
        for(int i=0;i<count;i+=5) Rain::SetStreak(vertices+i,eye);
    }
    return Call<void*>(0x3a635e,vertices,count,nullptr,1);
}

}
