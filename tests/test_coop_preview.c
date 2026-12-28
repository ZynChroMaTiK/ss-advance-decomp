#include "ssa/coop_preview.h"
#include "ssa/room_preview.h"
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
#define CHECK(x) do{if(!(x)){fprintf(stderr,"coop admission line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned calls,stop;
static int proceed(void *unused){(void)unused;return ++calls<stop;}
static unsigned char *read_file(const PathChar *path,size_t *size){FILE *f=open_input(path);long n;unsigned char *p;
    CHECK(f && !fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0 && n<=65*1024*1024 && !fseek(f,0,SEEK_SET));p=malloc(n);CHECK(p && fread(p,1,n,f)==(size_t)n);fclose(f);*size=n;return p;}
int main(int argc,PathChar **argv){SsaCoopPreview *c=calloc(1,sizeof(*c));SsaCampaignPreview *single=calloc(1,sizeof(*single));SsaRoomPreview *room=calloc(1,sizeof(*room));size_t size;unsigned char *data;
    CHECK(argc>=4 && c && single && room);data=read_file(argv[1],&size);
    CHECK(ssa_campaign_preview_load(single,data,size)==-1 && !single->storage);
    CHECK(ssa_room_preview_load(room,data,size)==-1 && ssa_arena_preview_load(room,data,size)==-1 && !room->loaded);
    CHECK(ssa_coop_preview_load(c,data,size)==1 && c->loaded && c->campaign.count==2 && c->player_count>=2);
    CHECK(!c->campaign.active && !c->campaign.has_entry && !c->campaign.complete);
    CHECK(ssa_campaign_preview_load(single,c->campaign.storage,c->campaign.size)==1 && !memcmp(single->identity,c->campaign.identity,32));
    for(unsigned i=0;i<2;++i){CHECK(ssa_room_preview_load(room,c->campaign.maps[i],c->campaign.map_sizes[i])==1);
        CHECK(room->gameplay.count==2 && room->gameplay.actors[0].type==5 && room->gameplay.actors[1].type==26);
        CHECK(c->starts[i][0].x==room->start.x && c->starts[i][0].y==room->start.y && c->starts[i][0].heading==room->start.heading);
        for(unsigned j=0;j<c->player_count;++j)CHECK(c->starts[i][j].x==room->start.x+192*(j%4) && c->starts[i][j].y==room->start.y+192*(j/4) && !c->starts[i][j].z);
        SsaSpawnMarker bad[16],before[16];memcpy(bad,c->starts[i],sizeof bad);bad[1]=bad[0];memcpy(before,bad,sizeof before);
        CHECK(ssa_room_preview_coop_starts(room,bad,c->player_count,c->campaign.exits[i])==-1 && !memcmp(before,bad,sizeof bad));ssa_room_preview_free(room);}
    uint8_t identity[32];memcpy(identity,c->identity,32);CHECK(ssa_coop_preview_load(c,data,size)==-1 && !memcmp(identity,c->identity,32));
    ssa_campaign_preview_free(single);ssa_coop_preview_free(c);
    /* Cancellation at every budget checkpoint must leave the output empty. */
    for(stop=1;stop<100;++stop){calls=0;SsaLoadControl control={proceed,NULL};int result=ssa_coop_preview_load_controlled(c,data,size,&control);
        if(result==1){CHECK(!memcmp(identity,c->identity,32));ssa_coop_preview_free(c);break;}
        CHECK(result==-1 && !c->loaded && !c->campaign.storage && !c->player_count);}
    CHECK(stop<100);free(data);
    data=read_file(argv[2],&size);CHECK(ssa_coop_preview_load(c,data,size)==1 && memcmp(identity,c->identity,32));ssa_coop_preview_free(c);free(data);
    for(int arg=3;arg<argc;++arg){data=read_file(argv[arg],&size);CHECK(ssa_coop_preview_load(c,data,size)==-1 && !c->loaded && !c->campaign.storage);free(data);}
    free(c);free(single);free(room);printf("PASS co-op admission: owned unchanged campaign, canonical starts, changed-heading identity, single-player/arena isolation, atomic rejection, %u cancellation checkpoints; %d malformed previews; no active game\n",stop-1,argc-3);return 0;
}
