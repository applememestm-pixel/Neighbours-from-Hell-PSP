#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "src-v6/engine/pc_import/episode_runtime.c"
static NfhGameplayEpisode d; static NfhPcScene s; static NfhEpisodeRuntime st;
static void check(const char* ep,const char* trick,const char* clip){
 char p[180];snprintf(p,sizeof p,"runtime_data/episodes/%s/gameplay.json",ep);assert(nfh_gameplay_load(p,&d));snprintf(p,sizeof p,"runtime_data/episodes/%s/scene.json",ep);assert(nfh_pc_scene_load(p,&s));assert(nfh_runtime_init(&st,&d,&s));st.gameplay_visuals=1;
 int t=trick_for_target(&d,trick);assert(t>=0);
 int score=st.score;
 award_one(&st,&d,trick);assert(st.trick_done[t]);assert(st.score==score+d.tricks[t].quota[0]);
 if(strcmp(st.neighbor_visual.actor,clip)){fprintf(stderr,"ERROR %s %s expected=%s got=%s\n",ep,trick,clip,st.neighbor_visual.actor);assert(0);}
 assert(st.neighbor_visual.total==action_time(&d,"neighbor",clip));int once=st.score;
 award_one(&st,&d,trick);assert(st.score==once);
 printf("REACTION_SELECTION %s %s -> %s duration=%d quota=%d counted_once\n",ep,trick,clip,st.neighbor_visual.total,d.tricks[t].quota[0]);
}
static void floor_chase(void){
 assert(nfh_gameplay_load("runtime_data/episodes/tutorial_3/gameplay.json",&d));
 assert(nfh_pc_scene_load("runtime_data/episodes/tutorial_3/scene.json",&s));
 assert(nfh_runtime_init(&st,&d,&s));st.gameplay_visuals=1;
 nfh_runtime_step(&st,&d,&s,NFH_RT_INTERACT);
 while(st.woody_visual.left)nfh_runtime_step(&st,&d,&s,NFH_RT_NONE);
 nfh_runtime_step(&st,&d,&s,NFH_RT_INTERACT);
 while(st.woody_visual.left)nfh_runtime_step(&st,&d,&s,NFH_RT_NONE);
 assert(nfh_runtime_item_count(&st,"marbles")==1);
 for(int r=0;r<s.room_count;r++)if(!strcmp(s.rooms[r].id,"kit"))st.room=r;
 st.x=520;st.sneaking=1;
 nfh_runtime_step(&st,&d,&s,NFH_RT_FLOOR);
 int ri=-1;for(int i=0;i<d.recipe_count;i++)if(!strcmp(d.recipes[i].target,"kit/marbles"))ri=i;
 assert(ri>=0&&st.floor_placed[ri]&&st.recipe_ready[ri]);
 st.neighbor_room=st.room;st.neighbor_x=478;st.neighbor_facing=1;st.x=650;
 st.chase_state=2;st.chase_timer=500;
 int saw=0;for(int f=0;f<400&&st.phase==NFH_RT_PLAYING;f++){nfh_runtime_step(&st,&d,&s,NFH_RT_NONE);if(st.neighbor_visual.left&&!strcmp(st.neighbor_visual.actor,"slip1"))saw=1;}
 assert(saw&&st.score==100&&st.phase==NFH_RT_WON);
 puts("FLOOR_CHASE PASS source hotspot crossed during pursuit -> slip before win");
}
int main(void){
 floor_chase();
 check("level_DIY","bas/electrotrap","eshock");check("level_DIY","anc/fuse","eshock");
 check("level_fitness","bas/electrotrap","eshock");check("level_fitness","anc/skippingrope_knotted","jumpcrash");
 check("level_hunter","bas/electrotrap","eshock");check("level_hunter","lir/tabacbox_explosive","pipe_explo");check("level_hunter","bas/gun_loaded","shoot_rifle");check("level_hunter","bas/gun_loaded_plugged","rifle_explode");check("level_hunter","bed/stickyhat","riphat");check("level_hunter","bed/medalbox_rat","handrat");check("level_hunter","bal/balloonhorn","blowballoon");
 check("level_laundry","bas/electrotrap","eshock");check("level_pie","kit/foamcream","spit");check("level_pig","kit/babybottle_nitro","shake_bottle_expo");check("level_suntan","toi/shoebrushset","brush_black_teeth");check("level_suntan","anc/deadflower","water_to_death");
}
