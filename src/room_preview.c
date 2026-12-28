#include "ssa/room_preview.h"
#include "preview_digest.h"
#include <stdlib.h>
#include <string.h>

static unsigned u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static int s16(const uint8_t *p){unsigned n=u16(p);return n<32768?(int)n:(int)n-65536;}
static uint32_t u32(const uint8_t *p){return u16(p)|(uint32_t)u16(p+2)<<16;}
static int span(size_t size,size_t at,size_t n){return at<=size && n<=size-at;}
static uint32_t crc(const uint8_t *p,size_t n){uint32_t c=~0u;size_t i;unsigned j;
    for(i=0;i<n;++i){c^=p[i];for(j=0;j<8;++j)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}return ~c;}
static uint32_t rotr(uint32_t x,unsigned n){return (x>>n)|(x<<(32-n));}
static void sha256(const uint8_t *p,size_t n,uint8_t digest[32]){
    static const uint32_t k[64]={
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    uint32_t state[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    size_t blocks=(n+9+63)/64,b;unsigned i;
    for(b=0;b<blocks;++b){uint32_t w[64],a,c,d,e,f,g,h,t,x,y,bb;uint8_t bytes[64]={0};
        for(i=0;i<64;++i){size_t pos=b*64+i;if(pos<n)bytes[i]=p[pos];else if(pos==n)bytes[i]=128;}
        if(b==blocks-1)for(i=0;i<8;++i)bytes[63-i]=(uint8_t)(((uint64_t)n*8)>>(i*8));
        for(i=0;i<16;++i)w[i]=(uint32_t)bytes[4*i]<<24|(uint32_t)bytes[4*i+1]<<16|(uint32_t)bytes[4*i+2]<<8|bytes[4*i+3];
        for(i=16;i<64;++i){x=w[i-15];y=w[i-2];w[i]=w[i-16]+(rotr(x,7)^rotr(x,18)^(x>>3))+w[i-7]+(rotr(y,17)^rotr(y,19)^(y>>10));}
        a=state[0];bb=state[1];c=state[2];d=state[3];e=state[4];f=state[5];g=state[6];h=state[7];
        for(i=0;i<64;++i){t=h+(rotr(e,6)^rotr(e,11)^rotr(e,25))+((e&f)^(~e&g))+k[i]+w[i];
            x=(rotr(a,2)^rotr(a,13)^rotr(a,22))+((a&bb)^(a&c)^(bb&c));h=g;g=f;f=e;e=d+t;d=c;c=bb;bb=a;a=t+x;}
        state[0]+=a;state[1]+=bb;state[2]+=c;state[3]+=d;state[4]+=e;state[5]+=f;state[6]+=g;state[7]+=h;
    }
    for(i=0;i<32;++i)digest[i]=(uint8_t)(state[i/4]>>(24-8*(i%4)));
}
typedef struct Entry {const uint8_t *p;size_t size,offset;uint32_t crc;} Entry;
uint32_t ssa_preview_crc32(const uint8_t *p,size_t n){return crc(p,n);}
void ssa_preview_sha256(const uint8_t *p,size_t n,uint8_t digest[32]){sha256(p,n,digest);}
/* Three canonical stored entries, no extraction, ZIP64, encryption, extra fields,
 * duplicate names, data descriptors, comments or hidden trailing payloads. */
static int archive(const uint8_t *p,size_t n,Entry *e,unsigned count){
    static const char *names[]={"map.wod","preview.json","scene.bin","starts.bin"};
    size_t at=0,central;unsigned i;
    if(!p || n<22 || n>8u*1024u*1024u)return 0;
    for(i=0;i<count;++i){size_t len=strlen(names[i]),bytes;
        if(!span(n,at,30+len) || u32(p+at)!=0x04034b50 || u16(p+at+6) || u16(p+at+8) ||
           u16(p+at+26)!=len || u16(p+at+28) || memcmp(p+at+30,names[i],len))return 0;
        bytes=u32(p+at+18);if(bytes!=u32(p+at+22) || !span(n,at+30+len,bytes))return 0;
        e[i]=(Entry){p+at+30+len,bytes,at,u32(p+at+14)};
        if(crc(e[i].p,bytes)!=e[i].crc)return 0;
        at+=30+len+bytes;
    }
    central=at;
    for(i=0;i<count;++i){size_t len=strlen(names[i]);
        if(!span(n,at,46+len) || u32(p+at)!=0x02014b50 || u16(p+at+8) || u16(p+at+10) ||
           u32(p+at+16)!=e[i].crc || u32(p+at+20)!=e[i].size || u32(p+at+24)!=e[i].size ||
           u16(p+at+28)!=len || u16(p+at+30) || u16(p+at+32) || u16(p+at+34) ||
           ((u32(p+at+38)>>16)&0170000)!=0100000 || u32(p+at+42)!=e[i].offset ||
           memcmp(p+at+46,names[i],len))return 0;
        at+=46+len;
    }
    return span(n,at,22) && n==at+22 && u32(p+at)==0x06054b50 && !u16(p+at+4) && !u16(p+at+6) &&
        u16(p+at+8)==count && u16(p+at+10)==count && u32(p+at+12)==at-central && u32(p+at+16)==central && !u16(p+at+20);
}
static int geometry(const SsaMapAssets *m,const SsaSpawnMarker *start){
    unsigned n=m->vertex_count,i,j;const uint8_t *s,*node,*block;
    if(n<4 || n>64 || m->thing_count || m->sector_count!=1 || m->node_count!=1 || m->leaf_count!=2 ||
       m->line_count!=n || m->side_count!=n || m->segment_count!=n || !m->texture_count || m->texture_count>64 ||
       !m->blockmap || !m->reject)return 0;
    s=m->data+m->sectors;node=m->data+m->nodes;block=m->data+m->blockmap;
    if(s16(s)<-2048 || s16(s)>2048 || s16(s+2)-s16(s)<128 || s16(s+2)-s16(s)>4096 ||
       !s[10] || s[10]==35 || s[10]==255 || !s[11] || u16(s+4) || u16(s+6) ||
       u16(s+8)!=2 || u16(s+16) || u16(s+18) || u16(m->data+m->reject))return 0;
    if(!span(m->size,u32(s+12),4) || u16(m->data+u32(s+12)) || u16(m->data+u32(s+12)+2)!=1)return 0;
    if(s16(node)!=s16(m->data+m->vertices) || s16(node+2)!=s16(m->data+m->vertices+2) ||
       s16(node+4)!=s16(m->data+m->vertices+8)-s16(node) ||
       s16(node+6)!=s16(m->data+m->vertices+10)-s16(node+2) || u16(node+28) || u16(node+30))return 0;
    if(u16(node+24)!=0x8001 || u16(node+26)!=0x8000)return 0;
    if(u16(m->data+m->leaves)!=2 || u16(m->data+m->leaves+2)!=0 ||
       u16(m->data+m->leaves+8)!=n-2 || u16(m->data+m->leaves+10)!=2)return 0;
    for(i=0;i<n;++i){const uint8_t *a=m->data+m->vertices+i*4,*b=m->data+m->vertices+((i+1)%n)*4;
        const uint8_t *l=m->data+m->lines+i*40,*sd=m->data+m->sides+i*12,*seg=m->data+m->segments+i*16;
        int x=s16(a),y=s16(a+2),dx=s16(b)-x,dy=s16(b+2)-y;int64_t cross;
        if(x< -8192 || x>8192 || y< -8192 || y>8192 || (!dx && !dy) || dx< -4096 || dx>4096 || dy< -4096 || dy>4096 ||
           u16(l)!=i || u16(l+2)!=(i+1)%n || u16(l+8)!=i || u16(l+10)!=65535 || u16(l+12) || u16(l+14)!=65535 ||
           u16(l+26)!=1 || u16(l+36) || u16(l+38) || u16(sd+4)!=65535 || u16(sd+6)>=m->texture_count ||
           u16(sd+8)!=65535 || u16(sd+10) || u16(seg)!=i || u16(seg+2)!=(i+1)%n || u16(seg+4)!=i || u16(seg+8))return 0;
        cross=(int64_t)dx*(start->y-y)-(int64_t)dy*(start->x-x);
        if(cross>=0 || cross*cross<INT64_C(2304)*((int64_t)dx*dx+(int64_t)dy*dy))return 0;
        for(j=0;j<n;++j)if(j!=i && j!=(i+1)%n){const uint8_t *v=m->data+m->vertices+j*4;
            if((int64_t)dx*(s16(v+2)-y)-(int64_t)dy*(s16(v)-x)>=0)return 0;}
        if(x-s16(block)<128 || y-s16(block+2)<128 || (int64_t)s16(block)+(int64_t)u16(block+4)*128-x<128 ||
           (int64_t)s16(block+2)+(int64_t)u16(block+6)*128-y<128)return 0;
    }
    /* Every cell must conservatively include every edge, as this profile emits. */
    for(i=0;i<u16(block+4)*u16(block+6);++i){const uint8_t *list=block+u16(block+8+i*2)*2;
        size_t off=(size_t)(list-m->data);if(!span(m->size,off,(n+2)*2))return 0;
        if(u16(list) || u16(list+2+n*2)!=65535)return 0;
        for(j=0;j<n;++j)if(u16(list+2+j*2)!=j)return 0;
    }
    return 1;
}
#include "map_preview_geometry.inc"
#include "map_preview_objects.inc"
#include "map_preview_gameplay.inc"
void ssa_room_preview_free(SsaRoomPreview *r){if(r){unsigned i;for(i=0;i<SSA_ACTOR_STATIC_LIMIT;++i){unsigned j;SsaActorResource *a=&r->decorations[i];free(r->images[i].pixels);
        if(a->images)for(j=0;j<a->count;++j)free(a->images[j].pixels);free(a->images);}ssa_map_assets_free(&r->map);ssa_texture_assets_free(&r->textures);memset(r,0,sizeof(*r));}}
static int load_preview(SsaRoomPreview *out,const void *data,size_t size,unsigned arena){
    static const char profile[]="{\"format\":\"ssa.room-preview\",\"version\":1}\n";
    static const char map_profile[]="{\"format\":\"ssa.map-preview\",\"version\":1}\n";
    static const char sprite_profile[]="{\"format\":\"ssa.map-preview\",\"version\":2}\n";
    static const char fence_profile[]="{\"format\":\"ssa.map-preview\",\"version\":3}\n";
    SsaRoomPreview *r;Entry e[4];uint8_t hash[32];const uint8_t *scene;size_t at;unsigned count,i,m,x,y;int multi,sprites,fences,gameplay;
    if(!out || out->loaded || out->map.data || out->textures.loaded || !archive(data,size,e,arena?4:3) ||
       e[2].size<564)return -1;
    gameplay=e[1].size==sizeof(fence_profile)-1 && !memcmp(e[1].p,"{\"format\":\"ssa.map-preview\",\"version\":4}\n",sizeof(fence_profile)-1);
    fences=e[1].size==sizeof(fence_profile)-1 && !memcmp(e[1].p,fence_profile,sizeof(fence_profile)-1);
    if(gameplay)fences=(u16(e[2].p+50)&2)!=0;
    sprites=(gameplay && (u16(e[2].p+50)&1)) || (fences && u16(e[2].p+50)==1) || (e[1].size==sizeof(sprite_profile)-1 && !memcmp(e[1].p,sprite_profile,sizeof(sprite_profile)-1));
    multi=gameplay || fences || sprites || (e[1].size==sizeof(map_profile)-1 && !memcmp(e[1].p,map_profile,sizeof(map_profile)-1));
    if(!multi && (e[1].size!=sizeof(profile)-1 || memcmp(e[1].p,profile,sizeof(profile)-1)))return -1;
    scene=e[2].p;sha256(e[0].p,e[0].size,hash);
    if(memcmp(scene,gameplay?"SSAMAP04":fences?"SSAMAP03":sprites?"SSAMAP02":multi?"SSAMAP01":"SSAROOM1",8) || memcmp(hash,scene+8,32) || u16(scene+46) || (u16(scene+50)&~(gameplay?11191u:fences?1u:0u)))return -1;
    count=u16(scene+48);if(!count || count>64)return -1;
    /* Admission owns a large decoded workspace; keep it off the caller stack. */
    r=calloc(1,sizeof(*r));if(!r)return -1;
    r->start.x=(int16_t)s16(scene+40);r->start.y=(int16_t)s16(scene+42);r->heading=(uint16_t)u16(scene+44);r->start.heading=r->heading>>8;
    for(i=0;i<256;++i){r->palette[i]=(uint16_t)u16(scene+52+i*2);if(r->palette[i]>32767)goto fail;}
    if(!ssa_map_assets_load_wod(&r->map,e[0].p,e[0].size))goto fail;
    r->map.sector_tree=(uint16_t)(gameplay && (u16(scene+50)&8192));
    if(r->map.sector_tree && !(u16(scene+50)&32))goto fail;
    r->map.wide_coordinates=(uint16_t)(gameplay && (u16(scene+50)&256));
    if(r->map.wide_coordinates && !r->map.sector_tree)goto fail;
    /* Tree indexing preserves the former geometry budget at either scale. */
    if(r->map.size>(r->map.wide_coordinates?1048576u:262140u)+
                   (r->map.sector_tree?32u*r->map.node_count:0u))goto fail;
    r->map.masked_portals=(uint16_t)fences;
    if(!(multi?geometry_map(&r->map,&r->start,gameplay,gameplay && (u16(scene+50)&32)):geometry(&r->map,&r->start)) || r->map.texture_count!=count)goto fail;
    if(r->map.sector_tree && !ssa_map_assets_sector_bounds(&r->map))goto fail;
    if(!multi)r->start.z=(int16_t)s16(r->map.data+r->map.sectors);
    r->textures.families[0].mip_indices=calloc(count,sizeof(*r->textures.families[0].mip_indices));
    if(!r->textures.families[0].mip_indices)goto fail;
    for(m=0;m<3;++m){SsaTextureArchive *a=&r->textures.families[0].archives[m];
        a->count=(uint16_t)count;a->images=calloc(count,sizeof(*a->images));if(!a->images)goto fail;}
    at=564;
    for(i=0;i<count;++i){unsigned w,h,j;size_t bytes;const uint8_t *desc=r->map.data+r->map.textures+i*16;
        if(!span(e[2].size,at,16))goto fail;
        w=u16(scene+at+8);h=u16(scene+at+10);bytes=(size_t)w*h;
        if((w!=32 && w!=64 && w!=128 && !(r->map.wide_coordinates && (w==256 || w==512))) ||
           (h!=32 && h!=64 && h!=128 && !(r->map.wide_coordinates && (h==256 || h==512))) ||
           u32(scene+at+12)!=bytes || !span(e[2].size,at+16,bytes) || memcmp(desc,scene+at,12))goto fail;
        if(!scene[at] || u32(desc+12))goto fail;
        for(j=0;j<8;++j){unsigned c=scene[at+j];
            if(c && !((c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_'))goto fail;
            if(!c && j<7 && scene[at+j+1])goto fail;}
        for(j=0;j<i;++j)if(!memcmp(scene+at,r->map.data+r->map.textures+j*16,8))goto fail;
        for(m=0;m<3;++m){SsaTextureImage *im=&r->textures.families[0].archives[m].images[i];
            memcpy(im->name,scene+at,8);im->width=(uint16_t)(w>>m);im->height=(uint16_t)(h>>m);
            im->pixels=malloc((size_t)im->width*im->height);if(!im->pixels)goto fail;
            for(x=0;x<im->width;++x)for(y=0;y<im->height;++y)im->pixels[(size_t)x*im->height+y]=scene[at+16+(size_t)(x<<m)*h+(y<<m)];
            r->textures.families[0].mip_indices[i][m]=(uint16_t)i;
        }
        at+=16+bytes;
    }
    if(gameplay && (u16(scene+50)&2048)){
        if(!sprites || !r->map.sector_tree || !preview_decorations(r,scene,e[2].size,&at))goto fail;
    }else if(sprites && !preview_objects(r,scene,e[2].size,&at))goto fail;
    if(gameplay && !preview_gameplay(r,scene,e[2].size,&at))goto fail;
    if(gameplay && ((u16(scene+50)&4)!=0)!=(r->gameplay.mover_count!=0))goto fail;
    if(gameplay && ((u16(scene+50)&512)!=0)!=(r->gameplay.event_count!=0))goto fail;
    if(gameplay && ((u16(scene+50)&128)!=0)!=(r->gameplay.teleport_count!=0))goto fail;
    if(gameplay && ((u16(scene+50)&16)!=0)!=(r->gameplay.switch_count!=0))goto fail;
    /* An omitted custom panorama uses the already-loaded original sky. */
    if(gameplay && (u16(scene+50)&32)){
        unsigned water[256]={0},dry[256]={0};
        if(!span(e[2].size,at,12+r->map.sector_count) || memcmp(scene+at,"SSAARCH1",8) ||
           u16(scene+at+8)!=r->map.sector_count || u16(scene+at+10))goto fail;
        at+=12;r->gameplay.architecture=1;
        for(i=0;i<r->map.sector_count;++i){unsigned type=scene[at+i],color=r->map.data[r->map.sectors+20*i+10];
            if(type>2)goto fail;r->gameplay.surfaces[i]=(uint8_t)type;
            if(type==1)water[color]=1;else dry[color]=1;
        }
        for(i=0;i<256;++i)if(water[i] && dry[i])goto fail;
        i=(unsigned)ssa_map_sector(&r->map,r->start.x*65536,r->start.y*65536);
        if(i>=r->map.sector_count || r->gameplay.surfaces[i])goto fail;
        for(i=0;i<r->gameplay.mover_count;++i)if(r->gameplay.surfaces[r->gameplay.movers[i].sector])goto fail;
        for(i=0;i<r->gameplay.teleport_count;++i){SsaCustomTeleport *t=&r->gameplay.teleports[i];
            int dest=ssa_map_sector(&r->map,t->x*65536,t->y*65536);if(dest<0 || r->gameplay.surfaces[dest])goto fail;}
        at+=r->map.sector_count;
    }
    if(at!=e[2].size)goto fail;
    if(arena){const uint8_t *p=e[3].p;SsaCustomLevel *c=&r->gameplay;
        if(!multi || e[3].size<16)goto fail;
        r->arena_pickups=!memcmp(p,"SSAAST02",8);
        if(!r->arena_pickups && (memcmp(p,"SSAAST01",8) || u32(p+12)))goto fail;
        r->arena_pad_count=u16(p+12);r->arena_pickup_schedule=u16(p+14);
        if(r->arena_pad_count>64 || (r->arena_pad_count?(r->arena_pickup_schedule<12 || r->arena_pickup_schedule>15):r->arena_pickup_schedule!=0))goto fail;
        if(r->arena_pickups && !r->arena_pad_count && !c->count)goto fail;
        r->arena_player_limit=u16(p+8);r->arena_start_count=u16(p+10);
        if(!r->arena_player_limit || r->arena_player_limit>16 || r->arena_start_count<r->arena_player_limit ||
           r->arena_start_count>16 || e[3].size!=16+8*(r->arena_start_count+r->arena_pad_count))goto fail;
        /* Only untriggered original pickups, never campaign controllers. */
        if((c->count && !r->arena_pickups) || c->loadout || c->exit_ankh || c->mover_count || c->switch_count || c->teleport_count ||
           c->event_count || c->tactical[0] || c->strategic[0])goto fail;
        for(i=0;i<c->count;++i){const SsaCustomActor *a=&c->actors[i];
            if(!gameplay_type(a->type) || a->type<=16 || a->type==48 || a->sector!=65535 || a->kills || a->delay || a->reserved || c->actor_switch[i] || c->actor_event[i])goto fail;}
        for(i=0;i<r->map.sector_count;++i)if(c->surfaces[i])goto fail;
        for(i=0;i<r->arena_start_count+r->arena_pad_count;++i){
            SsaSpawnMarker *s=i<r->arena_start_count?&r->arena_starts[i]:&r->arena_pads[i-r->arena_start_count];
            const uint8_t *v=p+16+8*i;unsigned j;
            s->x=(int16_t)s16(v);s->y=(int16_t)s16(v+2);s->heading=(uint16_t)u16(v+4);
            if(s->heading>255 || u16(v+6) || !geometry_map(&r->map,s,gameplay,c->architecture))goto fail;
            if(i<r->arena_start_count){for(j=0;j<i;++j){int dx=(int)s->x-r->arena_starts[j].x,dy=(int)s->y-r->arena_starts[j].y;
                if(abs(dx)<96 && abs(dy)<96)goto fail;}}
            else for(j=0;j<i-r->arena_start_count;++j)if(s->x==r->arena_pads[j].x && s->y==r->arena_pads[j].y)goto fail;
            for(j=0;j<r->object_count;++j){const SsaEntity *o=&r->objects[j].entity;
                int64_t dx=(int64_t)s->x-o->body.x/65536,dy=(int64_t)s->y-o->body.y/65536,rad=32+o->radius/65536;
                if(o->radius && dx*dx+dy*dy<rad*rad)goto fail;}
        }
        if(r->start.x!=r->arena_starts[0].x || r->start.y!=r->arena_starts[0].y ||
           r->start.heading!=r->arena_starts[0].heading)goto fail;
        {uint8_t identity[8+4*32];memcpy(identity,"SSAARP01",8);
            for(i=0;i<4;++i)sha256(e[i].p,e[i].size,identity+8+32*i);
            sha256(identity,sizeof identity,r->arena_identity);}
    }
    r->textures.loaded=r->loaded=1;*out=*r;free(r);return 1;
fail:ssa_room_preview_free(r);free(r);return -1;
}
int ssa_room_preview_load(SsaRoomPreview *out,const void *data,size_t size){return load_preview(out,data,size,0);}
int ssa_arena_preview_load(SsaRoomPreview *out,const void *data,size_t size){return load_preview(out,data,size,1);}
int ssa_room_preview_coop_starts(const SsaRoomPreview *r,SsaSpawnMarker *out,unsigned count,unsigned exit_sector){
    SsaSpawnMarker starts[SSA_MAX_PLAYERS];unsigned i,j;
    if(!r || !r->loaded || r->arena_start_count || !out || count<1 || count>SSA_MAX_PLAYERS || exit_sector>=r->map.sector_count)return -1;
    memcpy(starts,out,count*sizeof(*starts));
    if(starts[0].x!=r->start.x || starts[0].y!=r->start.y || starts[0].heading!=r->start.heading)return -1;
    for(i=0;i<count;++i){SsaSpawnMarker *s=&starts[i];int sector,bound=r->map.wide_coordinates?32000:8192;unsigned line,side,edges=0;MpPoint point={s->x,s->y};
        if(s->heading>255 || s->x< -bound || s->x>bound || s->y< -bound || s->y>bound)return -1;
        sector=ssa_map_sector(&r->map,(int32_t)s->x*65536,(int32_t)s->y*65536);
        if(sector<0 || (unsigned)sector==exit_sector || r->gameplay.surfaces[sector])return -1;
        /* The loaded room already proved topology/BSP ownership. Check only
         * this start against its native sector, without rebuilding geometry. */
        for(line=0;line<r->map.line_count;++line){const uint8_t *l=r->map.data+r->map.lines+40*line;
            for(side=0;side<2;++side)if(u16(l+12+2*side)==(unsigned)sector){
                MpPoint a=mp_vertex(&r->map,u16(l+2*side)),b=mp_vertex(&r->map,u16(l+2*(side^1)));
                double cross=mp_cross(a,b,point),dx=b.x-a.x,dy=b.y-a.y;
                if(r->map.sector_tree?!mp_start_clear(a,b,point):(cross>=0 || cross*cross<2304*(dx*dx+dy*dy)))return -1;++edges;}}
        if(edges<3)return -1;s->z=(int16_t)s16(r->map.data+r->map.sectors+20*sector);
        for(j=0;j<i;++j)if(abs((int)s->x-starts[j].x)<96 && abs((int)s->y-starts[j].y)<96)return -1;
        for(j=0;j<r->gameplay.mover_count;++j)if(r->gameplay.movers[j].sector==(unsigned)sector)return -1;
        for(j=0;j<r->object_count;++j){const SsaEntity *o=&r->objects[j].entity;
            int64_t dx=(int64_t)s->x-o->body.x/65536,dy=(int64_t)s->y-o->body.y/65536,rad=32+o->radius/65536;
            if(o->radius && dx*dx+dy*dy<rad*rad)return -1;}
        /* Conservative entry reservation, including dormant original actors.
         * This is not a new collision shape or a change to actor mechanics. */
        for(j=0;j<r->gameplay.count;++j)if(abs((int)s->x-r->gameplay.actors[j].x)<256 && abs((int)s->y-r->gameplay.actors[j].y)<256)return -1;
    }
    memcpy(out,starts,count*sizeof(*starts));return 1;
}
int ssa_arena_preview_content(SsaMultiplayerContent *out,const void *data,size_t size){
    SsaRoomPreview *r;SsaMultiplayerContent c={0};if(!out)return -1;
    r=calloc(1,sizeof(*r));if(!r)return -1;
    if(ssa_arena_preview_load(r,data,size)!=1){free(r);return -1;}
    c.version=SSA_MP_CONTENT_VERSION;c.mode=SSA_MP_CUSTOM_ARENA;c.capabilities=SSA_MP_MAP|(r->arena_pickups?SSA_MP_ARENA_ITEMS:0);c.player_limit=r->arena_player_limit;
    memcpy(c.identity,r->arena_identity,32);ssa_room_preview_free(r);free(r);*out=c;return 1;
}
