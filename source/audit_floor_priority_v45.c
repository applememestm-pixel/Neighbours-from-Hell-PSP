#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "src-v6/engine/pc_import/episode_runtime.c"
static NfhGameplayEpisode d;static NfhPcScene s;static NfhEpisodeRuntime st;
static int exact_floor_cases=0;
static void check_floor(const char *episode,int recipe,int dir){
 assert(nfh_runtime_init(&st,&d,&s));
 int t=trick_for_target(&d,d.recipes[recipe].target);assert(t>=0);
 int r=recipe_room(&d,&s,recipe);assert(r>=0);
 NfhGpiPoint hot;assert(nfh_runtime_find_hotspot(&d,d.recipes[recipe].target,"neighbor",&hot)||nfh_runtime_find_hotspot(&d,d.recipes[recipe].target,"woody",&hot));
 st.gameplay_visuals=1;st.room=st.neighbor_room=r;st.x=428;st.floor_placed_x[recipe]=428;
 st.floor_placed[recipe]=st.recipe_ready[recipe]=1;
 st.chase_state=2;st.chase_timer=500;st.neighbor_facing=dir;
 // Exercise the exact caught-at-trap bug using clone state, not a live guest write.
 // At threshold+/- the player collision would otherwise win.
 st.neighbor_x=428-dir*29;
 int score=st.score;
 assert(floor_reaction_before_chase(&st,&d,&s));
 assert(st.trick_done[t]&&st.recipe_triggered[recipe]&&st.chase_state==0);
 assert(!strcmp(st.neighbor_visual.actor,dir>0?"slip1":"slip3"));
 assert(st.neighbor_visual.total>0&&st.score==score+d.tricks[t].quota[0]);
 int once=st.score;assert(!floor_reaction_before_chase(&st,&d,&s)&&st.score==once);
 exact_floor_cases++;
 printf("FLOOR_CONTACT %s %s offset=%d approach=%d clip=%s duration=%d quota=%d\n",episode,d.recipes[recipe].target,hot.x,dir,st.neighbor_visual.actor,st.neighbor_visual.total,d.tricks[t].quota[0]);
}
int main(void){
 const char *eps[]={"level_art","level_barbecue","level_bath","level_DIY","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
 for(int k=0;k<17;k++){
  char p[180];snprintf(p,sizeof p,"runtime_data/episodes/%s/gameplay.json",eps[k]);assert(nfh_gameplay_load(p,&d));
  snprintf(p,sizeof p,"runtime_data/episodes/%s/scene.json",eps[k]);assert(nfh_pc_scene_load(p,&s));
  for(int i=0;i<d.recipe_count;i++){
   const NfhGpiRecipe*rec=&d.recipes[i];if(!rec->reachable||!rec->trick||trick_for_target(&d,rec->target)<0)continue;
   int room_ing=0,near=0;for(int j=0;j<rec->ingredient_count;j++)if(room_by_id(&s,rec->ingredients[j].name)>=0)room_ing=1;
   for(int j=0;j<d.trigger_count;j++){NfhGpiTrigger*t=&d.triggers[j];if(!strcmp(t->actor,"neighbor")&&!strcmp(t->position,"nearobj")&&!strcmp(t->object,rec->target))near=1;}
   if(room_ing&&near){check_floor(eps[k],i,1);check_floor(eps[k],i,-1);}
  }
 }
 printf("FLOOR_CONTACT source floor variants %d, both directions, correct animation and one score once\n",exact_floor_cases/2);
 assert(exact_floor_cases>30);return 0;
}
