#include "ssa/campaign_preview.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"campaign link line%d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void load(SsaCampaignPreview *c,const char *path,int valid){FILE *f=fopen(path,"rb");long n;uint8_t *bytes;
    CHECK(f);CHECK(!fseek(f,0,SEEK_END));n=ftell(f);CHECK(n>0);rewind(f);bytes=malloc((size_t)n);CHECK(bytes);
    CHECK(fread(bytes,1,(size_t)n,f)==(size_t)n);fclose(f);
    CHECK(ssa_campaign_preview_load(c,bytes,(size_t)n)==(valid?1:-1));free(bytes);
}
int main(int argc,char **argv){SsaCampaignPreview a={0},b={0},c={0};int i;
    CHECK(argc>=4);load(&a,argv[1],1);load(&b,argv[2],1);load(&c,argv[3],1);
    CHECK(!memcmp(a.identity,b.identity,32));CHECK(memcmp(a.identity,c.identity,32));
    ssa_campaign_preview_free(&c);
    for(i=4;i<argc;++i){load(&c,argv[i],0);CHECK(!c.storage);}
    ssa_campaign_preview_free(&a);ssa_campaign_preview_free(&b);
    puts("PASS: linked campaign identity ignores ZIP metadata, binds package resolution, rejects malformed lock/hash/profile entries");return 0;
}
