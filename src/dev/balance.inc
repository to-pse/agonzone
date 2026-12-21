/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

static void hud_add(uint32_t cpu_ticks,uint32_t fence) {
    sums[0]+=transform_ticks; sums[1]+=edge_ticks;
    sums[2]+=cpu_ticks; sums[3]+=tx_ticks; sums[4]+=fence;
}

static void commit_sample(uint32_t residual) {
    Balance *b=recording;
    if(pair_wld) world_confirm(sample.elapsed+residual-b->ticks);
    if(b->play && live_mode(mode)) {
        tank_sum.vertices+=sample.tank.vertices;
        tank_sum.edges+=sample.tank.edges;
        tank_sum.bytes+=sample.tank.bytes;
        if(sample.comparison) {
            Comparison *c=&comparison[sample.comparison-1];
            c->frames++;
            c->ticks+=sample.elapsed+residual-b->ticks;
            c->input+=sample.part[INPUT];
            c->geom+=sample.part[GEOM];
            c->tx+=sample.part[GEOM_TX];
            c->sent+=sample.sent;
        }
    }
    for(unsigned i=0;i<PARTS;i++) b->part[i]+=sample.part[i];
    b->part[FENCE]+=residual;
    b->ticks=sample.elapsed+residual;
    b->frames++;
    b->flips+=sample.forward!=0;
    b->reports+=sample.report;
    b->logical+=sample.logical;
    b->sent+=sample.sent;
    b->forward+=sample.forward;
    b->audio+=sample.audio;
    b->audio_tx+=sample.audio_tx;
    b->bg_wire+=sample.bg_wire;
    b->bg_logical+=sample.bg_logical;
    if(full_mode(mode)) {
        ObjectCounts *sum=&full_counts[variant][mode==FULL_P];
        sum->boxes+=sample.objects.boxes;
        sum->pyramids+=sample.objects.pyramids;
        sum->normal+=sample.objects.normal;
        sum->fallbacks+=sample.objects.fallbacks;
    }
}

static int balance_ok(const Balance *b,unsigned m,unsigned v) {
    uint32_t remaining=b->ticks;
    if(b->error || (m!=CPU && b->frames!=b->flips)) return 0;
    if(v==ACK_ASYNC && (overlap[m].ready+overlap[m].blocked!=b->flips ||
                        overlap[m].wait>b->part[FENCE])) return 0;
    for(unsigned i=0;i<PARTS;i++) {
        uint32_t t=b->part[i];
        if(t>remaining || (t&1)) return 0;
        remaining-=t;
    }
    return !remaining;
}

static void balance_print(void) {
    int any=0;
    for(unsigned m=0;m<MODES;m++) for(unsigned v=0;v<VARIANTS;v++) {
        const Balance *b=&windows[v][m];
        if(!b->frames && !b->error) continue;
        if(!any) printf("mode-v,N,P,frames,ticks,I,G,GT,H,HT,F,A,R,L,acks,reports,err,check\n");
        any=1;
        if(b->play) printf("PLAY/");
        printf("%s-%c,%u,%u,%lu,%lu",names[m],'A'+v,b->count,b->detail,
               (unsigned long)b->frames,(unsigned long)b->ticks);
        for(unsigned i=0;i<PARTS;i++) printf(",%lu",(unsigned long)b->part[i]);
        printf(",%u,%u,%u,%s\n",b->flips,b->reports,(unsigned)b->error,
               balance_ok(b,m,v)?"OK":"ERR");
    }
    if(!any) return;
    printf("mode-v,FPS120,ms/frame,G,S,F,other,logical,geomUART,allUART\n");
    for(unsigned m=0;m<MODES;m++) for(unsigned v=0;v<VARIANTS;v++) {
        const Balance *b=&windows[v][m];
        if(!b->frames || !b->ticks) continue;
        unsigned long fps10=b->frames*1200UL/b->ticks;
        uint32_t g=b->part[GEOM],s=b->part[GEOM_TX]+b->part[HUD_TX],f=b->part[FENCE];
        unsigned long divisor=120UL*b->frames;
        if(b->play) printf("PLAY/");
        printf("%s-%c,%lu.%lu,%lu,%lu,%lu,%lu,%lu",names[m],'A'+v,fps10/10,fps10%10,
               b->ticks*1000UL/divisor,g*1000UL/divisor,s*1000UL/divisor,
               f*1000UL/divisor,(b->ticks-g-s-f)*1000UL/divisor);
        printf(",%lu,%lu,%lu\n",(unsigned long)b->logical,
                (unsigned long)b->sent,(unsigned long)b->forward);
        if(b->bg_logical) printf("bgUART=%u bgLogical=%u\n",b->bg_wire,b->bg_logical);
        if(b->audio) printf("%s-%c audioUART=%lu audioTX=%lu (included in HT)\n",
                names[m],'A'+v,(unsigned long)b->audio,(unsigned long)b->audio_tx);
    }
    for(unsigned m=0;m<MODES;m++) {
        const Balance *b=&windows[ACK_ASYNC][m];
        if(b->frames) printf("%s-D GP ticks send=%lu wait=%lu ready=%u blocked=%u\n",
            names[m],(unsigned long)(b->part[FENCE]-overlap[m].wait),
            (unsigned long)overlap[m].wait,overlap[m].ready,overlap[m].blocked);
    }
    for(unsigned m=OBJ_R;m<=OBJ_P;m++) {
        const Balance *b=&windows[ACK_GP][m];
        if(!b->frames) continue;
        uint32_t xy=object_xy_ticks[m-OBJ_R], calls=m==OBJ_P?b->frames*OBJ_COUNT:0;
        printf("%s prep ticks: XY=%lu pack=%lu SET=%lu CALL=%lu\n",names[m],
            (unsigned long)xy,(unsigned long)(b->part[GEOM]-xy),
            (unsigned long)calls,(unsigned long)calls);
    }
    for(unsigned v=0;v<VARIANTS;v++) for(unsigned p=0;p<2;p++) {
        unsigned m=p?FULL_P:FULL;
        if(!windows[v][m].frames) continue;
        const ObjectCounts *c=&full_counts[v][p];
        unsigned calls=c->boxes+c->pyramids;
        printf("%s-%c box=%u pyr=%u std=%u fb=%u SET=%u CALL=%u\n",
            names[m],'A'+v,c->boxes,c->pyramids,c->normal,c->fallbacks,calls,calls);
    }
    if(game_window) for(unsigned v=0;v<VARIANTS;v++) for(unsigned m=0;m<MODES;m++) {
        if(game_window!=&windows[v][m]) continue;
        printf("PLAY/%s-%c steps=%u scan=%u tests=%u hits=%u limited=%u simTicks=%lu\n",
               names[m],'A'+v,game_stats.steps,game_stats.scanned,game_stats.tests,
               game_stats.hits,game_stats.limited,(unsigned long)game_ticks);
        if(shot_stats.scanned || shot_stats.created || shot_stats.ended) {
            printf("SEG scan=%u tests=%u box=%u pyr=%u\n",shot_stats.scanned,
                   shot_stats.tests,shot_stats.hits[0],shot_stats.hits[1]);
            printf("FX created=%u ended=%u replaced=%u\n",shot_stats.created,
                   shot_stats.ended,shot_stats.replaced);
        }
        if(enemy_stats.motion.steps || tank_sum.vertices || enemy_stats.contacts[0]) {
            const GameStats *s=&enemy_stats.motion;
            printf("TANK drive=%u turn=%u scan=%u tests=%u static=%u limited=%u\n",
                   enemy_stats.driven,enemy_stats.turned,s->scanned,s->tests,s->hits,s->limited);
            printf("PAIR player=%u enemy=%u playerLimited=%u\n",
                   enemy_stats.contacts[0],enemy_stats.contacts[1],game_stats.limited);
            printf("TANK V=%u L=%u bytes=%u\n",tank_sum.vertices,tank_sum.edges,tank_sum.bytes);
        }
    }
}
