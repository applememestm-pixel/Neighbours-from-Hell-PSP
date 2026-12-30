/* Controlled host-native fixtures: not a claim of human PSP gameplay. */
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include "source/src-v6/engine/pc_import/episode_runtime.c"
static NfhGameplayEpisode d; static NfhPcScene s; static NfhEpisodeRuntime st;
static void load(const char *ep){
 char p[240];snprintf(p,sizeof(p),"source/runtime_data/episodes/%s/gameplay.json",ep);assert(nfh_gameplay_load(p,&d));
 snprintf(p,sizeof(p),"source/runtime_data/episodes/%s/scene.json",ep);assert(nfh_pc_scene_load(p,&s));assert(nfh_runtime_init(&st,&d,&s));
}
int main(void){
 const char *eps[]={"level_art","level_barbecue","level_bath","level_DIY","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
 int cases=0;
 for(int k=0;k<17;k++){
  load(eps[k]);int raw=0;
  for(int i=0;i<d.trick_count;i++){
   int once=st.raw_score;
   st.angry=strncmp(d.id,"level_",6)?0:(i?50:0);
   count_trick(&st,&d,i);raw+=d.tricks[i].quota[0];
   assert(st.raw_score==raw);assert(st.score==(raw>100?100:raw));
   count_trick(&st,&d,i);assert(st.raw_score==raw);
   if(st.breakdown_frames){assert(st.raw_score==once+d.tricks[i].quota[0]);while(st.breakdown_frames)anger_step(&st,&d);raw+=3;}
   assert(st.raw_score==raw);assert(st.score==(raw>100?100:raw));
  }
  printf("SCORE_ALL_DECLARED %s raw=%d authoritative=%d combos=%d (includes source-exclusive alternatives)\n",d.id,st.raw_score,st.score,st.breakdowns);
  for(int i=0;i<d.recipe_count;i++){
   const NfhGpiRecipe*r=&d.recipes[i];if(!r->reachable||!r->trick||trick_for_target(&d,r->target)<0)continue;
   int room_ing=0,near=0;for(int j=0;j<r->ingredient_count;j++)if(room_by_id(&s,r->ingredients[j].name)>=0)room_ing=1;
   for(int j=0;j<d.trigger_count;j++)if(!strcmp(d.triggers[j].actor,"neighbor")&&!strcmp(d.triggers[j].position,"nearobj")&&!strcmp(d.triggers[j].object,r->target))near=1;
   if(!room_ing||!near)continue;
   for(int dir=-1;dir<=1;dir+=2){
    assert(nfh_runtime_init(&st,&d,&s));int room=recipe_room(&d,&s,i);assert(room>=0);
    NfhGpiPoint hot;assert(nfh_runtime_find_hotspot(&d,r->target,"neighbor",&hot)||nfh_runtime_find_hotspot(&d,r->target,"woody",&hot));
    st.gameplay_visuals=1;st.room=st.neighbor_room=room;st.floor_placed_x[i]=428;st.floor_placed[i]=st.recipe_ready[i]=1;st.chase_state=2;st.neighbor_facing=dir;
    float original=st.neighbor_x=428+hot.x-dir*52;
    assert(floor_reaction_before_chase(&st,&d,&s));assert(st.neighbor_x==original);
    assert(st.recipe_triggered[i]&&!strcmp(st.neighbor_visual.actor,dir<0?"slip3":"slip1"));
    assert(!floor_reaction_before_chase(&st,&d,&s));cases++;
    assert(nfh_runtime_init(&st,&d,&s));st.gameplay_visuals=1;st.neighbor_room=room;st.floor_placed_x[i]=428;st.floor_placed[i]=st.recipe_ready[i]=1;st.neighbor_facing=dir;st.neighbor_x=original;
    assert(floor_contact(&st,&d,&s));assert(st.neighbor_x==original);assert(st.recipe_triggered[i]);cases++;
   }
  }
 }
 load("level_sofa");int count=sizeof sofa_routine/sizeof(*sofa_routine);
 st.gameplay_visuals=1;st.pending_laxative=2;st.peep_stage=SOFA_DRINK;routine_advance(&st,&d,count);assert(st.peep_stage==SOFA_LEAVE);routine_advance(&st,&d,count);assert(st.peep_stage==SOFA_TOILET_CLEAN&&nfh_runtime_wc_running(&st,&d));st.pending_laxative=0;assert(!nfh_runtime_wc_running(&st,&d));
 /* Full authoritative saturation also gates actual visual and score settle. */
 st.score=97;st.raw_score=97;st.phase=NFH_RT_PLAYING;st.breakdown_frames=1;st.neighbor_visual.left=15;st.neighbor_visual.priority=2;anger_step(&st,&d);assert(st.score==100&&st.raw_score==100);complete_check(&st,&d);assert(!st.auto_finish_pending);
 award_rating(&st,3);assert(st.score==100&&st.raw_score==103);st.neighbor_visual.left=0;complete_check(&st,&d);assert(st.auto_finish_pending&&st.phase==NFH_RT_PLAYING);st.frame+=96;complete_check(&st,&d);assert(st.phase==NFH_RT_WON);
 printf("PASS floor contact no-teleport cases=%d, Sofa cap raw103/display100 and deferred visual finish\n",cases);
}
