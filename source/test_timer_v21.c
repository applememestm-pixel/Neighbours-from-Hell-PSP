#include <assert.h>
#include <stdio.h>
#include "src-v6/engine/pc_import/episode_runtime.h"
static NfhEpisodeRuntime st;
static NfhGameplayEpisode d;
static NfhPcScene scene;
static void load(void){
 assert(nfh_gameplay_load("runtime_data/episodes/level_peep/gameplay.json",&d));
 assert(nfh_pc_scene_load("runtime_data/episodes/level_peep/scene.json",&scene));
 assert(nfh_runtime_init(&st,&d,&scene));
 assert(d.time_source_ticks==3600&&d.min_quota==50);
}
int main(void){
 load();assert(nfh_runtime_time_left(&st,&d)==-1);
 for(int i=0;i<18001;i++)nfh_runtime_step(&st,&d,&scene,NFH_RT_NONE);
 assert(st.phase==NFH_RT_PLAYING&&!st.result_by_timer);
 load();st.time_limit_on=1;assert(nfh_runtime_time_left(&st,&d)==18000);
 for(int i=0;i<17999;i++)nfh_runtime_step(&st,&d,&scene,NFH_RT_NONE);
 assert(st.phase==NFH_RT_PLAYING&&nfh_runtime_time_left(&st,&d)==1);
 nfh_runtime_step(&st,&d,&scene,NFH_RT_PAUSE);for(int i=0;i<600;i++)nfh_runtime_step(&st,&d,&scene,NFH_RT_NONE);
 assert(st.phase==NFH_RT_PAUSED&&nfh_runtime_time_left(&st,&d)==1);
 nfh_runtime_step(&st,&d,&scene,NFH_RT_PAUSE);nfh_runtime_step(&st,&d,&scene,NFH_RT_NONE);
 assert(st.phase==NFH_RT_BELOW_QUOTA&&st.result_by_timer&&st.frame==18000);
 nfh_runtime_step(&st,&d,&scene,NFH_RT_CANCEL);assert(st.phase==NFH_RT_PLAYING&&st.time_limit_on&&st.frame==0);
 /* Standalone boundary unit test injects only a score; no claim this is controller play. */
 st.score=50;for(int i=0;i<18000;i++)nfh_runtime_step(&st,&d,&scene,NFH_RT_NONE);
 assert(st.phase==NFH_RT_WON&&st.result_by_timer&&st.frame==18000);
 puts("PASS 5-min source-tick conversion, disabled time, enabled exact boundary, pause, restart, quota at expiration");
 return 0;
}
