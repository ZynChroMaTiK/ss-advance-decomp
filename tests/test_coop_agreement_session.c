#include "ssa/coop_agreement.h"
#include "ssa/coop_session.h"
#include "../src/preview_digest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"agreement session line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static uint8_t *read_file(const char *name,size_t *size){FILE *f=fopen(name,"rb");CHECK(f && !fseek(f,0,SEEK_END));long n=ftell(f);CHECK(n>0 && !fseek(f,0,SEEK_SET));uint8_t *p=malloc((size_t)n);CHECK(p && fread(p,1,(size_t)n,f)==(size_t)n);fclose(f);*size=(size_t)n;return p;}
int main(int argc,char **argv){CHECK(argc==5);size_t rn;uint8_t *rom=read_file(argv[1],&rn),digest[32];ssa_preview_sha256(rom,rn,digest);unsigned cases=0,guards=0;
    for(unsigned file=2;file<5;++file){size_t n;uint8_t *data=read_file(argv[file],&n);unsigned players=file==2?2:file==3?4:16;
        for(unsigned ff=0;ff<2;++ff){SsaCoopAgreementDescriptor descriptors[16];SsaCoopAgreement *peers[16]={0};
            for(unsigned observer=0;observer<players;++observer){SsaCoopSession *s=NULL;CHECK(ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);
                SsaCoopAgreementDescriptor d,old;memset(&d,0xa5,sizeof d);old=d;
                CHECK(ssa_coop_agreement_describe(s,&d)==-1 && !memcmp(&d,&old,sizeof d));++guards;
                CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1);SsaCoopSessionInfo info;CHECK(ssa_coop_session_info(s,&info)==1);
                CHECK(ssa_coop_session_friendly_fire_set(s,info.generation,0,ff)==1 && ssa_coop_session_info(s,&info)==1);
                CHECK(ssa_coop_agreement_describe(s,&d)==1 && !memcmp(d.bytes+24,info.identity,32) && !memcmp(d.bytes+56,digest,32));
                CHECK(d.bytes[12]==players && d.bytes[16]==ff && d.bytes[17]==1 && d.bytes[20]==info.generation);
                if(observer)CHECK(!memcmp(&d,&descriptors[0],sizeof d));
                descriptors[observer]=d;
                SsaNativeGame *g=ssa_coop_session_game(s);CHECK(g);g->frame_game.flags|=1;old=d;
                CHECK(ssa_coop_agreement_describe(s,&d)==-1 && !memcmp(&d,&old,sizeof d));g->frame_game.flags&=~1u;++guards;
                g->error_line=1;CHECK(ssa_coop_agreement_describe(s,&d)==-1);g->error_line=0;++guards;
                SsaCoopMoveCommand cmd[16]={0};for(unsigned i=0;i<players;++i)cmd[i].controls_enabled=1;
                CHECK(ssa_coop_session_step(s,info.generation,0,cmd,players)==1 && ssa_coop_agreement_describe(s,&d)==-1);++guards;
                CHECK(ssa_coop_session_close(&s)==1 && ssa_coop_session_open(&s,data,n,0,observer,rom,rn,NULL)==1);
                CHECK(ssa_coop_session_lifecycle_start(s,1,0)==1 && ssa_coop_session_info(s,&info)==1);
                CHECK(ssa_coop_session_friendly_fire_set(s,info.generation,0,ff)==1 && ssa_coop_session_info(s,&info)==1);
                CHECK(ssa_coop_session_friendly_fire_set(s,info.generation,0,!ff)==1 && ssa_coop_session_info(s,&info)==1);
                CHECK(ssa_coop_session_friendly_fire_set(s,info.generation,0,ff)==1 && ssa_coop_session_info(s,&info)==1);
                CHECK(ssa_coop_agreement_describe(s,&d)==-1 && !memcmp(&d,&old,sizeof d));++guards;
                CHECK(ssa_coop_session_close(&s)==1);++cases;
            }
            peers[0]=ssa_coop_agreement_host(0,&descriptors[0],0);CHECK(peers[0]);
            for(unsigned i=1;i<players;++i){peers[i]=ssa_coop_agreement_join("127.0.0.1",ssa_coop_agreement_port(peers[0]),&descriptors[i],i,0);CHECK(peers[i]);}
            uint64_t now;for(now=0;now<5000;now+=5){unsigned agreed=0;for(unsigned i=0;i<players;++i){CHECK(ssa_coop_agreement_poll(peers[i],now)==0);agreed+=ssa_coop_agreement_info(peers[i]).state==SSA_COOP_AGREEMENT_AGREED;}if(agreed==players)break;}
            CHECK(now<5000);for(unsigned i=0;i<players;++i)ssa_coop_agreement_close(peers[i]);
        }free(data);
    }free(rom);printf("PASS native co-op descriptors: %u observer/rule cases, %u guards; immutable content/ROM identity, lifecycle, tick0 and real UDP agreement\n",cases,guards);return 0;
}
