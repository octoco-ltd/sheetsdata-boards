static void arm_(void){request(ARM_AWAY);run(2);}
static void scenario(const char *n){
    if(!strcmp(n,"plug")){ kind=GOOD; boot(); run(12); note("light on, USB plugged in, the adapter stays good"); machine.light=UINT64_MAX-1; zero(); run(1);
        usb_on(); run(12); sum("USB in"); note("USB pulled"); machine.light=UINT64_MAX-1; run(1); zero(); usb_out(); run(12); sum("USB out"); }
    if(!strcmp(n,"change")){ usb_on(); boot(); run(12); note("adapter plugged in"); zero(); kind=GOOD; run(12); sum("adapter in"); note("adapter pulled"); zero(); kind=NONE; run(12); sum("adapter out"); }
    if(!strcmp(n,"ripple")||!strcmp(n,"ripple1")||!strcmp(n,"hiccup")||!strcmp(n,"hiccup1")){ bool two=!strchr(n,'1'); kind=*n=='r'?RIPPLE:HICCUP; if(two)usb_on(); quiet_log=1; boot(); run(12); arm_();
        sum("armed"); zero(); quiet_log=0; run(4); quiet_log=1; run(600); sum("10 minutes"); run(600); sum("20 minutes"); note("motion in front of detector 3"); input.mv[2]=1800; run(5); printf("mode %s\n",mode_name(view.mode)); }
    if(!strcmp(n,"weak")||!strcmp(n,"weak1")){ kind=HICCUP; if(!strchr(n,'1'))usb_on(); quiet_log=1; boot(); run(12); arm_(); sum("armed"); zero(); input.mv[0]=1800; quiet_log=0; run(5); quiet_log=1; run(600); sum("10 min alarm"); request(DISARM); input.mv[0]=1200; zero(); run(60); sum("after"); }
    if(!strcmp(n,"deaf")){ usb_on(); kind=NONE; known_=true; boot(); quiet_log=1; run(12); arm_(); sum("armed"); deaf=true; note("U13 silent"); zero(); run(880); sum("14:40 later"); run(40); sum("15:20 later"); note("motion"); input.mv[2]=1800; run(5); printf("mode %s\n",mode_name(view.mode)); }
    if(!strcmp(n,"magnet")){ usb_on(); known_=true; away=true; glitch=1; boot(); run(5); arm_(); note("armed without a magnet, U13 missed one message at the start"); run(15); }
    if(!strcmp(n,"again")){ usb_on(); kind=AC16; boot(); run(5); note("transformer replaced by a good adapter"); kind=NONE; run(1); kind=GOOD; zero(); run(75); sum("after the change"); }
    if(!strcmp(n,"nopack")){ pack=false; kind=GOOD; boot(); journal.pack_test=UNTESTED; run(12); note("no pack, adapter good, USB plugged in"); usb_on(); run(12); note("USB out"); usb_out(); run(5); note("siren"); request(ARM_AWAY); machine.panel.mode=ALARM; run(5); }
    if(!strcmp(n,"nopackarmed")){ kind=GOOD; boot(); run(12); arm_(); pack=false; run(3); note("no pack, armed, USB plugged in"); usb_on(); run(3); }
    if(!strcmp(n,"nopackswap")){ kind=GOOD; usb_on(); boot(); run(12); pack=false; run(3); note("no pack, disarmed, both supplies, adapter pulled"); kind=NONE; run(3); }
    if(!strcmp(n,"nopackcold")){ kind=GOOD; pack=false; journal=(Journal){.format=2,.panel.mode=AWAY,.clock=800000,.rtc=1000}; boot(); run(5); printf("end\n"); }
    if(!strcmp(n,"nopackalarm")){ kind=GOOD; pack=false; boot(); journal.pack_test=UNTESTED; aux_w=4.2; run(12); note("siren"); machine.panel.mode=ALARM; journal.until=0; run(5); printf("end\n"); }
    if(!strcmp(n,"deaflatch")){ kind=GOOD; usb_on(); boot(); run(12); deaf=true; note("U13 silent while the adapter carries the board, then the adapter goes"); run(12); kind=NONE; zero(); run(60); sum("USB still plugged in"); }
    if(!strcmp(n,"deadloop")){ kind=GOOD; u11_dead=true; usb_on(); pack=false; boot(); journal.pack_test=UNTESTED; run(3); }
    if(!strcmp(n,"deadpack")){ kind=GOOD; u11_dead=true; usb_on(); boot(); run(20); sum("U11 dead, pack good"); }
    if(!strncmp(n,"step",4)){ int drop=0; double w=atof(n+4)/1000; quiet_log=1; kind=GOOD; usb_on(); boot(); run(12); arm_(); run(w); zero(); input.mv[0]=1800; run(1.5); printf("phase %s ms: %u switchings, mains_lost %u\n",n+4,swaps,lost); (void)drop; }
    if(!strcmp(n,"cc")||!strcmp(n,"cc1")){ kind=CC; if(!strchr(n,'1'))usb_on(); quiet_log=1; boot(); run(12); arm_(); zero(); input.mv[0]=1800; quiet_log=0; run(3); quiet_log=1; run(600); sum("10 min alarm"); }
    if(!strcmp(n,"reva")){ kind=NONE; usb_on(); deaf=true; quiet_log=0; boot(); run(12); run(1800); sum("revision A, USB"); }
    if(!strcmp(n,"deaflong")){ usb_on(); known_=true; boot(); run(12); deaf=true; note("U13 silent"); run(1900); sum("half an hour"); }
    if(!strcmp(n,"restart")){ kind=GOOD; usb_on(); journal=(Journal){.format=2,.panel.mode=ALARM,.clock=800000,.rtc=1000,.until=1500000,.walled=true}; record(&journal,TRIGGER,1,&view); reset_reason=2; input.mv[0]=1800; boot(); run(12); }
    if(!strcmp(n,"coldaway")){ kind=GOOD; journal=(Journal){.format=2,.panel.mode=AWAY,.clock=800000,.rtc=1000,.walled=true,.pack_test=PASSED}; away=true; boot(); run(4); }
    if(!strcmp(n,"brownout")){ kind=GOOD; usb_on(); boot(); run(12); arm_(); note("U13 loses its settings"); memset(ereg,0,sizeof ereg); run(12); }
}
