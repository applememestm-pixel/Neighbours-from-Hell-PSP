#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "src-v6/engine/pc_import/episode_runtime.h"
static NfhEpisodeRuntime st;static NfhGameplayEpisode d;static NfhPcScene sc;
static void load(void){assert(nfh_gameplay_load("runtime_data/episodes/tutorial_3/gameplay.json",&d));assert(nfh_pc_scene_load("runtime_data/episodes/tutorial_3/scene.json",&sc));assert(nfh_runtime_init(&st,&d,&sc));st.gameplay_visuals=1;st.animate_doors=1;st.room=2;}
int main(void){
 load();st.x=sc.rooms[2].path_end.x;float x=st.x;nfh_runtime_step(&st,&d,&sc,NFH_RT_RIGHT);printf("BOUNDARY phase=%d movement=%f\n",st.pet_visual_phase,st.x-x);assert(st.x==x);
#ifdef V47
 assert(st.pet_visual_phase==NFH_PET_SLEEP);
#else
 assert(st.pet_visual_phase==NFH_PET_WAKE);
#endif
 load();st.x=480;st.sneaking=1;st.woody_stun=1;st.woody_visual.left=7;st.woody_visual.total=10;st.woody_visual.priority=4;st.woody_visual.room=2;strcpy(st.woody_visual.actor,"fear3_loop");x=st.x;nfh_runtime_step(&st,&d,&sc,NFH_RT_LEFT);printf("RECOVERY stun=%d fear=%d movement=%f\n",st.woody_stun,st.woody_visual.left,st.x-x);
#ifdef V47
 assert(!st.woody_stun&&!st.woody_visual.left&&st.x==x-2);
#else
 assert(!st.woody_stun&&st.woody_visual.left==6&&st.x==x);
#endif
 // Real source noise still wakes when actually walking (not sneak).
 load();st.x=480;nfh_runtime_step(&st,&d,&sc,NFH_RT_LEFT);assert(st.pet_visual_phase==NFH_PET_WAKE);
 load();st.x=480;st.sneaking=1;nfh_runtime_step(&st,&d,&sc,NFH_RT_LEFT);assert(st.pet_visual_phase==NFH_PET_SLEEP&&st.x==478);
 puts("PASS controlled dog boundary/recovery A/B, source noise and sneak");
}
