/* Internal portable builder shared by Vulkan and the sanitizer fixture. */
typedef struct OverlayRect {uint32_t left,top,right,bottom,color,mode,pad0,pad1;} OverlayRect;
typedef struct OverlayBins {uint32_t *words;size_t capacity,count;uint32_t bin_offset,list_offset,tiles_x;} OverlayBins;
static int overlay_reserve(OverlayBins *b,size_t count)
{
    if(count<=b->capacity)return 1;
    if(count>SIZE_MAX/sizeof(uint32_t))return 0;
    uint32_t *words=realloc(b->words,count*sizeof(uint32_t));if(!words)return 0;
    b->words=words;b->capacity=count;return 1;
}
static int overlay_bins(OverlayBins *b,const OverlayRect *rects,size_t count,unsigned width,unsigned height,size_t max_words)
{
    if(!b || (!rects && count) || count>262144 || !width || !height || width>INT_MAX || height>INT_MAX)return 0;
    size_t tx=((size_t)width+31)/32,ty=((size_t)height+31)/32;
    if(tx>SIZE_MAX/ty)return 0;
    size_t tiles=tx*ty,rect_words=count*8,refs=0;
    if(max_words>UINT32_MAX)max_words=UINT32_MAX;
    if(rect_words>max_words || tiles>(max_words-rect_words)/2)return 0;
    size_t head=rect_words+tiles*2;
    for(size_t i=0;i<count;++i){const OverlayRect *q=rects+i;
        if(q->left>=q->right || q->top>=q->bottom || q->right>width || q->bottom>height || q->mode>258)return 0;
        size_t n=((q->right-1)/32-q->left/32+1)*((size_t)(q->bottom-1)/32-q->top/32+1);
        if(n>max_words-head-refs)return 0;
        refs+=n;
    }
    if(!overlay_reserve(b,head+refs))return 0;
    if(rect_words)memcpy(b->words,rects,rect_words*4);
    memset(b->words+rect_words,0,tiles*8);
    for(size_t i=0;i<count;++i){const OverlayRect *q=rects+i;
        for(unsigned y=q->top/32;y<=(q->bottom-1)/32;++y)for(unsigned x=q->left/32;x<=(q->right-1)/32;++x)
            ++b->words[rect_words+2*((size_t)y*tx+x)+1];
    }
    uint32_t cursor=0;
    for(size_t i=0;i<tiles;++i){uint32_t *bin=b->words+rect_words+2*i,n=bin[1];bin[0]=cursor;bin[1]=0;cursor+=n;}
    for(size_t i=0;i<count;++i){const OverlayRect *q=rects+i;
        for(unsigned y=q->top/32;y<=(q->bottom-1)/32;++y)for(unsigned x=q->left/32;x<=(q->right-1)/32;++x){
            uint32_t *bin=b->words+rect_words+2*((size_t)y*tx+x);b->words[head+bin[0]+bin[1]++]=(uint32_t)i;}
    }
    b->count=head+refs;b->bin_offset=(uint32_t)rect_words;b->list_offset=(uint32_t)head;b->tiles_x=(uint32_t)tx;return 1;
}
