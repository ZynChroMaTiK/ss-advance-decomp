#include "ssa/texture_overrides.h"
#include "preview_digest.h"
#include <stdlib.h>
#include <string.h>
static unsigned r16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t r32(const uint8_t *p){return r16(p)|(uint32_t)r16(p+2)<<16;}
static int span(size_t n,size_t at,size_t bytes){return at<=n && bytes<=n-at;}
/* Original lower mips are matched by folded name, not byte identity. Egypt
 * wall07g has uppercase names in its lower-resolution archives. */
static int mip_name(const char a[8],const char b[8],unsigned mip){unsigned i;
    if(!mip)return !memcmp(a,b,8);
    for(i=0;i<8;++i){unsigned x=(unsigned char)a[i],y=(unsigned char)b[i];
        if(x>='A' && x<='Z')x+=32;
        if(y>='A' && y<='Z')y+=32;
        if(x!=y)return 0;
        if(!x)return 1;}
    return 1;}
typedef struct Entry{const uint8_t *p;size_t n,offset;uint32_t crc;}Entry;
static int archive(const uint8_t *p,size_t n,Entry e[2]){
    static const char *names[]={"overrides.bin","preview.json"};size_t at=0,central;unsigned i;
    if(!p || n<22 || n>8u*1024u*1024u)return 0;
    for(i=0;i<2;++i){size_t len=strlen(names[i]),bytes;
        if(!span(n,at,30+len) || r32(p+at)!=0x04034b50 || r16(p+at+6) || r16(p+at+8) || r16(p+at+26)!=len || r16(p+at+28) || memcmp(p+at+30,names[i],len))return 0;
        bytes=r32(p+at+18);if(bytes!=r32(p+at+22) || !span(n,at+30+len,bytes))return 0;
        e[i]=(Entry){p+at+30+len,bytes,at,r32(p+at+14)};
        if(ssa_preview_crc32(e[i].p,bytes)!=e[i].crc)return 0;
        at+=30+len+bytes;
    }
    central=at;
    for(i=0;i<2;++i){size_t len=strlen(names[i]);
        if(!span(n,at,46+len) || r32(p+at)!=0x02014b50 || r16(p+at+8) || r16(p+at+10) ||
           r32(p+at+16)!=e[i].crc || r32(p+at+20)!=e[i].n || r32(p+at+24)!=e[i].n ||
           r16(p+at+28)!=len || r16(p+at+30) || r16(p+at+32) || r16(p+at+34) ||
           ((r32(p+at+38)>>16)&0170000)!=0100000 || r32(p+at+42)!=e[i].offset || memcmp(p+at+46,names[i],len))return 0;
        at+=46+len;
    }
    return span(n,at,22) && at+22==n && r32(p+at)==0x06054b50 && !r16(p+at+4) && !r16(p+at+6) &&
        r16(p+at+8)==2 && r16(p+at+10)==2 && r32(p+at+12)==at-central && r32(p+at+16)==central && !r16(p+at+20);
}
void ssa_texture_overrides_free(SsaTextureOverrides *p){if(p){free(p->storage);memset(p,0,sizeof(*p));}}
int ssa_texture_overrides_load(SsaTextureOverrides *out,const void *data,size_t size,const uint8_t *rom,size_t rom_size){
    static const uint8_t expected[32]={0xf3,0xea,0xfb,0x3c,0xb3,0xa7,0xe1,0x9d,0x4a,0x0d,0xaa,0xd8,0x7a,0x6d,0x60,0xe9,
        0x25,0x0b,0x2a,0x4e,0x10,0x75,0x77,0x9a,0xca,0x8a,0xf1,0xb1,0xe3,0x98,0x12,0x58};
    static const char profile[]="{\"format\":\"ssa.texture-overrides\",\"version\":1}\n";
    SsaTextureOverrides p={0};SsaTextureAssets base={0};Entry e[2];const uint8_t *b;uint8_t hash[32];size_t at;unsigned i,m;
    if(!out || out->storage || out->loaded || !rom || rom_size!=8388608 || !archive(data,size,e) || e[0].n<560 ||
       e[1].n!=sizeof(profile)-1 || memcmp(e[1].p,profile,sizeof(profile)-1))return -1;
    b=e[0].p;p.family=r16(b+8);p.count=r16(b+10);
    if(memcmp(b,"SSATEX01",8) || p.family>1 || !p.count || p.count>(p.family?121u:101u) || r32(b+12) || memcmp(b+16,expected,32))return -1;
    ssa_preview_sha256(rom,rom_size,hash);if(memcmp(hash,expected,32) || memcmp(b+48,rom+0x454a5c+p.family*512,512))return -1;
    if(ssa_texture_assets_load(&base,rom,rom_size)!=1)return -1;
    at=560;
    for(i=0;i<p.count;++i){SsaTextureOverrideRecord *r=&p.records[i];size_t bytes=0;
        if(!span(e[0].n,at,18))goto fail;
        r->index=(uint16_t)r16(b+at);memcpy(r->name,b+at+2,8);r->width=(uint16_t)r16(b+at+10);r->height=(uint16_t)r16(b+at+12);
        if(i && r->index<=p.records[i-1].index)goto fail;
        for(m=0;m<3;++m){const SsaTextureImage *im=ssa_texture_assets_image(&base,p.family,r->index,m);
            if(!im || !mip_name(im->name,r->name,m) || im->width!=(r->width>>m) || im->height!=(r->height>>m))goto fail;
            bytes+=(size_t)im->width*im->height;}
        if(r32(b+at+14)!=bytes || !span(e[0].n,at+18,bytes))goto fail;
        r->pixels=b+at+18;at+=18+bytes;
    }
    if(at!=e[0].n)goto fail;
    p.storage=malloc(e[0].n);if(!p.storage)goto fail;memcpy(p.storage,b,e[0].n);p.size=e[0].n;
    for(i=0;i<p.count;++i)p.records[i].pixels=p.storage+(p.records[i].pixels-b);
    p.loaded=1;ssa_texture_assets_free(&base);*out=p;return 1;
fail:ssa_texture_assets_free(&base);ssa_texture_overrides_free(&p);return -1;
}
int ssa_texture_overrides_apply(const SsaTextureOverrides *p,SsaNativeGame *g){unsigned i,m;
    if(!p || !p->loaded || !p->storage || p->family>1 || !p->count || p->count>(p->family?121u:101u) || !g || !g->loaded || g->error_line || g->room_preview || g->arena_mode ||
       g->frame_game.counter || g->game.updating || g->world.query_active || !g->textures.loaded)return -1;
    if(ssa_texture_assets_family(g->level)!=(int)p->family)return 0;
    for(i=0;i<p->count;++i){const SsaTextureOverrideRecord *r=&p->records[i];
        for(m=0;m<3;++m){const SsaTextureImage *im=ssa_texture_assets_image(&g->textures,p->family,r->index,m);
            if(!im || !im->pixels || !mip_name(im->name,r->name,m) || im->width!=(r->width>>m) || im->height!=(r->height>>m))return -1;}}
    for(i=0;i<p->count;++i){const SsaTextureOverrideRecord *r=&p->records[i];const uint8_t *pixels=r->pixels;
        for(m=0;m<3;++m){const SsaTextureImage *im=ssa_texture_assets_image(&g->textures,p->family,r->index,m);size_t n=(size_t)im->width*im->height;
            memcpy(im->pixels,pixels,n);pixels+=n;}}
    return 1;
}
