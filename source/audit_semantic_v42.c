#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src-v6/engine/pc_import/episode_runtime.c"
#include "action_assets_v41.h"
static NfhGameplayEpisode d;static NfhPcScene scene;static NfhEpisodeRuntime st;
int main(void){
 int clips=0,frames=0,normal=0,refs=0,full=0,missing=0;
 for(unsigned i=0;i<sizeof(action_clips_v41)/sizeof(*action_clips_v41);i++){
  const NfhActionClip *c=&action_clips_v41[i];
  memset(&d,0,sizeof d);snprintf(d.id,sizeof d.id,"%s",c->episode);
  assert(action_time(&d,c->object,c->name)==(int)c->n*5);
  NfhActorVisual v={0};int actor=!strcmp(c->object,"woody")||!strcmp(c->object,"neighbor");
  int npc=!strcmp(c->object,"neighbor");
  start_visual(&v,&d,0,0,npc,actor?c->name:"inv",actor?"":c->object,actor?"":c->name,0,1);
  assert(v.left==c->n*5 && v.total==v.left);
  assert(!strcmp(actor?v.actor:v.object_anim,c->name));
  for(int tick=0;tick<(int)c->n;tick++){const NfhActionFrame*f=&action_frames_v41[c->start+(unsigned)tick];assert(f->page<0||(f->w>0&&f->h>0&&f->x+f->w<=512&&f->y+f->h<=512));frames++;}
  // Low priority action cannot displace another live higher-priority animation.
  v.priority=3;start_visual(&v,&d,0,0,npc,"use_mid","","",0,1);assert(v.priority==3);clips++;
 }
 printf("CLIP_RUNTIME_LOOKUP %d clips %d frames; exact native durations and priority\n",clips,frames);
 const char *eps[]={"level_art","level_barbecue","level_bath","level_DIY","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
 for(int k=0;k<17;k++){
  char p[180];snprintf(p,sizeof p,"runtime_data/episodes/%s/gameplay.json",eps[k]);assert(nfh_gameplay_load(p,&d));
  for(int i=0;i<d.object_count;i++){const NfhGpiObject*o=&d.objects[i];for(int j=0;j<o->action_count;j++){const NfhGpiAction*a=&o->actions[j];int npc=!strcmp(a->actor,"neighbor");if(!npc&&strcmp(a->actor,"woody"))continue;
   refs++;NfhActorVisual v={0};
   visual_action(&v,&d,0,i,npc,o,a,0,1);
   if(v.left>0){full++;if(v.actor[0]&&strcmp(v.actor,"inv"))assert(action_time(&d,npc?"neighbor":"woody",v.actor)>0);if(v.object_anim[0])assert(action_time(&d,v.object,v.object_anim)>0);}
   else if(strcmp(a->name,"enter")&&strcmp(a->name,"leave")&&strcmp(a->name,"idle1")&&strcmp(a->name,"idle2")&&strcmp(a->name,"lookat")&&(a->actor_anim[0]||a->object_anim[0])&&strcmp(a->actor_anim,"ms")&&strcmp(a->actor_anim,"inv")){printf("UNRESOLVED %s %s %s actor=%s obj=%s\n",eps[k],o->id,a->name,a->actor_anim,a->object_anim);missing++;}
  }}
  snprintf(p,sizeof p,"runtime_data/episodes/%s/scene.json",eps[k]);assert(nfh_pc_scene_load(p,&scene));assert(nfh_runtime_init(&st,&d,&scene));st.gameplay_visuals=1;
  st.hidden=1; // fixture observes actor schedule without interfering with it, not a playable completion.
  unsigned acts=0;int last=0;
  for(int f=0;f<12000&&st.phase==NFH_RT_PLAYING;f++){nfh_runtime_step(&st,&d,&scene,NFH_RT_NONE);if(st.neighbor_visual.left>last)acts++;last=st.neighbor_visual.left;}
  printf("ROUTINE_FIXTURE %-15s visual_starts=%u score=%d phase=%d frames=%u\n",eps[k],acts,st.score,st.phase,st.frame);if(acts)normal++;
 }
 printf("ACTION_REFERENCES %d runtime visual selections %d unresolved non-door/non-idle strict %d; active routine in %d episodes\n",refs,full,missing,normal);
 return 0;
}
