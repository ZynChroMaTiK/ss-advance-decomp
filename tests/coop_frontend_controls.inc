static void control_sample(App *p,uint64_t *now,unsigned weapon,unsigned variant){
    SsaCoopFrame frame={0};
    for(unsigned n=0;n<1000 && !frame.sampled;++n){++*now;
        CHECK(ssa_coop_checked_frame(p->coop.owner,*now,NULL,NULL,&frame)==1);
    }
    if(!frame.sampled || frame.command.weapon!=weapon || frame.command.variant!=variant)
        fprintf(stderr,"control command: expected %u/%u, got %u/%u, sampled=%u mapped=%u captured=%u context=%u\n",weapon,variant,frame.command.weapon,frame.command.variant,frame.sampled,p->controls_ready,p->captured,controls_context(p));
    CHECK(frame.sampled && frame.command.weapon==weapon && frame.command.variant==variant);
    CHECK(ssa_coop_checked_info(p->coop.owner,&p->coop.info)==1);
}
static void control_settle(App *p,uint64_t *now,unsigned weapon,unsigned variant){
    unsigned settled=0;
    for(unsigned n=0;n<240 && !settled;++n){control_sample(p,now,0,0);
        SsaNativeGame *g=ssa_coop_checked_game(p->coop.owner);
        settled=g->gameplay.weapon.current==weapon && g->alternates.variant==variant;
    }
    CHECK(settled);
}
static void coop_control_inputs(App *p,uint64_t *now){
    /* The pre-admission solo fixture grants an inventory; all following changes use
     * actual window messages and the production checked command scheduler. */
    SsaNativeGame *g=ssa_coop_checked_game(p->coop.owner);CHECK(g && g->alternates.enabled);
    CHECK(ssa_coop_checked_focus(p->coop.owner,1)==1);p->captured=1;
    press(p,'1');control_sample(p,now,1,0);control_settle(p,now,1,0);
    uint16_t requested=g->gameplay.weapon.requested;
    press(p,'2');CHECK(g->gameplay.weapon.requested==requested);control_sample(p,now,2,1);control_settle(p,now,2,1);
    press(p,'2');press(p,'2');control_sample(p,now,2,1);
    SendMessageW(p->window,WM_MOUSEWHEEL,MAKEWPARAM(0,60),0);control_sample(p,now,0,0);CHECK(p->wheel_remainder==60);
    SendMessageW(p->window,WM_MOUSEWHEEL,MAKEWPARAM(0,60),0);control_sample(p,now,2,0);control_settle(p,now,2,0);
    press(p,'Q');control_sample(p,now,2,1);control_settle(p,now,2,1);
    press(p,'3');press(p,'Q');control_sample(p,now,2,0);control_settle(p,now,2,0);
    press(p,'8');control_sample(p,now,9,0);
    press(p,'9');control_sample(p,now,0,0);
    press(p,'0');control_sample(p,now,8,0);
    /* Queued events accumulate; an empty weapon cannot overwrite them. */
    press(p,'2');SendMessageW(p->window,WM_MOUSEWHEEL,MAKEWPARAM(0,(WORD)(short)-240),0);
    press(p,'9');control_sample(p,now,4,0);
    press(p,'2');CHECK(ssa_coop_checked_focus(p->coop.owner,0)==1);control_sample(p,now,0,0);
    CHECK(ssa_coop_checked_focus(p->coop.owner,1)==1);
    press(p,'2');CHECK(ssa_coop_checked_overlay(p->coop.owner,1)==1);control_sample(p,now,0,0);
    CHECK(ssa_coop_checked_overlay(p->coop.owner,0)==1);
    CHECK(!p->profile.enabled && !IsWindowVisible(p->window));
    unsigned saved_mode=p->settings.display_mode;
    p->settings.display_mode=SSA_DISPLAY_WINDOWED;CHECK(display_mode_apply(p,SSA_DISPLAY_WINDOWED));
    press(p,VK_F11);CHECK(p->settings.display_mode==SSA_DISPLAY_FULLSCREEN && !IsWindowVisible(p->window));
    SendMessageW(p->window,WM_KEYDOWN,VK_F11,(LPARAM)1<<30);CHECK(p->settings.display_mode==SSA_DISPLAY_FULLSCREEN);
    press(p,VK_F11);CHECK(p->settings.display_mode==SSA_DISPLAY_WINDOWED && !IsWindowVisible(p->window));
    p->settings.display_mode=saved_mode;
    /* Fresh physical bindings reach the checked owner through the shared mapper. */
    CHECK(ssa_coop_checked_focus(p->coop.owner,1)==1);p->captured=1; /* F11 above intentionally released the hidden window. */
    unsigned startup=p->startup_test;p->startup_test=0;
    controls_test_focus=p->window;p->controls_ready=1;ssa_controls_defaults(&p->controls);
    memset(&p->control_state,0,sizeof p->control_state);p->control_context=0;controls_dispatch(p);
    CHECK(ssa_controls_bind(&p->controls,SSA_CTL_WEAPON1,0,'Z',0));
    press(p,'1');control_sample(p,now,0,0);
    press(p,'Z');control_sample(p,now,1,0);
    CHECK(ssa_controls_bind(&p->controls,SSA_CTL_WEAPON1,0,SSA_PAD_NORTH,1));
    SsaGamepadState pad={0};pad.connected=1;pad.family=SSA_PAD_PLAYSTATION;
    controls_pad_sample(p,&pad,*now,0);pad.buttons=1u<<SSA_PAD_NORTH;
    controls_pad_sample(p,&pad,*now+4,.004);control_sample(p,now,1,0);
    pad.buttons=0;controls_pad_sample(p,&pad,*now+4,.004);
    p->controls_ready=0;p->startup_test=startup;controls_test_focus=NULL;
    puts("PASS co-op remapping: unbound key suppressed, keyboard and PlayStation action reach checked commands");
    /* Pausing immediately completes the incoming visual transition. */
    p->coop.launch_fade=2;p->coop.launch_gain=0;press(p,VK_ESCAPE);
    CHECK(p->coop.confirm_leave && !p->coop.launch_fade);pause_draw(p,*now);
    press(p,VK_ESCAPE);pause_draw(p,*now);CHECK(!p->coop.confirm_leave);
    p->captured=0;p->coop.progress_at=*now;
    puts("PASS co-op controls: wheel fractions, queued events, number order, single/dual Colt, Q, focus/overlay clearing and pause during reveal");
}
