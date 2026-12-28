static void range_team(unsigned maximum,unsigned actual){
    SsaCoopLobby *s[16]={0};SsaCoopAgreement *stream[16]={0};
    SsaCoopLobbyConfig cfg={0};cfg.players=maximum;cfg.maps=3;cfg.friendly_fire=1;strcpy(cfg.title,"Variable roster");
    memset(cfg.identity,17,32);uint8_t final_id[32];memset(final_id,29,32);uint64_t now=1;
    CHECK(!ssa_coop_lobby_host_range(0,&cfg,0,"Host",0,now));
    CHECK(!ssa_coop_lobby_host_range(0,&cfg,maximum+1,"Host",0,now));
    s[0]=ssa_coop_lobby_host_range(0,&cfg,actual,"Host",0,now);CHECK(s[0]);
    for(unsigned j=1;j<=actual;++j){char name[25];snprintf(name,sizeof name,"Guest %u",j);
        s[j]=ssa_coop_lobby_join("127.0.0.1",ssa_coop_lobby_port(s[0]),name,j,now);CHECK(s[j]);
        pump(s,j+1,&now,40);SsaCoopLobbyInfo info=ssa_coop_lobby_info(s[j]);
        CHECK(info.local==j && info.min_players==actual && info.max_players==maximum);
        CHECK(ssa_coop_lobby_content(s[j],cfg.identity)==1);pump(s,j+1,&now,40);
        if(j+1<actual)CHECK(!ssa_coop_lobby_info(s[0]).can_start);
    }
    /* Leave a hole, so both peer bindings and authored starts need compaction. */
    ssa_coop_lobby_close(s[1]);s[1]=NULL;pump(s,actual+1,&now,100);
    unsigned roster=((1u<<(actual+1))-1)&~2u;
    SsaCoopLobbyInfo info=ssa_coop_lobby_info(s[0]);
    CHECK(info.connected==actual && info.roster==roster && info.can_start && info.state==SSA_COOP_LOBBY_WAITING);
    CHECK(ssa_coop_lobby_start(s[0])==0); /* Cannot hand off the maximum-sized descriptor. */
    CHECK(ssa_coop_lobby_finalize(s[2],roster,final_id)==-1);
    CHECK(ssa_coop_lobby_finalize(s[0],roster|2,final_id)==0);
    CHECK(ssa_coop_lobby_finalize(s[0],roster,final_id)==1);
    CHECK(ssa_coop_lobby_finalize(s[0],roster,final_id)==-1);
    CHECK(ssa_coop_lobby_info(s[0]).state==SSA_COOP_LOBBY_WAITING);
    SsaNet *late=ssa_net_join("127.0.0.1",ssa_coop_lobby_port(s[0]),SSA_COOP_LOBBY_PROTOCOL,now);CHECK(late);
    SsaCoopAgreementDescriptor d={0};memcpy(d.bytes,"SSACNET1",8);
    for(unsigned j=0;j<4;++j)d.bytes[8+j]=(uint8_t)(SSA_COOP_NET_PROTOCOL>>(8*j));
    d.bytes[12]=(uint8_t)actual;d.bytes[16]=1;d.bytes[17]=1;d.bytes[20]=3;memcpy(d.bytes+24,final_id,32);memset(d.bytes+56,2,32);
    unsigned complete=0,checked=0;
    for(unsigned r=0;r<3000 && complete<actual;++r){now+=5;complete=0;
        if(late){SsaNetEvent event;int result;while((result=ssa_net_poll(late,now,&event))>0){}
            if(result<0){ssa_net_close(late);late=NULL;}}
        for(unsigned j=0;j<=actual;++j){if(j==1)continue;
            if(s[j]){int result=ssa_coop_lobby_poll(s[j],now);CHECK(result>=0);info=ssa_coop_lobby_info(s[j]);
                if(info.sealing){CHECK(info.launch_roster==roster && info.config.players==actual && info.min_players==actual && info.max_players==maximum);
                    CHECK(info.local==(j?j-1:0) && !memcmp(info.config.identity,final_id,32));
                    if(j && !(checked&(1u<<j)) && r>=100){
                        CHECK(ssa_coop_lobby_content(s[j],cfg.identity)==0);
                        CHECK(ssa_coop_lobby_content(s[j],final_id)==1);checked|=1u<<j;
                    }
                }
                if(!j && r<100)CHECK(!result && info.state==SSA_COOP_LOBBY_WAITING);
                if(result==1){stream[j]=ssa_coop_checked_stream_lobby(s[j],&d,now);CHECK(stream[j]);ssa_coop_lobby_close(s[j]);s[j]=NULL;}
            }
            if(stream[j]){SsaNetEvent event;CHECK(ssa_coop_stream_poll(stream[j],now,&event)==0);
                SsaCoopAgreementInfo agreed=ssa_coop_agreement_info(stream[j]);CHECK(agreed.players==actual && agreed.local==(j?j-1:0));
                complete+=agreed.state==SSA_COOP_AGREEMENT_AGREED;
            }
        }
    }
    CHECK(complete==actual);for(unsigned j=0;j<=actual;++j){ssa_coop_agreement_close(stream[j]);ssa_coop_lobby_close(s[j]);}
    ssa_net_close(late);
    ++teams;
}
static void range_departure(void){
    SsaCoopLobbyConfig c={0};c.players=4;c.maps=1;c.identity[0]=1;strcpy(c.title,"Sealed departure");
    uint64_t now=1;SsaCoopLobby *s[2]={ssa_coop_lobby_host_range(0,&c,2,"Host",0,now),NULL};CHECK(s[0]);
    s[1]=ssa_coop_lobby_join("127.0.0.1",ssa_coop_lobby_port(s[0]),"Guest",1,now);CHECK(s[1]);
    pump(s,2,&now,40);CHECK(ssa_coop_lobby_content(s[1],c.identity)==1);pump(s,2,&now,40);
    uint8_t id[32]={2},empty[32]={0};CHECK(ssa_coop_lobby_finalize(s[0],3,empty)==-1);
    CHECK(ssa_coop_lobby_finalize(s[0],3,id)==1);
    ssa_coop_lobby_close(s[1]);s[1]=NULL;unsigned failed=0;
    for(unsigned r=0;r<100 && !failed;++r){now+=5;failed=ssa_coop_lobby_poll(s[0],now)<0;}
    CHECK(failed && ssa_coop_lobby_info(s[0]).state==SSA_COOP_LOBBY_FAILED);
    ssa_coop_lobby_close(s[0]);
}
