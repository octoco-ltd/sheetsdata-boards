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
    // the pack is pulled while the charger runs: BAT jumps, or it stays up without a word
    if(!strcmp(n,"pulled")||!strcmp(n,"pulledmute")){ kind=GOOD; bat=8.28; mute=n[6]; boot(); quiet_log=1; run(200); sum("full pack"); note("pack pulled"); pack=false; node=8.28; run(mute?1000:3); sum("pulled"); printf("battery %d tested %d ready %d\n",view.bat,view.tested,view.ready); }
    // nothing there, for two hours
    if(!strcmp(n,"bare")){ kind=GOOD; pack=false; boot(); journal.pack_test=UNTESTED; quiet_log=1; run(60); zero(); uint32_t was=journal.sequence; int top=0; for(int i=0;i<720;i++){run(10);if(view.bat>top)top=view.bat;} printf("bare top %d pack %d service %d faults %d events %u brownouts %u\n",top,view.pack,journal.service,journal.faults[0]|journal.faults[1],(unsigned)(journal.sequence-was),brownouts); }
    // the protection has tripped. It lets go once current flows
    if(!strcmp(n,"tripped")||!strcmp(n,"trippedlow")){ kind=GOOD; tripped=true; bat=n[7]?4.9:6.1; boot(); journal.pack_test=UNTESTED; quiet_log=1; run(25); printf("before %d\n",view.bat); run(20); printf("after %d mA %d charge %d tripped %d\n",view.bat,power.sample.ibat,power.budget.charge,tripped); bat+=0; run(60); printf("later %d mA %d charge %d tripped %d\n",view.bat,power.sample.ibat,power.budget.charge,tripped); bat=6.5; run(5); printf("end %d mA %d charge %d\n",view.bat,power.sample.ibat,power.budget.charge); }
    // the supply changes while the siren sounds and there is no pack
    if(!strcmp(n,"sirenout")||!strcmp(n,"sirenin")){ bool out=n[5]=='o'; kind=out?GOOD:NONE; usb_on(); pack=false; boot(); journal.pack_test=UNTESTED; run(12); machine.panel.mode=ALARM; journal.until=0; run(5); printf("bell %d\n",view.bell); note(out?"adapter pulled":"adapter plugged in"); kind=out?NONE:GOOD; run(5); printf("bell %d\n",view.bell); }
    // nobody comes home to disarm: the battery charges all the same, and a tripped one is woken
    if(!strcmp(n,"holiday")||!strcmp(n,"holidaytripped")){ kind=GOOD; bat=7.9; boot(); quiet_log=1; run(12); arm_(); input.mv[0]=1800; run(2); printf("siren %d charge %d\n",view.bell,power.budget.charge); input.mv[0]=1200;
        if(n[7]){tripped=true;bat=6.1;} run(1000); printf("later %s siren %d charge %d tripped %d aux %d\n",mode_name(view.mode),view.bell,power.budget.charge,tripped,view.aux); }
    // a 9 V charger: slow charge, and it is said
    if(!strcmp(n,"nine")||!strcmp(n,"five")){ usb_v=*n=='n'?9:5; pd1_=0x48; pd0_=*n=='n'?0x24:0x14; bat=7.2; boot(); quiet_log=1; run(70); printf("charge %d mA %d weak %d trouble %d\n",power.budget.charge,power.sample.ibat,view.weak,view.trouble); }
    // ... and no pack: first the message, then the siren
    if(!strcmp(n,"ninebare")){ usb_v=9; pd1_=0x48; pd0_=0x24; pack=false; journal=(Journal){.format=2,.panel.mode=ALARM,.clock=800000,.rtc=1000,.until=1500000}; record(&journal,TRIGGER,1,&view); input.mv[0]=1800; bell_w=3; boot(); run(20); printf("bell %d pending %d\n",view.bell,view.pending); while(journal.count){ uint32_t id=priority(&journal)->seq; delivery(id); run(0.1); } run(1); printf("bell %d pending %d\n",view.bell,view.pending); }
    if(!strcmp(n,"brownout")){ kind=GOOD; usb_on(); boot(); run(12); arm_(); note("U13 loses its settings"); memset(ereg,0,sizeof ereg); run(12); }
}
