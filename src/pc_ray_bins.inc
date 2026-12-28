/* Portable checked packing of ordered native godray spans for the GPU.
 * Build in ordinary CPU memory, then upload once; mapped upload memory need
 * not support fast read/modify/write of row counters. */
typedef struct DeviceRay {uint32_t words[32];} DeviceRay;
typedef struct RayBins {uint32_t *words;size_t capacity,count;uint32_t rows,commands;} RayBins;
static int ray_bins(RayBins *b,const DeviceRay *rays,size_t count,const uint16_t *palette,
    const uint8_t *tables,unsigned table_count,unsigned width,unsigned height,size_t max_words)
{
    if(!b || !palette || (!rays && count) || (!tables && table_count) || count>262144 || table_count>257 ||
       !width || !height || width>INT_MAX || height>INT_MAX)return 0;
    size_t rows=256+(size_t)table_count*1088;
    if(height>(SIZE_MAX-rows)/2)return 0;
    size_t list=rows+(size_t)height*2;
    if(count>(SIZE_MAX-list)/33)return 0;
    size_t commands=list+count,words=commands+count*32;
    if(words>max_words || words>UINT32_MAX || words>SIZE_MAX/4)return 0;
    for(size_t i=0;i<count;++i){const uint32_t *w=rays[i].words;
        if(w[0]>=width || w[1]>=height || !w[2] || w[2]>width-w[0] || w[6]>1 ||
           w[5]<256 || w[5]>=rows || (w[5]-256)%1088)return 0;
    }
    if(words>b->capacity){uint32_t *p=realloc(b->words,words*4);if(!p)return 0;b->words=p;b->capacity=words;}
    uint32_t *data=b->words;
    for(unsigned i=0;i<256;++i)data[i]=palette[i];
    if(table_count)memcpy(data+256,tables,(size_t)table_count*4352);
    memset(data+rows,0,(size_t)height*8);
    for(size_t i=0;i<count;++i)++data[rows+rays[i].words[1]*2+1];
    uint32_t cursor=(uint32_t)list;
    for(unsigned y=0;y<height;++y){uint32_t *bin=data+rows+(size_t)y*2,n=bin[1];bin[0]=cursor;bin[1]=0;cursor+=n;}
    for(size_t i=0;i<count;++i){uint32_t *bin=data+rows+rays[i].words[1]*2;
        data[bin[0]+bin[1]++]=(uint32_t)i;memcpy(data+commands+i*32,rays[i].words,128);}
    b->count=words;b->rows=(uint32_t)rows;b->commands=(uint32_t)commands;return 1;
}
