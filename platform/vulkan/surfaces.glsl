// Integer tile selection and original palette indices mirror the shared CPU
// samplers. Only geometric distances use float, as does the Vulkan rasterizer.
layout(std430,binding=2) readonly buffer SurfaceData {uint surface[];};
uint surfaceHash(uint n){n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);}
bool waterColor(uint color,int height){return surface[288u+color]!=0u || (surface[2]==3u && color==120u && height==96);}
bool lavaColor(uint color){return surface[17696u+color]!=0u;}
float surfaceFade(float distance){float f=(1536.0-distance)/768.0;return f*f*(3.0-2.0*f)*65536.0;}
uint sheet(uint id,uint at){return texels[surface[8u+id]+at];}
bool edgePresent(int tile,int offset,uint seed){return surfaceHash(uint(tile)*0x517cc1b7u^uint(offset)*0x6c8e9cf5u^seed)%100u<62u;}
int surfaceEdge(uint color,int height,ivec2 texel,float distance,uint ceiling,bool water,bool lava){
    bool liquid=water || lava;
    uint base=surface[5];if(base==0u)return 0;
    vec2 point=vec2(texel)*2.0+1.0;ivec2 cell=ivec2(floor(point/128.0));uint seed=surface[1];
    if(!liquid){seed^=ceiling!=0u?0xa511e9b3u:0x63d83595u;
        if(distance>768.0 && float(surfaceHash(uint(texel.x)^uint(texel.y)*197u^seed)&65535u)>=surfaceFade(distance))return 0;}
    uint bucket=surfaceHash(uint(cell.x)*0x9e3779b9u^uint(cell.y)*0x85ebca6bu)&4095u;
    uint at=surface[base+surface[base]+bucket];float nearest2=1024.0,along=0.0,shore=0.0;
    while(at!=0xffffffffu){uint ref=base+surface[base+1u]+at*4u;at=surface[ref+1u];
        if(ivec2(surface[ref+2u],surface[ref+3u])!=cell)continue;
        uint line=base+surface[base+2u]+surface[ref]*8u;
        vec2 origin=vec2(uintBitsToFloat(surface[line]),uintBitsToFloat(surface[line+1u]));
        vec2 delta=vec2(uintBitsToFloat(surface[line+2u]),uintBitsToFloat(surface[line+3u]));
        vec2 relative=point-origin;uint side=delta.x*relative.y-delta.y*relative.x>0.0?1u:0u;
        uint sector=surface[line+6u+side],other=surface[line+6u+(side^1u)];if(sector==65535u)continue;
        uint s=base+surface[base+3u]+sector*4u;
        if(int(surface[s+ceiling])!=height || surface[s+2u+ceiling]!=color)continue;
        if(other!=65535u){uint o=base+surface[base+3u]+other*4u;
            if(int(surface[o+ceiling])==height && (ceiling!=0u?int(surface[o])<height:int(surface[o+1u])>height) &&
                (!liquid || (lava?lavaColor(surface[o+2u]):waterColor(surface[o+2u],height))))continue;}
        float t=dot(relative,delta)*uintBitsToFloat(surface[line+4u]);
        if(!liquid && (t<0.0 || t>1.0))continue;t=clamp(t,0.0,1.0);
        vec2 diff=relative-t*delta;float dist2=dot(diff,diff);
        if(dist2>=(liquid?nearest2:4096.0))continue;
        float a=dot(point,delta)*uintBitsToFloat(surface[line+5u]);
        float normal=(origin.y*delta.x-origin.x*delta.y)*uintBitsToFloat(surface[line+5u]);
        if(delta.x<0.0 || (delta.x==0.0 && delta.y<0.0)){a=-a;normal=-normal;}
        if(liquid){nearest2=dist2;along=a;shore=normal;continue;}
        int textureX=int(floor(a/2.0))+int(seed&63u),tile=int(floor(float(textureX)/64.0)),offset=int(floor(normal/2.0));
        if(!edgePresent(tile,offset,seed))continue;
        uint joins=(edgePresent(tile-1,offset,seed)?1u:0u)|(edgePresent(tile+1,offset,seed)?2u:0u);
        uint bank=0u; // One shared edge set, matching the CPU sampler.
        uint u=uint(textureX)&63u,v=uint(sqrt(dist2)/2.0);
        if(sheet(8u+ceiling,(bank*32u+v)*256u+joins*64u+u)!=0u)return 1;
    }
    if(!liquid || nearest2>=1024.0)return 0;
    if(lava){along=floor(along*256.0+.5)/256.0;shore=floor(shore*256.0+.5)/256.0;}
    int textureX=int(floor(along/2.0))+int(seed&63u),tile=int(floor(float(textureX)/64.0));
    uint variant=surfaceHash(uint(tile)*0x517cc1b7u^uint(int(floor(shore/2.0)))*0x6c8e9cf5u^seed)&15u;
    uint u=uint(textureX)&63u,v=uint(sqrt(nearest2)/2.0),phase=(surface[3]/6u+(seed&31u))&31u;
    uint value;
    if(lava){phase=(surface[3]/12u+(seed&15u))&15u;
        value=sheet(14u,(phase*16u+v)*512u+(variant&7u)*64u+u);}
    else value=sheet(12u,(phase*16u+v)*1024u+variant*64u+u);
    if(distance>768.0 && float(surfaceHash(uint(texel.x)*0x517cc1b7u^uint(texel.y)*0x6c8e9cf5u^seed)&65535u)>=surfaceFade(distance))return 0;
    return int(value);
}
uint glint(ivec2 t,uint cell,float distance){
    uint clock=surface[3]+(cell&127u),age=clock&127u;if(age>=48u)return 0u;
    uint random=surfaceHash(cell^(clock>>7)*0x27d4eb2du);if(random%3u!=0u)return 0u;
    uint phase=age/6u;if(phase>=4u)phase=7u-phase;
    ivec2 p=ivec2(4u+(random>>8)%24u,4u+(random>>16)%24u);
    ivec2 d=(t&31)-p+3;if(any(lessThan(d,ivec2(0))) || any(greaterThanEqual(d,ivec2(8))))return 0u;
    if(distance>768.0 && float(surfaceHash(uint(t.x)^uint(t.y)*131u)&65535u)>=(1536.0-distance)*65536.0/768.0)return 0u;
    return sheet(10u,uint(d.y)*32u+phase*8u+uint(d.x));
}
uint ripple(ivec2 t,float distance){
    uint cell=surfaceHash((uint(t.x)>>5)*0x517cc1b7u^(uint(t.y)>>5)*0x6c8e9cf5u^surface[1]^0x9e3779b9u);
    uint clock=surface[3]+(cell&255u),age=clock&255u;if(age>=72u)return 0u;
    uint random=surfaceHash(cell^(clock>>8)*0x165667b1u);if(random%3u==0u)return 0u;
    ivec2 p=ivec2(12u+(random>>8)%8u,12u+(random>>16)%8u),d=(t&31)-p+11;
    if(any(lessThan(d,ivec2(0))) || any(greaterThanEqual(d,ivec2(24))))return 0u;
    if((random&2u)!=0u)d.x=23-d.x;if((random&4u)!=0u)d.y=23-d.y;
    if(distance>768.0 && float(surfaceHash(uint(t.x)^uint(t.y)*197u)&65535u)>=(1536.0-distance)*65536.0/768.0)return 0u;
    return sheet(11u,(age/6u*24u+uint(d.y))*192u+((random>>24)&7u)*24u+uint(d.x));
}
uint surfaceColor(uint color,uint ceiling,int height,vec2 world,float distance,inout uint code){
    if(surface[0]==0u)return color;
    code|=65536u;
    bool water=ceiling==0u && waterColor(color,height);
    bool inRange=distance>=0.0 && distance<1536.0 && all(greaterThan(world,vec2(-65536.0))) && all(lessThan(world,vec2(65536.0)));
    ivec2 t=ivec2(floor(world/2.0));
    if(ceiling==0u && lavaColor(color)){
        if((surface[0]&1u)!=0u && inRange && (distance<=768.0 || float(surfaceHash(uint(t.x)^uint(t.y)*197u^surface[1])&65535u)<surfaceFade(distance))){
            uint ink=uint(surfaceEdge(color,height,t,distance,0u,false,true));
            if(ink==0u){uint cell=surfaceHash((uint(t.x)>>5)*0x517cc1b7u^(uint(t.y)>>5)*0x6c8e9cf5u^surface[1]);
                uint phase=(surface[3]/12u+((cell>>16)&31u))&31u;
                ivec2 p=(t&31)+ivec2((cell>>8)%9u,(cell>>24)%9u)-4;
                if(cell%3u!=0u && phase<16u && all(greaterThanEqual(p,ivec2(0))) && all(lessThan(p,ivec2(32))))
                    ink=sheet(13u,(phase*32u+uint(p.y))*128u+((cell>>5)&3u)*32u+uint(p.x));}
            if(ink!=0u)return surface[17952u+(ink-1u)*256u+color];
        }
        if((surface[0]&2u)!=0u)code|=131072u;
        return color;
    }
    if(water){
        if((surface[0]&2u)==0u)return color;
        if((surface[0]&1u)!=0u && inRange){
            uint cell=surfaceHash((uint(t.x)>>5)*0x9e3779b9u^(uint(t.y)>>5)*0x85ebca6bu^surface[1]),ink;
            if((cell&256u)==0u){
                ink=glint(t,cell,distance);if(ink!=0u)return ink==3u?color:surface[(ink==2u?800u:544u)+color];
                ink=ripple(t,distance);if(ink!=0u)return ink==3u?color:surface[(ink==1u?1056u:800u)+color];}
            ink=uint(surfaceEdge(color,height,t,distance,0u,true,false));
            if(ink!=0u)return ink==3u?color:surface[(ink==2u?800u:1056u)+color];
        }
        code|=131072u;return color;
    }
    if((surface[0]&1u)==0u || !inRange || color==0u)return color;
    if(surfaceEdge(color,height,t,distance,ceiling,false,false)!=0)return surface[32u+color];
    uint cell=((uint(t.y)>>7)&63u)*64u+((uint(t.x)>>7)&63u),tile=surface[1312u+ceiling*4096u+cell],bank=surface[9504u+ceiling*4096u+cell];
    uint x=uint(t.x)&127u,y=uint(t.y)&127u;
    if(sheet(bank,(tile/4u*128u+y)*512u+tile%4u*128u+x)==0u)return color;
    if(distance<=768.0)return surface[32u+color];
    uint at=surface[4]+(bank*16384u+y*128u+x)*2u,threshold=texels[at]|(texels[at+1u]<<8);
    return float(threshold)<floor(surfaceFade(distance))?surface[32u+color]:color;
}
