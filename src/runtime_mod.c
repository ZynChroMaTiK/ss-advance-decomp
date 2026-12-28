#include "ssa/runtime_mod.h"
#include "ssa/room_preview.h"
#include "preview_digest.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

static unsigned u16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint32_t u32(const uint8_t *p){return u16(p)|(uint32_t)u16(p+2)<<16;}
static int span(size_t n,size_t at,size_t bytes){return at<=n && bytes<=n-at;}
typedef struct Entry {const uint8_t *data;size_t size,offset;uint32_t crc;unsigned kind;} Entry;
#include "runtime_mod_flat.inc"
/* Two regular STORED entries, either order. Metadata is not content identity. */
static int archive(const uint8_t *p,size_t n,Entry out[2]){
    Entry entries[2];size_t at=0,central;unsigned i,seen=0;
    if(!p || n<22 || n>SSA_MOD_MAX_BYTES)return 0;
    for(i=0;i<2;++i){size_t len,bytes;unsigned kind;
        if(!span(n,at,30) || u32(p+at)!=0x04034b50 || u16(p+at+6) || u16(p+at+8) || u16(p+at+28))return 0;
        len=u16(p+at+26);bytes=u32(p+at+18);
        if(!span(n,at+30,len) || bytes!=u32(p+at+22) || !span(n,at+30+len,bytes))return 0;
        if(len==8 && !memcmp(p+at+30,"mod.json",8))kind=0;
        else if(len==11 && !memcmp(p+at+30,"content.zip",11))kind=1;
        else return 0;
        if(seen&(1u<<kind) || !bytes || bytes>(kind?64u*1024u*1024u:4096u))return 0;
        seen|=1u<<kind;entries[i]=(Entry){p+at+30+len,bytes,at,u32(p+at+14),kind};
        if(ssa_preview_crc32(entries[i].data,bytes)!=entries[i].crc)return 0;
        out[kind]=entries[i];at+=30+len+bytes;
    }
    central=at;
    for(i=0;i<2;++i){const Entry *e=&entries[i];const char *name=e->kind?"content.zip":"mod.json";size_t len=strlen(name);
        if(!span(n,at,46+len) || u32(p+at)!=0x02014b50 || u16(p+at+8) || u16(p+at+10) ||
           u32(p+at+16)!=e->crc || u32(p+at+20)!=e->size || u32(p+at+24)!=e->size || u16(p+at+28)!=len ||
           u16(p+at+30) || u16(p+at+32) || u16(p+at+34) || ((u32(p+at+38)>>16)&0170000)!=0100000 ||
           u32(p+at+42)!=e->offset || memcmp(p+at+46,name,len))return 0;
        at+=46+len;
    }
    return seen==3 && span(n,at,22) && at+22==n && u32(p+at)==0x06054b50 && !u16(p+at+4) && !u16(p+at+6) &&
        u16(p+at+8)==2 && u16(p+at+10)==2 && u32(p+at+12)==at-central && u32(p+at+16)==central && !u16(p+at+20);
}
typedef struct Json {const uint8_t *p,*end;} Json;
static void space(Json *j){while(j->p<j->end && (*j->p==' ' || *j->p=='\t' || *j->p=='\r' || *j->p=='\n'))++j->p;}
static int take(Json *j,unsigned c){space(j);if(j->p==j->end || *j->p!=c)return 0;++j->p;return 1;}
static int hex(unsigned c){return c>='0' && c<='9'?(int)c-'0':c>='a' && c<='f'?(int)c-'a'+10:c>='A' && c<='F'?(int)c-'A'+10:-1;}
/* Printable ASCII, including escaped ASCII; bounded, nonrecursive JSON subset. */
static int string(Json *j,char *out,size_t capacity){size_t n=0;
    if(!take(j,'"'))return 0;
    while(j->p<j->end){unsigned c=*j->p++;
        if(c=='"'){out[n]=0;return 1;}
        if(c=='\\'){
            if(j->p==j->end)return 0;
            c=*j->p++;
            if(c=='u'){unsigned k;c=0;
                for(k=0;k<4;++k){int v;if(j->p==j->end || (v=hex(*j->p++))<0)return 0;c=(c<<4)|(unsigned)v;}}
            else if(c!='"' && c!='\\' && c!='/')return 0;
        }
        if(c<32 || c>126 || n+1>=capacity)return 0;
        out[n++]=(char)c;
    }
    return 0;
}
static int capabilities(Json *j,unsigned *bits){char value[64];unsigned b;
    *bits=0;if(!take(j,'['))return 0;
    space(j);if(j->p<j->end && *j->p==']'){++j->p;return 1;}
    for(;;){
        if(!string(j,value,sizeof(value)))return 0;
        if(!strcmp(value,"indexed-world-v1"))b=1;
        else if(!strcmp(value,"static-maps-v1"))b=2;
        else if(!strcmp(value,"linear-campaign-v1"))b=4;
        else if(!strcmp(value,"original-walls-v1"))b=8;
        else if(!strcmp(value,"static-sprites-v1"))b=16;
        else if(!strcmp(value,"masked-portals-v1"))b=32;
        else if(!strcmp(value,"xm-music-v1"))b=64;
        else if(!strcmp(value,"campaign-presentation-v1"))b=128;
        else if(!strcmp(value,"original-gameplay-v1"))b=256;
        else if(!strcmp(value,"sector-movers-v1"))b=512;
        else if(!strcmp(value,"use-switches-v1"))b=2048;
        else if(!strcmp(value,"architecture-v1"))b=4096;
        else if(!strcmp(value,"original-graphics-v1"))b=8192;
        else if(!strcmp(value,"surface-decals-v1"))b=16384;
        else if(!strcmp(value,"decorative-sprites-v1"))b=1048576;
        else if(!strcmp(value,"campaign-replacements-v1"))b=4194304;
        else if(!strcmp(value,"original-xm-v1"))b=8388608;
        else if(!strcmp(value,"event-music-v1"))b=16777216;
        else if(!strcmp(value,"original-sounds-v1"))b=33554432;
        else if(!strcmp(value,"campaign-sounds-v1"))b=67108864;
        else if(!strcmp(value,"ambient-emitters-v1"))b=134217728;
        else if(!strcmp(value,"custom-arena-v1"))b=268435456;
        else if(!strcmp(value,"arena-items-v1"))b=536870912;
        else if(!strcmp(value,"region-events-v1"))b=262144;
        else if(!strcmp(value,"wide-coordinates-v1"))b=131072;
        else if(!strcmp(value,"sector-teleports-v1"))b=65536;
        else if(!strcmp(value,"sector-tree-v1"))b=32768;
        else return 0;
        if(*bits&b)return 0;
        *bits|=b;space(j);
        if(j->p<j->end && *j->p==']'){++j->p;return 1;}
        if(!take(j,','))return 0;
    }
}
static int release_valid(const char *s){unsigned part;
    for(part=0;part<3;++part){const char *start=s;size_t n;
        while(*s>='0' && *s<='9')++s;
        n=(size_t)(s-start);if(!n || n>6 || (n>1 && *start=='0'))return 0;
        if(part<2){if(*s++!='.')return 0;}else if(*s)return 0;
    }
    return 1;
}
static int digest(const char *s,uint8_t out[32]){unsigned i;
    if(strlen(s)!=64)return 0;
    for(i=0;i<32;++i){int a=hex((unsigned char)s[2*i]),b=hex((unsigned char)s[2*i+1]);if(a<0 || b<0)return 0;out[i]=(uint8_t)(a*16+b);}
    return 1;
}
static int manifest(SsaRuntimeMod *m,const Entry *e,uint8_t payload_hash[32],uint8_t rom_hash[32],unsigned version){
    static const char *keys[]={"format","version","id","release","title","kind","requiredCapabilities","baseRomSha256","payload","payloadSha256"};
    Json j={e->data,e->data+e->size};char key[64],value[256];unsigned fields=0,caps=0,k,i;
    if(!take(&j,'{'))return 0;
    for(;;){
        if(!string(&j,key,sizeof(key)) || !take(&j,':'))return 0;
        for(k=0;k<10;++k)if(!strcmp(key,keys[k]))break;
        if(k==10 || (fields&(1u<<k)))return 0;
        fields|=1u<<k;
        if(k==1){if(!take(&j,'0'+version))return 0;}
        else if(k==6){if(!capabilities(&j,&caps))return 0;}
        else{
            if(!string(&j,value,sizeof(value)))return 0;
            switch(k){
            case 0:if(strcmp(value,"ssa.runtime-mod"))return 0;break;
            case 2:
                if(!value[0] || strlen(value)>48 || !strcmp(value,"base") || value[0]<'a' || value[0]>'z')return 0;
                for(i=1;value[i];++i)if(!((value[i]>='a' && value[i]<='z') || (value[i]>='0' && value[i]<='9') || value[i]=='_' || value[i]=='-'))return 0;
                memcpy(m->id,value,strlen(value)+1);break;
            case 3:if(!release_valid(value))return 0;memcpy(m->release,value,strlen(value)+1);break;
            case 4:if(!value[0] || strlen(value)>127)return 0;memcpy(m->title,value,strlen(value)+1);break;
            case 5:if(!strcmp(value,"campaign"))m->kind=SSA_MOD_CAMPAIGN;else if(!strcmp(value,"textures"))m->kind=SSA_MOD_TEXTURES;else if(!strcmp(value,"graphics") && version==2)m->kind=SSA_MOD_GRAPHICS;else if(!strcmp(value,"arena") && version==2)m->kind=SSA_MOD_ARENA;else return 0;break;
            case 7:if(!digest(value,rom_hash))return 0;break;
            case 8:if(strcmp(value,version==1?"content.zip":"content/"))return 0;break;
            case 9:if(!digest(value,payload_hash))return 0;break;
            default:return 0;
            }
        }
        space(&j);if(j.p<j.end && *j.p=='}'){++j.p;break;}
        if(!take(&j,','))return 0;
    }
    if(m->kind==SSA_MOD_ARENA){
        m->arena_items=(caps&536870912u)!=0;space(&j);
        return j.p==j.end && fields==1023 && caps==(268435457u|(m->arena_items?536870912u:0u));
    }
    m->events=(caps&262144u)!=0;
    m->decorations=(caps&1048576u)!=0;
    m->combined_graphics=(caps&4194304u)!=0;
    m->original_xm=(caps&8388608u)!=0;m->has_graphics=(caps&8192u)!=0;
    m->event_music=(caps&16777216u)!=0;
    m->original_sounds=(caps&33554432u)!=0;m->campaign_sounds=(caps&67108864u)!=0;m->ambient_emitters=(caps&134217728u)!=0;
    if(m->original_sounds && (version!=2 || m->kind==SSA_MOD_TEXTURES))return 0;
    if((m->campaign_sounds && m->kind!=SSA_MOD_CAMPAIGN) || (m->ambient_emitters && !m->campaign_sounds))return 0;
    if(m->event_music && (m->kind!=SSA_MOD_CAMPAIGN || !(caps&64u)))return 0;
    if(m->original_xm && (version!=2 || m->kind==SSA_MOD_TEXTURES))return 0;
    if(m->kind==SSA_MOD_GRAPHICS && !m->has_graphics && ((!m->original_xm && !m->original_sounds) || (caps&16384u)))return 0;
    if(m->combined_graphics && (m->kind!=SSA_MOD_CAMPAIGN || version!=2 || !(caps&8192u)))return 0;
    m->wide_coordinates=(caps&131072u)!=0;
    m->teleports=(caps&65536u)!=0;m->sector_tree=(caps&32768u)!=0;m->architecture=(caps&4096u)!=0;m->switches=(caps&2048u)!=0;m->movers=(caps&512u)!=0;m->gameplay=(caps&256u)!=0;m->presentation=(caps&128u)!=0;m->xm_music=(caps&64u)!=0;m->static_sprites=(caps&16u)!=0;m->masked_portals=(caps&32u)!=0;
    m->decal_art=(caps&16384u)!=0;
    space(&j);return j.p==j.end && fields==1023 && caps==((m->original_sounds?33554432u:0u)|(m->campaign_sounds?67108864u:0u)|(m->ambient_emitters?134217728u:0u)|(m->event_music?16777216u:0u)|(m->original_xm?8388608u:0u)|(m->kind==SSA_MOD_CAMPAIGN?(7u|(m->static_sprites?16u:0u)|(m->masked_portals?32u:0u)|(m->xm_music?64u:0u)|(m->presentation?128u:0u)|(m->gameplay?256u:0u)|(m->movers?512u:0u)|(m->switches?2048u:0u)|(m->architecture?4096u:0u)|(m->sector_tree?32768u:0u)|(m->teleports?65536u:0u)|(m->wide_coordinates?131072u:0u)|(m->events?262144u:0u)|(m->decorations?1048576u:0u)|(m->combined_graphics?(4194304u|8192u|(m->decal_art?16384u:0u)):0u)):m->kind==SSA_MOD_GRAPHICS?((m->has_graphics?8192u:0u)|(m->decal_art?16384u:0u)):8u));
}
void ssa_runtime_mod_free(SsaRuntimeMod *m){if(m){ssa_campaign_preview_free(&m->campaign);ssa_texture_overrides_free(&m->textures);ssa_graphics_overrides_free(&m->graphics);ssa_music_replacements_free(&m->music_replacements);ssa_sound_bank_free(&m->sound_replacements);free(m->arena_storage);memset(m,0,sizeof(*m));}}
int ssa_runtime_mod_multiplayer_content(const SsaRuntimeMod *m,SsaMultiplayerContent *out){
    SsaMultiplayerContent c={SSA_MP_CONTENT_VERSION,SSA_MP_ORIGINAL_ARENA,0,{0}};unsigned i,any=0;
    if(m && out && m->kind==SSA_MOD_ARENA && m->arena_storage && m->arena_size){*out=m->arena_content;return 1;}
    if(!m || !out || m->kind!=SSA_MOD_GRAPHICS || m->campaign.storage || m->textures.storage)return -1;
    if(m->has_graphics && m->graphics.storage)c.capabilities|=SSA_MP_GRAPHICS;
    if(m->original_xm && m->music_replacements.storage)c.capabilities|=SSA_MP_XM;
    if(m->original_sounds && m->sound_replacements.storage)c.capabilities|=SSA_MP_SOUNDS;
    if(m->decal_art)c.capabilities|=SSA_MP_DECALS;
    for(i=0;i<32;++i)any|=m->identity[i];
    if(!any || !(c.capabilities&7) || ((c.capabilities&SSA_MP_DECALS) && !(c.capabilities&SSA_MP_GRAPHICS)))return -1;
    memcpy(c.identity,m->identity,32);*out=c;return 1;
}
int ssa_runtime_mod_load(SsaRuntimeMod *out,const void *data,size_t size,const uint8_t *rom,size_t rom_size){
    return ssa_runtime_mod_load_controlled(out,data,size,rom,rom_size,NULL);
}
int ssa_runtime_mod_load_controlled(SsaRuntimeMod *out,const void *data,size_t size,const uint8_t *rom,size_t rom_size,const SsaLoadControl *control){
    static const char pinned[]="f3eafb3cb3a7e19d4a0daad87a6d60e9250b2a4e1075779aca8af1b1e3981258";
    SsaRuntimeMod m={0};Entry e[2],graphics={0},music={0},sounds={0};FlatEntry files[59];unsigned count=0,version=1;
    uint8_t *compiled=NULL;uint8_t expected[32],rom_hash[32],hash[32],payload_hash[32],identity[72];
    if(!out || out->kind || out->arena_storage || out->campaign.storage || out->textures.storage || out->graphics.storage || out->music_replacements.storage || out->sound_replacements.storage || !rom || rom_size!=8388608 || !ssa_load_continue(control))return -1;
    if(!archive(data,size,e)){
        version=2;count=flat_archive(data,size,files);
        if(!count || !flat_take(files,count,"mod.json",&e[0]))return -1;
    }
    if(!manifest(&m,&e[0],payload_hash,rom_hash,version))return -1;
    digest(pinned,expected);if(memcmp(expected,rom_hash,32))return -1;
    ssa_preview_sha256(rom,rom_size,hash);if(memcmp(hash,expected,32))return -1;
    if(version==1)ssa_preview_sha256(e[1].data,e[1].size,hash);
    else flat_digest(files,count,hash);
    if(memcmp(hash,payload_hash,32) || !ssa_load_continue(control))return -1;
    if(m.original_xm && !flat_take(files,count,"content/original-music.bin",&music))return -1;
    if(m.original_sounds && !flat_take(files,count,"content/original-sounds.bin",&sounds))return -1;
    if(m.kind==SSA_MOD_GRAPHICS){
        const char *profile=m.original_xm || m.original_sounds?"{\"format\":\"ssa.original-replacements\",\"version\":1}\n":"{\"format\":\"ssa.graphics-overrides\",\"version\":1}\n";Entry info;
        if(count!=2+m.has_graphics+m.original_xm+m.original_sounds || (m.has_graphics && !flat_take(files,count,"content/graphics.bin",&e[1])) ||
           !flat_take(files,count,"content/preview.json",&info) || info.size!=strlen(profile) || memcmp(info.data,profile,info.size))return -1;
    }else if(version==2){
        if(m.combined_graphics && !flat_take(files,count,"content/graphics.bin",&graphics))return -1;
        compiled=flat_compile(files,count,m.kind,&e[1].size);
        if(!compiled)return -1;
        e[1].data=compiled;
    }
    /* Domain separation binds exact manifest/payload bytes, not ZIP metadata. */
    memcpy(identity,version==1?"SSAMOD01":"SSAMOD02",8);ssa_preview_sha256(e[0].data,e[0].size,identity+8);memcpy(identity+40,hash,32);
    ssa_preview_sha256(identity,sizeof(identity),m.identity);
    if(m.original_xm && ssa_music_replacements_load_controlled(&m.music_replacements,music.data,music.size,control)!=1)goto fail;
    if(m.original_sounds){
        if(ssa_sound_bank_load(&m.sound_replacements,sounds.data,sounds.size,SSA_SOUND_TARGETS)!=1)goto fail;
        for(unsigned i=0;i<SSA_SOUND_TARGETS;++i)if(m.sound_replacements.sounds[i].flags)goto fail;
    }
    if(m.kind==SSA_MOD_CAMPAIGN){
        if(m.combined_graphics && (ssa_graphics_overrides_load(&m.graphics,graphics.data,graphics.size,rom,rom_size)!=1 || m.decal_art!=m.graphics.decals))goto fail;
        if(ssa_campaign_preview_load_controlled(&m.campaign,e[1].data,e[1].size,control)!=1)goto fail;
        if(m.campaign.event_music!=m.event_music)goto fail;
        if(m.campaign.campaign_sounds!=m.campaign_sounds || m.campaign.ambient_emitters!=m.ambient_emitters)goto fail;
        if(m.campaign.decorations!=m.decorations || m.campaign.events!=m.events || m.campaign.wide_coordinates!=m.wide_coordinates || m.campaign.teleports!=m.teleports || m.campaign.sector_tree!=m.sector_tree || m.campaign.architecture!=m.architecture || m.campaign.switches!=m.switches || m.campaign.movers!=m.movers || m.campaign.gameplay!=m.gameplay || m.campaign.static_sprites!=m.static_sprites || m.campaign.masked_portals!=m.masked_portals || m.campaign.xm_music!=m.xm_music || (unsigned)(m.campaign.panel_count!=0)!=m.presentation)goto fail;
        memcpy(m.campaign.identity,m.identity,32);
    }else if(m.kind==SSA_MOD_ARENA){
        if(ssa_arena_preview_content(&m.arena_content,e[1].data,e[1].size)!=1 ||
           m.arena_items!=((m.arena_content.capabilities&SSA_MP_ARENA_ITEMS)!=0))goto fail;
        memcpy(m.arena_content.identity,m.identity,32);
        m.arena_storage=compiled;m.arena_size=e[1].size;compiled=NULL;
    }else if(m.kind==SSA_MOD_GRAPHICS){if(m.has_graphics && ssa_graphics_overrides_load(&m.graphics,e[1].data,e[1].size,rom,rom_size)!=1)goto fail;
        if(m.decal_art!=m.graphics.decals)goto fail;
    }else if(ssa_texture_overrides_load(&m.textures,e[1].data,e[1].size,rom,rom_size)!=1)goto fail;
    if(!ssa_load_continue(control))goto fail;
    free(compiled);*out=m;return 1;
fail:free(compiled);ssa_runtime_mod_free(&m);return -1;
}
