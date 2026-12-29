#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "src-v6/engine/pc_import/episode_runtime.c"
static NfhGameplayEpisode d;static NfhPcScene s;static NfhEpisodeRuntime st;
static void load(const char*ep){char p[160];snprintf(p,sizeof p,"runtime_data/episodes/%s/gameplay.json",ep);assert(nfh_gameplay_load(p,&d));snprintf(p,sizeof p,"runtime_data/episodes/%s/scene.json",ep);assert(nfh_pc_scene_load(p,&s));assert(nfh_runtime_init(&st,&d,&s));st.gameplay_visuals=1;}
static void step(NfhRuntimeInput i){nfh_runtime_step(&st,&d,&s,i);}
static int actor_room(const char*name){for(int r=0;r<s.room_count;r++)for(int j=0;j<s.rooms[r].actor_count;j++)if(!strcmp(s.rooms[r].actors[j].name,name))return r;return -1;}
static void bark(const char*ep,const char*name,int wake,int alarm,int fall){
 load(ep);int r=actor_room(name);assert(r>=0);st.room=r;st.x=s.rooms[r].path_start.x;
 st.sneaking=1;step(NFH_RT_RIGHT);assert(st.pet_visual_phase==NFH_PET_SLEEP&&!st.woody_stun);
 st.sneaking=0;step(NFH_RT_RIGHT);assert(st.pet_visual_phase==NFH_PET_WAKE&&st.pet_visual_total==wake);assert(st.alarm_room<0&&!st.woody_stun&&!st.pet_alarm_frames);
 for(int i=0;i<wake-1;i++){step(NFH_RT_NONE);assert(st.pet_visual_phase==NFH_PET_WAKE&&!st.woody_stun);}
 step(NFH_RT_NONE);fprintf(stderr,"BARK phase=%d total=%d stun=%d alarm_room=%d room=%d nr=%d frame=%u chase=%d\n",st.pet_visual_phase,st.pet_visual_total,st.woody_stun,st.alarm_room,st.room,st.neighbor_room,st.frame,st.chase_state);assert(st.pet_visual_phase==NFH_PET_BARK&&st.pet_visual_total==alarm&&st.woody_stun==alarm&&(st.alarm_room>=0||st.chase_state==2));
 float x=st.x;step(NFH_RT_RIGHT);assert(st.x==x);assert(!strncmp(st.woody_visual.actor,"fear",4));
 st.room=(r+1)%s.room_count;st.hidden=1;
 for(int i=0;i<alarm-1;i++)step(NFH_RT_NONE);
 assert(st.pet_visual_phase==NFH_PET_FALL_ASLEEP&&st.pet_visual_total==fall);
 for(int i=0;i<fall;i++)step(NFH_RT_NONE);
 assert(st.pet_visual_phase==NFH_PET_SLEEP&&st.pet_visual_room==-1&&!st.pet_alarm_frames);
 printf("PASS %s: stealth/no wake; wakeup %d ticks no alarm; bark %d ticks with Woody stun; fallasleep %d ticks; sleep\n",name,wake,alarm,fall);
}
static void feed(void){
 load("level_pig");int r=actor_room("chili");assert(r>=0);
 st.hidden=1;st.room=0;st.neighbor_room=r;int index=0;for(;index<(int)(sizeof(pig_routine)/sizeof(pig_routine[0]));index++)if(!strcmp(pig_routine[index].id,"chili"))break;
 assert(index<(int)(sizeof(pig_routine)/sizeof(pig_routine[0])));
 NfhGpiPoint hp;assert(nfh_runtime_find_hotspot(&d,"chili","neighbor",&hp));st.neighbor_x=hp.x;
 for(int j=0;j<s.rooms[r].actor_count;j++)if(!strcmp(s.rooms[r].actors[j].name,"chili"))st.neighbor_x+=s.rooms[r].actors[j].position.x;
 st.peep_stage=index;st.pending_cookie=1;int t=trick_for_target(&d,"kit/cookiebox_hot");assert(t>=0);
 step(NFH_RT_NONE);assert(st.pet_visual_phase==NFH_PET_FEED_WAIT&&!st.trick_done[t]);
 int eat=0,hot=0,fire=0;for(int f=0;f<800&&!fire;f++){step(NFH_RT_NONE);
  if(st.pet_visual_phase==NFH_PET_EAT){eat=1;assert(!st.trick_done[t]);}
  if(st.pet_visual_phase==NFH_PET_HOT){hot=1;assert(!st.trick_done[t]);}
  if(st.pet_visual_phase==NFH_PET_FIRE){fire=1;assert(st.trick_done[t]&&st.score==d.tricks[t].quota[0]&&!strcmp(st.neighbor_visual.actor,"burn"));}
 }
 assert(eat&&hot&&fire);printf("PASS chili feed: actual routine -> eat -> before_fire -> spit_fire + neighbor burn + source quota once\n");
}
int main(void){bark("level_hunter","dog",40,175,80);bark("level_pig","chili",55,110,110);feed();return 0;}
