/* Static map-preview admission. Included by room_preview.c; never used for ROM
 * maps. Reconstruct source sectors and prove BSP ownership before game init. */
#include <math.h>
#define MP_LINES 5120
#define MP_SECTORS 2048
#define MP_LEAVES 2048
#define MP_SEGMENTS 9216
#define MP_VERTICES 8192
typedef struct MpPoint {double x,y;} MpPoint;
typedef struct MpSector {unsigned count;MpPoint points[512];} MpSector;
typedef struct MpWorkspace {
    MpSector sectors[MP_SECTORS];
    unsigned side_use[2*MP_LINES],segment_use[MP_SEGMENTS];
    uint8_t adjacency[MP_SECTORS][MP_SECTORS],visited[MP_SECTORS];
} MpWorkspace;
static double mp_cross(MpPoint a,MpPoint b,MpPoint p){return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);}
static MpPoint mp_vertex(const SsaMapAssets *m,unsigned i){const uint8_t *v=m->data+m->vertices+4*i;MpPoint p={(double)s16(v),(double)s16(v+2)};return p;}
static int mp_equal(MpPoint a,MpPoint b){return a.x==b.x && a.y==b.y;}
static int mp_between(MpPoint a,MpPoint b,MpPoint p){
    return !mp_cross(a,b,p) && p.x>=fmin(a.x,b.x) && p.x<=fmax(a.x,b.x) && p.y>=fmin(a.y,b.y) && p.y<=fmax(a.y,b.y);}
static int mp_start_clear(MpPoint a,MpPoint b,MpPoint p){
    double dx=b.x-a.x,dy=b.y-a.y,x=p.x-a.x,y=p.y-a.y;
    double t=x*dx+y*dy,len=dx*dx+dy*dy,c=mp_cross(a,b,p);
    if(t>=len){x=p.x-b.x;y=p.y-b.y;}
    return t<=0 || t>=len ? x*x+y*y>=2304 : c*c>=2304*len;
}
static int mp_inside(const MpSector *s,MpPoint p,int strict){unsigned i;
    int hit=0;
    for(i=0;i<s->count;++i){
        MpPoint a=s->points[i],b=s->points[(i+1)%s->count];
        if(mp_between(a,b,p))return !strict;
        if((a.y>p.y)!=(b.y>p.y) && (mp_cross(a,b,p)>0)==(b.y>a.y))hit=!hit;
    }
    return hit;
}
/* A sector tree stores exact bounds for each branch. Reconstruct from
 * admitted sector outlines and already validated children, bottom up. */
static int mp_box(const SsaMapAssets *m,const MpSector *sectors,unsigned child,const uint8_t *box){
    int bounds[4]={32767,32767,-32768,-32768};
    unsigned i,k;
    if(child&32768){
        const MpSector *s=&sectors[child&32767];
        for(i=0;i<s->count;i++){
            int x=(int)s->points[i].x,y=(int)s->points[i].y;
            if(x<bounds[0])bounds[0]=x;
            if(y<bounds[1])bounds[1]=y;
            if(x>bounds[2])bounds[2]=x;
            if(y>bounds[3])bounds[3]=y;
        }
    }else{
        const uint8_t *b=m->data+m->nodes+32*child+8;
        for(k=0;k<4;k++){
            int a=s16(b+2*k),c=s16(b+8+2*k);
            bounds[k]=k<2?(a<c?a:c):(a>c?a:c);
        }
    }
    for(k=0;k<4;k++)if(bounds[k]!=s16(box+2*k))return 0;
    return 1;
}
static unsigned mp_clip(MpPoint out[512],const MpPoint *in,unsigned count,MpPoint a,MpPoint b,int sign){
    unsigned i,n=0;for(i=0;i<count;++i){MpPoint p=in[i],q=in[(i+1)%count];double cp=sign*mp_cross(a,b,p),cq=sign*mp_cross(a,b,q);
        if(cp>=0){if(n==512)return 513;out[n++]=p;}
        if(cp*cq<0){double t=cp/(cp-cq);MpPoint r={p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t};if(n==512)return 513;out[n++]=r;}}
    return n;
}
static int geometry_map_inner(const SsaMapAssets *m,SsaSpawnMarker *start,unsigned gameplay,unsigned architecture,MpWorkspace *workspace){
    MpSector *sectors=workspace->sectors;unsigned *side_use=workspace->side_use,*segment_use=workspace->segment_use;
    uint8_t (*adjacency)[MP_SECTORS]=workspace->adjacency,*visited=workspace->visited;
    unsigned node_parent[MP_LEAVES],leaf_parent[MP_LEAVES],node_side[MP_LEAVES],leaf_side[MP_LEAVES];
    unsigned i,j,k,sd,expected=0,start_sector=MP_SECTORS;MpPoint position={start->x,start->y};
    int bound=m->wide_coordinates?32000:8192,block_size=m->wide_coordinates?256:128;
    double minx=32000,miny=32000,maxx=-32000,maxy=-32000;const uint8_t *block;
    visited[0]=1;
    if(m->thing_count || !m->sector_count || m->sector_count>2047 || m->line_count<3 || m->line_count>MP_LINES ||
       m->vertex_count<3 || m->vertex_count>MP_VERTICES || !m->side_count || m->side_count>2*MP_LINES ||
       !m->segment_count || m->segment_count>MP_SEGMENTS || m->node_count>=MP_LEAVES ||
       !m->texture_count || m->texture_count>64 || !m->blockmap || !m->reject)return 0;
    if(m->sector_tree && !m->wide_coordinates && (m->sector_count>512 || m->line_count>2048 || m->segment_count>4096 || m->vertex_count>4096))return 0;
    if(m->sector_tree){if(!architecture || m->node_count+1!=m->leaf_count || m->leaf_count!=m->sector_count)return 0;}
    else if(!m->node_count || m->leaf_count!=m->node_count+1 || m->sector_count>128 || m->line_count>384 ||
            m->segment_count>768 || m->vertex_count>1024 || m->leaf_count>256)return 0;
    if(!architecture && (m->sector_count>16 || m->line_count>96 || m->segment_count>96 || m->vertex_count>256 || m->leaf_count>64))return 0;
    for(i=0;i<m->vertex_count;++i){MpPoint p=mp_vertex(m,i);
        if(p.x< -bound || p.x>bound || p.y< -bound || p.y>bound)return 0;
        minx=fmin(minx,p.x);maxx=fmax(maxx,p.x);miny=fmin(miny,p.y);maxy=fmax(maxy,p.y);
        for(j=0;j<i;++j)if(mp_equal(p,mp_vertex(m,j)))return 0;
    }
    if(maxx-minx>(m->wide_coordinates?64000:m->sector_tree?16384:architecture?8192:4096) || maxy-miny>(m->wide_coordinates?64000:m->sector_tree?16384:architecture?8192:4096))return 0;
    for(i=0;i<m->line_count;++i){const uint8_t *line=m->data+m->lines+40*i;unsigned flags=u16(line+26);
        MpPoint a=mp_vertex(m,u16(line)),b=mp_vertex(m,u16(line+2));
        if(fabs(b.x-a.x)>32767 || fabs(b.y-a.y)>32767)return 0;
        if(mp_equal(a,b) || (flags!=1 && flags!=4 && !(m->masked_portals && flags==5)) || u16(line+36) || u16(line+38))return 0;
        if(flags==1 && (u16(line+10)!=65535 || u16(line+14)!=65535))return 0;
        if((flags&4) && (u16(line+12)==u16(line+14) || u16(line+14)>=m->sector_count))return 0;
        for(sd=0;sd<((flags&4)?2u:1u);++sd){unsigned si=u16(line+8+2*sd),sec=u16(line+12+2*sd);const uint8_t *side;
            if(si>=m->side_count || sec>=m->sector_count || side_use[si]++)return 0;
            side=m->data+m->sides+12*si;if(u16(side+10)!=sec)return 0;
            for(k=4;k<=8;k+=2)if(u16(side+k)!=65535 && u16(side+k)>=m->texture_count)return 0;
            if(flags==1){if(u16(side+6)==65535 || u16(side+4)!=65535 || u16(side+8)!=65535)return 0;}
            else{const uint8_t *front=m->data+m->sectors+20*sec,*back=m->data+m->sectors+20*u16(line+12+2*(sd^1));
                if((!m->masked_portals && u16(side+6)!=65535) || (s16(front+2)>s16(back+2) && u16(side+4)==65535) ||
                   (s16(front)<s16(back) && u16(side+8)==65535) || (!m->sector_tree && fmin(s16(front+2),s16(back+2))<=fmax(s16(front),s16(back))))return 0;
                adjacency[sec][u16(line+12+2*(sd^1))]=1;}
        }
        for(j=0;j<i;++j){const uint8_t *other=m->data+m->lines+40*j;MpPoint c=mp_vertex(m,u16(other)),d=mp_vertex(m,u16(other+2));
            if((mp_equal(a,c) && mp_equal(b,d)) || (mp_equal(a,d) && mp_equal(b,c)) ||
               (mp_cross(a,b,c)*mp_cross(a,b,d)<0 && mp_cross(c,d,a)*mp_cross(c,d,b)<0))return 0;
            if((!mp_equal(c,a) && !mp_equal(c,b) && mp_between(a,b,c)) || (!mp_equal(d,a) && !mp_equal(d,b) && mp_between(a,b,d)) ||
               (!mp_equal(a,c) && !mp_equal(a,d) && mp_between(c,d,a)) || (!mp_equal(b,c) && !mp_equal(b,d) && mp_between(c,d,b)))return 0;
        }
    }
    for(i=0;i<m->side_count;++i)if(side_use[i]!=1)return 0;
    if(m->masked_portals){unsigned fences=0,uses[64]={0};
        for(i=0;i<m->line_count;++i){const uint8_t *l=m->data+m->lines+40*i;unsigned flags=u16(l+26);
            const uint8_t *a=m->data+m->sides+12*u16(l+8);
            if(flags&4){const uint8_t *b=m->data+m->sides+12*u16(l+10);
                if(u16(a+6)!=u16(b+6) || ((flags==5)!=(u16(a+6)!=65535)))return 0;
                if(u16(a+6)!=65535){if(s16(a+2) || s16(b+2))return 0;++fences;}
            }
            for(sd=0;sd<((flags&4)?2u:1u);++sd){const uint8_t *s=m->data+m->sides+12*u16(l+8+2*sd);
                for(k=4;k<=8;k+=2)if(u16(s+k)!=65535)uses[u16(s+k)]|=(flags&4) && k==6?2:1;
            }
        }
        if(!fences || fences>(m->sector_tree?128u:16u))return 0;
        for(i=0;i<m->texture_count;++i)if(uses[i]==3)return 0;
    }
    for(i=0;i<m->sector_count;++i){const uint8_t *sec=m->data+m->sectors+20*i;unsigned first=MP_VERTICES,current=MP_VERTICES,edges=0,used[MP_LINES]={0};double area=0;
        if(s16(sec)<-2048 || s16(sec)>2048 || s16(sec+2)-s16(sec)<128 || s16(sec+2)-s16(sec)>4096 ||
           u16(sec+4) || u16(sec+6) || u16(sec+16) || u16(sec+18) || !sec[10] || sec[10]==35 || sec[10]==255 || (!sec[11] && !gameplay))return 0;
        for(j=0;j<m->line_count;++j){const uint8_t *line=m->data+m->lines+40*j;
            for(sd=0;sd<2;++sd)if(u16(line+12+sd*2)==i){unsigned v=u16(line+sd*2);++edges;if(v<first)first=v;}}
        if(edges<3 || edges>512)return 0;
        current=first;
        for(j=0;j<edges;++j){unsigned found=0,next=MP_VERTICES;
            sectors[i].points[j]=mp_vertex(m,current);
            for(k=0;k<m->line_count;++k){const uint8_t *line=m->data+m->lines+40*k;
                for(sd=0;sd<2;++sd)if(u16(line+12+sd*2)==i && u16(line+sd*2)==current){
                    if(used[k]++ || found++)return 0;
                    next=u16(line+2*(sd^1));}}
            if(!found || (next==first && j+1!=edges))return 0;
            current=next;
        }
        if(current!=first)return 0;
        sectors[i].count=edges;
        for(j=0;j<edges;++j){MpPoint a=sectors[i].points[j],b=sectors[i].points[(j+1)%edges];area+=a.x*b.y-b.x*a.y;
            if(!m->sector_tree)for(k=0;k<edges;++k)if(mp_cross(a,b,sectors[i].points[k])>0)return 0;}
        if(area>=0)return 0;
        for(j=0;j<i;++j){for(k=0;k<edges;++k)if(mp_inside(&sectors[j],sectors[i].points[k],1))return 0;
            for(k=0;k<sectors[j].count;++k)if(mp_inside(&sectors[i],sectors[j].points[k],1))return 0;}
        if(mp_inside(&sectors[i],position,1)){
            if(start_sector!=MP_SECTORS)return 0;
            start_sector=i;
            for(j=0;j<edges;++j){MpPoint a=sectors[i].points[j],b=sectors[i].points[(j+1)%edges];double c=mp_cross(a,b,position);
                if(m->sector_tree?!mp_start_clear(a,b,position):c*c<2304*((b.x-a.x)*(b.x-a.x)+(b.y-a.y)*(b.y-a.y)))return 0;}
        }
    }
    if(start_sector==MP_SECTORS)return 0;
    /* Only BSP maps require portal connectivity. Sector-tree maps may contain
     * disconnected regions; their ownership is validated below. */
    if(!m->sector_tree){
        for(i=0;i<m->sector_count;++i)for(j=0;j<m->sector_count;++j)if(visited[j])
            for(k=0;k<m->sector_count;++k)if(adjacency[j][k])visited[k]=1;
        for(i=0;i<m->sector_count;++i)if(!visited[i])return 0;
    }
    memset(node_parent,255,sizeof(node_parent));memset(leaf_parent,255,sizeof(leaf_parent));
    memset(node_side,0,sizeof(node_side));memset(leaf_side,0,sizeof(leaf_side));
    for(i=0;i<m->node_count;++i){const uint8_t *node=m->data+m->nodes+32*i;
        if(m->sector_tree){
            if(memcmp(node,"SSABOX01",8) || u16(node+28) || u16(node+30))return 0;
        }else if(s16(node)<-8192 || s16(node)>8192 || s16(node+2)<-8192 || s16(node+2)>8192 ||
           (!s16(node+4) && !s16(node+6)) || abs(s16(node+4))>(architecture?8192:4096) || abs(s16(node+6))>(architecture?8192:4096) || u16(node+28) || u16(node+30))return 0;
        for(sd=0;sd<2;++sd){unsigned child=u16(node+24+sd*2),index=child&32767;unsigned *parent,*side;
            if(child&32768){if(index>=m->leaf_count)return 0;parent=&leaf_parent[index];side=&leaf_side[index];}
            else{if(index>=i)return 0;parent=&node_parent[index];side=&node_side[index];}
            if(m->sector_tree && !mp_box(m,sectors,child,node+8+sd*8))return 0;
            if(*parent!=~0u)return 0;
            *parent=i;*side=sd;
            if(s16(node+8+sd*8)>s16(node+12+sd*8) || s16(node+10+sd*8)>s16(node+14+sd*8))return 0;
        }
    }
    for(i=0;i+1<m->node_count;++i)if(node_parent[i]==~0u)return 0;
    for(i=0;i<m->leaf_count;++i){const uint8_t *leaf=m->data+m->leaves+8*i;unsigned count=u16(leaf),sec=u16(leaf+4),depth=0;
        unsigned ancestors[MP_LEAVES],branches[MP_LEAVES],parent=leaf_parent[i],branch=leaf_side[i];int region_found=0;
        if((m->node_count && parent==~0u) || !count || u16(leaf+2)!=expected || u16(leaf+6) || sec>=m->sector_count || expected+count>m->segment_count)return 0;
        if(m->sector_tree && (sec!=i || count!=sectors[sec].count))return 0;
        while(parent!=~0u){if(depth>=48)return 0;ancestors[depth]=parent;branches[depth++]=branch;branch=node_side[parent];parent=node_parent[parent];}
        /* Indexed sector leaves must reproduce the complete oriented loop
         * below. Only BSP leaves need half-plane clipping. */
        if(m->sector_tree){region_found=1;depth=0;}
        /* Intersect every source sector with this BSP leaf. A nonempty region
         * must belong to the leaf's sector; conservative bboxes must contain it. */
        for(j=0;!m->sector_tree && j<m->sector_count;++j){MpPoint a[512],b[512];unsigned n=sectors[j].count,t;double area=0;
            memcpy(a,sectors[j].points,n*sizeof(*a));
            for(k=0;k<depth && n;++k){const uint8_t *node=m->data+m->nodes+32*ancestors[k];MpPoint p={s16(node),s16(node+2)},q={p.x+s16(node+4),p.y+s16(node+6)};
                n=mp_clip(b,a,n,p,q,branches[k]?1:-1);if(n>512)return 0;memcpy(a,b,n*sizeof(*a));}
            for(t=0;t<n;++t)area+=a[t].x*a[(t+1)%n].y-a[(t+1)%n].x*a[t].y;
            if(fabs(area)<0.00001)continue;
            if(j!=sec)return 0;
            region_found=1;
            for(k=0;k<depth;++k){const uint8_t *box=m->data+m->nodes+32*ancestors[k]+8+8*branches[k];
                for(t=0;t<n;++t)if(a[t].x<s16(box)-0.00001 || a[t].y<s16(box+2)-0.00001 || a[t].x>s16(box+4)+0.00001 || a[t].y>s16(box+6)+0.00001)return 0;}
        }
        if(!region_found)return 0;
        for(j=expected;j<expected+count;++j){const uint8_t *seg=m->data+m->segments+16*j,*line,*side;MpPoint a,b,p,q;unsigned li=u16(seg+4),direction=u16(seg+8),si,heading,offset;
            if(u16(seg)>=m->vertex_count || u16(seg+2)>=m->vertex_count || li>=m->line_count || direction>1 || u16(seg+12) || u16(seg+14))return 0;
            line=m->data+m->lines+40*li;si=u16(line+8+2*direction);
            if(si>=m->side_count || u16(line+12+2*direction)!=sec)return 0;
            side=m->data+m->sides+12*si;a=mp_vertex(m,u16(seg));b=mp_vertex(m,u16(seg+2));
            if(m->sector_tree){unsigned edge=j-expected;
                if(!mp_equal(a,sectors[sec].points[edge]) || !mp_equal(b,sectors[sec].points[(edge+1)%count]))return 0;}
            p=mp_vertex(m,u16(line+2*direction));q=mp_vertex(m,u16(line+2*(direction^1)));
            if(!mp_between(p,q,a) || !mp_between(p,q,b) || (b.x-a.x)*(q.x-p.x)+(b.y-a.y)*(q.y-p.y)<=0)return 0;
            heading=(unsigned)(long)lround(atan2(q.x-p.x,q.y-p.y)*65536/(2*3.14159265358979323846))&65535;
            offset=(unsigned)(s16(side)+(long)lround(hypot(a.x-p.x,a.y-p.y)))&65535;
            if(u16(seg+6)!=heading || u16(seg+10)!=offset || (!offset && s16(side)))return 0;
            for(k=0;k<depth;++k){const uint8_t *node=m->data+m->nodes+32*ancestors[k];MpPoint v={s16(node),s16(node+2)},w={v.x+s16(node+4),v.y+s16(node+6)};int sign=branches[k]?1:-1;
                if(sign*mp_cross(v,w,a)<0 || sign*mp_cross(v,w,b)<0)return 0;}
            segment_use[j]=1;
        }
        expected+=count;
    }
    if(expected!=m->segment_count)return 0;
    /* Each oriented source line is covered once, without gaps or overlap. */
    for(i=0;i<m->line_count;++i)for(sd=0;sd<2;++sd){const uint8_t *line=m->data+m->lines+40*i;MpPoint p,q;double end,at=0;unsigned steps=0;
        if(u16(line+8+2*sd)==65535)continue;
        p=mp_vertex(m,u16(line+2*sd));q=mp_vertex(m,u16(line+2*(sd^1)));
        end=(q.x-p.x)*(q.x-p.x)+(q.y-p.y)*(q.y-p.y);
        while(at<end){unsigned found=0;double next=at;
            for(j=0;j<m->segment_count;++j){const uint8_t *seg=m->data+m->segments+16*j;MpPoint a,b;
                if(u16(seg+4)!=i || u16(seg+8)!=sd || !segment_use[j])continue;
                a=mp_vertex(m,u16(seg));b=mp_vertex(m,u16(seg+2));
                if((a.x-p.x)*(q.x-p.x)+(a.y-p.y)*(q.y-p.y)==at){++found;next=(b.x-p.x)*(q.x-p.x)+(b.y-p.y)*(q.y-p.y);segment_use[j]=0;}}
            if(found!=1 || next<=at || next>end || ++steps>MP_SEGMENTS)return 0;
            at=next;
        }
    }
    for(i=0;i<m->segment_count;++i)if(segment_use[i])return 0;
    for(i=0;i<m->sector_count;++i){const uint8_t *sec=m->data+m->sectors+20*i;unsigned count=u16(sec+8),at=0;const uint8_t *list;
        if(!span(m->size,u32(sec+12),count*2))return 0;
        list=m->data+u32(sec+12);
        for(j=0;j<m->leaf_count;++j)if(u16(m->data+m->leaves+8*j+4)==i){if(at>=count || u16(list+2*at++)!=j)return 0;}
        if(at!=count)return 0;
    }
    for(i=0;i<((unsigned)m->sector_count*m->sector_count+15)/16*2;++i)if(m->data[m->reject+i])return 0;
    block=m->data+m->blockmap;
    if(minx-s16(block)<block_size || miny-s16(block+2)<block_size || s16(block)+u16(block+4)*block_size-maxx<block_size || s16(block+2)+u16(block+6)*block_size-maxy<block_size)return 0;
    for(i=0;i<u16(block+4)*u16(block+6);++i){size_t offset=(size_t)m->blockmap+u16(block+8+2*i)*2;const uint8_t *list;
        if(!span(m->size,offset,(m->line_count+2)*2))return 0;
        list=m->data+offset;
        if(u16(list) || u16(list+2+2*m->line_count)!=65535)return 0;
        for(j=0;j<m->line_count;++j)if(u16(list+2+2*j)!=j)return 0;
    }
    start->z=(int16_t)s16(m->data+m->sectors+20*start_sector);return 1;
}

static int geometry_map(const SsaMapAssets *m,SsaSpawnMarker *start,unsigned gameplay,unsigned architecture){
    MpWorkspace *workspace=calloc(1,sizeof(*workspace));int result;
    if(!workspace)return 0;result=geometry_map_inner(m,start,gameplay,architecture,workspace);free(workspace);return result;
}
