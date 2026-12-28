/* End-to-end sequence clock, synth delivery and pause coverage. */
typedef struct ModulationProbe {unsigned controls;int value;} ModulationProbe;
static void mod_probe_reset(void *p){memset(p,0,sizeof(ModulationProbe));}
static int mod_probe_note(void *p,unsigned n,const SsaAudioTrack *t,const SsaAudioVoice *v)
{(void)p;(void)n;(void)t;(void)v;return 1;}
static void mod_probe_release(void *p,unsigned n){(void)p;(void)n;}
static void mod_probe_control(void *p,unsigned n,const SsaAudioTrack *t)
{ModulationProbe *probe=p;(void)n;++probe->controls;probe->value=t->modulation;}
static void mod_probe_sample(void *p,float out[2]){(void)p;out[0]=out[1]=0;}
static void modulation_fixture(const uint8_t *rom){
    static const unsigned rates[]={8000,22050,24000,44100,48000,96000},tempos[]={37,75,125};
    static const uint8_t sequence[]={0xc2,7,0xc4,13,0xb0,0xb2,0x04,0xf0,0x7f,0x08};
    uint8_t *copy=malloc(0x800000);SsaAudio *a=malloc(sizeof(*a)),*b=malloc(sizeof(*b));
    unsigned rate,tempo,n;int16_t *whole=malloc(192026*sizeof(*whole)),*chunks=malloc(192026*sizeof(*chunks));
    CHECK(copy && a && b && whole && chunks);memcpy(copy,rom,0x800000);memcpy(copy+0x7ff000,sequence,sizeof sequence);
    for(rate=0;rate<6;++rate)for(tempo=0;tempo<3;++tempo){
        ModulationProbe probe={0},other={0};SsaAudioTrack held;
        SsaAudioSynth synth={&probe,mod_probe_reset,mod_probe_note,mod_probe_release,mod_probe_control,mod_probe_sample,NULL};
        unsigned frames=rates[rate]+13,ticks=(unsigned)((uint64_t)frames*tempos[tempo]*48/(rates[rate]*60u));
        int phase=(int)((ticks*7)&255),triangle=phase<64?phase:phase<192?128-phase:phase-256,expected=triangle*13;
        expected=expected<0?-((-expected+63)/64):expected/64;
        memset(a,0,sizeof(*a));CHECK(ssa_audio_init(a,copy,0x800000,rates[rate])==1);
        a->players[0].active=a->players[0].count=1;a->players[0].tempo=tempos[tempo];
        a->players[0].tracks[0].active=1;a->players[0].tracks[0].pc=0x7ff000;
        *b=*a;CHECK(ssa_audio_set_synth(a,&synth)==1);synth.context=&other;CHECK(ssa_audio_set_synth(b,&synth)==1);
        CHECK(ssa_audio_render(a,whole,frames)==1);
        for(n=0;n<frames;){unsigned count=frames-n;if(count>113)count=113;
            CHECK(ssa_audio_render(b,chunks+n*2,count)==1);n+=count;}
        CHECK(!memcmp(whole,chunks,frames*2*sizeof(*whole)));
        CHECK(!memcmp(a->players,b->players,sizeof a->players));
        CHECK(probe.controls==ticks && other.controls==ticks && probe.value==expected && other.value==expected);
        CHECK(a->players[0].tracks[0].lfo_phase==(unsigned)phase);
        CHECK(ssa_audio_music(a,4,0)==1);held=a->players[0].tracks[0];n=probe.controls;
        CHECK(ssa_audio_render(a,whole,frames)==1 && !memcmp(&held,&a->players[0].tracks[0],sizeof held));
        CHECK(probe.controls==n && ssa_audio_music(a,5,0)==1);
        CHECK(ssa_audio_render(a,whole,frames)==1 && ssa_audio_render(b,chunks,frames)==1);
        CHECK(!memcmp(a->players,b->players,sizeof a->players) && probe.value==other.value);
        CHECK(!a->errors && !b->errors);
    }
    free(whole);free(chunks);free(a);free(b);free(copy);
}
