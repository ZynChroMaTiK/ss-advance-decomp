/* Physical devices feed the existing session handlers through one action map.
 * UI navigation is deliberately fixed, so every binding can be repaired. */
static unsigned controls_context(const App *a){
    if(GetForegroundWindow()!=a->window)return 0;
    if(a->coop.owner)return a->coop.playing && !a->coop.error && !a->coop.confirm_leave && !coop_deciding(a->coop.info.state)?1:2;
    return a->menu_active || a->screen_active || a->story_active || a->mod_screen_active || a->net_active || a->map_active || a->arena_results?2:1;
}
static void controls_emit(App *a,unsigned action,unsigned down){
    static const unsigned keys[SSA_CTL_ACTIONS]={'W','S','A','D',0,VK_SPACE,'E','R',0,0,'Q','H','M',VK_TAB,'P',VK_OEM_PLUS,VK_OEM_MINUS,'1','2','3','4','5','6','7','8','9','0'};
    if(action==SSA_CTL_FIRE)(void)game_message(a->window,down?WM_LBUTTONDOWN:WM_LBUTTONUP,0,0);
    else if(action==SSA_CTL_PREV || action==SSA_CTL_NEXT){
        if(down)(void)game_message(a->window,WM_MOUSEWHEEL,MAKEWPARAM(0,action==SSA_CTL_PREV?WHEEL_DELTA:-WHEEL_DELTA),0);
    }else (void)game_message(a->window,down?WM_KEYDOWN:WM_KEYUP,keys[action],0);
}
static void controls_dispatch(App *a){
    unsigned context=controls_context(a);
    if(context!=a->control_context){
        uint32_t old=a->control_state.held;
        a->control_state.held=0;ssa_controls_block(&a->control_state);
        a->control_ui_down=0;a->control_wheel=0;a->control_fraction_x=a->control_fraction_y=0;
        a->control_context=context;
        for(unsigned i=0;i<SSA_CTL_ACTIONS;++i)if(old&(1u<<i))controls_emit(a,i,0);
    }
    uint32_t old=a->control_state.held,next=context==1?ssa_controls_resolve(&a->controls,&a->control_state,1):0;
    a->control_state.held=next;
    for(unsigned i=0;i<SSA_CTL_ACTIONS;++i)if((old&~next)&(1u<<i))controls_emit(a,i,0);
    for(unsigned i=0;i<SSA_CTL_ACTIONS;++i)if((next&~old)&(1u<<i)){
        controls_emit(a,i,1);
        if(controls_context(a)!=context){ssa_controls_block(&a->control_state);break;}
    }
}
static void controls_change(App *a){
    if(!a->controls_ready || !a->menu || ssa_controls_equal(&a->controls,&a->menu->controls))return;
    if(!ssa_controls_valid(&a->menu->controls))return;
    a->controls=a->menu->controls;ssa_controls_block(&a->control_state);
    if(a->profile.enabled && !ssa_win32_controls_write(&a->controls,a->controls_path)){
        a->menu_notice="Controls could not be saved.";a->menu_notice_ticks=300;
    }
}
static void controls_clear_binding(App *a){
    SsaMenu *m=a->menu;
    if(a->menu_active && m && !m->control_capture && (m->page==SSA_MENU_KEYS || m->page==SSA_MENU_PAD_BINDINGS))
        (void)ssa_controls_bind(&m->controls,m->selection,m->control_slot,0,m->page==SSA_MENU_PAD_BINDINGS);
}
static LRESULT CALLBACK proc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    App *a=(App *)(uintptr_t)GetWindowLongPtrW(w,GWLP_USERDATA);
    if(!a || !a->controls_ready || a->startup_test || a->smoke)return game_message(w,msg,wp,lp);
    unsigned token=0,down=0,pulse=0;
    if((msg==WM_SYSKEYDOWN || msg==WM_SYSKEYUP) && wp==VK_F4 && (lp&((LPARAM)1<<29)))return game_message(w,msg,wp,lp);
    if(msg==WM_KEYDOWN || msg==WM_KEYUP || msg==WM_SYSKEYDOWN || msg==WM_SYSKEYUP){token=(unsigned)wp;down=msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN;}
    else if(msg==WM_LBUTTONDOWN || msg==WM_LBUTTONUP){token=SSA_CTL_MOUSE1;down=msg==WM_LBUTTONDOWN;}
    else if(msg==WM_RBUTTONDOWN || msg==WM_RBUTTONUP){token=SSA_CTL_MOUSE2;down=msg==WM_RBUTTONDOWN;}
    else if(msg==WM_MBUTTONDOWN || msg==WM_MBUTTONUP){token=SSA_CTL_MOUSE3;down=msg==WM_MBUTTONDOWN;}
    else if(msg==WM_XBUTTONDOWN || msg==WM_XBUTTONUP){token=GET_XBUTTON_WPARAM(wp)==XBUTTON1?SSA_CTL_MOUSE4:SSA_CTL_MOUSE5;down=msg==WM_XBUTTONDOWN;}
    else if(msg==WM_MOUSEWHEEL){token=(short)HIWORD(wp)>0?SSA_CTL_WHEEL_UP:SSA_CTL_WHEEL_DOWN;down=pulse=1;}
    if(msg==WM_KILLFOCUS || msg==WM_CANCELMODE || msg==WM_ENTERSIZEMOVE || msg==WM_ENTERMENULOOP){
        ssa_controls_block(&a->control_state);a->control_state.held=0;a->control_context=0;
        a->control_ui_down=0;a->control_wheel=0;a->control_fraction_x=a->control_fraction_y=0;
    }
    if(!token || token>=SSA_CTL_TOKENS)return game_message(w,msg,wp,lp);
    /* Observe context before the new press; entering gameplay blocks only inputs
     * already held in the previous screen, never its first fresh press. */
    controls_dispatch(a);
    ssa_controls_key(&a->control_state,token,down);
    if(a->menu_active && a->menu && a->menu->control_capture){
        if(down && !((msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN) && (lp&((LPARAM)1<<30))))(void)ssa_menu_bind_input(a->menu,token,0);
        ssa_controls_block(&a->control_state);
        if(pulse)ssa_controls_key(&a->control_state,token,0);
        return 0;
    }
    if(a->menu_active && a->menu && (a->menu->page==SSA_MENU_KEYS || a->menu->page==SSA_MENU_PAD_BINDINGS) && token==VK_DELETE){
        if(down)controls_clear_binding(a);return 0;
    }
    if(token==VK_ESCAPE || token==VK_F5 || token==VK_F11){
        if(pulse)ssa_controls_key(&a->control_state,token,0);
        return game_message(w,msg,wp,lp);
    }
    if(controls_context(a)!=1){
        ssa_controls_block(&a->control_state);
        if(pulse)ssa_controls_key(&a->control_state,token,0);
        return game_message(w,msg,wp,lp);
    }
    if(pulse){
        ssa_controls_key(&a->control_state,token,0);
        int steps=ssa_weapon_wheel_steps(&a->control_wheel,(short)HIWORD(wp));
        if(steps<0)steps=-steps;
        while(steps--){ssa_controls_key(&a->control_state,token,1);controls_dispatch(a);
            ssa_controls_key(&a->control_state,token,0);controls_dispatch(a);}
    }else controls_dispatch(a);
    return msg==WM_XBUTTONDOWN || msg==WM_XBUTTONUP?TRUE:0;
}
static void controls_pad_ui(App *a,uint32_t buttons,uint64_t now){
    static const unsigned pads[]={SSA_PAD_UP,SSA_PAD_DOWN,SSA_PAD_LEFT,SSA_PAD_RIGHT,SSA_PAD_MOVE_UP,SSA_PAD_MOVE_DOWN,SSA_PAD_MOVE_LEFT,SSA_PAD_MOVE_RIGHT,SSA_PAD_SOUTH,SSA_PAD_EAST,SSA_PAD_START,SSA_PAD_WEST};
    static const unsigned keys[]={VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_RETURN,VK_ESCAPE,VK_RETURN,VK_DELETE};
    uint32_t fresh=buttons&~a->control_ui_down;
    unsigned repeat=buttons && buttons==a->control_ui_down && now>=a->control_repeat_at;
    if(fresh)a->control_repeat_at=now+400;
    else if(repeat)a->control_repeat_at=now+120;
    for(unsigned i=0;i<sizeof pads/sizeof *pads;++i){uint32_t bit=1u<<pads[i];unsigned key=keys[i];
        if(a->coop.owner && coop_deciding(a->coop.info.state) && pads[i]==SSA_PAD_EAST)key='N';
        if(pads[i]==SSA_PAD_START && (a->screen_active || a->coop.confirm_leave))key=VK_ESCAPE;
        if((a->control_ui_down&~buttons)&bit)(void)game_message(a->window,WM_KEYUP,key,0);
        if((fresh&bit) || (repeat && i<8 && (buttons&bit))){
            if(key==VK_DELETE)controls_clear_binding(a);
            else (void)game_message(a->window,WM_KEYDOWN,key,0);
        }
    }
    a->control_ui_down=buttons;
}
/* This split permits deterministic virtual-device/frontend checks without
 * requiring a physical controller or polling the native message queue. */
static void controls_pad_sample(App *a,const SsaGamepadState *pad,uint64_t now,double dt){
    unsigned changed=pad->connected && (!a->pad.connected || pad->instance_id!=a->pad.instance_id);
    a->pad=*pad;
    controls_dispatch(a);
    uint32_t buttons=ssa_controls_pad_buttons(&a->controls,pad);
    ssa_controls_pad(&a->control_state,buttons);
    if(changed){a->control_state.pad_blocked|=buttons;a->control_fraction_x=a->control_fraction_y=0;}
    if(a->menu_active && a->menu){SsaMenu *m=a->menu;
        m->control_pad_connected=pad->connected;m->control_pad_family=pad->family;
        snprintf(m->control_pad_name,sizeof m->control_pad_name,"%s",pad->name);
        if(m->control_capture){
            if(!buttons)m->control_capture_ready=1;
            else if(m->control_capture_ready && m->page==SSA_MENU_PAD_BINDINGS)
                for(unsigned i=1;i<SSA_PAD_BUTTONS;++i)if(i!=SSA_PAD_GUIDE && (buttons&(1u<<i))){(void)ssa_menu_bind_input(m,i,1);break;}
            ssa_controls_block(&a->control_state);a->control_ui_down=0;return;
        }
    }
    unsigned context=controls_context(a);
    if(context!=1){
        if(context==2)controls_pad_ui(a,buttons&~a->control_state.pad_blocked,now);
        else ssa_controls_block(&a->control_state);
        return;
    }
    controls_dispatch(a);
    if(!a->captured || controls_context(a)!=1){a->control_fraction_x=a->control_fraction_y=0;return;}
    double x,y;ssa_controls_look(&a->controls,pad,&x,&y);
    if(dt>0.05)dt=0.05;if(dt<0)dt=0;
    /* Match mouse angular units without coupling controller speed to its setting. */
    double scale=65536.0*dt/((64*(a->settings.mouse_sensitivity+1)+5)/10);
    a->control_fraction_x+=x*scale;a->control_fraction_y+=y*scale;
    int dx=(int)a->control_fraction_x,dy=(int)a->control_fraction_y;
    a->control_fraction_x-=dx;a->control_fraction_y-=dy;
    if(a->coop.owner)(void)ssa_coop_checked_relative_xy(a->coop.owner,dx,dy);
    else ssa_pc_input_runtime_relative(&a->game->input_runtime,dx,a->original_renderer?0:dy);
}
static void controls_poll(App *a,uint64_t now){
    if(!a->controls_ready || a->smoke || a->startup_test)return;
    LARGE_INTEGER stamp;double dt;
    if(!a->control_frequency.QuadPart)(void)QueryPerformanceFrequency(&a->control_frequency);
    if(a->control_frequency.QuadPart && QueryPerformanceCounter(&stamp)){
        dt=a->control_clock.QuadPart?(double)(stamp.QuadPart-a->control_clock.QuadPart)/(double)a->control_frequency.QuadPart:0;
        if(a->control_clock.QuadPart && dt<0.004)return;
        a->control_clock=stamp;
    }else{
        if(a->control_poll_at && now-a->control_poll_at<4)return;
        dt=a->control_poll_at?(now-a->control_poll_at)/1000.0:0;
    }
    a->control_poll_at=now;
    if(!a->gamepad_attempted){a->gamepad_attempted=1;(void)ssa_gamepad_device_open(&a->gamepad);}
    /* Missing key-up after focus loss must not leave an action stuck. */
    for(unsigned i=1;i<256;++i)if(a->control_state.down[i] && !(GetAsyncKeyState((int)i)&0x8000))ssa_controls_key(&a->control_state,i,0);
    static const unsigned mouse_vk[]={VK_LBUTTON,VK_RBUTTON,VK_MBUTTON,VK_XBUTTON1,VK_XBUTTON2};
    for(unsigned i=0;i<5;++i)if(!(GetAsyncKeyState((int)mouse_vk[i])&0x8000))ssa_controls_key(&a->control_state,SSA_CTL_MOUSE1+i,0);
    SsaGamepadState pad={0};ssa_gamepad_device_poll(&a->gamepad,a->controls.device,&pad);
    controls_pad_sample(a,&pad,now,dt);
}
