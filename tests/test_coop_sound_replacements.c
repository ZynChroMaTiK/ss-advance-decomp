#include "ssa/coop_session.h"
#include "../src/preview_digest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <wchar.h>
typedef wchar_t PathChar;
#define main wmain
#define open_input(path) _wfopen(path,L"rb")
#else
typedef char PathChar;
#define open_input(path) fopen(path,"rb")
#endif
#define CHECK(x) do{if(!(x)){fprintf(stderr,"replacement bank line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;uint8_t *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=97*1024*1024);rewind(f);
    p=malloc((size_t)n);CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;
}
typedef struct Budget {unsigned calls,stop;} Budget;
static int proceed(void *v){Budget *b=v;return ++b->calls<b->stop;}
static unsigned cancellation(const uint8_t *data,size_t size){
    SsaCoopPreview *c=calloc(1,sizeof *c),*zero=calloc(1,sizeof *zero);CHECK(c && zero);unsigned stop;
    for(stop=1;stop<100;++stop){Budget b={0,stop};SsaLoadControl ctl={proceed,&b};int result=ssa_coop_preview_load_controlled(c,data,size,&ctl);
        if(result==1){ssa_coop_preview_free(c);break;}
        CHECK(result==-1 && !memcmp(c,zero,sizeof *c));
    }
    CHECK(stop<100);free(c);free(zero);return stop-1;
}
static void identity(const SsaCoopPreview *c,const uint8_t *zip,unsigned banked,uint8_t out[32]){
    /* Canonical local member sizes/names, independent of the loader's domain. */
    uint8_t bytes[104];size_t offset=30+12+c->campaign.size+30+10;
    if(banked)offset+=30+19+c->sound_replacements.size;
    size_t starts=48+c->campaign.count*(128+8*c->player_count);
    memcpy(bytes,banked?"SSACOOP2":"SSACOOP1",8);
    ssa_preview_sha256(c->campaign.storage,c->campaign.size,bytes+8);
    ssa_preview_sha256(zip+offset,starts,bytes+40);
    if(banked)ssa_preview_sha256(c->sound_replacements.storage,c->sound_replacements.size,bytes+72);
    ssa_preview_sha256(bytes,banked?104:72,out);
}
int main(int argc,PathChar **argv){
    CHECK(argc>=7);size_t rn,n,oldn;uint8_t *rom=read_file(argv[1],&rn),*old=read_file(argv[2],&oldn);
    SsaCoopPreview *c=calloc(1,sizeof *c),*legacy=calloc(1,sizeof *legacy);CHECK(c && legacy);
    CHECK(ssa_coop_preview_load(legacy,old,oldn)==1 && !legacy->sound_replacements.storage);
    uint8_t expected[32],first[32];identity(legacy,old,0,expected);CHECK(!memcmp(expected,legacy->identity,32));
    unsigned old_cancel=cancellation(old,oldn);CHECK(old_cancel==9);
    uint8_t *data=read_file(argv[3],&n);CHECK(ssa_coop_preview_load(c,data,n)==1 && c->sound_replacements.count==110);
    CHECK(c->campaign.size==legacy->campaign.size && !memcmp(c->campaign.storage,legacy->campaign.storage,c->campaign.size));
    CHECK(!memcmp(c->starts,legacy->starts,sizeof c->starts) && memcmp(c->identity,legacy->identity,32));
    identity(c,data,1,expected);CHECK(!memcmp(expected,c->identity,32));memcpy(first,c->identity,32);
    CHECK(ssa_coop_preview_load(c,data,n)==-1 && !memcmp(first,c->identity,32));
    unsigned bank_cancel=cancellation(data,n);CHECK(bank_cancel==old_cancel+2);
    SsaCoopSession *session=NULL;CHECK(ssa_coop_session_open(&session,data,n,0,0,rom,rn,NULL)==1);
    /* Caller bytes are no longer available to admission or the late PCM attach. */
    memset(data,0,n);free(data);
    for(unsigned i=0;i<110;++i){const SsaPcm *s=&c->sound_replacements.sounds[i];CHECK(s->data && s->data>=c->sound_replacements.storage && s->data+s->bytes<=c->sound_replacements.storage+c->sound_replacements.size && !s->flags);}
    SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(session,&info)==1 && !memcmp(info.identity,first,32));
    CHECK(ssa_coop_session_music_start(session,1,0,48000,NULL)==1 && ssa_coop_session_player_sounds_set(session,1,0,1)==1);
    SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<info.players;++i)cmd[i].controls_enabled=1;
    int16_t pcm[128];for(unsigned tick=0;tick<8;++tick)CHECK(ssa_coop_session_step(session,1,tick,cmd,info.players)==1 && ssa_coop_session_music_render(session,1,tick+1,pcm,64)==1);
    CHECK(ssa_coop_session_music_stop(session,1,8)==1 && ssa_coop_session_music_start(session,1,8,8000,NULL)==1 && ssa_coop_session_close(&session)==1);
    ssa_coop_preview_free(c);CHECK(!c->sound_replacements.storage);ssa_coop_preview_free(c);
    for(unsigned arg=4;arg<6;++arg){data=read_file(argv[arg],&n);CHECK(ssa_coop_preview_load(c,data,n)==1 && memcmp(c->identity,first,32));identity(c,data,1,expected);CHECK(!memcmp(c->identity,expected,32));ssa_coop_preview_free(c);free(data);}
    for(int arg=6;arg<argc;++arg){data=read_file(argv[arg],&n);CHECK(ssa_coop_preview_load(c,data,n)==-1 && !c->loaded && !c->campaign.storage && !c->sound_replacements.storage);free(data);}
    ssa_coop_preview_free(legacy);free(c);free(legacy);free(old);free(rom);
    printf("PASS replacement admission: 110 slots, owned bytes, unchanged legacy payload/identity, bank identity, %u/%u cancellation checkpoints, %d malformed inputs, late PCM attach/detach\n",old_cancel,bank_cancel,argc-6);return 0;
}
