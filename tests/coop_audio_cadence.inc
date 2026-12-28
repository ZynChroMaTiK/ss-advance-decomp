/* Deterministic hardware clock: delayed rendering/polling consumes queued PCM
 * at its declared rate. No audio device, playback or generated music file. */
typedef struct ClockSink {
    const int16_t *pcm[SSA_COOP_AUDIO_BUFFER_LIMIT];
    unsigned done[SSA_COOP_AUDIO_BUFFER_LIMIT],order[SSA_COOP_AUDIO_BUFFER_LIMIT];
    unsigned head,count,offset,block;
    uint64_t heard,gaps;
} ClockSink;
static int clock_ready(void *v,unsigned slot){return ((ClockSink *)v)->done[slot]!=0;}
static int clock_write(void *v,unsigned slot,const int16_t *p,unsigned frames){
    ClockSink *b=v;CHECK(slot<SSA_COOP_AUDIO_BUFFER_LIMIT && !b->pcm[slot] && b->count<SSA_COOP_AUDIO_BUFFER_LIMIT);
    CHECK(frames==b->block);b->pcm[slot]=p;b->done[slot]=0;
    b->order[(b->head+b->count)%SSA_COOP_AUDIO_BUFFER_LIMIT]=slot;++b->count;return 1;
}
static int clock_reset(void *v){ClockSink *b=v;
    memset(b->pcm,0,sizeof b->pcm);memset(b->done,0,sizeof b->done);b->count=b->head=b->offset=0;return 1;}
static void clock_consume(ClockSink *b,unsigned frames){
    while(frames--){
        if(!b->count){++b->gaps;continue;}
        unsigned slot=b->order[b->head];CHECK(b->pcm[slot]);
        for(unsigned c=0;c<2;++c)CHECK(b->pcm[slot][2*b->offset+c]==sample(b->heard,c));
        ++b->heard;
        if(++b->offset==b->block){b->offset=0;b->pcm[slot]=NULL;b->done[slot]=1;
            b->head=(b->head+1)%SSA_COOP_AUDIO_BUFFER_LIMIT;--b->count;}
    }
}
static uint64_t cadence(unsigned rate,unsigned buffers){
    static const unsigned stalls[]={4,8,17,33,45,65,90,110,12};
    SsaCoopSession s;init(&s,rate);ClockSink b={0};b.block=rate/100;
    SsaCoopAudioDevice *d=NULL;SsaCoopAudioSink sink={&b,clock_ready,clock_write,clock_reset,clock_reset};
    CHECK(ssa_coop_audio_device_open_buffered(&d,&s,&sink,100,2)==-1 && !d);
    CHECK(ssa_coop_audio_device_open_buffered(&d,&s,&sink,100,SSA_COOP_AUDIO_BUFFER_LIMIT+1)==-1 && !d);
    CHECK(ssa_coop_audio_device_open_buffered(&d,&s,&sink,100,buffers)==1);
    CHECK(ssa_coop_audio_device_pump(d,&s,s.si.generation,s.si.tick)==1);
    uint64_t elapsed=0;unsigned fraction=0;
    for(unsigned i=0;i<270;++i){unsigned units=stalls[i%9]*rate+fraction,frames=units/1000;fraction=units%1000;
        clock_consume(&b,frames);elapsed+=frames;tick(&s);
        CHECK(ssa_coop_audio_device_pump(d,&s,s.si.generation,s.si.tick)==1);
    }
    CHECK(b.heard+b.gaps==elapsed);
    SsaCoopAudioDeviceInfo info;CHECK(ssa_coop_audio_device_info(d,&info)==1 && info.buffers==buffers && !info.error);
    CHECK(ssa_coop_audio_device_close(&d)==1 && !d);
    printf("cadence %uHz %u buffers: played=%llu gap_frames=%llu elapsed=%llu\n",rate,buffers,
        (unsigned long long)b.heard,(unsigned long long)b.gaps,(unsigned long long)elapsed);
    return b.gaps;
}
static void cadence_checks(void){
    const unsigned rates[]={8000,44100,48000};
    for(unsigned i=0;i<3;++i){CHECK(cadence(rates[i],SSA_COOP_AUDIO_BUFFERS)>0);
        CHECK(cadence(rates[i],SSA_COOP_AUDIO_BUFFER_LIMIT)==0);}
}
