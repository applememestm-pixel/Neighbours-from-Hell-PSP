#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "src-v6/engine/pc_import/episode_runtime.h"
static NfhPcScene s;static NfhGameplayEpisode d;static NfhEpisodeRuntime t;
int main(void){
const char*ids[]={"level_DIY","level_art","level_barbecue","level_bath","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
int ordinary=0,tutorial=0;
for(int e=0;e<17;e++){
 char p[200];snprintf(p,sizeof p,"runtime_data/episodes/%s/gameplay.json",ids[e]);assert(nfh_gameplay_load(p,&d));snprintf(p,sizeof p,"runtime_data/episodes/%s/scene.json",ids[e]);assert(nfh_pc_scene_load(p,&s));assert(nfh_runtime_init(&t,&d,&s));
 assert(t.room==d.start_room&&t.x==d.start_position.x);int actors=0,npcs=0;for(int r=0;r<s.room_count;r++)for(int a=0;a<s.rooms[r].actor_count;a++){NfhPcEntity*o=&s.rooms[r].actors[a];if(!strcmp(o->name,"woody")){assert(r==t.room&&o->position.x==t.x&&o->position.y==d.start_position.y);actors++;}if(!strcmp(o->name,"neighbor")){assert(t.has_neighbor&&r==t.neighbor_room&&o->position.x==t.neighbor_x);npcs++;}}
 assert(actors==1&&npcs==(t.has_neighbor?1:0));int nr=t.neighbor_room;float nx=t.neighbor_x;t.animate_doors=1;t.time_limit_on=1;int time=nfh_runtime_time_left(&t,&d);
 if(e>=14){assert(!nfh_runtime_start_entry(&t,&d,&s));assert(!t.entry_active&&t.frame==0);tutorial++;printf("PASS %s original tutorial room=%s x=%.0f npc=%d\n",ids[e],s.rooms[t.room].id,t.x,npcs);continue;}
 assert(nfh_runtime_start_entry(&t,&d,&s));int n=0;while(t.entry_active&&n<300){int old=t.room;float prev=t.x;nfh_runtime_step(&t,&d,&s,NFH_RT_WALK_RIGHT);n++;assert(t.phase==NFH_RT_PLAYING);assert(t.inventory_count==0);assert(nfh_runtime_time_left(&t,&d)==time);assert(nfh_runtime_play_frames(&t)==0);if(n<154)assert(nr==t.neighbor_room&&nx==t.neighbor_x);if(old==t.room&&!t.player_door.left&&!strcmp(s.rooms[t.room].id,"fro"))assert(t.x<=prev&&prev-t.x<=4.01f);}
 assert(!t.entry_active&&n<=250&&!strcmp(s.rooms[t.room].id,"anc")&&t.player_door.left==0&&t.gameplay_start_frame==t.frame);float start=t.x;nfh_runtime_step(&t,&d,&s,NFH_RT_WALK_LEFT);assert(t.x<start&&nfh_runtime_play_frames(&t)==1);ordinary++;
 printf("PASS %s original fro→anc ticks=%d x=%.0f playable clock=1 NPC original room=%s\n",ids[e],n,start,s.rooms[nr].id);
}
printf("ENTRY PASS ordinary=%d tutorial=%d all initial actor positions\n",ordinary,tutorial);
}
