/* Copyright (C) 2026 Tobias Erichsen
 * SPDX-License-Identifier: GPL-3.0-or-later */

int profile_active;
uint32_t profile_ticks[PR_COUNT], profile_calls[PR_COUNT];
uint32_t profile_intersections, profile_divisions;
uint32_t profile_bad, profile_reads, profile_max[3], profile_wide;
static uint32_t profile_frames, profile_geometry;
static void profile_reset(void) {
    memset(profile_ticks,0,sizeof profile_ticks);
    memset(profile_calls,0,sizeof profile_calls);
    profile_frames=profile_geometry=profile_intersections=profile_divisions=0;
    profile_bad=profile_reads=profile_wide=0;
    memset(profile_max,0,sizeof profile_max);
}
static void profile_report(void) {
    static const char *names[]={"OBJ","MESH","PROJ","NEAR","CLIP","VDU","INTERSECT"};
    uint32_t sum=0;
    printf("PROFILE CPU frames=%lu geometry ticks=%lu\n",(unsigned long)profile_frames,(unsigned long)profile_geometry);
    for(unsigned i=0;i<PR_COUNT;i++) {
        if(i!=PR_INTERSECT) sum+=profile_ticks[i];
        printf("%s ticks=%lu calls=%lu\n",names[i],(unsigned long)profile_ticks[i],(unsigned long)profile_calls[i]);
    }
    if(!profile_bad && sum<=profile_geometry)
        printf("REST ticks=%lu\n",(unsigned long)(profile_geometry-sum));
    else printf("REST invalid (bad intervals or sum)\n");
    printf("Bad intervals=%lu timer samples=%lu\n",(unsigned long)profile_bad,(unsigned long)profile_reads);
    printf("Clip max abs A=%lu B=%lu D=%lu\n",(unsigned long)profile_max[0],(unsigned long)profile_max[1],(unsigned long)profile_max[2]);
    printf("Clip products outside int32=%lu\n",(unsigned long)profile_wide);
    uint32_t start=profile_now();
    for(unsigned i=0;i<4096;i++) { uint32_t a=profile_now(); uint32_t b=profile_now(); profile_ticks[PR_COUNT-1]+=profile_delta(a,b); }
    printf("Calibration 4096 empty pairs ticks=%lu\n",(unsigned long)(profile_now()-start));
    printf("Projection divisions=%lu clip intersections=%lu\n",(unsigned long)profile_divisions,(unsigned long)profile_intersections);
}
