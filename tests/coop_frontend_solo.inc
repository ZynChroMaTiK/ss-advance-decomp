/* Controlled native frontend regression: host-only checked admission, input,
 * all renderer paths, a forced fatal state, explicit veto/retry and completion.
 * Placement and hazard injection match the existing two-player fixture policy. */
static void solo_flow(App *p,unsigned capacity,unsigned ff){
    SsaMenu *m=p->menu;CoopFrontend *c=&p->coop;
    CHECK(!c->owner && !c->lobby && m->page==SSA_MENU_MULTIPLAYER);
    m->coop.campaign=1;m->coop.map=0;m->coop.friendly_fire=ff;
    unsigned saved_rules=m->coop.rules;if(capacity==1 && !ff)m->coop.rules=15;
    menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);
    CHECK(m->page==SSA_MENU_COOP);menu_key(p,VK_DOWN);type_text(p,L"1");menu_key(p,VK_RETURN);
    type_text(p,capacity==1?L"1":L"2");menu_key(p,VK_RETURN);
    CHECK(m->coop.min_players==1 && m->coop.players==capacity);
    menu_key(p,VK_DOWN);menu_key(p,VK_DOWN);menu_key(p,VK_RETURN);CHECK(c->lobby && !c->owner);
    for(unsigned n=0;n<10;++n)CHECK(coop_lobby_service(p,GetTickCount64()) && !c->owner);
    CHECK(m->net_can_start);m->selection=1;menu_key(p,VK_RETURN);
    for(unsigned n=0;n<15000 && !c->owner;++n){CHECK(coop_lobby_service(p,GetTickCount64()));Sleep(1);}
    CHECK(c->owner && c->info.current.players==1 && c->info.current.observer==0);
    if(capacity==1 && !ff){
        CHECK(c->info.state==SSA_CHECKED_ADMITTING);
        SsaNativeGame *g=ssa_coop_checked_game(c->owner);CHECK(g && g->alternates.enabled);
        g->players[0].inventory.weapons=1023;
        for(unsigned i=0;i<10;++i)g->players[0].inventory.ammo[i]=100;
        g->players[0].inventory.ammo[9]=0;g->alternates.dual_colts=1;
    }
    uint64_t now=GetTickCount64();unsigned rendered=0,killed=0,retried=0,vetoed=0,exits=0,done=0,last_gen=0,last_tick=0;
    for(unsigned n=0;n<5000 && !done;++n,now+=5){
        CHECK(coop_service(p,now) && !c->error);SsaCoopCheckedInfo *i=&c->info;
        CHECK(i->current.players==1 && i->current.friendly_fire==ff);
        if(i->state==SSA_CHECKED_COMPLETE){CHECK(exits==2 && retried && vetoed);done=1;break;}
        if(coop_deciding(i->state)){
            if(!i->voted && !c->vote){
                if(i->state==SSA_CHECKED_FATAL){CHECK(killed && !i->current.map);
                    if(!vetoed){press(p,'N');vetoed=1;}else{press(p,VK_RETURN);retried=1;}
                }else{CHECK(i->current.map==exits);++exits;press(p,VK_RETURN);}
                CHECK(c->vote);
            }
            continue;
        }
        if(!c->playing)continue;
        SsaNativeGame *g=ssa_coop_checked_game(c->owner);CHECK(g && g->player_count==1 && g->coop_entry);
        if(!rendered){SsaCoopFrame frame={0};
            CHECK(ssa_coop_checked_frame(c->owner,now,renderer_matrix,p,&frame)>=0 && !frame.draw_failed);
            CHECK(ssa_coop_checked_focus(c->owner,1)==1);press(p,'H');rendered=1;
            if(capacity==1 && !ff){coop_control_inputs(p,&now);
                /* Resume the hazard fixture on a fresh committed step, before
                 * its next verification; the controls probe polls to INPUT. */
                last_gen=c->info.current.generation;last_tick=c->info.current.tick;continue;
            }
        }
        if(i->current.generation==last_gen && i->current.tick==last_tick)continue;
        last_gen=i->current.generation;last_tick=i->current.tick;
        if(!last_tick)continue;
        if(!killed && last_tick>=10){
            g->custom.architecture=0;memset(g->custom.surfaces,0,sizeof g->custom.surfaces);
            g->map.data[g->map.sectors+10]=255;place_player(g,0,128,128);killed=1;
        }else if(retried){place_player(g,0,3500,512);}
    }
    CHECK(done && rendered && killed && m->coop.players==capacity && m->coop.min_players==1);
    back(p,now);m->coop.rules=saved_rules;
    printf("PASS solo co-op: capacity %u, FF %u, explicit start, renderers, fatal/veto/retry, two exits, completion\n",capacity,ff);
}
