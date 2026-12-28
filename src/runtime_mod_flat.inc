/* Flat v2 delivery adapter. Archives exist only in temporary memory to reuse
 * the mandatory, independently validated legacy consumers. Nothing is extracted. */
typedef struct FlatEntry {Entry entry;char name[64];unsigned used;} FlatEntry;
static void flat_w16(uint8_t *p,unsigned v){p[0]=(uint8_t)v;p[1]=(uint8_t)(v>>8);}
static void flat_w32(uint8_t *p,uint32_t v){flat_w16(p,v);flat_w16(p+2,v>>16);}
static int flat_compare(const void *a,const void *b){return strcmp(((const FlatEntry *)a)->name,((const FlatEntry *)b)->name);}
static unsigned flat_archive(const uint8_t *p,size_t n,FlatEntry files[59]){
    size_t at=0,central;unsigned i,count;const uint8_t *end;
    if(!p || n<22 || n>SSA_MOD_MAX_BYTES)return 0;
    end=p+n-22;count=u16(end+10);
    if(count<3 || count>59 || u32(end)!=0x06054b50 || u16(end+8)!=count || u16(end+4) || u16(end+6) || u16(end+20))return 0;
    memset(files,0,59*sizeof(*files));
    for(i=0;i<count;++i){size_t len,bytes,j;Entry *e=&files[i].entry;
        if(!span(n,at,30) || u32(p+at)!=0x04034b50 || u16(p+at+6) || u16(p+at+8) || u16(p+at+28))return 0;
        len=u16(p+at+26);bytes=u32(p+at+18);
        if(!len || len>=64 || !bytes || bytes>64u*1024u*1024u || bytes!=u32(p+at+22) ||
           !span(n,at+30,len) || !span(n,at+30+len,bytes))return 0;
        for(j=0;j<len;++j)if(p[at+30+j]<32 || p[at+30+j]>126)return 0;
        memcpy(files[i].name,p+at+30,len);
        if(!strcmp(files[i].name,"mod.json") && bytes>4096)return 0;
        *e=(Entry){p+at+30+len,bytes,at,u32(p+at+14),0};
        if(ssa_preview_crc32(e->data,bytes)!=e->crc)return 0;
        at+=30+len+bytes;
    }
    central=at;
    for(i=0;i<count;++i){Entry *e=&files[i].entry;size_t len=strlen(files[i].name);
        if(!span(n,at,46+len) || u32(p+at)!=0x02014b50 || u16(p+at+8) || u16(p+at+10) ||
           u32(p+at+16)!=e->crc || u32(p+at+20)!=e->size || u32(p+at+24)!=e->size || u16(p+at+28)!=len ||
           u16(p+at+30) || u16(p+at+32) || u16(p+at+34) || ((u32(p+at+38)>>16)&0170000)!=0100000 ||
           u32(p+at+42)!=e->offset || memcmp(p+at+46,files[i].name,len))return 0;
        at+=46+len;
    }
    if(at!=n-22 || u32(end+12)!=at-central || u32(end+16)!=central)return 0;
    qsort(files,count,sizeof(*files),flat_compare);
    for(i=1;i<count;++i)if(!strcmp(files[i-1].name,files[i].name))return 0;
    return count;
}
static int flat_take(FlatEntry *files,unsigned count,const char *name,Entry *out){unsigned i;
    for(i=0;i<count;++i)if(!strcmp(files[i].name,name)){
        if(files[i].used)return 0;
        files[i].used=1;*out=files[i].entry;return 1;
    }
    return 0;
}
static void flat_digest(const FlatEntry *files,unsigned count,uint8_t out[32]){
    uint8_t records[8+59*100]={0};size_t at=8;unsigned i;
    memcpy(records,"SSAFILE2",8);
    for(i=0;i<count;++i)if(strcmp(files[i].name,"mod.json")){
        memcpy(records+at,files[i].name,strlen(files[i].name));
        flat_w32(records+at+64,(uint32_t)files[i].entry.size);
        ssa_preview_sha256(files[i].entry.data,files[i].entry.size,records+at+68);at+=100;
    }
    ssa_preview_sha256(records,at,out);
}
/* Canonical bounded STORED ZIPs for the existing consumers, never disk files. */
static uint8_t *flat_zip(FlatEntry *files,unsigned count,size_t limit,size_t *size){
    size_t n=22,at=0,central;unsigned i;uint8_t *p;
    qsort(files,count,sizeof(*files),flat_compare);
    for(i=0;i<count;++i){size_t add=76+2*strlen(files[i].name);
        if(files[i].entry.size>limit || n>limit-files[i].entry.size)return NULL;
        n+=files[i].entry.size;if(add>limit || n>limit-add)return NULL;n+=add;
    }
    p=calloc(1,n);if(!p)return NULL;
    for(i=0;i<count;++i){Entry *e=&files[i].entry;size_t len=strlen(files[i].name);
        e->offset=at;e->crc=ssa_preview_crc32(e->data,e->size);
        flat_w32(p+at,0x04034b50);flat_w16(p+at+4,20);flat_w32(p+at+14,e->crc);
        flat_w32(p+at+18,(uint32_t)e->size);flat_w32(p+at+22,(uint32_t)e->size);flat_w16(p+at+26,(unsigned)len);
        memcpy(p+at+30,files[i].name,len);memcpy(p+at+30+len,e->data,e->size);at+=30+len+e->size;
    }
    central=at;
    for(i=0;i<count;++i){Entry *e=&files[i].entry;size_t len=strlen(files[i].name);
        flat_w32(p+at,0x02014b50);flat_w16(p+at+4,0x314);flat_w16(p+at+6,20);flat_w32(p+at+16,e->crc);
        flat_w32(p+at+20,(uint32_t)e->size);flat_w32(p+at+24,(uint32_t)e->size);flat_w16(p+at+28,(unsigned)len);
        flat_w32(p+at+38,0100644u<<16);flat_w32(p+at+42,(uint32_t)e->offset);
        memcpy(p+at+46,files[i].name,len);at+=46+len;
    }
    flat_w32(p+at,0x06054b50);flat_w16(p+at+8,count);flat_w16(p+at+10,count);
    flat_w32(p+at+12,(uint32_t)(at-central));flat_w32(p+at+16,(uint32_t)central);*size=n;return p;
}
static int flat_member(FlatEntry *files,unsigned count,const char *path,const char *name,FlatEntry *out){
    memset(out,0,sizeof(*out));
    if(strlen(name)>=sizeof(out->name) || !flat_take(files,count,path,&out->entry))return 0;
    memcpy(out->name,name,strlen(name)+1);return 1;
}
static uint8_t *flat_compile(FlatEntry *files,unsigned count,unsigned kind,size_t *size){
    FlatEntry root[23]={0};uint8_t *maps[16]={0},*result=NULL;unsigned entries=0,i,j,map_count=0;
    if(kind==SSA_MOD_ARENA){
        static const char *names[]={"map.wod","preview.json","scene.bin","starts.bin"};
        for(i=0;i<4;++i){char path[64];snprintf(path,sizeof path,"content/%s",names[i]);
            if(!flat_member(files,count,path,names[i],&root[i]))goto done;}
        entries=4;
    }else if(kind==SSA_MOD_TEXTURES){
        if(!flat_member(files,count,"content/overrides.bin","overrides.bin",&root[0]) ||
           !flat_member(files,count,"content/preview.json","preview.json",&root[1]))goto done;
        entries=2;
    }else{
        if(!flat_member(files,count,"content/campaign.bin","campaign.bin",&root[0]) ||
           !flat_member(files,count,"content/campaign.json","campaign.json",&root[1]) || root[0].entry.size<12)goto done;
        entries=2;map_count=u16(root[0].entry.data+8);if(!map_count || map_count>16)goto done;
        for(i=0;i<count;++i)if(!strcmp(files[i].name,"content/content.lock.json")){
            if(!flat_member(files,count,"content/content.lock.json","content.lock.json",&root[entries++]) ||
               !flat_member(files,count,"content/resolution.bin","resolution.bin",&root[entries++]))goto done;
            break;
        }
        for(i=0;i<map_count;++i){
            static const char *names[]={"map.wod","preview.json","scene.bin"};FlatEntry map[3];
            char path[64];size_t bytes=0;
            for(j=0;j<3;++j){snprintf(path,sizeof(path),"content/maps/%03u/%s",i,names[j]);
                if(!flat_member(files,count,path,names[j],&map[j]))goto done;}
            maps[i]=flat_zip(map,3,8u*1024u*1024u,&bytes);if(!maps[i])goto done;
            snprintf(root[entries].name,sizeof(root[entries].name),"maps/%03u.zip",i);
            root[entries++].entry=(Entry){maps[i],bytes,0,0,0};
        }
    }
    if(kind==SSA_MOD_CAMPAIGN)for(i=0;i<count;++i)if(!strcmp(files[i].name,"content/music.bin")){
        if(!flat_member(files,count,"content/music.bin","music.bin",&root[entries++]))goto done;break;
    }
    if(kind==SSA_MOD_CAMPAIGN)for(i=0;i<count;++i)if(!strcmp(files[i].name,"content/presentation.bin")){
        if(!flat_member(files,count,"content/presentation.bin","presentation.bin",&root[entries++]))goto done;break;
    }
    if(kind==SSA_MOD_CAMPAIGN)for(i=0;i<count;++i)if(!strcmp(files[i].name,"content/sounds.bin")){
        if(!flat_member(files,count,"content/sounds.bin","sounds.bin",&root[entries++]))goto done;break;
    }
    for(i=0;i<count;++i)if(!files[i].used)goto done;
    result=flat_zip(root,entries,(kind==SSA_MOD_TEXTURES || kind==SSA_MOD_ARENA?8u:64u)*1024u*1024u,size);
done:for(i=0;i<16;++i)free(maps[i]);return result;
}
