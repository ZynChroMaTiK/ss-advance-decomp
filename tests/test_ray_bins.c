#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>
#include "../src/pc_ray_bins.inc"
static unsigned checks,seed=0x9e3779b9;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"ray bins line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static unsigned next(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void)
{
    RayBins b={0};DeviceRay rays[1000];uint16_t palette[256];uint8_t tables[4*4352];
    for(unsigned i=0;i<256;++i)palette[i]=(uint16_t)next();
    for(unsigned i=0;i<sizeof tables;++i)tables[i]=(uint8_t)next();
    for(unsigned frame=0;frame<300;++frame){unsigned w=1+next()%2000,h=1+next()%1200,n=next()%1000;
        for(unsigned i=0;i<n;++i){uint32_t *r=rays[i].words;for(unsigned j=0;j<32;++j)r[j]=next();
            r[0]=next()%w;r[1]=next()%h;r[2]=1+next()%(w-r[0]);r[5]=256+1088*(next()%4);r[6]=next()&1;}
        CHECK(ray_bins(&b,rays,n,palette,tables,4,w,h,UINT32_MAX));
        for(unsigned i=0;i<256;++i)CHECK(b.words[i]==palette[i]);
        CHECK(!memcmp(b.words+256,tables,sizeof tables));
        unsigned seen=0;
        for(unsigned y=0;y<h;++y){const uint32_t *row=b.words+b.rows+y*2;unsigned at=0;
            CHECK(row[0]>=b.rows+2*h && (size_t)row[0]+row[1]<=b.commands);
            for(unsigned i=0;i<n;++i)if(rays[i].words[1]==y){CHECK(at<row[1] && b.words[row[0]+at++]==i);
                CHECK(!memcmp(b.words+b.commands+i*32,rays[i].words,128));++seen;}
            CHECK(at==row[1]);}
        CHECK(seen==n);
        size_t count=b.count;uint32_t last=b.words[count-1];
        CHECK(!ray_bins(&b,rays,n,palette,tables,4,w,h,count-1));CHECK(b.count==count && b.words[count-1]==last);
    }
    DeviceRay r={{0}};r.words[2]=1;r.words[5]=256;
    CHECK(ray_bins(&b,&r,1,palette,tables,1,1,1,UINT32_MAX));
    for(unsigned field=0;field<7;++field){DeviceRay bad=r;
        if(field==3 || field==4)continue;
        bad.words[field]=UINT32_MAX;size_t count=b.count;uint32_t before=b.words[b.commands];
        CHECK(!ray_bins(&b,&bad,1,palette,tables,1,1,1,UINT32_MAX));CHECK(b.count==count && b.words[b.commands]==before);}
    CHECK(!ray_bins(&b,NULL,1,palette,tables,1,1,1,UINT32_MAX));
    CHECK(!ray_bins(&b,&r,262145,palette,tables,1,1,1,UINT32_MAX));
    CHECK(!ray_bins(&b,&r,1,palette,tables,258,1,1,UINT32_MAX));
    CHECK(!ray_bins(&b,&r,1,palette,tables,1,UINT32_MAX,1,UINT32_MAX));
    CHECK(!ray_bins(&b,&r,1,palette,tables,1,1,UINT32_MAX,UINT32_MAX));
    CHECK(ray_bins(&b,NULL,0,palette,NULL,0,1,1,UINT32_MAX));
    free(b.words);printf("PASS ray bins: %u checks, 300 ordered random frames and invalid-input guards\n",checks);return 0;
}
