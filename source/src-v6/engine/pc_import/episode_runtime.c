#include "episode_runtime.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
/* Original PC SetSpeedMsg: steady mg1/mg3 = 8 px at 12Hz,
   mr1/mr3 = 18 px. Runtime world coordinates are source pixels at 60Hz.
   The current walk atlas uses only the steady loop, not mg0/mg2 startup. */
#define NFH_NPC_WALK_STEP (8.0f/5.0f)
#define NFH_NPC_RUN_STEP (18.0f/5.0f)
static float npc_abs(float x){return x<0?-x:x;}
/* Original source SetSpeedMsg: Woody mg1/mg3=17; sn1/sn3=5 at
   12Hz. 60Hz runtime coordinates use fifth-world-pixel fixed-point.
   Preserve exact authored path endpoints; no accumulated float drift.
   The current sprite loop does not model mg0/sn0 startup separately. */
static float woody_next_x(float x,int direction,int sneaking){
 const int pos=(int)(x*5.0f+(x>=0?0.5f:-0.5f));
 return (float)(pos+direction*(sneaking?5:17))/5.0f;
}


#include "../../../action_timing_v41.h"
#include "../../../source_action_times_pc.h"
int nfh_runtime_source_action_frames(const NfhGameplayEpisode*d,const NfhGpiObject*o,const NfhGpiAction*a){
 if(!d||!o||!a)return -1;
 int automatic=!strcmp(a->time,"auto");char*end=NULL;long declared=automatic?0:strtol(a->time,&end,10);
 if(!automatic&&(!a->time[0]||!end||*end||declared<0||declared>32767))return -1;
 for(unsigned i=0;i<sizeof(nfh_pc_action_times)/sizeof(*nfh_pc_action_times);i++){
  const NfhPcActionTime*t=&nfh_pc_action_times[i];
  if(t->auto_time!=automatic||(!automatic&&t->ticks!=declared)||t->noise!=a->noise||
      strcmp(t->episode,d->id)||strcmp(t->object,o->id)||strcmp(t->actor,a->actor)||strcmp(t->name,a->name)||
      strcmp(t->actor_anim,a->actor_anim)||strcmp(t->object_anim,a->object_anim)||
      strcmp(t->actor_next,a->actor_next_anim)||strcmp(t->object_next,a->object_next_anim))continue;
  return (int)t->ticks*5;
 }
 return -1;
}
static int action_time(const NfhGameplayEpisode*d,const char*object,const char*name){
 if(!name||!name[0]||!strcmp(name,"inv")||!strcmp(name,"ms"))return 0;
 int fallback=0;
 for(unsigned i=0;i<sizeof(action_timings_v41)/sizeof(*action_timings_v41);i++){const NfhActionTiming*a=&action_timings_v41[i];if(strcmp(a->object,object)||strcmp(a->name,name))continue;if(!strcmp(a->episode,d->id))return (int)a->n*5;if(!strcmp(a->episode,"generic"))fallback=(int)a->n*5;}
 return fallback;
}
static void start_visual_timed(NfhActorVisual*v,const NfhGameplayEpisode*d,int room,int base,int npc,const char*actor,const char*object,const char*object_anim,int duration,int priority,int exact){
 if(v->left>0&&v->priority>priority)return;
 const char*who=npc?"neighbor":"woody";
 int a=action_time(d,who,actor),b=action_time(d,object?object:"",object_anim);
 if((!a&&!b)||(exact&&duration<=0))return;
 memset(v,0,sizeof(*v));v->room=room;v->base=base;v->priority=priority;
 if(a||(!strcmp(actor?actor:"","inv")&&b))snprintf(v->actor,sizeof(v->actor),"%s",actor);
 if(b){snprintf(v->object,sizeof(v->object),"%s",object);snprintf(v->object_anim,sizeof(v->object_anim),"%s",object_anim);}
 int native=a>b?a:b;v->total=v->left=exact?duration:(duration>native?duration:native);
 // Non-authoritative Woody fallback must not extend input lock beyond its clip.
 if(!exact&&!npc&&v->total>native)v->total=v->left=native;
}
static void start_visual(NfhActorVisual*v,const NfhGameplayEpisode*d,int room,int base,int npc,const char*actor,const char*object,const char*object_anim,int duration,int priority){
 start_visual_timed(v,d,room,base,npc,actor,object,object_anim,duration,priority,0);
}
static void visual_action(NfhActorVisual*v,const NfhGameplayEpisode*d,int room,int base,int npc,const NfhGpiObject*o,const NfhGpiAction*a,int duration,int priority){
 if(!a)return;
 const char*obj=o->gfx[0]?o->gfx:o->id;
 if(!action_time(d,obj,a->object_anim))obj=o->id;
 /* The engine registration resolves auto independently from routine order.
    Only NPC actions use source duration here; ordinary Woody fallback remains
    unchanged and the door system has separate source endpoint counters. */
 int at=npc?nfh_runtime_source_action_frames(d,o,a):-1;
 start_visual_timed(v,d,room,base,npc,a->actor_anim,obj,a->object_anim,at>=0?at:duration,priority,at>=0);
}
static const NfhGpiAction* find_action(const NfhGpiObject*o,const char*who,const char*name){
 for(int i=0;i<o->action_count;i++)if(!strcmp(o->actions[i].actor,who)&&!strcmp(o->actions[i].name,name))return &o->actions[i];
 return NULL;
}
static void woody_action(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int base,const NfhGpiObject*o,const char*name,const char*fallback){
 const NfhGpiAction*a=o?find_action(o,"woody",name):NULL;
 if(a)visual_action(&st->woody_visual,d,st->room,base,0,o,a,0,1);
 if(!st->woody_visual.left&&fallback)start_visual(&st->woody_visual,d,st->room,base,0,fallback,"","",0,1);
}
static int room_by_id(const NfhPcScene*s,const char*id){for(int i=0;i<s->room_count;i++)if(!strcmp(s->rooms[i].id,id))return i;return -1;}
static int named_room(const NfhPcScene*s,const char*id){const char*p=strchr(id,'/');if(!p)return -1;char r[NFH_PC_NAME_MAX];size_t n=(size_t)(p-id);if(n>=sizeof(r))return -1;memcpy(r,id,n);r[n]=0;return room_by_id(s,r);}
static int object_id(const NfhGameplayEpisode*d,const char*id){return nfh_gameplay_find_object(d,id);}
/* A named source action with independently registered identity; no inference
   from unrelated actor clips. Fallback only if the exact action is absent. */
static int named_source_frames(const NfhGameplayEpisode*d,const char*object,const char*actor,const char*name){
 int frames=-1;
 /* Episode overrides and generic definitions may share an object ID but
    supply different actors' actions (e.g. chili feeding vs wake/sleep). */
 for(int i=0;i<d->object_count;i++)if(!strcmp(d->objects[i].id,object)){
  const NfhGpiObject*o=&d->objects[i];
  for(int k=0;k<o->action_count;k++){const NfhGpiAction*a=&o->actions[k];if(strcmp(a->actor,actor)||strcmp(a->name,name))continue;
   int f=nfh_runtime_source_action_frames(d,o,a);if(f<0)continue;
   if(frames>=0&&frames!=f)return -1;
   frames=f;
  }
 }
 return frames;
}
static int named_or_clip_frames(const NfhGameplayEpisode*d,const char*object,const char*actor,const char*name,const char*clip_object,const char*clip){
 int f=named_source_frames(d,object,actor,name);return f>=0?f:action_time(d,clip_object,clip);
}
static void start_registered_actor(NfhActorVisual*v,const NfhGameplayEpisode*d,int room,int npc,const char*object,const char*action,const char*clip,int priority){
 int f=named_source_frames(d,object,npc?"neighbor":"woody",action);
 start_visual_timed(v,d,room,-1,npc,clip,"","",f>0?f:0,priority,f>0);
}
int nfh_runtime_find_hotspot(const NfhGameplayEpisode*d,const char*id,const char*name,NfhGpiPoint*out){int i=object_id(d,id);if(i<0)return 0;for(int h=0;h<d->objects[i].hotspot_count;h++)if(!strcmp(d->objects[i].hotspots[h].name,name)){if(out)*out=d->objects[i].hotspots[h].offset;return 1;}return 0;}
/* Source HAL room trigger may expose a real object behind its named dummy.
 * Tutorial 2/3 declare anc/ark as a room trigger but place anc/ark_dummy.
 * Resolve only an exact name and hotspot match, never grant inventory directly. */
static void activate_room_triggers(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){
 const NfhPcRoom*r=&s->rooms[st->room];
 for(int t=0;t<d->trigger_count;t++){
  const NfhGpiTrigger*tr=&d->triggers[t];
  if(strcmp(tr->actor,"woody")||strcmp(tr->position,"room")||strcmp(tr->type,"always")||named_room(s,tr->object)!=st->room)continue;
  int target=object_id(d,tr->object); NfhGpiPoint target_hp;
  if(target<0||!d->objects[target].content_count||!nfh_runtime_find_hotspot(d,tr->object,"woody",&target_hp))continue;
  for(int i=0;i<r->object_count;i++){
   const char*id=r->objects[i].name;size_t n=strlen(tr->object);
   if(strncmp(id,tr->object,n)||strcmp(id+n,"_dummy"))continue;
   NfhGpiPoint dummy_hp;int base=object_id(d,id);
   if(base>=0&&st->active_object[base]<0&&nfh_runtime_find_hotspot(d,id,"woody",&dummy_hp)&&target_hp.x==dummy_hp.x&&target_hp.y==dummy_hp.y)
    st->active_object[base]=target;
  }
 }
}
static int source_walk_tutorial(const NfhGameplayEpisode*d){
 if(d->trick_count!=1||strcmp(d->tricks[0].name,"trick")||!d->trigger_count)return 0;
 for(int i=0;i<d->trigger_count;i++)if(strcmp(d->triggers[i].actor,"woody")||strcmp(d->triggers[i].behavior,"target"))return 0;
 return 1;
}
static void walk_tutorial_step(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){
 if(!source_walk_tutorial(d)||st->tutorial_step>=d->trigger_count)return;
 const NfhGpiTrigger*t=&d->triggers[st->tutorial_step];if(named_room(s,t->object)!=st->room)return;
 int reached=!strcmp(t->position,"room");
 if(!strcmp(t->position,"nearobj")){
  NfhGpiPoint hp; const NfhPcRoom*r=&s->rooms[st->room];
  if(nfh_runtime_find_hotspot(d,t->object,"woody",&hp))
   for(int i=0;i<r->object_count;i++)if(!strcmp(r->objects[i].name,t->object)){
    int x=hp.x+(r->objects[i].has_position?r->objects[i].position.x:0);
    reached=abs((int)st->x-x)<=16;break;
   }
 }
 if(reached&&++st->tutorial_step==d->trigger_count){
  st->trick_done[0]=1;st->raw_score=d->tricks[0].quota[0];st->score=st->raw_score>100?100:st->raw_score;st->phase=NFH_RT_WON;
 }
}
static int trick_for_target(const NfhGameplayEpisode*d,const char*target){for(int i=0;i<d->trick_count;i++){if(!strcmp(d->tricks[i].name,target))return i;size_t n=strlen(d->tricks[i].name),m=strlen(target);if(m>n&&target[m-n-1]=='/'&&!strcmp(target+m-n,d->tricks[i].name))return i;}return -1;}
static int recipe_maps_trick(const NfhGpiRecipe*r,const char*name){if(!r->trick||!r->reachable)return 0;if(!strcmp(r->target,name)||(!strcmp(r->target,"anc/phoneringing")&&!strcmp(name,"anc/phone")))return 1;size_t a=strlen(r->target),b=strlen(name);return a>b&&r->target[a-b-1]=='/'&&!strcmp(r->target+a-b,name);}
int nfh_runtime_reachable_tricks(const NfhGameplayEpisode*d){int n=0;for(int i=0;i<d->trick_count;i++){int found=0;for(int j=0;j<d->recipe_count;j++)if(recipe_maps_trick(&d->recipes[j],d->tricks[i].name)){found=1;break;}if(found)n++;}return n;}
int nfh_runtime_item_count(const NfhEpisodeRuntime*s,const char*name){if(!s||!name)return 0;for(int i=0;i<s->inventory_count;i++)if(!strcmp(s->inventory[i].name,name))return s->inventory[i].count;return 0;}
static int item_add(NfhEpisodeRuntime*s,const char*name,int count){if(count<=0)return 1;for(int i=0;i<s->inventory_count;i++)if(!strcmp(s->inventory[i].name,name)){s->inventory[i].count+=count;return 1;}if(s->inventory_count>=NFH_RT_MAX_ITEMS)return 0;strncpy(s->inventory[s->inventory_count].name,name,NFH_GPI_NAME_MAX-1);s->inventory[s->inventory_count].count=count;++s->inventory_count;return 1;}
static void item_remove(NfhEpisodeRuntime*s,const char*name,int count){for(int i=0;i<s->inventory_count;i++)if(!strcmp(s->inventory[i].name,name)){s->inventory[i].count-=count;if(s->inventory[i].count<=0){for(int j=i;j<s->inventory_count-1;j++)s->inventory[j]=s->inventory[j+1];--s->inventory_count;if(s->selected_item>=s->inventory_count)s->selected_item=s->inventory_count? s->inventory_count-1:0;}return;}}
static int object_distance(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int oi){
 if(oi<0||oi>=d->object_count)return 100000;
 const NfhPcRoom*r=&s->rooms[st->room];
 if(st->dynamic_object[oi]&&named_room(s,d->objects[oi].id)==st->room){NfhGpiPoint p;if(nfh_runtime_find_hotspot(d,d->objects[oi].id,"woody",&p))return abs((int)st->x-p.x);}
 for(int i=0;i<r->object_count;i++)if(!strcmp(r->objects[i].name,d->objects[oi].id)){NfhGpiPoint p;if(nfh_runtime_find_hotspot(d,r->objects[i].name,"woody",&p))return abs((int)st->x-p.x);}
 for(int i=0;i<r->actor_count;i++)if(!strcmp(r->actors[i].name,d->objects[oi].id)){NfhGpiPoint p;if(nfh_runtime_find_hotspot(d,r->actors[i].name,"woody",&p))return abs((int)st->x-p.x);}
 return 100000;
}
static int nearest_object(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int*which,int*dist){
 int best=100000,idx=-1;
 for(int i=0;i<d->object_count;i++){
  int delta=object_distance(st,d,s,i);
  if(delta>=100000)continue;
  int available=d->objects[st->active_object[i]>=0?st->active_object[i]:i].content_count&&st->opened[i]<2;
  int old=idx>=0&&d->objects[st->active_object[idx]>=0?st->active_object[idx]:idx].content_count&&st->opened[idx]<2;
  if(delta<best||(delta==best&&available&&!old)){best=delta;idx=i;}
 }
 if(which)*which=idx;
 if(dist)*dist=best;
 return idx>=0;
}
static void cycle_target(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int direction){int nearest=-1,distance=100000;nearest_object(st,d,s,&nearest,&distance);if(nearest<0||distance>42)return;if(st->target_hint<0||object_distance(st,d,s,st->target_hint)>42){st->target_hint=nearest;return;}const NfhPcRoom*r=&s->rooms[st->room];int current=-1;for(int i=0;i<r->object_count;i++)if(!strcmp(r->objects[i].name,d->objects[st->target_hint].id)){current=i;break;}if(current<0){st->target_hint=nearest;return;}for(int step=1;step<=r->object_count;step++){int next=(current+direction*step)%r->object_count;if(next<0)next+=r->object_count;int oi=object_id(d,r->objects[next].name);if(oi>=0&&object_distance(st,d,s,oi)<=42){st->target_hint=oi;return;}}}
static int nearest_route(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int*which,int*dist){const NfhPcRoom*r=&s->rooms[st->room];int best=100000,idx=-1;for(int i=0;i<r->neighbor_count;i++){NfhGpiPoint p;if(!nfh_runtime_find_hotspot(d,r->neighbors[i].door_in,"woody",&p))continue;int delta=abs((int)st->x-p.x);if(delta<best){best=delta;idx=i;}}if(which)*which=idx;
 if(dist)*dist=best;
 return idx>=0;}
static int route_distance(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int ri){const NfhPcRoom*r=&s->rooms[st->room];NfhGpiPoint p;if(ri<0||ri>=r->neighbor_count||!nfh_runtime_find_hotspot(d,r->neighbors[ri].door_in,"woody",&p))return 100000;return abs((int)st->x-p.x);}
static void cycle_route(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int direction){const NfhPcRoom*r=&s->rooms[st->room];if(!r->neighbor_count)return;int selected=st->route_hint;if(selected<0||selected>=r->neighbor_count||route_distance(st,d,s,selected)>42){int distance=999;nearest_route(st,d,s,&selected,&distance);if(selected<0||distance>24)return;st->route_hint=selected;return;}for(int step=1;step<=r->neighbor_count;step++){int next=(selected+direction*step)%r->neighbor_count;if(next<0)next+=r->neighbor_count;if(route_distance(st,d,s,next)<=24){st->route_hint=next;return;}}}
static int door_kind(const NfhGameplayEpisode*d,const char*name){
 int i=object_id(d,name);if(i<0)return -1;const char*g=d->objects[i].gfx;
 if(strstr(g,"doorleft"))return 0;
 if(strstr(g,"doorright"))return 1;
 if(strstr(g,"doorback"))return 2;
 return -1;
}
static void begin_door(NfhDoorTransit*t,const NfhGameplayEpisode*d,const NfhPcScene*s,int from,int to,int route,int npc){
 static const int leave[2][3]={{25,24,26},{20,20,23}},enter[2][3]={{19,16,10},{20,20,12}};
 if(route<0||from<0||to<0)return;
 const NfhPcEntity*q=&s->rooms[from].neighbors[route];
 int a=door_kind(d,q->door_in),b=door_kind(d,q->door_out);if(a<0||b<0)return;
 t->from=from;t->to=to;t->route=route;t->src_kind=a;t->dst_kind=b;/* Transit fields name the world-space phases. Original XML ENTER is origin (actor walks INTO door), LEAVE is destination (actor walks OUT OF door). */
 t->leave_frames=enter[npc][a];t->enter_frames=leave[npc][b];
 /* Both original XML animations run at once. The destination sequence
    already contains the closed-door delay while the source actor enters. */
 t->total=(t->leave_frames>t->enter_frames?t->leave_frames:t->enter_frames)*5;t->left=t->total;++t->serial;
}
static int door_route_for(const NfhGameplayEpisode*d,const NfhPcScene*s,int from,int to,float x){
 if(from<0||from>=s->room_count||to<0||to>=s->room_count)return -1;
 int best=-1,dist=100000;const NfhPcRoom*r=&s->rooms[from];
 for(int j=0;j<r->neighbor_count;j++){const NfhPcEntity*q=&r->neighbors[j];if(strcmp(q->name,s->rooms[to].id))continue;NfhGpiPoint p;if(!nfh_runtime_find_hotspot(d,q->door_in,"neighbor",&p)&&!nfh_runtime_find_hotspot(d,q->door_in,"woody",&p))continue;int dd=abs((int)x-p.x);if(dd<dist){dist=dd;best=j;}}
 return best;
}
/* The demo reserves both halves (using_by) while an actor is in a door.
   Compare actual named endpoints, including the reverse route. */
static int door_is_reserved(const NfhPcScene*s,const NfhDoorTransit*t,const NfhPcEntity*q){
 if(!t->left||t->from<0||t->from>=s->room_count||t->route<0||t->route>=s->rooms[t->from].neighbor_count)return 0;
 const NfhPcEntity*a=&s->rooms[t->from].neighbors[t->route];
 return !strcmp(a->door_in,q->door_in)||!strcmp(a->door_in,q->door_out)||!strcmp(a->door_out,q->door_in)||!strcmp(a->door_out,q->door_out);
}
int nfh_runtime_door_frame(const NfhDoorTransit*t,int source){
 if(!t||t->left<=0||t->left>t->total)return -1;
 int n=source?t->leave_frames:t->enter_frames;if(n<=0)return -1;
 int i=(t->total-t->left)/5;return i<n?i:n-1;
}
static void route_player(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int ri){const NfhPcRoom*r=&s->rooms[st->room];const NfhPcEntity*route=&r->neighbors[ri];int dest=room_by_id(s,route->name);if(dest<0||(st->animate_doors&&door_is_reserved(s,&st->neighbor_door,route)))return;if(st->animate_doors){unsigned old_serial=st->player_door.serial;begin_door(&st->player_door,d,s,st->room,dest,ri,0);if(st->player_door.serial==old_serial||!st->player_door.left)return;}NfhGpiPoint spawn;float x=s->rooms[dest].path_start.x;if(nfh_runtime_find_hotspot(d,route->door_out,"woody_out",&spawn)||nfh_runtime_find_hotspot(d,route->door_out,"woody",&spawn))x=spawn.x;/* Some original door-out markers are 2px outside the walk path. Clamp now instead of a one-frame shift after entering. */float lo=s->rooms[dest].path_start.x,hi=s->rooms[dest].path_end.x;if(lo>hi){float a=lo;lo=hi;hi=a;}if(x<lo)x=lo;if(x>hi)x=hi;st->room=dest;st->x=x;st->hidden=0;st->route_hint=-1;st->target_hint=-1;if(!st->player_door.left)activate_room_triggers(st,d,s);
 if(!strncmp(d->id,"level_",6)&&!strcmp(s->rooms[dest].id,"fro")){if(st->animate_doors&&st->player_door.left)st->door_pending_exit=1;else st->phase=st->score>=d->min_quota?NFH_RT_WON:NFH_RT_BELOW_QUOTA;}
}
static int directional_route(NfhEpisodeRuntime *st,const NfhGameplayEpisode *d,
 const NfhPcScene *s,int horizontal,int direction) {
 const NfhPcRoom *r=&s->rooms[st->room];
 int best=-1, distance=43,best_x=0;
 /* The PSP reference uses a prospective movement crossing the room collision
    boundary before starting a horizontal door (woody_update_h_move).
    A nearby object must remain reachable: interior doors use the explicit X
    route action instead of stealing ordinary horizontal walking. */
 int edge=direction<0?(r->path_start.x<r->path_end.x?r->path_start.x:r->path_end.x):(r->path_start.x>r->path_end.x?r->path_start.x:r->path_end.x);
 float next=woody_next_x(st->x,direction,st->sneaking);
 if(horizontal&&(next-edge)*direction<=0)return 0;
 for(int i=0;i<r->neighbor_count;i++){
  int dest=room_by_id(s,r->neighbors[i].name);
  if(dest<0)continue;
  const NfhPcRoom *dst=&s->rooms[dest];NfhGpiPoint hp;
  if(!nfh_runtime_find_hotspot(d,r->neighbors[i].door_in,"woody",&hp))continue;
  int dx=dst->offset.x-r->offset.x,dy=dst->offset.y-r->offset.y;
  /* Source ladders have their Woody hotspot above the walking floor. */
  int vertical=hp.y<r->path_start.y-16||abs(dy)>abs(dx);
  if(horizontal){if(vertical||dx*direction<=0)continue;}
  else {if(!vertical||dy*direction<=0)continue;}
  int delta=abs(horizontal?edge-hp.x:(int)st->x-hp.x);
  if(delta<distance || (i==st->route_hint&&delta<43)){distance=delta;best=i;best_x=hp.x;}
  if(i==st->route_hint && best==i)break;
 }
 /* UP is also the contextual enter key for every authored door near Woody.
    Preserve actual vertical direction first, and explicit route selection. */
 if(!horizontal&&direction<0){
  int hint=st->route_hint;
  if(hint>=0&&hint<r->neighbor_count){NfhGpiPoint hp;if(nfh_runtime_find_hotspot(d,r->neighbors[hint].door_in,"woody",&hp)&&abs((int)st->x-hp.x)<=42){best=hint;distance=abs((int)st->x-hp.x);best_x=hp.x;}}
  if(best<0){for(int i=0;i<r->neighbor_count;i++){NfhGpiPoint hp;if(!nfh_runtime_find_hotspot(d,r->neighbors[i].door_in,"woody",&hp))continue;int delta=abs((int)st->x-hp.x);if(delta<distance){distance=delta;best=i;best_x=hp.x;}}}
 }
 if(best>=0){
  if(!horizontal&&distance>8)st->x=woody_next_x(st->x,st->x<best_x?1:-1,st->sneaking);
  else {int was=st->room;route_player(st,d,s,best);if(!horizontal&&st->room!=was)st->door_vertical_guard=direction<0?NFH_RT_MOVE_UP:NFH_RT_MOVE_DOWN;}
  return 1;
 }
 return 0;
}
static int object_has_flag(const NfhGpiObject*o,const char*flag){for(int i=0;i<o->flag_count;i++)if(!strcmp(o->flags[i],flag))return 1;return 0;}
static int target_ready(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const char*name){for(int i=0;i<d->recipe_count;i++)if(st->recipe_ready[i]&&!strcmp(d->recipes[i].target,name))return 1;return 0;}
static int current_object(const NfhEpisodeRuntime*st,int oi){if(oi<0)return -1;return st->active_object[oi]>=0?st->active_object[oi]:oi;}
static int recipe_matches(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int ri,int clicked,const char*room_id){const NfhGpiRecipe*r=&d->recipes[ri];if(r->wrong||!r->reachable||st->recipe_ready[ri])return 0;int object_used=0,selected_used=0,needs_item=0;int current=current_object(st,clicked);for(int i=0;i<r->ingredient_count;i++){const NfhGpiIngredient*x=&r->ingredients[i];if(current>=0&&!strcmp(x->name,d->objects[current].id)){object_used=1;continue;}if(!strcmp(x->name,room_id)){object_used=1;continue;}if(nfh_runtime_item_count(st,x->name)>0){needs_item=1;if(st->inventory_count&&!strcmp(x->name,st->inventory[st->selected_item].name))selected_used=1;continue;}/* All reachable authored combinations have at most one object ingredient. A historical ready bit is not a current clicked object. */return 0;}return object_used&&(!needs_item||selected_used);}
/* Primary button cannot silently consume an inventory item. */
static int primary_recipe_matches(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int ri,int clicked,const char*room_id){
 if(!recipe_matches(st,d,ri,clicked,room_id))return 0;
 int current=current_object(st,clicked);const NfhGpiRecipe*r=&d->recipes[ri];
 for(int i=0;i<r->ingredient_count;i++){
  const char*id=r->ingredients[i].name;
  if((current>=0&&!strcmp(id,d->objects[current].id))||!strcmp(id,room_id))continue;
  if(nfh_runtime_item_count(st,id)>0)return 0;

 }
 return 1;
}
static int primary_object_action(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int oi,const char*room_id){
 if(oi<0)return 0;
 const NfhGpiObject*o=&d->objects[current_object(st,oi)];
 if(object_has_flag(o,"hideout"))return 0;
 if(o->content_count&&st->opened[oi]<2)return 1;
 for(int i=0;i<o->stdaction_count;i++){const char*a=o->stdactions[i];if(o->content_count&&st->opened[oi]>=2&&(!strcmp(a,"open")||!strcmp(a,"take")))continue;if(!strcmp(a,"use")||!strcmp(a,"open")||!strcmp(a,"take"))return 1;}
 for(int r=0;r<d->recipe_count;r++)if(primary_recipe_matches(st,d,r,oi,room_id))return 1;
 return 0;
}
static void recipe_visual(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int clicked,int current,const NfhGpiRecipe*r){
  {
   if(clicked<0)woody_action(st,d,-1,NULL,"","laydown");
   else if(current>=0){
    const NfhGpiObject*o=&d->objects[current];const NfhGpiAction*a=NULL;
    for(int j=0;j<r->ingredient_count&&!a;j++)if(!strchr(r->ingredients[j].name,'/'))a=find_action(o,"woody",r->ingredients[j].name);
    if(!a){const int next=object_id(d,r->target);if(next>=0){const NfhGpiObject*variant=&d->objects[next];for(int j=0;j<r->ingredient_count&&!a;j++)if(!strchr(r->ingredients[j].name,'/')){a=find_action(variant,"woody",r->ingredients[j].name);if(a)o=variant;}}}
    if(!a)for(int j=0;j<o->action_count;j++)if(!strcmp(o->actions[j].actor,"woody")&&strcmp(o->actions[j].name,"open")&&strcmp(o->actions[j].name,"close")&&strcmp(o->actions[j].name,"take")){a=&o->actions[j];break;}
    if(a)visual_action(&st->woody_visual,d,st->room,clicked,0,o,a,0,1);
    else start_visual(&st->woody_visual,d,st->room,clicked,0,"use_mid","","",0,1);
   }
  }
}
static void apply_recipes_now(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int clicked,const char*room_id,int primary_only,int suppress_visual,int specific_recipe){
 /* Game XML defines reversible valve-object states. Perform exactly one
    declared transition per controller interaction, rather than chaining both. */
 if(specific_recipe<0&&!strcmp(d->id,"level_DIY")&&clicked>=0){
  int current=current_object(st,clicked);const char*id=d->objects[current].id;
  if(!strncmp(id,"bas/valve_",10)||!strncmp(id,"bas/heatvalve_",14)){
   int heat=!strncmp(id,"bas/heatvalve_",14),on=strstr(id,"_on")!=NULL;
   const char*next=heat?(on?"bas/heatvalve_off":"bas/heatvalve_on"):(on?"bas/valve_off":"bas/valve_on");
   for(int r=0;r<d->recipe_count;r++)if(!strcmp(d->recipes[r].target,next)&&(primary_only?primary_recipe_matches(st,d,r,clicked,room_id):recipe_matches(st,d,r,clicked,room_id))){
    st->active_object[clicked]=object_id(d,next);
    if(heat)st->diy_heat_prepared=!on;else st->diy_water_prepared=!on;
    return;
   }
  }
 }
 int current=current_object(st,clicked);
 for(int ri=0;ri<d->recipe_count;ri++){
  if(specific_recipe>=0&&ri!=specific_recipe)continue;
  if(!(primary_only?primary_recipe_matches(st,d,ri,clicked,room_id):recipe_matches(st,d,ri,clicked,room_id)))continue;
  const NfhGpiRecipe*r=&d->recipes[ri];st->recipe_ready[ri]=1;
  if(st->gameplay_visuals&&!suppress_visual)recipe_visual(st,d,clicked,current,r);
  for(int i=0;i<r->ingredient_count;i++)if(!strcmp(r->ingredients[i].name,room_id)&&strchr(r->target,'/')){
   st->floor_placed[ri]=1;st->floor_placed_x[ri]=(int)st->x;break;
  }
  for(int i=0;i<r->ingredient_count;i++){
   const NfhGpiIngredient*x=&r->ingredients[i];
   if(x->remove&&nfh_runtime_item_count(st,x->name)>0)item_remove(st,x->name,1);
   if(x->remove&&clicked>=0&&current>=0&&!strcmp(x->name,d->objects[current].id))st->used[clicked]=1;
  }
  if(clicked>=0&&strchr(r->target,'/')){
   int target=nfh_gameplay_find_object(d,r->target);if(target>=0)st->active_object[clicked]=target;
   if(!strcmp(d->id,"level_DIY")&&!strcmp(r->target,"bas/water")){
    int outlet=object_id(d,"bas/outlet_no_water");if(outlet>=0)st->active_object[outlet]=object_id(d,"bas/outlet");
   }
  }
  if(!strchr(r->target,'/'))item_add(st,r->target,1);
  /* One explicit input commits one selected combination. Consuming an item
     may move the selection, but never authorizes the next item/recipe. */
  return;
 }
}
/* Authored demo Peep placement lengths; other episodes use the actual
   registered playable animation rather than an invented universal delay. */
static int demo_prank_frames(const NfhGameplayEpisode*d,const NfhGpiRecipe*r){
 if(strcmp(d->id,"level_peep"))return 0;
 if(!strcmp(r->target,"kit/microwavedirty")||!strcmp(r->target,"kit/binoculars_glue"))return 108;
 if(!strcmp(r->target,"lir/sofa_fartbag")||!strcmp(r->target,"lir/twistedantenna"))return 54;
 return 0;
}
static void apply_recipes(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int clicked,const char*room_id,int primary_only){
 if(st->prank_pending)return;
 if(st->gameplay_visuals){for(int i=0;i<d->recipe_count;i++){
  const NfhGpiRecipe*r=&d->recipes[i];if(!(primary_only?primary_recipe_matches(st,d,i,clicked,room_id):recipe_matches(st,d,i,clicked,room_id)))continue;
  if(!r->trick)break;
  recipe_visual(st,d,clicked,current_object(st,clicked),r);
  if(st->woody_visual.left>0){int known=demo_prank_frames(d,r);if(known>0)st->woody_visual.total=st->woody_visual.left=known;
   st->prank_pending=1;st->prank_recipe=i;st->prank_clicked=clicked;st->prank_room=st->room;st->prank_primary=primary_only;st->prank_room_arg=room_id&&room_id[0];return;}
  break;
 }}
 apply_recipes_now(st,d,clicked,room_id,primary_only,0,-1);
}
static void collect_contents(NfhEpisodeRuntime*st,const NfhGpiObject*o,int oi){for(int i=0;i<o->content_count;i++){if(item_add(st,o->contents[i].name,o->contents[i].count))st->opened[oi]=2;}}
enum { PICKUP_NONE=0,PICKUP_OPEN=1,PICKUP_TAKE=2,PICKUP_CLOSE=3 };
/* All local source content containers register a take action. Only play
   authored opens/closes with actual clip frames; no fake opener for NONE. */
static int pickup_action(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhGpiObject*o,const char*name){
 const NfhGpiAction*a=find_action(o,"woody",name);if(!a)return 0;
 visual_action(&st->woody_visual,d,st->pickup_room,st->pickup_base,0,o,a,0,1);
 return st->woody_visual.left>0;
}
static void pickup_advance(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){
 if(!st->pickup_stage)return;
 if(st->pickup_room!=st->room||st->chase_state||st->woody_stun||st->woody_visual.priority>1){
  if(st->pickup_stage!=PICKUP_CLOSE&&st->pickup_base>=0&&st->pickup_base<d->object_count&&st->opened[st->pickup_base]==1)st->opened[st->pickup_base]=0;
  if(st->woody_visual.priority==1)memset(&st->woody_visual,0,sizeof st->woody_visual);
  st->pickup_stage=PICKUP_NONE;return;
 }
 if(st->woody_visual.left>0)return;
 const NfhGpiObject*o=&d->objects[st->pickup_effective];int base=st->pickup_base;
 if(st->pickup_stage==PICKUP_OPEN){st->pickup_stage=PICKUP_TAKE;if(pickup_action(st,d,o,"take"))return;}
 if(st->pickup_stage==PICKUP_TAKE){collect_contents(st,o,base);st->pickup_stage=PICKUP_CLOSE;if(object_has_flag(o,"container")&&pickup_action(st,d,o,"close"))return;}
 st->pickup_stage=PICKUP_NONE;
}
static void pickup_begin(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int base,int effective){
 const NfhGpiObject*o=&d->objects[effective];
 if(!st->gameplay_visuals){collect_contents(st,o,base);return;}
 st->pickup_base=base;st->pickup_effective=effective;st->pickup_room=st->room;
 if(object_has_flag(o,"container")&&!st->opened[base]){
  st->opened[base]=1;st->pickup_stage=PICKUP_OPEN;
  if(pickup_action(st,d,o,"open"))return;
 }
 st->pickup_stage=PICKUP_TAKE;
 if(!pickup_action(st,d,o,"take"))pickup_advance(st,d);
}
static void set_action(NfhEpisodeRuntime*st,const NfhGpiObject*o){if(o->stdaction_count){strncpy(st->last_action,o->stdactions[0],NFH_GPI_NAME_MAX-1);st->action_frames=30;}for(int i=0;i<o->action_count;i++)if(!strcmp(o->actions[i].actor,"woody")){strncpy(st->last_action,o->actions[i].name,NFH_GPI_NAME_MAX-1);int n=atoi(o->actions[i].time);st->action_frames=n>0?n*60:30;return;}}
static int recipe_room(const NfhGameplayEpisode*d,const NfhPcScene*s,int ri){int room=named_room(s,d->recipes[ri].target);if(room>=0)return room;for(int j=0;j<d->recipes[ri].ingredient_count;j++){room=named_room(s,d->recipes[ri].ingredients[j].name);if(room>=0)return room;}return -1;}
/* Logical source goals, not raw mutually exclusive variant IDs.
 * A single banana/soap is consumed in one authored room, and Hunter's
 * loaded/loaded+plugged are alternative terminal states of the same gun. */
static const char *logical_trick(const NfhGameplayEpisode*d,int i){
 const char*n=d->tricks[i].name,*tail=strrchr(n,'/');
 if(tail&&(!strcmp(tail+1,"groundbanana")||!strcmp(tail+1,"groundsoap")))return tail+1;
 if(!strcmp(d->id,"level_hunter")&&(!strcmp(n,"bas/gun_loaded")||!strcmp(n,"bas/gun_loaded_plugged")))return "bas/gun";
 return n;
}
int nfh_runtime_logical_tricks(const NfhGameplayEpisode*d,const NfhEpisodeRuntime*st){
 int result=0;for(int i=0;i<d->trick_count;i++){
  if(st&&!st->trick_done[i])continue;
  const char*g=logical_trick(d,i);int duplicate=0;
  for(int j=0;j<i;j++)if((!st||st->trick_done[j])&&!strcmp(g,logical_trick(d,j))){duplicate=1;break;}
  if(!duplicate)result++;
 }
 return result;
}
static void complete_check(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){
 int tutorial=!strncmp(d->id,"tutorial_",9),all=!st->unsupported_tricks&&d->trick_count>0;
 for(int i=0;i<d->trick_count;i++)if(!st->trick_done[i])all=0;
 if(tutorial){if(all&&(!st->gameplay_visuals||st->neighbor_visual.left<=0||st->neighbor_visual.priority<2))st->phase=NFH_RT_WON;return;}
 if(strncmp(d->id,"level_",6)||!st->gameplay_visuals||st->entry_active||st->phase!=NFH_RT_PLAYING)return;
 int goals=nfh_runtime_logical_tricks(d,NULL);all=goals>0&&nfh_runtime_logical_tricks(d,st)==goals;
 if(!all&&st->score<100)return;
 if(st->score<d->min_quota||st->action_reaction||st->breakdown_frames||st->woody_visual.left||st->player_door.left||st->pickup_stage||st->prank_pending||st->woody_stun||st->chase_state||(st->neighbor_visual.left>0&&st->neighbor_visual.priority>=2))return;
 /* Original ends after the last reaction/untrick. Freeze new input/NPC
    only then and let the existing 96-frame score presentation finish. */
 st->auto_finish_pending=1;
 if(st->frame-st->score_changed_frame>=96)st->phase=NFH_RT_WON;
}
static int same_actor_hotspot(const NfhGameplayEpisode*d,const char*a,const char*b){NfhGpiPoint x,y;if(!nfh_runtime_find_hotspot(d,a,"neighbor",&x)&&!nfh_runtime_find_hotspot(d,a,"woody",&x))return 0;if(!nfh_runtime_find_hotspot(d,b,"neighbor",&y)&&!nfh_runtime_find_hotspot(d,b,"woody",&y))return 0;return x.x==y.x&&x.y==y.y;}
static int neighbor_action_index(const NfhGpiObject*o){for(int i=0;i<o->action_count;i++)if(!strcmp(o->actions[i].actor,"neighbor")&&strcmp(o->actions[i].name,"enter")&&strcmp(o->actions[i].name,"leave"))return i;return -1;}
static int action_state_score(const char*action,const char*state){const char*s=strchr(state,'/');if(!s)return 0;s++;int score=0;char token[64];size_t n=0;for(const char*p=action;*p;p++){if(*p=='_'){if(n){token[n]=0;if(strstr(s,token))score+=3;n=0;}}else if(n+1<sizeof(token))token[n++]=*p;}if(n){token[n]=0;if(strstr(s,token))score+=3;}return score;}
static int neighbor_state_candidate(const NfhGameplayEpisode*d,const char*room,const NfhGpiObject*current,int action){int best=-1,best_score=-1;for(int ri=0;ri<d->recipe_count;ri++){const NfhGpiRecipe*r=&d->recipes[ri];if(r->wrong||!r->reachable||!r->trick)continue;for(int j=0;j<r->ingredient_count;j++){const char*name=r->ingredients[j].name;if(!strchr(name,'/'))continue;int oi=nfh_gameplay_find_object(d,name);size_t room_len=strlen(room);if(oi<0||strncmp(name,room,room_len)||name[room_len]!='/')continue;if(!same_actor_hotspot(d,current->id,name))continue;int score=action_state_score(current->actions[action].name,name);if(score>best_score){best=oi;best_score=score;}}}return best;}
/* Match the demo's 12 Hz anger logic: 53 logic ticks of hold, then
 * -0.36 per logic tick. A trick while already angry starts the UI counter;
 * at 130 render frames the original adds exactly +3. Freeze with gameplay. */
static void award_rating(NfhEpisodeRuntime*st,int points){
 if(st->raw_score<st->score)st->raw_score=st->score;
 st->raw_score+=points;
 st->score=st->raw_score>100?100:st->raw_score<0?0:st->raw_score;
 st->score_changed_frame=st->frame;
}
static void count_trick(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int trick){
 if(trick<0||trick>=d->trick_count||st->trick_done[trick])return;
 st->trick_done[trick]=1;award_rating(st,d->tricks[trick].quota[0]);
 if(!strncmp(d->id,"level_",6)){if(st->angry>0)st->breakdown_frames=130;st->angry=100.0f;st->angry_cooldown=53;}
}
static void anger_step(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){
 if(++st->angry_logic==5){st->angry_logic=0;
  if(st->angry_cooldown>0)--st->angry_cooldown;else if(st->angry>0){
   /* Real PC Peep (280 source ticks) and Sofa (240) meter captures
      confirm level-driven linear decay. Preserve previous hold and
      breakdown rules; trick-specific overrides remain unverified. */
   float decrement=d->angry_time>0?100.0f/(float)d->angry_time:0.36f;
   st->angry=st->angry<=decrement*1.002f?0.0f:st->angry-decrement;
  }
 }
 if(st->breakdown_frames>0&&!--st->breakdown_frames){++st->breakdowns;award_rating(st,3);}
}
static void react_room(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int room,int event_object){for(int i=0;i<d->recipe_count;i++){if(!st->recipe_ready[i]||st->recipe_triggered[i]||!d->recipes[i].trick)continue;int target_room=recipe_room(d,s,i);if(target_room>=0&&target_room!=room)continue;int has_trigger=0,permitted=0;for(int j=0;j<d->trigger_count;j++){const NfhGpiTrigger*t=&d->triggers[j];if(strcmp(t->object,d->recipes[i].target))continue;has_trigger=1;if(t->actor[0]&&strcmp(t->actor,"neighbor"))continue;if(!strcmp(t->position,"room")){permitted=1;continue;}if(!strcmp(t->position,"nearobj")){NfhGpiPoint p;if((nfh_runtime_find_hotspot(d,t->object,"neighbor",&p)||nfh_runtime_find_hotspot(d,t->object,"woody",&p))&&abs((int)st->neighbor_x-(p.x+(st->floor_placed[i]?st->floor_placed_x[i]:0)))<=55)permitted=1;}}
  if(!has_trigger){int target=nfh_gameplay_find_object(d,d->recipes[i].target);if(event_object==-1||(event_object>=0&&target>=0&&current_object(st,event_object)==target))permitted=1;}
  if(st->floor_placed[i]&&event_object!=-2&&event_object!=-1)continue;
  if(!permitted) continue;
  st->recipe_triggered[i]=1;int trick=trick_for_target(d,d->recipes[i].target);count_trick(st,d,trick);
  if(st->gameplay_visuals){
   if(st->floor_placed[i]){
    start_visual(&st->neighbor_visual,d,st->neighbor_room,-1,1,st->neighbor_facing<0?"slip3":"slip1","","",0,3);
    st->action_reaction=1;
    break; /* no second slip in the same frame */
   }else st->action_reaction=2;
  }}
 complete_check(st,d);}
static void prepare_neighbor_events(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int room){st->neighbor_event_count=0;st->neighbor_event_index=0;const NfhPcRoom*r=&s->rooms[room];
 for(int i=0;i<d->recipe_count&&st->neighbor_event_count<NFH_RT_MAX_NEIGHBOR_EVENTS;i++){
  if(!st->floor_placed[i]||!st->recipe_ready[i]||st->recipe_triggered[i]||recipe_room(d,s,i)!=room)continue;
  for(int j=0;j<d->trigger_count;j++){
   const NfhGpiTrigger*t=&d->triggers[j];
   if(strcmp(t->actor,"neighbor")||strcmp(t->position,"nearobj")||strcmp(t->object,d->recipes[i].target))continue;
   NfhRuntimeNeighborEvent*ev=&st->neighbor_events[st->neighbor_event_count++];ev->object=-1;ev->action=-1;ev->target=(short)i;break;
  }
 }
 for(int i=0;i<r->object_count&&st->neighbor_event_count<NFH_RT_MAX_NEIGHBOR_EVENTS;i++){int base=object_id(d,r->objects[i].name);if(base<0)continue;int current=current_object(st,base);const NfhGpiObject*o=&d->objects[current];int action=neighbor_action_index(o);if(action<0)continue;int target=neighbor_state_candidate(d,r->id,o,action);int prepared=0;for(int j=0;j<d->recipe_count;j++)if(st->recipe_ready[j]&&!strcmp(d->recipes[j].target,o->id))prepared=1;if(target<0&&!prepared)continue;NfhRuntimeNeighborEvent*e=&st->neighbor_events[st->neighbor_event_count++];e->object=(short)base;e->action=(short)action;e->target=(short)target;}}
static int neighbor_next_route(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){int prev[NFH_PC_MAX_ROOMS],via[NFH_PC_MAX_ROOMS],q[NFH_PC_MAX_ROOMS],head=0,tail=0,target=-1;for(int i=0;i<s->room_count;i++){prev[i]=-1;via[i]=-1;}int start=st->neighbor_room;prev[start]=start;q[tail++]=start;while(head<tail){int u=q[head++];if(u!=start&&!(st->neighbor_visit_mask&(1u<<u))){target=u;break;}for(int k=0;k<s->rooms[u].neighbor_count;k++){NfhGpiPoint hotspot;const NfhPcEntity *edge=&s->rooms[u].neighbors[k];if(!nfh_runtime_find_hotspot(d,edge->door_in,"neighbor",&hotspot)||!nfh_runtime_find_hotspot(d,edge->door_out,"neighbor_out",&hotspot))continue;int v=room_by_id(s,edge->name);if(v>=0&&prev[v]<0){prev[v]=u;via[v]=k;q[tail++]=v;}}}if(target<0){return -1;}int u=target;while(prev[u]!=start&&prev[u]!=u)u=prev[u];return via[u];}
/* Peep reference: neighbour.c actions 0..78, not the generic all-room patrol.
 * Visit the same objects in order; never patrol Woody-only parts of the house.
 * Gates through the geometry and recipe event at each visited object. */
static void peep_neighbor_step(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){
 enum {SOFA,TO_KITCHEN,MICROWAVE,BINOCULARS,TO_LIVING,TV};
 static const char *ids[]={"lir/sofa","lir/kit","kit/microwave","kit/binoculars","kit/lir","lir/tv"};
 int k=st->peep_stage;
 if(st->peep_wait){--st->peep_wait;return;}st->neighbor_intent=object_id(d,ids[k]);st->peep_anim=0;
 int base=object_id(d,ids[k]); if(base<0)return;
 int effective=current_object(st,base);
 if(k==TV&&effective==base){st->peep_stage=SOFA;return;} /* checks TV from doorway */
 NfhGpiPoint hp;if(!nfh_runtime_find_hotspot(d,d->objects[effective].id,"neighbor",&hp))return;
 float dx=hp.x-st->neighbor_x;if(npc_abs(dx)>NFH_NPC_WALK_STEP){st->neighbor_x+=dx<0?-NFH_NPC_WALK_STEP:NFH_NPC_WALK_STEP;return;}
 st->neighbor_x=hp.x;
 if(k==TO_KITCHEN||k==TO_LIVING){
  const NfhPcRoom*r=&s->rooms[st->neighbor_room];
  for(int i=0;i<r->neighbor_count;i++)if(!strcmp(r->neighbors[i].door_in,ids[k])){
    int dest=room_by_id(s,r->neighbors[i].name);
    if(dest<0||(st->animate_doors&&door_is_reserved(s,&st->player_door,&r->neighbors[i]))||!nfh_runtime_find_hotspot(d,r->neighbors[i].door_out,"neighbor_out",&hp))return;
    st->neighbor_room=dest;st->neighbor_x=hp.x;break;
  }
  st->peep_wait=24;
 }else{
  react_room(st,d,s,st->neighbor_room,base);
  if(k==SOFA){st->peep_anim=effective==base?1:2;st->peep_wait=(effective==base?6+32*3+26*2+6:42)*5;}
  else if(k==BINOCULARS){st->peep_anim=effective==base?3:4;st->peep_wait=(effective==base?72:89)*5;}
  else if(effective!=base){
   st->peep_wait=115;
   if(st->gameplay_visuals){const NfhGpiObject*o=&d->objects[effective];const NfhGpiAction*a=find_action(o,"neighbor",k==MICROWAVE?"clean":"repair");if(a){int f=nfh_runtime_source_action_frames(d,o,a);if(f>=0)st->peep_wait=f;visual_action(&st->neighbor_visual,d,st->neighbor_room,base,1,o,a,st->peep_wait,2);if(st->neighbor_visual.left>st->peep_wait)st->peep_wait=st->neighbor_visual.left;}else start_visual(&st->neighbor_visual,d,st->neighbor_room,base,1,"shout0","","",0,2);st->action_reaction=0;}
  }
  if(effective!=base)st->active_object[base]=-1;
 }
 st->peep_duration=st->peep_wait;st->peep_stage=(k+1)%6;st->action_reaction=0;
}
/* Original object XML exposes action names, timing, hotspots and trick variants,
 * but not the original HAL interpreter or complete routine order. These explicit
 * activities reconstruct feasible ordinary routines from the declared actions.
 * Move through the actual graph, invoking actions only at their own room/hotspot.
 * No arbitrary award just for visiting a room. */
typedef struct {const char*id;const char*normal_action;int normal_wait;} NfhActivity;
/* Live original normal routes. Intermediate source actions use the exact
   registration duration; no invented idle padding. Conditional legacy
   reaction detours remain available, not claimed as original HAL order. */
enum {SOFA_ENTER_FIRST,SOFA_REMOTE_FIRST,SOFA_LEAVE_FIRST,SOFA_MICROWAVE,SOFA_BEER,
      SOFA_TV,SOFA_ENTER,SOFA_DRINK,SOFA_REMOTE,SOFA_SIT,SOFA_LEAVE,
      SOFA_TOILET_CLEAN,SOFA_TOILET_ENTER,SOFA_TOILET_USE,SOFA_TOILET_PAPER,SOFA_TOILET_LEAVE};
static const NfhActivity sofa_routine[]={
 {"lir/sofa","enter",25},{"lir/sofa","sit_remo",130},{"lir/sofa","leave",25},
 {"kit/microwave",NULL,0},{"kit/beer","take",75},{"lir/tv",NULL,0},
 {"lir/sofa","enter",25},{"lir/sofa","sit_beer",155},{"lir/sofa","sit_remo",130},
 {"lir/sofa","sit",155},{"lir/sofa","leave",25},
 {"toi/toilet","clean",235},{"toi/toilet","enter",0},{"toi/toilet","shit_with_paper",430},
 {"toi/toilet","grabpaper",25},{"toi/toilet","leave",0}
};
enum {MAIL_CAKE_FIRST,MAIL_CAKE_TAKE_FIRST,MAIL_MUM,MAIL_BOX_ENTER,MAIL_BOX_SEARCH,
      MAIL_BOX_READ,MAIL_BOX_RETURN,MAIL_BOX_LEAVE,MAIL_MICROWAVE,MAIL_CANDLE,
      MAIL_CAKE_PUT,MAIL_CAKE_LIGHT,MAIL_CAKE_CELEBRATE,MAIL_CAKE_TAKE,MAIL_TOILET};
static const NfhActivity mail_routine[]={
 {"kit/cake","celebrate",280},{"kit/cake","take_candle",15},
 {"anc/mum",NULL,0},{"anc/mailbox","enter",10},{"anc/mailbox","search_mailbox",70},
 {"anc/mailbox","read_mail",195},{"anc/mailbox","return_mail",25},{"anc/mailbox","leave",10},
 {"kit/microwave",NULL,0},{"kit/candlebox","take",75},
 {"kit/cake","put_candle",15},{"kit/cake","light_candle",15},
 {"kit/cake","celebrate",280},{"kit/cake","take_candle",15},{"toi/toilet",NULL,100}
};
enum {PIE_PUT,PIE_COOK,PIE_OUT,PIE_CREAM,PIE_AFTERSHAVE,PIE_GREASE,PIE_BASIN,PIE_AFTER_RETURN,PIE_GREASE_RETURN,PIE_EAT,PIE_TOILET,PIE_MUM,PIE_TAKE};
static const NfhActivity pie_routine[]={
 {"kit/microwave","put_apple_pie",15},{"kit/microwave","cook",945},{"kit/microwave","take_apple_pie",15},
 {"kit/whippedcream","put_cream",150},{"toi/aftershave","take",15},{"toi/grease","take",15},
 {"toi/basin","shave",210},{"toi/aftershave","give",15},{"toi/grease","give",15},
 {"kit/applepie","eat",120},{"toi/toilet",NULL,100},{"anc/mum",NULL,0},{"kit/applepie","take",15}
};
/* Reconstructed routines from original XML object action chains, plus briefing.
   Piano football becomes available only after window reaction (fly_into_kitchen).
   Phone house trigger interrupts the active activity and resumes it after answering.
   Bath starts filling from the described tub_empty/give then returns after book/candy/pudding. */
enum {PIANO_WINDOW,PIANO_BALL,PIANO_MICROWAVE,PIANO_FLOWER,PIANO_MUM,PIANO_ENTER,PIANO_PLAY,PIANO_LEAVE,PIANO_TOILET};
static const NfhActivity piano_routine[]={
 {"kit/window","shout",480},{"kit/football","kick",75},{"kit/microwave",NULL,0},{"anc/flower","sniff",225},{"anc/mum",NULL,0},
 {"lir/score","enter",0},{"lir/score","play_piano_normally",355},{"lir/score","leave",0},{"toi/toilet",NULL,80}
};
enum {BATH_CANDY,BATH_PUDDING,BATH_MICROWAVE,BATH_FILL,BATH_SHOWER_ENTER,BATH_TOWEL,BATH_SHOWER_SHOW,
      BATH_SHOWER_DRY,BATH_SHOWER_LEAVE,BATH_TOILET,BATH_MUM,BATH_BOOK};
static const NfhActivity bath_routine[]={
 {"lir/candy","eat_candy",45},{"kit/milkbottle","make_pudding",475},{"kit/microwave",NULL,0},
 {"toi/tub_empty","give",15},{"toi/shower","enter",165},{"toi/shower","take_towel",10},{"toi/shower","show_hair",270},{"toi/shower","dry",90},{"toi/shower","leave",30},
 {"toi/toilet",NULL,100},{"anc/mum",NULL,0},{"lir/book","read_book",565}
};
enum {ART_PAINT,ART_DOVE,ART_FLASH,ART_MAGNESIUM,ART_RELOAD,ART_STOOL,
      ART_POT_ENTER,ART_POT_WORK,ART_POT_LEAVE,ART_STATUE};
static const NfhActivity art_routine[]={
 {"bal/picture_empty","paint_nonsense",200},{"bal/dove_free",NULL,30},
 {"bed/camera","flash",205},{"bed/magnesiumbottle","take",15},{"bed/camera","give",15},
 {"kit/stool",NULL,0},{"kit/potterswheel","enter",20},{"kit/potterswheel","potter",275},
 {"kit/potterswheel","leave",20},{"lir/footstool","sculpt",315}
};
enum {SUN_TEETH,SUN_COFFEE,SUN_COFFEE_DRINK,SUN_CHAIR,SUN_CAN_TAKE,SUN_FLOWER,SUN_CAN_RETURN};
static const NfhActivity suntan_routine[]={
 {"toi/toothbrushset","brush_teeth",195},{"kit/coffeebox","make_coffee",235},{"kit/coffeebox","drink_coffee",130},
 {"bal/foldingchair","sunbath",125},{"bal/ewer","take3",15},{"anc/flower","water",125},{"bal/ewer","give",15}
};
/* Original Pig and BBQ object actions define these causal sequences.
   HAL routine order is reconstructed; source action time retained when numeric. */
/* Actual original Pig passive cycle: sleep/clock, teeth, key board,
   bottle, pig, bottle again, cookie box, bird, key board, teeth. */
enum { PIG_SLEEP,PIG_CLOCK,PIG_TEETH_GIVE,PIG_KEY_TAKE,PIG_BOTTLE_TAKE,
       PIG_FEED,PIG_BOTTLE_GIVE,PIG_COOKIE,PIG_BIRD,PIG_KEY_GIVE,PIG_TEETH_TAKE };
static const NfhActivity pig_routine[]={
 {"bed/bed","sleep",1495},{"bed/alarmclock","ring",90},{"bed/teeth_empty","give",60},
 {"bed/keyboard","take",75},{"kit/babybottle","take",120},{"anc/pig","feed",180},
 {"kit/babybottle","give",75},{"kit/cookiebox","take",360},{"chili","give",150},
 {"bed/keyboard","give",75},{"bed/teeth_empty","take",150}
};
enum {BBQ_MEAT,BBQ_BEER,BBQ_GRILL_GIVE,BBQ_POUR,BBQ_EXT_TAKE,BBQ_EXT_USE,BBQ_SPRAY,BBQ_PLANT,BBQ_GRILL_TAKE,BBQ_GRILL_WAIT,
      BBQ_TABLE_GIVE,BBQ_TABLE_ENTER,BBQ_TABLE_EAT,BBQ_TABLE_LEAVE,BBQ_WINE};
static const NfhActivity barbecue_routine[]={
 {"kit/meatbowl","take",480},{"bal/beer","take",90},{"bal/barbecue","give",15},{"bal/barbecue","pour_beer",350},
 {"bed/extinguisher","take",100},{"bal/barbecue","extinguish",120},{"bal/spray","spray",190},{"bal/plant","grow",120},
 {"bal/barbecue","take",30},{"bal/barbecue","wait",60},{"lir/table","give",15},{"lir/table","enter",20},{"lir/table","eat",400},{"lir/table","leave",20},{"lir/wine","drink",70}
};
enum {LAUNDRY_DET_OPEN,LAUNDRY_DET_TAKE,LAUNDRY_DET_CLOSE,LAUNDRY_WASH_GIVE,LAUNDRY_WASH,LAUNDRY_WASH_GET,
      LAUNDRY_OUTLET,LAUNDRY_DRY_GIVE,LAUNDRY_DRY,LAUNDRY_DRY_TAKE,LAUNDRY_IRON_GIVE1,LAUNDRY_IRON1,
      LAUNDRY_RACK_PUT,LAUNDRY_FOOD_TAKE,LAUNDRY_FISH,LAUNDRY_FOOD_GIVE,LAUNDRY_RACK_TAKE,
      LAUNDRY_IRON_GIVE2,LAUNDRY_IRON2,LAUNDRY_VAC_TAKE,LAUNDRY_VAC,LAUNDRY_VAC_GIVE};
static const NfhActivity laundry_routine[]={
 {"kit/detergent","open",15},{"kit/detergent","take",160},{"kit/detergent","close",15},
 {"bas/washingmachine","give",15},{"bas/washingmachine","wash",295},{"bas/washingmachine","get_clothes",60},
 {"bas/outlet",NULL,80},{"bas/tumbledrier","give",15},{"bas/tumbledrier","dry",145},{"bas/tumbledrier","take",60},
 {"bed/ironingboard","give",80},{"bed/ironingboard","iron",355},{"bal/noclothes","putclothes",90},
 {"wor/fishfood","take",80},{"wor/aquarium","feed",450},{"wor/fishfood","give",15},
 {"bal/noclothes","take",100},{"bed/ironingboard","give",80},{"bed/ironingboard","iron",355},
 {"lir/vacuum","take",80},{"lir/carpet","vacuum",450},{"lir/vacuum","give",15}
};
/* Full live original Fitness thought cycle, observed 120/120 source
   icon samples plus room/action landmarks. Source action durations are
   selected by exact registration; HAL silent movement/idle delays remain
   reconstructed. Keep the authored conditional outlet reaction reachable. */
static const NfhActivity fitness_routine[]={
 {"wor/book","take",80},{"wor/aquarium","feed",400},{"lir/mat","make_yoga",350},
 {"wor/book","take",80},{"bed/trampoline","jump",355},{"lir/hometrainer","train",235},
 {"kit/mixer","mix",115},{"bas/outlet",NULL,80},{"bas/expander","train",300},
 {"bas/barbell","use_barbell",300},{"anc/skippingrope","take",235}
};
enum {DIY_TOOL_TAKE,DIY_TOOL_WORK,DIY_TOOL_GIVE,DIY_VALVE_OFF,DIY_HEAT_VALVE,DIY_HEATER,DIY_BASIN,DIY_VALVE_ON,
      DIY_FUSE_GET,DIY_LADDER_ENTER,DIY_LADDER_DRILL,DIY_LADDER_TOUCH,DIY_LADDER_DOWN,DIY_LADDER_LEAVE,DIY_FUSE_PUT,
      DIY_CHAIR_BUILD,DIY_CHAIR_ASSEMBLE,DIY_CHAIR_DISASSEMBLE,DIY_OUTLET};
static const NfhActivity diy_routine[]={
 {"bal/anglegrinder","take",60},{"bal/anglegrinder","grind",300},{"bal/anglegrinder","give",60},
 {"bas/valve_on","switch_off",100},{"bas/heatvalve_off","switch_on",140},{"kit/heater","vent",350},{"toi/basin_flooded","repair",300},{"bas/valve_on","switch_on",100},
 {"anc/fuse","get_fuse",150},{"wor/ladder","enter",80},{"wor/ladder","drill",75},{"wor/ladder","touch",60},{"wor/ladder","climb_down",65},{"wor/ladder","leave",0},
 {"anc/fuse","put_fuse",15},{"lir/stoolkit","build",55},{"lir/pieces","assemble",255},{"lir/pieces","disassemble",155},{"bas/outlet_no_water",NULL,200}
};
enum {HUNT_POLISH_TAKE,HUNT_CUPS,HUNT_POLISH_GIVE,HUNT_PIPE_TAKE1,HUNT_SMOKE1,HUNT_PHONO_OPEN,HUNT_RECORD,
      HUNT_PHONO_PUT,HUNT_PIPE_TAKE2,HUNT_SMOKE2,HUNT_PHONO_CLOSE,HUNT_OUTLET,HUNT_PROP_TAKE,HUNT_PROP_VISUAL,
      HUNT_HAT_TAKE,HUNT_HAT_VISUAL,HUNT_MEDAL_TAKE,HUNT_MEDAL_VISUAL,HUNT_MEDAL_GIVE,HUNT_HAT_RETURN,HUNT_HAT_GIVE,
      HUNT_HORN_TAKE,HUNT_HORN_VISUAL,HUNT_HORN_GIVE};
static const NfhActivity hunter_routine[]={
 {"kit/polish","take",100},{"wor/cups","polish",355},{"kit/polish","give",75},
 {"lir/tabacbox","take",180},{"lir/tabacbox","smokepipe",180},{"lir/lockedphono","open",70},{"lir/records","search_record",115},
 {"lir/lockedphono","put_record",30},{"lir/tabacbox","take",180},{"lir/tabacbox","smokepipe",180},{"lir/lockedphono","close",70},
 {"bas/outlet",NULL,80},{"bas/gun","take",260},{"bas/gun","shoot_klick",75},
 {"bed/hat","take",150},{"bed/hat","takehat",75},{"bed/medalbox","take",140},{"bed/medalbox","wearmedals",75},
 {"bed/medalbox","give",75},{"bed/hat","putbackhat",75},{"bed/hat","give",75},
 {"bal/woodhorn","take",300},{"bal/woodhorn","blowhorn",75},{"bal/woodhorn","give",75}
};
static int neighbor_route_to(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int target){
 int q[NFH_PC_MAX_ROOMS],prev[NFH_PC_MAX_ROOMS],via[NFH_PC_MAX_ROOMS],head=0,tail=0,start=st->neighbor_room;
 for(int i=0;i<s->room_count;i++)prev[i]=via[i]=-1;
 q[tail++]=start;prev[start]=start;
 while(head<tail){int u=q[head++];if(u==target)break;const NfhPcRoom*r=&s->rooms[u];
  for(int k=0;k<r->neighbor_count;k++){NfhGpiPoint hp;const NfhPcEntity*route=&r->neighbors[k];
   if(!nfh_runtime_find_hotspot(d,route->door_in,"neighbor",&hp)||!nfh_runtime_find_hotspot(d,route->door_out,"neighbor_out",&hp))continue;
   int v=room_by_id(s,route->name);if(v>=0&&prev[v]<0){q[tail++]=v;prev[v]=u;via[v]=k;}
  }
 }
 if(target<0||prev[target]<0||target==start)return -1;
 while(prev[target]!=start)target=prev[target];
 return via[target];
}
static int floor_contact(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){
 int before=st->raw_score;
 for(int i=0;i<d->recipe_count;i++)if(st->floor_placed[i]&&st->recipe_ready[i]&&!st->recipe_triggered[i]&&recipe_room(d,s,i)==st->neighbor_room){
  const char*target=d->recipes[i].target;int found=0;for(int k=0;k<d->trigger_count;k++)
   if(!strcmp(d->triggers[k].object,target)&&!strcmp(d->triggers[k].actor,"neighbor")&&!strcmp(d->triggers[k].position,"nearobj"))found=1;
  NfhGpiPoint p; if(found&&(nfh_runtime_find_hotspot(d,target,"neighbor",&p)||nfh_runtime_find_hotspot(d,target,"woody",&p))&&npc_abs(st->neighbor_x-(p.x+st->floor_placed_x[i]))<=55){react_room(st,d,s,st->neighbor_room,-2);break;}
 }
 return st->raw_score!=before;
}
static void award_one(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const char*name){
 int t=trick_for_target(d,name);if(t<0||st->trick_done[t])return;
 count_trick(st,d,t);if(st->gameplay_visuals){
  st->action_reaction=2;
  const char*clip=NULL;
  if(!strcmp(name,"lir/tabacbox_explosive"))clip="pipe_explo";
  else if(strstr(name,"stickyhat")||strstr(name,"hatcut"))clip="riphat";
  else if(strstr(name,"medal")&&strstr(name,"rat"))clip="handrat";
  else if(strstr(name,"balloon"))clip="blowballoon";
  else if(strstr(name,"gun_loaded_plugged"))clip="rifle_explode";
  else if(!strcmp(name,"bas/gun_loaded"))clip="shoot_rifle";
  else if(!strcmp(name,"bas/electrotrap")||!strcmp(name,"anc/fuse"))clip="eshock";
  else if(!strcmp(name,"anc/skippingrope_knotted"))clip="jumpcrash";
  else if(!strcmp(name,"kit/babybottle_nitro"))clip="shake_bottle_expo";
  else if(!strcmp(name,"toi/shoebrushset"))clip="brush_black_teeth";
  else if(!strcmp(name,"anc/deadflower"))clip="water_to_death";
  else if(!strcmp(name,"kit/foamcream"))clip="spit";
  if(clip){
   const int oi=object_id(d,"neighbor");
   const NfhGpiAction *a=oi>=0?find_action(&d->objects[oi],"neighbor",clip):NULL;
   if(a&&action_time(d,"neighbor",a->actor_anim))clip=a->actor_anim;
   if(action_time(d,"neighbor",clip))start_visual(&st->neighbor_visual,d,st->neighbor_room,-1,1,clip,"","",0,3);
  }
 }
 for(int i=0;i<d->recipe_count;i++)if(!strcmp(d->recipes[i].target,name)&&st->recipe_ready[i])st->recipe_triggered[i]=1;
}
static int xml_action(const NfhGpiObject*o,const char*name){
 if(!name)return -1;
 for(int i=0;i<o->action_count;i++)if(!strcmp(o->actions[i].actor,"neighbor")&&!strcmp(o->actions[i].name,name))return i;
 return -1;
}
static int npc_go_to(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int room){
 if(st->neighbor_room==room)return 1;
 int ri=neighbor_route_to(st,d,s,room);if(ri<0)return 0;
 const NfhPcEntity*door=&s->rooms[st->neighbor_room].neighbors[ri];NfhGpiPoint hp;
 if(!nfh_runtime_find_hotspot(d,door->door_in,"neighbor",&hp))return 0;
 float step=(st->alarm_room>=0||st->chase_state==2)?NFH_NPC_RUN_STEP:NFH_NPC_WALK_STEP;
 if(npc_abs(st->neighbor_x-hp.x)>step){st->neighbor_x+=st->neighbor_x<hp.x?step:-step;floor_contact(st,d,s);return 0;}
 st->neighbor_x=hp.x;
 int dest=room_by_id(s,door->name);
 if(dest<0||(st->animate_doors&&door_is_reserved(s,&st->player_door,door))||!nfh_runtime_find_hotspot(d,door->door_out,"neighbor_out",&hp))return 0;
 st->neighbor_room=dest;st->neighbor_x=hp.x;return 0;
}
static int pet_in_room(const NfhPcScene*s,int room){
 if(room<0||room>=s->room_count)return 0;
 for(int i=0;i<s->rooms[room].actor_count;i++){const char*n=s->rooms[room].actors[i].name;if(!strcmp(n,"chili"))return 22;if(!strcmp(n,"dog"))return 35;}return 0;
}
const char *nfh_runtime_pet_clip(const NfhEpisodeRuntime*st){
 switch(st->pet_visual_phase){
 case NFH_PET_WAKE:return "wakeup";
 case NFH_PET_BARK:return st->pet_visual_direction<0?"bark3":"bark1";
 case NFH_PET_FALL_ASLEEP:return "fallasleep";
 case NFH_PET_EAT:return "eat_cookie";
 case NFH_PET_HOT:return "before_fire";
 case NFH_PET_FIRE:return "spit_fire";
 case NFH_PET_WHINE:return st->pet_visual_direction<0?"poor3":"poor1";
 default:return "sleep";
 }
}
static const char *pet_name(const NfhEpisodeRuntime*st){return st->pet_visual_kind==35?"dog":"chili";}
static int pet_source_phase_frames(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int phase){
 const char*pet=pet_name(st);
 if(phase==NFH_PET_WHINE)return named_or_clip_frames(d,pet,pet,st->pet_visual_direction<0?"whine3":"whine1",pet,nfh_runtime_pet_clip(st));
 if(phase==NFH_PET_WAKE)return named_or_clip_frames(d,pet,pet,"wakeup",pet,"wakeup");
 if(phase==NFH_PET_FALL_ASLEEP)return named_or_clip_frames(d,pet,pet,"fallasleep",pet,"fallasleep");
 if(phase==NFH_PET_EAT)return named_or_clip_frames(d,"chili","neighbor","eat","chili","eat_cookie");
 if(phase==NFH_PET_HOT)return named_or_clip_frames(d,"chili","neighbor","get_hot","chili","before_fire");
 if(phase==NFH_PET_FIRE)return named_or_clip_frames(d,"chili","neighbor","spit_fire","chili","spit_fire");
 if(phase==NFH_PET_FEED_WAIT)return named_or_clip_frames(d,"chili","neighbor","give","neighbor","give");
 return action_time(d,pet,nfh_runtime_pet_clip(st));
}
static void pet_set_phase(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int phase,int duration){
 st->pet_visual_phase=phase;
 int native=pet_source_phase_frames(st,d,phase);
 st->pet_visual_total=st->pet_visual_left=duration>0?duration:native;
 if(phase==NFH_PET_SLEEP){st->pet_visual_left=st->pet_visual_total=0;st->pet_visual_room=-1;}
}
static int pet_direction(const NfhEpisodeRuntime*st,const NfhPcScene*s,int room,const char*name){
 if(st->room!=room)return 1;
 for(int j=0;j<s->rooms[room].actor_count;j++)if(!strcmp(s->rooms[room].actors[j].name,name)){return st->x<s->rooms[room].actors[j].position.x?-1:1;}
 return 1;
}
static void pet_begin_wake(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int room,int kind){
 if(st->pet_visual_phase!=NFH_PET_SLEEP)return;
 st->pet_visual_kind=kind;st->pet_visual_room=room;st->pet_visual_direction=pet_direction(st,s,room,pet_name(st));st->pet_visual_hot=0;
 pet_set_phase(st,d,NFH_PET_WAKE,0);
 st->pet_cooldown=st->pet_visual_total+kind*5+pet_source_phase_frames(st,d,NFH_PET_FALL_ASLEEP)+240;
}
static int pet_begin_feed(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int room,int hot){
 st->pet_visual_kind=22;st->pet_visual_room=room;st->pet_visual_hot=hot;st->pet_visual_direction=1;
 int give=pet_source_phase_frames(st,d,NFH_PET_FEED_WAIT);if(give<=0)give=80;
 pet_set_phase(st,d,NFH_PET_FEED_WAIT,give);
 int wait=give+pet_source_phase_frames(st,d,NFH_PET_EAT)+pet_source_phase_frames(st,d,NFH_PET_FALL_ASLEEP);
 if(hot){int fire=pet_source_phase_frames(st,d,NFH_PET_FIRE);wait+=pet_source_phase_frames(st,d,NFH_PET_HOT)+fire;}
 if(wait>st->pet_cooldown)st->pet_cooldown=wait;
 return wait;
}
static void pet_visual_tick(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){
 if(st->pet_visual_phase==NFH_PET_SLEEP||st->pet_visual_left<=0||--st->pet_visual_left>0)return;
 switch(st->pet_visual_phase){
 case NFH_PET_WAKE:
  /* Source wakeup has noise 0; the bark has noise 2 and is the actual alarm. */
  pet_set_phase(st,d,NFH_PET_BARK,st->pet_visual_kind*5);
  st->pet_alarm_room=st->pet_visual_room;st->pet_alarm_frames=st->pet_visual_total;
  st->alarm_room=st->pet_visual_room;st->pet_alarm_kind=st->pet_visual_kind;st->alarm_search=0;st->peep_wait=0;
  /* Interrupt ordinary work, not an ongoing trap/catch reaction. The normal
     routine has already advanced at action start; resume that next stage. */
  if(st->neighbor_visual.priority<2)memset(&st->neighbor_visual,0,sizeof st->neighbor_visual);
  if(!st->npc_sleeping)st->peep_anim=0;
  if(st->room==st->pet_visual_room&&!st->hidden&&!st->player_door.left){
   st->woody_stun=st->pet_alarm_frames;memset(&st->woody_visual,0,sizeof(st->woody_visual));
   start_registered_actor(&st->woody_visual,d,st->room,0,"woody",st->pet_visual_direction<0?"fear1":"fear3",st->pet_visual_direction<0?"fear1":"fear3",4);
  }
  break;
 case NFH_PET_BARK:case NFH_PET_WHINE:pet_set_phase(st,d,NFH_PET_FALL_ASLEEP,0);break;
 case NFH_PET_FEED_WAIT:pet_set_phase(st,d,NFH_PET_EAT,0);break;
 case NFH_PET_EAT:pet_set_phase(st,d,st->pet_visual_hot?NFH_PET_HOT:NFH_PET_FALL_ASLEEP,0);break;
 case NFH_PET_HOT:
  pet_set_phase(st,d,NFH_PET_FIRE,0);
  award_one(st,d,"kit/cookiebox_hot");st->action_reaction=0;
  start_registered_actor(&st->neighbor_visual,d,st->pet_visual_room,1,"chili","spit_fire","burn",3);
  break;
 case NFH_PET_FIRE:pet_set_phase(st,d,NFH_PET_FALL_ASLEEP,0);break;
 default:pet_set_phase(st,d,NFH_PET_SLEEP,0);break;
 }
}
static void pet_noise(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int movement_or_action){
 int pet=pet_in_room(s,st->room);
 if(st->pet_alarm_frames>0)--st->pet_alarm_frames;
 if(st->pet_cooldown>0)--st->pet_cooldown;
 if(st->gameplay_visuals)pet_visual_tick(st,d);
 if(!pet||st->sneaking||st->hidden||!movement_or_action||st->pet_cooldown>0||st->alarm_room>=0)return;
 if(st->gameplay_visuals){pet_begin_wake(st,d,s,st->room,pet);return;}
 st->pet_alarm_room=st->room;st->pet_alarm_frames=pet*5;st->pet_cooldown=pet*5+240;
 st->alarm_room=st->room;st->alarm_search=0;st->peep_wait=0;
}
enum { NFH_PIG_BED_ENTER=10,NFH_PIG_BED_LOOP=11,NFH_PIG_BED_ALARM=12,NFH_PIG_BED_LEAVE=13 };
static void clear_pig_sleep(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){
 if(strcmp(d->id,"level_pig"))return;
 int b=object_id(d,"bed/bed");if(b>=0)st->active_object[b]=-1;
 st->npc_sleeping=0;st->peep_wait=0;st->peep_anim=0;if(st->peep_stage==PIG_CLOCK)st->peep_stage=PIG_TEETH_GIVE;
 memset(&st->neighbor_visual,0,sizeof st->neighbor_visual);
}
static int pig_bed_action(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int bed,const NfhGpiObject*o,const char*name,int priority){
 const NfhGpiAction*a=find_action(o,"neighbor",name);if(!a)return 0;
 int t=atoi(a->time);int ticks=t>0?t*5:0;
 visual_action(&st->neighbor_visual,d,st->neighbor_room,bed,1,o,a,ticks,priority);
 return st->neighbor_visual.left;
}
static int pig_bed_advance(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){
 if(strcmp(d->id,"level_pig")||!st->gameplay_visuals||st->peep_anim<NFH_PIG_BED_ENTER||st->peep_anim>NFH_PIG_BED_LEAVE)return 0;
 int b=object_id(d,"bed/bed"),sleep=object_id(d,"bed/bed_sleep");
 if(b<0||sleep<0){clear_pig_sleep(st,d);return 1;}
 const NfhGpiObject*o=&d->objects[sleep];int ticks=0;
 if(st->peep_anim==NFH_PIG_BED_ENTER){
  st->active_object[b]=sleep;ticks=pig_bed_action(st,d,b,o,"sleep",1);st->peep_anim=NFH_PIG_BED_LOOP;
 }else if(st->peep_anim==NFH_PIG_BED_LOOP){
  int clock=object_id(d,"bed/alarmclock");
  int cactus=clock>=0&&st->active_object[clock]>=0&&xml_action(o,"hit_cactus")>=0;
  if(cactus){award_one(st,d,"bed/cactusclock");st->active_object[clock]=-1;}
  ticks=pig_bed_action(st,d,b,o,cactus?"hit_cactus":"hit_alarm",cactus?2:1);
  st->action_reaction=0;st->peep_anim=NFH_PIG_BED_ALARM;st->peep_stage=PIG_TEETH_GIVE;st->neighbor_intent=clock;
 }else if(st->peep_anim==NFH_PIG_BED_ALARM){
  ticks=pig_bed_action(st,d,b,o,"leave",1);st->peep_anim=NFH_PIG_BED_LEAVE;
 }else{clear_pig_sleep(st,d);return 1;}
 st->peep_wait=st->peep_duration=ticks>0?ticks:1;return 1;
}
static int neighbor_alarm(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){
 if(st->alarm_room<0)return 0;
 if(st->npc_sleeping&&!strcmp(d->id,"level_pig"))clear_pig_sleep(st,d);
 if(st->neighbor_room!=st->alarm_room){npc_go_to(st,d,s,st->alarm_room);return 1;}
 if(st->room==st->alarm_room&&!st->hidden&&!st->player_door.left&&!st->alarm_search){if(st->gameplay_visuals){st->chase_state=2;st->chase_timer=600;st->alarm_room=-1;}else st->phase=NFH_RT_CAUGHT;return 1;}
 if(!st->gameplay_visuals){if(++st->alarm_search>=120){st->alarm_room=-1;st->alarm_search=0;}return 1;}
 if(st->alarm_search){
  /* Both the original registered shout and the animal's authored whine
     must finish. Do not advance the normal routine during the reprimand. */
  if(st->neighbor_visual.left||st->pet_visual_phase==NFH_PET_WHINE)return 1;
  printf("NFH_PET_SCOLD_END frame=%d room=%d stage=%d\n",st->frame,st->alarm_room,st->peep_stage);
  st->alarm_room=-1;st->alarm_search=0;return 1;
 }
 int kind=st->pet_alarm_kind;
 if(!kind)kind=pet_in_room(s,st->alarm_room);
 const char*pet=kind==35?"dog":"chili";
 const NfhPcRoom*r=&s->rooms[st->alarm_room];const NfhPcEntity*entity=NULL;
 for(int i=0;i<r->actor_count;i++)if(!strcmp(r->actors[i].name,pet)){entity=&r->actors[i];break;}
 if(!entity){st->alarm_room=-1;return 1;}
 /* Authored neighbor hotspot: dog offset0/0, chili25/15. */
 float x=(float)entity->position.x+(kind==22?25:0);
 float lo=r->path_start.x,hi=r->path_end.x;if(lo>hi){float t=lo;lo=hi;hi=t;}if(x<lo)x=lo;if(x>hi)x=hi;
 if(npc_abs(st->neighbor_x-x)>NFH_NPC_RUN_STEP){st->neighbor_x+=st->neighbor_x<x?NFH_NPC_RUN_STEP:-NFH_NPC_RUN_STEP;return 1;}
 int facing=st->neighbor_x<=x?1:-1;st->neighbor_x=x;st->neighbor_facing=facing;
 st->pet_visual_kind=kind;st->pet_visual_room=st->alarm_room;st->pet_visual_direction=-facing;
 pet_set_phase(st,d,NFH_PET_WHINE,0);
 /* Source registers shout0 and shout2 (front/back) and animal poor1/3.
    Exact compiled HAL scolding choice is unavailable; use registered shout0. */
 memset(&st->neighbor_visual,0,sizeof st->neighbor_visual);
 start_registered_actor(&st->neighbor_visual,d,st->neighbor_room,1,"neighbor","shout0","shout0",2);
 st->alarm_search=1;
 if(st->pet_cooldown<st->pet_visual_total+240)st->pet_cooldown=st->pet_visual_total+240;
 printf("NFH_PET_SCOLD_BEGIN frame=%d room=%d pet=%s x=%.1f shout=%d whine=%d stage=%d\n",st->frame,st->alarm_room,pet,st->neighbor_x,st->neighbor_visual.total,st->pet_visual_total,st->peep_stage);
 return 1;
}
int nfh_runtime_wc_running(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){
 return !strcmp(d->id,"level_sofa")&&st->pending_laxative==2&&
   (st->peep_stage==SOFA_TOILET_CLEAN||st->peep_stage==SOFA_TOILET_ENTER);
}
static void routine_advance(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int count){
 int old=st->peep_stage;st->peep_stage=(old+1)%count;
 if(!strcmp(d->id,"level_sofa")&&old==SOFA_DRINK&&st->pending_laxative==2)st->peep_stage=SOFA_LEAVE;
 if(!strcmp(d->id,"level_sofa")&&old==SOFA_TOILET_LEAVE)st->peep_stage=SOFA_MICROWAVE;
 if(!strcmp(d->id,"level_mail")&&old==MAIL_TOILET)st->peep_stage=MAIL_MUM;
 if(!strcmp(d->id,"level_suntan")&&old==SUN_CAN_RETURN)st->peep_stage=SUN_COFFEE;
}
static int routine_room_has_ready_floor(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int room){
 for(int i=0;i<d->recipe_count;i++)if(st->floor_placed[i]&&st->recipe_ready[i]&&!st->recipe_triggered[i]&&recipe_room(d,s,i)==room)return 1;
 return 0;
}
static void routine_neighbor_step(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,const NfhActivity*list,int count){
 if(st->peep_wait){
  int phone=object_id(d,"anc/phone");
  if(strcmp(d->id,"level_piano")||phone<0||st->active_object[phone]<0){--st->peep_wait;return;}
  st->peep_wait=0;
 }
 if(pig_bed_advance(st,d))return;
 st->peep_anim=0;
 const NfhActivity*activity=&list[st->peep_stage%count];
 NfhActivity phone={"anc/phone","phone",155};
 int phone_base=object_id(d,"anc/phone");
 int phone_interrupt=!strcmp(d->id,"level_piano")&&phone_base>=0&&st->active_object[phone_base]>=0&&!strcmp(d->objects[st->active_object[phone_base]].id,"anc/phoneringing");
 if(phone_interrupt)activity=&phone;
 int target=named_room(s,activity->id),base=object_id(d,activity->id);
 int pig=!strcmp(d->id,"level_pig"),bbq=!strcmp(d->id,"level_barbecue"),laundry=!strcmp(d->id,"level_laundry"),fitness=!strcmp(d->id,"level_fitness"),diy=!strcmp(d->id,"level_DIY"),hunt=!strcmp(d->id,"level_hunter");
 int art=!strcmp(d->id,"level_art"),sofa=!strcmp(d->id,"level_sofa"),mail=!strcmp(d->id,"level_mail");
 int pie=!strcmp(d->id,"level_pie"),piano=!strcmp(d->id,"level_piano"),bath=!strcmp(d->id,"level_bath"),sun=!strcmp(d->id,"level_suntan");
 int stage=st->peep_stage;
 float move_step=nfh_runtime_wc_running(st,d)?NFH_NPC_RUN_STEP:NFH_NPC_WALK_STEP;
 if(pig&&!strcmp(activity->id,"chili"))target=room_by_id(s,"lir");
 /* Skip detour for extinguisher if grill did not catch fire. */
 if(bbq&&(stage==BBQ_EXT_TAKE||stage==BBQ_EXT_USE)&&!st->pending_fuel){st->peep_stage=BBQ_SPRAY;return;}
 if(pig&&st->npc_sleeping&&st->peep_stage==PIG_CLOCK){st->npc_sleeping=0;}
 if(base<0||target<0)return;
 /* These authored objects are only a normal goal where independently
    observed. Legacy trap-only detours are retained only when prepared. */
 if(piano&&stage==PIANO_WINDOW&&object_id(d,"kit/football")>=0&&st->dynamic_object[object_id(d,"kit/football")]){routine_advance(st,d,count);return;}
 if((pie||piano||bath)&&!strcmp(activity->id,"anc/mum")&&current_object(st,base)==base){routine_advance(st,d,count);return;}
 if((piano||bath)&&!strcmp(activity->id,"kit/microwave")&&current_object(st,base)==base){routine_advance(st,d,count);return;}
 if((pie||piano||bath)&&!strcmp(activity->id,"toi/toilet")&&current_object(st,base)==base&&!routine_room_has_ready_floor(st,d,s,target)){routine_advance(st,d,count);return;}
 if(diy&&stage==DIY_HEAT_VALVE&&!st->diy_heat_prepared&&current_object(st,base)==base){routine_advance(st,d,count);return;}
 if((laundry||hunt||diy)&&(!strcmp(activity->id,"bas/outlet")||!strcmp(activity->id,"bas/outlet_no_water"))&&current_object(st,base)==base){routine_advance(st,d,count);return;}
 if(laundry&&stage>=LAUNDRY_VAC_TAKE){
  int vacuum=object_id(d,"lir/vacuum"),carpet=object_id(d,"lir/carpet");
  if(!st->pending_vacuum&&(vacuum<0||current_object(st,vacuum)==vacuum)&&(carpet<0||current_object(st,carpet)==carpet)){st->peep_stage=0;return;}
 }
 if(bbq&&stage==BBQ_PLANT&&!st->pending_growth){routine_advance(st,d,count);return;}
 if(bath&&stage==BATH_SHOWER_SHOW){int tub=object_id(d,"toi/tub_empty");int hair=object_id(d,"toi/tub_hair");
  if(tub<0||hair<0||current_object(st,tub)!=hair){routine_advance(st,d,count);return;}
 }
 /* Normal live route has no visits to these trap-only objects. Preserve
    the prior reaction reachability only when the corresponding player
    preparation exists; do not present these as proven original detours. */
 if(sofa&&((stage==SOFA_MICROWAVE||stage==SOFA_TV)&&current_object(st,base)==base)){
  routine_advance(st,d,count);return;
 }
 if(sofa&&stage>=SOFA_TOILET_CLEAN&&st->pending_laxative!=2){st->peep_stage=SOFA_MICROWAVE;return;}
 if(sofa&&stage==SOFA_TOILET_CLEAN&&current_object(st,base)==base){routine_advance(st,d,count);return;}
 if(mail&&((stage==MAIL_MUM||stage==MAIL_MICROWAVE)&&current_object(st,base)==base)){
  routine_advance(st,d,count);return;
 }
 if(mail&&stage==MAIL_TOILET&&current_object(st,base)==base&&!routine_room_has_ready_floor(st,d,s,target)){
  routine_advance(st,d,count);return;
 }
 if(art&&stage==ART_STOOL&&current_object(st,base)==base){routine_advance(st,d,count);return;}
 if(art&&stage==ART_DOVE){int aux=object_id(d,"aux");if(aux<0||st->active_object[aux]!=base||st->dynamic_object[base]){
  routine_advance(st,d,count);return;
 }}
 /* The unmodified PC route has no outlet thought or stop. Retain its
    authored reactive branch when the player actually prepared it. */
 if(fitness&&!strcmp(activity->id,"bas/outlet")&&current_object(st,base)==base){st->peep_stage=(st->peep_stage+1)%count;return;}
 st->neighbor_intent=base;
 /* Keep source target thought on the seat/stool during source sub-actions. */
 if(art&&(stage==ART_STOOL||stage==ART_DOVE)){
  int goal=object_id(d,stage==ART_STOOL?"kit/potterswheel":"bal/picture_empty");if(goal>=0)st->neighbor_intent=goal;
 }
 if(sofa&&(stage==SOFA_LEAVE_FIRST||stage==SOFA_LEAVE||stage==SOFA_MICROWAVE)){
  int goal=object_id(d,stage==SOFA_LEAVE&&st->pending_laxative==2?"toi/toilet":"kit/beer");if(goal>=0)st->neighbor_intent=goal;
 }
 if(mail&&(stage==MAIL_MUM||stage==MAIL_MICROWAVE||stage==MAIL_TOILET)){
  int goal=object_id(d,stage==MAIL_MICROWAVE?"kit/candlebox":"anc/mailbox");if(goal>=0)st->neighbor_intent=goal;
 }
 if(fitness&&!strcmp(activity->id,"bas/outlet")){int goal=object_id(d,"bas/expander");if(goal>=0)st->neighbor_intent=goal;}
 /* In-between source actions share the visible original goal, not an
    unrelated generic icon. Only authored registered target keys used. */
 const char*goal=NULL;
 if(pie){if(stage==PIE_AFTERSHAVE||stage==PIE_GREASE||stage==PIE_AFTER_RETURN||stage==PIE_GREASE_RETURN||stage==PIE_TOILET)goal="toi/basin";else if(stage==PIE_MUM)goal="kit/applepie";}
 if(piano){if(stage==PIANO_WINDOW||stage==PIANO_MICROWAVE)goal="kit/football";else if(stage==PIANO_MUM)goal="lir/score";}
 if(bath){if(stage==BATH_SHOWER_ENTER||stage==BATH_SHOWER_SHOW)goal="toi/tub_empty";else if(stage==BATH_SHOWER_DRY||stage==BATH_SHOWER_LEAVE||stage==BATH_MUM)goal="lir/book";else if(stage==BATH_MICROWAVE)goal="kit/milkbottle";}
 if(diy&&stage==DIY_OUTLET)goal="lir/stoolkit";
 if(laundry&&stage==LAUNDRY_OUTLET)goal="bas/tumbledrier";
 if(hunt){if(stage==HUNT_OUTLET)goal="bas/gun";else if(stage>=HUNT_HAT_TAKE&&stage<=HUNT_HAT_GIVE)goal="bed/hat";}
 if(bbq){if(stage==BBQ_SPRAY||stage==BBQ_PLANT)goal="bal/plant";else if(stage==BBQ_EXT_TAKE||stage==BBQ_EXT_USE)goal="bal/barbecue";}
 if(pig&&stage==PIG_SLEEP&&!st->peep_duration)goal="anc/pig";
 if(goal){int oi=object_id(d,goal);if(oi>=0)st->neighbor_intent=oi;}
 NfhGpiPoint hp;
 if(st->neighbor_room!=target){
  int ri=neighbor_route_to(st,d,s,target);if(ri<0)return;
  const NfhPcEntity*door=&s->rooms[st->neighbor_room].neighbors[ri];
  if(!nfh_runtime_find_hotspot(d,door->door_in,"neighbor",&hp))return;
  if(npc_abs(st->neighbor_x-hp.x)>move_step){st->neighbor_facing=st->neighbor_x<hp.x?1:-1;st->neighbor_x+=st->neighbor_facing*move_step;floor_contact(st,d,s);return;}
  int dest=room_by_id(s,door->name);if(dest<0||(st->animate_doors&&door_is_reserved(s,&st->player_door,door))||!nfh_runtime_find_hotspot(d,door->door_out,"neighbor_out",&hp))return;
  st->neighbor_room=dest;st->neighbor_x=hp.x;st->peep_wait=nfh_runtime_wc_running(st,d)?0:24;return;
 }
 int cur=current_object(st,base);
 if(!nfh_runtime_find_hotspot(d,d->objects[cur].id,"neighbor",&hp)&&!nfh_runtime_find_hotspot(d,d->objects[cur].id,"woody",&hp))return;
 if(pig&&!strcmp(activity->id,"chili"))for(int i=0;i<s->rooms[target].actor_count;i++)if(!strcmp(s->rooms[target].actors[i].name,"chili"))hp.x+=s->rooms[target].actors[i].position.x;
 if(npc_abs(st->neighbor_x-hp.x)>move_step){st->neighbor_facing=st->neighbor_x<hp.x?1:-1;st->neighbor_x+=st->neighbor_facing*move_step;floor_contact(st,d,s);return;}
 st->neighbor_x=hp.x;if(floor_contact(st,d,s)&&st->gameplay_visuals)return;
 const NfhGpiObject*o=&d->objects[cur];int action=xml_action(o,activity->normal_action),wait=activity->normal_wait,pet_wait=0;
 /* Candle prank needs BOTH the source pickup of the explosive candle and the
    subsequent cake action (put_tnt/light_tnt/celebrate_boom). */
 if(diy&&!strcmp(activity->id,"anc/fuse")){
  if(stage==DIY_FUSE_GET){if(target_ready(st,d,"anc/fuse"))st->pending_fuse=1;
   if(action>=0)st->active_object[base]=object_id(d,"anc/no_fuse");
  }else if(stage==DIY_FUSE_PUT&&action>=0)st->active_object[base]=-1;
 }else if(diy&&!strcmp(activity->id,"wor/ladder")){
  if(stage==DIY_LADDER_TOUCH&&st->pending_fuse&&xml_action(o,"touch_electricity")>=0){
   award_one(st,d,"anc/fuse");st->pending_fuse=0;action=xml_action(o,"touch_electricity");
  }
  if(stage==DIY_LADDER_DRILL&&cur!=base&&xml_action(o,"drill_break")>=0){award_one(st,d,"wor/ladder_cut");action=xml_action(o,"drill_break");st->active_object[base]=-1;wait=120;}
 }else if(diy&&!strcmp(activity->id,"bas/valve_on")){
  if(action>=0)st->active_object[base]=stage==DIY_VALVE_ON?-1:object_id(d,"bas/valve_off");
 }else if(diy&&!strcmp(activity->id,"toi/basin_flooded")){
  if(st->diy_water_prepared&&action>=0){award_one(st,d,"toi/basin_flooded");st->diy_water_prepared=0;}
  st->active_object[base]=object_id(d,"toi/basin");
 }else if(diy&&!strcmp(activity->id,"bas/heatvalve_off")){
  if(action>=0||st->diy_heat_prepared)st->active_object[base]=object_id(d,"bas/heatvalve_on");
 }else if(diy&&!strcmp(activity->id,"kit/heater")){
  if(st->diy_heat_prepared&&action>=0){award_one(st,d,"kit/heater_hot");st->diy_heat_prepared=0;}
 }else if(diy&&!strcmp(activity->id,"bal/anglegrinder")&&cur!=base){
  if(stage==DIY_TOOL_WORK&&xml_action(o,"repair")>=0){award_one(st,d,"bal/anglegrinder_manipulated");action=xml_action(o,"repair");st->active_object[base]=-1;}
 }else if(hunt&&!strcmp(activity->id,"lir/lockedphono")){
  if(stage==HUNT_PHONO_OPEN&&cur==base&&action>=0){st->active_object[base]=object_id(d,"lir/phono_open");int pipe=object_id(d,"lir/tabacbox");if(pipe>=0)st->dynamic_object[pipe]=1;}
  else if(stage==HUNT_PHONO_PUT&&cur!=base&&action>=0){
   if(!strcmp(o->id,"lir/phono_nail")&&xml_action(o,"play")>=0){award_one(st,d,"lir/phono_nail");action=xml_action(o,"play");}
   st->active_object[base]=object_id(d,"lir/phono_play");
  }else if(stage==HUNT_PHONO_CLOSE)st->active_object[base]=-1;
 }else if(hunt&&!strcmp(activity->id,"lir/tabacbox")){
  st->dynamic_object[base]=1;
  if(stage==HUNT_PIPE_TAKE1||stage==HUNT_PIPE_TAKE2){
   int actor=object_id(d,"neighbor");if(cur!=base&&action>=0&&actor>=0&&xml_action(&d->objects[actor],"smokepipe_explosive")>=0){
    award_one(st,d,"lir/tabacbox_explosive");st->peep_stage=stage==HUNT_PIPE_TAKE1?HUNT_SMOKE1:HUNT_SMOKE2;
   }
   st->active_object[base]=-1;
  }
 }else if(hunt&&!strcmp(activity->id,"kit/polish")){
  if(stage==HUNT_POLISH_TAKE){if(cur!=base&&action>=0)st->pending_polish=1;st->active_object[base]=-1;}
 }else if(hunt&&!strcmp(activity->id,"wor/cups")){
  if(st->pending_polish&&xml_action(o,"blackpolish")>=0){award_one(st,d,"kit/blackpolish");action=xml_action(o,"blackpolish");st->pending_polish=0;}
 }else if(hunt&&(!strcmp(activity->id,"bed/hat")||!strcmp(activity->id,"bed/medalbox")||!strcmp(activity->id,"bal/woodhorn")||!strcmp(activity->id,"bas/gun"))){
  int actor=object_id(d,"neighbor");if(cur!=base&&actor>=0&&action>=0){
   /* Named fictional animation states from the original game, not real-world behavior. */
   const char*act=!strcmp(activity->id,"bed/hat")?"riphat":!strcmp(activity->id,"bed/medalbox")?"ratdance":!strcmp(activity->id,"bal/woodhorn")?"blowballoon":!strcmp(o->id,"bas/gun_loaded_plugged")?"shoot_loaded_plugged":!strcmp(o->id,"bas/gun_loaded")?"shoot_loaded":NULL;
   if(act&&xml_action(&d->objects[actor],act)>=0){
    award_one(st,d,o->id);if(st->gameplay_visuals)visual_action(&st->neighbor_visual,d,st->neighbor_room,-1,1,&d->objects[actor],&d->objects[actor].actions[xml_action(&d->objects[actor],act)],0,3);st->active_object[base]=-1;wait=130;
    /* After the authored fictional reaction, do not immediately replay its
       corresponding ordinary animation as if nothing happened. */
    if(stage==HUNT_PROP_TAKE||stage==HUNT_HAT_TAKE||stage==HUNT_MEDAL_TAKE||stage==HUNT_HORN_TAKE)st->peep_stage=stage+1;
   }
  }
 }else if(((laundry||fitness||hunt)&&!strcmp(activity->id,"bas/outlet"))||(diy&&!strcmp(activity->id,"bas/outlet_no_water"))){
  int actor=object_id(d,"neighbor");if(cur!=base&&actor>=0&&xml_action(&d->objects[actor],"electroshock")>=0&&xml_action(o,"repair")>=0){award_one(st,d,"bas/electrotrap");action=xml_action(o,"repair");st->active_object[base]=-1;}
 }else if(laundry&&!strcmp(activity->id,"bal/noclothes")){
  if(stage==LAUNDRY_RACK_PUT&&cur==base&&xml_action(o,"putclothes")>=0)st->active_object[base]=object_id(d,"bal/clothes");
  else if(stage==LAUNDRY_RACK_TAKE&&cur!=base){
   if(!strcmp(o->id,"bal/clothes_food")&&xml_action(o,"repair")>=0){award_one(st,d,"bal/clothes_food");action=xml_action(o,"repair");}
   st->active_object[base]=-1;
  }
 }else if(laundry&&!strcmp(activity->id,"bed/ironingboard")){
  if((stage==LAUNDRY_IRON_GIVE1||stage==LAUNDRY_IRON_GIVE2)&&cur==base&&action>=0)st->active_object[base]=object_id(d,"bed/ironingboard_clothes");
  else if((stage==LAUNDRY_IRON1||stage==LAUNDRY_IRON2)&&cur!=base){
   if(!strcmp(o->id,"bed/ironingboard_burn")&&xml_action(o,"repair")>=0&&xml_action(o,"look_clothes")>=0){award_one(st,d,"bed/ironingboard_burn");action=xml_action(o,"look_clothes");}
   st->active_object[base]=-1;
  }
 }else if(laundry&&!strcmp(activity->id,"bas/washingmachine")){
  if(stage==LAUNDRY_WASH_GET&&cur!=base&&action>=0){react_room(st,d,s,st->neighbor_room,base);st->active_object[base]=-1;}
 }else if(laundry&&!strcmp(activity->id,"bas/tumbledrier")){
  if(stage==LAUNDRY_DRY&&cur!=base&&action>=0){react_room(st,d,s,st->neighbor_room,base);st->active_object[base]=-1;}
 }else if(laundry&&!strcmp(activity->id,"wor/fishfood")){
  if(stage==LAUNDRY_FOOD_TAKE){if(cur!=base&&action>=0)st->pending_soap=1;st->active_object[base]=-1;}
 }else if(laundry&&!strcmp(activity->id,"wor/aquarium")){
  if(st->pending_soap&&xml_action(o,"feedsoap")>=0){award_one(st,d,"wor/fishfood_soap");action=xml_action(o,"feedsoap");st->pending_soap=0;}
 }else if(laundry&&!strcmp(activity->id,"lir/vacuum")){
  if(stage==LAUNDRY_VAC_TAKE){if(cur!=base&&action>=0)st->pending_vacuum=1;st->active_object[base]=-1;}
 }else if(laundry&&!strcmp(activity->id,"lir/carpet")){
  if(cur!=base&&st->pending_vacuum&&xml_action(o,"vacuum_hole")>=0&&xml_action(o,"vacuum_explode")>=0){award_one(st,d,"lir/vacuum_hole");st->pending_vacuum=0;action=xml_action(o,"vacuum_explode");}
  if(cur!=base)st->active_object[base]=-1;
 }else if(fitness&&!strcmp(activity->id,"wor/aquarium")){
  int foods=object_id(d,"wor/fishfood");
  if(foods>=0&&st->active_object[foods]>=0&&xml_action(o,"feed_steroid")>=0){award_one(st,d,"wor/fishfood_steroid");action=xml_action(o,"feed_steroid");st->active_object[foods]=-1;}
 }else if(fitness&&!strcmp(activity->id,"wor/book")){
  /* The second observed book visit must not erase a previously acquired
     substituted book before the next yoga use. Consume only at yoga. */
  if(cur!=base&&action>=0){st->pending_book=1;}st->active_object[base]=-1;
 }else if(fitness&&!strcmp(activity->id,"lir/mat")){
  if(st->pending_book&&xml_action(o,"knot_yoga")>=0){award_one(st,d,"wor/book_replaced");action=xml_action(o,"knot_yoga");st->pending_book=0;}
 }else if(fitness&&!strcmp(activity->id,"anc/skippingrope")){
  int actor=object_id(d,"neighbor");if(cur!=base&&actor>=0&&xml_action(&d->objects[actor],"skip_knotted_rope")>=0&&action>=0){award_one(st,d,"anc/skippingrope_knotted");st->active_object[base]=-1;}
 }else if(fitness&&!strcmp(activity->id,"bas/barbell")){
  if(cur!=base&&xml_action(o,"use_sawed_barbell")>=0){award_one(st,d,"bas/barbell_sawed");action=xml_action(o,"use_sawed_barbell");st->active_object[base]=-1;}
 }else if(pig&&!strcmp(activity->id,"kit/cookiebox")){
  st->pending_cookie=cur!=base&&action>=0;st->active_object[base]=-1;
 }else if(pig&&!strcmp(activity->id,"chili")){
  if(st->gameplay_visuals&&action>=0&&xml_action(o,"eat")>=0){
   int hot=st->pending_cookie&&xml_action(o,"get_hot")>=0&&xml_action(o,"spit_fire")>=0;
   pet_wait=pet_begin_feed(st,d,st->neighbor_room,hot);st->pending_cookie=0;
   wait=action_time(d,"neighbor","give");
  }else if(st->pending_cookie&&xml_action(o,"get_hot")>=0&&xml_action(o,"spit_fire")>=0){award_one(st,d,"kit/cookiebox_hot");st->pending_cookie=0;action=xml_action(o,"spit_fire");wait=130;}
 }else if(pig&&!strcmp(activity->id,"kit/babybottle")){
  if(st->peep_stage==PIG_BOTTLE_TAKE){st->pending_nitro=cur!=base&&action>=0;st->active_object[base]=-1;}
 }else if(pig&&!strcmp(activity->id,"anc/pig")){
  int actor=object_id(d,"neighbor");
  if(st->pending_nitro&&actor>=0&&xml_action(&d->objects[actor],"bottle_explode")>=0){award_one(st,d,"kit/babybottle_nitro");st->pending_nitro=0;wait=120;}
  if(cur!=base&&xml_action(o,"catch_pig")>=0){award_one(st,d,"anc/pigout");action=xml_action(o,"catch_pig");st->active_object[base]=-1;}
 }else if(pig&&!strcmp(activity->id,"bed/teeth_empty")){
  if(st->peep_stage==PIG_TEETH_GIVE&&cur==base&&action>=0)st->active_object[base]=object_id(d,"bed/teeth");
  else if(st->peep_stage==PIG_TEETH_TAKE&&cur!=base&&action>=0){if(!strcmp(o->id,"bed/teeth_tabasco"))award_one(st,d,"bed/teeth_tabasco");st->active_object[base]=-1;}
 }else if(pig&&!strcmp(activity->id,"bed/bed")){
  int sleeping=object_id(d,"bed/bed_sleep");
  if(cur!=base&&xml_action(o,"repair")>=0&&xml_action(o,"sleep")>=0)award_one(st,d,"bed/bed_pins");
  if(sleeping>=0&&xml_action(&d->objects[sleeping],"sleep")>=0){
   const NfhGpiObject*bed=&d->objects[sleeping];const NfhGpiAction*sleep=&bed->actions[xml_action(bed,"sleep")];
   int pins=cur!=base&&xml_action(o,"sleep")>=0;
   st->npc_sleeping=1;wait=atoi(sleep->time)*5;action=-1;
   if(st->gameplay_visuals){
    if(!pins)st->active_object[base]=sleeping;
    int enter=pig_bed_action(st,d,base,pins?o:bed,pins?"sleep":"enter",pins?2:1);
    st->peep_anim=NFH_PIG_BED_ENTER;wait=enter>0?enter:1;st->action_reaction=0;
   }else st->active_object[base]=sleeping;
  }
 }else if(pig&&!strcmp(activity->id,"bed/alarmclock")){
  int bed=object_id(d,"bed/bed"),sleep=object_id(d,"bed/bed_sleep");
  if(cur!=base&&sleep>=0&&xml_action(&d->objects[sleep],"hit_cactus")>=0&&action>=0){award_one(st,d,"bed/cactusclock");st->active_object[base]=-1;}
  if(bed>=0)st->active_object[bed]=-1;
 }else if(bbq&&!strcmp(activity->id,"bal/beer")){
  st->pending_fuel=cur!=base&&action>=0;st->active_object[base]=-1;
 }else if(bbq&&!strcmp(activity->id,"bal/barbecue")){
  if(stage==BBQ_POUR&&st->pending_fuel&&xml_action(o,"pour_fuel")>=0){award_one(st,d,"bal/fuelbeer");action=xml_action(o,"pour_fuel");st->active_object[base]=object_id(d,"bal/barbecue_burn");wait=120;}
  else if(stage==BBQ_EXT_USE&&cur!=base&&xml_action(o,"extinguish")>=0){if(st->pending_extinguisher&&xml_action(o,"extinguish_explo")>=0){award_one(st,d,"bed/extinguisher_knotted");action=xml_action(o,"extinguish_explo");}st->pending_extinguisher=st->pending_fuel=0;st->active_object[base]=-1;}
 }else if(bbq&&!strcmp(activity->id,"bed/extinguisher")){
  st->pending_extinguisher=cur!=base&&action>=0;st->active_object[base]=-1;
 }else if(bbq&&!strcmp(activity->id,"bal/spray")){
  st->pending_growth=cur!=base&&xml_action(o,"growspray")>=0;st->active_object[base]=-1;
 }else if(bbq&&!strcmp(activity->id,"bal/plant")){
  if(st->pending_growth&&xml_action(o,"grow")>=0&&xml_action(o,"fight")>=0){award_one(st,d,"bal/growspray");action=xml_action(o,"fight");st->pending_growth=0;st->active_object[base]=object_id(d,"bal/plant_dead");}
 }else if(bbq&&!strcmp(activity->id,"lir/table")){
  int chair=object_id(d,"lir/chair");if(chair>=0&&st->active_object[chair]>=0&&xml_action(o,"cry")>=0&&xml_action(o,"repair")>=0){award_one(st,d,"lir/chair_pins");action=xml_action(o,"cry");st->active_object[chair]=-1;}
 }else if(art&&!strcmp(activity->id,"kit/potterswheel")){
  /* The variant owns the actual work clip, not the preceding sit-down.
     Preserve its state through enter; score only the work reaction. */
  if(stage==ART_POT_WORK&&cur!=base&&xml_action(o,"potter_fast")>=0){
   action=xml_action(o,"potter_fast");react_room(st,d,s,st->neighbor_room,base);st->active_object[base]=-1;
  }
 }else if(art&&!strcmp(activity->id,"bal/picture_empty")){
  int painted=object_id(d,"bal/picture");
  if(cur==base){if(painted>=0&&action>=0)st->active_object[base]=painted;}
  else if(painted>=0&&cur==painted){
   /* Real original ordinary later pass: palette/brush at easel, not
      cleaning. paint1/2/3 share the authored paint actor clip; exact
      variant sequence is not measured, use the first normal variant. */
   int normal=xml_action(o,"paint1");if(normal>=0)action=normal;
  }else if(!strcmp(o->id,"bal/picture_smeared")&&xml_action(o,"clean")>=0){
   action=xml_action(o,"clean");react_room(st,d,s,st->neighbor_room,base);st->active_object[base]=painted;
  }
 }else if(!strcmp(d->id,"level_art")&&!strcmp(activity->id,"bal/dove_free")){
  int aux=object_id(d,"aux");if(aux>=0&&st->active_object[aux]==base){award_one(st,d,"bal/dove_free");st->dynamic_object[base]=1;}
 }else if(sun&&!strcmp(activity->id,"toi/toothbrushset")&&cur!=base){
  int actor=object_id(d,"neighbor");if(actor>=0&&xml_action(&d->objects[actor],"brush_black_teeth")>=0){award_one(st,d,"toi/shoebrushset");st->active_object[base]=-1;wait=120;}
 }else if(sun&&!strcmp(activity->id,"bal/ewer")&&cur!=base){
  int actor=object_id(d,"neighbor");if(stage==SUN_CAN_TAKE&&actor>=0&&xml_action(&d->objects[actor],"water_to_death")>=0)st->pending_poison=1;
 }else if(sun&&!strcmp(activity->id,"anc/flower")&&st->pending_poison){
  int actor=object_id(d,"neighbor");if(actor>=0&&xml_action(&d->objects[actor],"water_to_death")>=0){award_one(st,d,"anc/deadflower");st->pending_poison=0;st->active_object[base]=object_id(d,"anc/deadflower");wait=120;}
 }else if(sun&&!strcmp(activity->id,"bal/foldingchair")){
  int cream=object_id(d,"bal/suncream");if(cream>=0&&st->active_object[cream]>=0&&xml_action(o,"sunbath")>=0){
   const NfhGpiObject*normal=&d->objects[base];if(xml_action(normal,"sunbath_cream_sweet")>=0&&xml_action(normal,"beeattack")>=0){award_one(st,d,"bal/suncream_sweet");st->active_object[cream]=-1;wait=180;}
  }
  if(cur!=base&&xml_action(o,"repair")>=0){award_one(st,d,"bal/foldingchair_pins");st->active_object[base]=-1;wait=120;}
 }else if(!strcmp(d->id,"level_piano")&&phone_interrupt){
  if(xml_action(o,"phone")>=0){award_one(st,d,"anc/phone");for(int i=0;i<d->recipe_count;i++)if(!strcmp(d->recipes[i].target,"anc/phoneringing")){st->recipe_triggered[i]=1;st->recipe_ready[i]=0;}st->active_object[base]=-1;action=xml_action(o,"phone");}
 }else if(piano&&!strcmp(activity->id,"kit/window")){
  int ball=object_id(d,"kit/football");if(ball>=0&&!st->dynamic_object[ball]){
   int ok=0;for(int i=0;i<d->objects[ball].action_count;i++)if(!strcmp(d->objects[ball].actions[i].name,"fly_into_kitchen"))ok=1;
   if(ok)st->dynamic_object[ball]=1;
  }
 }else if(piano&&!strcmp(activity->id,"kit/football")){
  if(cur!=base&&action>=0){react_room(st,d,s,st->neighbor_room,base);st->active_object[base]=-1;}
  st->dynamic_object[base]=0;
 }else if(piano&&!strcmp(activity->id,"lir/score")){
  if(stage==PIANO_PLAY&&cur!=base&&xml_action(o,"play_piano_offkey")>=0){
   action=xml_action(o,"play_piano_offkey");react_room(st,d,s,st->neighbor_room,base);st->active_object[base]=-1;
  }
 }else if(bath&&!strcmp(activity->id,"toi/tub_empty")){
  int tub=object_id(d,"toi/tub");if(tub>=0&&cur==base&&xml_action(o,"give")>=0){st->active_object[base]=tub;st->bath_filled=1;}
 }else if(bath&&!strcmp(activity->id,"toi/shower")){
  int tub=object_id(d,"toi/tub_empty"),towel=object_id(d,"toi/towel");
  if(stage==BATH_SHOWER_SHOW&&tub>=0&&st->active_object[tub]>=0&&!strcmp(d->objects[st->active_object[tub]].id,"toi/tub_hair")&&xml_action(o,"show_hair")>=0){award_one(st,d,"toi/tub_hair");st->active_object[tub]=object_id(d,"toi/tub");action=xml_action(o,"show_hair");}
  if(stage==BATH_SHOWER_DRY&&towel>=0&&st->active_object[towel]>=0&&!strcmp(d->objects[st->active_object[towel]].id,"toi/dirtytowel")&&xml_action(o,"show_black")>=0){award_one(st,d,"toi/dirtytowel");st->active_object[towel]=-1;action=xml_action(o,"show_black");}
  if(stage==BATH_SHOWER_LEAVE&&tub>=0){st->active_object[tub]=-1;st->bath_filled=0;}
 }else if(mail&&!strcmp(activity->id,"anc/mailbox")){
  /* Source mailbox variant also opens/searches before the actual trap
     reaction. Do not consume the prepared object on enter/search. */
  if(cur!=base&&stage==MAIL_BOX_READ&&xml_action(o,"take_trap")>=0){
   action=xml_action(o,"take_trap");react_room(st,d,s,st->neighbor_room,base);
  }else if(cur!=base&&stage==MAIL_BOX_RETURN){action=-1;wait=0;}
  else if(cur!=base&&stage==MAIL_BOX_LEAVE){st->active_object[base]=-1;}
 }else if(!strcmp(activity->id,"kit/candlebox")&&cur!=base){st->pending_candle=1;st->active_object[base]=-1;action=xml_action(o,"take");}
 else if(!strcmp(activity->id,"kit/cake")&&st->pending_candle&&xml_action(o,"celebrate_boom")>=0){
  if(mail&&stage==MAIL_CAKE_PUT)action=xml_action(o,"put_tnt");
  else if(mail&&stage==MAIL_CAKE_LIGHT)action=xml_action(o,"light_tnt");
  else if(!mail||stage==MAIL_CAKE_CELEBRATE){
   award_one(st,d,"kit/candlebox_boom");st->pending_candle=0;action=xml_action(o,"celebrate_boom");wait=120;
  }
 }else if(!strcmp(d->id,"level_pie")&&!strcmp(activity->id,"toi/aftershave")&&cur!=base){
   if(stage==PIE_AFTERSHAVE){st->pending_aftershave=1;st->active_object[base]=-1;action=xml_action(o,"take");}
 }else if(!strcmp(d->id,"level_pie")&&!strcmp(activity->id,"toi/grease")&&cur!=base){
   if(stage==PIE_GREASE){st->pending_grease=1;st->active_object[base]=-1;action=xml_action(o,"take");}
 }else if(!strcmp(d->id,"level_pie")&&!strcmp(activity->id,"toi/basin")){
   if(st->pending_aftershave&&xml_action(o,"shave_glue")>=0){award_one(st,d,"toi/aftershave_glue");st->pending_aftershave=0;action=xml_action(o,"shave_glue");}
   if(st->pending_grease&&xml_action(o,"grow_hair")>=0){award_one(st,d,"toi/grease_exchanged");st->pending_grease=0;action=xml_action(o,"grow_hair");}
 }else if(!strcmp(d->id,"level_pie")&&!strcmp(activity->id,"kit/whippedcream")&&cur!=base){
   int actor=object_id(d,"neighbor");
   if(actor>=0&&xml_action(o,"put_cream")>=0&&xml_action(&d->objects[actor],"eat_foam")>=0){award_one(st,d,"kit/foamcream");st->active_object[base]=-1;action=xml_action(o,"put_cream");wait=120;}
 }else if(!strcmp(activity->id,"kit/beer")&&cur!=base){st->pending_laxative=1;st->active_object[base]=-1;action=xml_action(o,"take");}
 else if(sofa&&!strcmp(activity->id,"toi/toilet")){
  /* Source registered toilet actions remain separate. The live original
     normal route never enters here; this legacy conditional detour is
     enabled only by the already-drunk laxative. */
  int paper=object_id(d,"toi/paperbracket");int missing=paper>=0&&st->opened[paper]==2;
  if(stage==SOFA_TOILET_CLEAN&&cur!=base&&xml_action(o,"clean")>=0){
   action=xml_action(o,"clean");react_room(st,d,s,st->neighbor_room,base);st->active_object[base]=-1;
  }else if(stage==SOFA_TOILET_USE&&missing){action=xml_action(o,"shit_without_paper");}
  else if(stage==SOFA_TOILET_PAPER&&missing&&xml_action(o,"nopaper")>=0){
   award_one(st,d,"toiletpaper");action=xml_action(o,"nopaper");st->action_reaction=2;
  }else if(stage==SOFA_TOILET_LEAVE){st->pending_laxative=0;}
 }
 else{
  if(sofa&&!strcmp(activity->id,"lir/sofa")&&stage==SOFA_DRINK&&st->pending_laxative==1&&xml_action(o,"sit_beer")>=0){
   award_one(st,d,"kit/laxativebeer");st->pending_laxative=2;printf("NFH_LAXATIVE_DRINK frame=%d\n",st->frame);
  }
  if(cur!=base){
   int special=xml_action(o,"play_piano_offkey");if(special<0)special=xml_action(o,"eat_bathcandy");if(special<0)special=xml_action(o,"read_stickybook");if(special<0)special=xml_action(o,"make_foampudding");if(special<0)special=xml_action(o,"flash");if(special<0)special=xml_action(o,"potter_fast");if(special<0)special=xml_action(o,"sculpt");if(special<0)special=xml_action(o,"fall");if(special<0)special=xml_action(o,"repair");if(special<0)special=xml_action(o,"take_trap");if(special<0)special=xml_action(o,"clean");if(special>=0)action=special;
   if(action>=0){react_room(st,d,s,st->neighbor_room,base);
    if(!strcmp(d->id,"level_art")&&!strcmp(activity->id,"bal/picture_empty"))st->active_object[base]=object_id(d,"bal/picture");else st->active_object[base]=-1;wait=120;}

  }
 }
 if(action>=0){const NfhGpiAction*a=&o->actions[action];int t=nfh_runtime_source_action_frames(d,o,a);if(t>=0)wait=t;else if(atoi(a->time)>0)wait=atoi(a->time)*5;strncpy(st->last_action,a->name,NFH_GPI_NAME_MAX-1);
  if(st->gameplay_visuals){visual_action(&st->neighbor_visual,d,st->neighbor_room,base,1,o,a,wait,st->action_reaction?2:1);if(st->neighbor_visual.left)wait=st->neighbor_visual.total;}
 }
 else if(st->gameplay_visuals&&wait>0&&!st->npc_sleeping&&(strcmp(activity->id,"lir/sofa")||cur!=base)){
  int actor=object_id(d,"neighbor");const NfhGpiAction*aa=actor>=0&&activity->normal_action?find_action(&d->objects[actor],"neighbor",activity->normal_action):NULL;
  if(!st->action_reaction&&aa)visual_action(&st->neighbor_visual,d,st->neighbor_room,-1,1,&d->objects[actor],aa,wait,1);
  else {
   const char*fallback=st->action_reaction?"shout0":activity->normal_action&&action_time(d,"neighbor",activity->normal_action)?activity->normal_action:"use_mid";
   start_visual(&st->neighbor_visual,d,st->neighbor_room,base,1,fallback,"","",wait,st->action_reaction?2:1);
  }
  if(st->neighbor_visual.left)wait=st->neighbor_visual.total;
 }
 if(!strcmp(activity->id,"lir/sofa")&&cur==base&&(!st->gameplay_visuals||!st->neighbor_visual.left)){st->peep_anim=1;wait=800;}
 if(st->gameplay_visuals&&st->action_reaction==2&&(!st->neighbor_visual.left||!strcmp(st->neighbor_visual.actor,"use_mid")||!strcmp(st->neighbor_visual.actor,"use_low"))){start_visual(&st->neighbor_visual,d,st->neighbor_room,-1,1,"shout0","","",0,2);if(st->neighbor_visual.left>wait)wait=st->neighbor_visual.left;}
 if(pet_wait>wait)wait=pet_wait;
 st->action_reaction=0;
 st->peep_duration=st->peep_wait=wait;if(!phone_interrupt)routine_advance(st,d,count);
}
static int chase_neighbor(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){
 if(!st->gameplay_visuals||st->entry_active)return 0;
 if(st->chase_state==3){if(!st->neighbor_visual.left){st->phase=NFH_RT_CAUGHT;st->chase_state=0;}return 1;}
 int here=st->room==st->neighbor_room&&!st->player_door.left&&!st->neighbor_door.left;
 int dx=(int)(st->x-st->neighbor_x);
 if(!st->chase_state){
  if(!here||st->hidden||st->npc_sleeping||(st->neighbor_visual.priority>=2&&st->neighbor_visual.left))return 0;
  /* The supplied reference demo woody_check_caught uses same room,
     neither actor inside a door, Woody not hidden. No distance/facing reprieve. */
  st->chase_state=1;st->chase_timer=600;st->peep_wait=0;st->peep_anim=0;
  st->neighbor_facing=dx<0?-1:1;
  memset(&st->neighbor_visual,0,sizeof(st->neighbor_visual));
  start_registered_actor(&st->neighbor_visual,d,st->neighbor_room,1,"neighbor",dx<0?"discover3":"discover1",dx<0?"discover3":"discover1",4);
  if(!st->woody_stun){memset(&st->woody_visual,0,sizeof st->woody_visual);start_registered_actor(&st->woody_visual,d,st->room,0,"woody",dx<0?"fear3":"fear1",dx<0?"fear3":"fear1",4);}
  st->door_queued=NFH_RT_NONE;
  return 1;
 }
 if(st->chase_state==1){if(st->neighbor_visual.left)return 1;st->chase_state=2;}
 if(--st->chase_timer<=0||st->hidden){
  st->chase_state=0;st->chase_timer=0;
  if(!st->woody_stun&&st->woody_visual.priority>=4)memset(&st->woody_visual,0,sizeof st->woody_visual);
  start_registered_actor(&st->neighbor_visual,d,st->neighbor_room,1,"neighbor","search","search",3);return 1;
 }
 if(!here){if(st->room!=st->neighbor_room)npc_go_to(st,d,s,st->room);return 1;}
 if(abs(dx)>30){st->neighbor_facing=dx<0?-1:1;st->neighbor_x+=dx<0?-NFH_NPC_RUN_STEP:NFH_NPC_RUN_STEP;return 1;}
 st->chase_state=3;memset(&st->neighbor_visual,0,sizeof(st->neighbor_visual));
 start_registered_actor(&st->neighbor_visual,d,st->neighbor_room,1,"woody",dx<0?"kill3":"kill1",dx<0?"kill3":"kill1",4);
 return 1;
}
/* Floor near-object triggers belong to the actor's world position, not its chosen task.
 * A chasing neighbor walks on exactly the same floor as a routine neighbor. */
static int floor_reaction_before_chase(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){
 if(!st->gameplay_visuals||st->neighbor_door.left||st->chase_state==3||(st->neighbor_visual.left&&st->neighbor_visual.priority>=2&&st->chase_state!=1))return 0;
 for(int i=0;i<d->recipe_count;i++){
  if(!st->floor_placed[i]||!st->recipe_ready[i]||st->recipe_triggered[i]||!d->recipes[i].trick||recipe_room(d,s,i)!=st->neighbor_room)continue;
  for(int j=0;j<d->trigger_count;j++){
   const NfhGpiTrigger*t=&d->triggers[j];
   if(strcmp(t->actor,"neighbor")||strcmp(t->position,"nearobj")||strcmp(t->object,d->recipes[i].target))continue;
   NfhGpiPoint p;if(!nfh_runtime_find_hotspot(d,t->object,"neighbor",&p)&&!nfh_runtime_find_hotspot(d,t->object,"woody",&p))continue;
   /* Use the same source near-object range as react_room().
    A kill checks <=30px from Woody; 28px around a +25px trap hotspot
    let the kill win before a physically overlapping slip could trigger. */
   if(abs((int)st->neighbor_x-(p.x+st->floor_placed_x[i]))>55)continue;
   st->recipe_triggered[i]=1;count_trick(st,d,trick_for_target(d,d->recipes[i].target));
   st->chase_state=0;st->chase_timer=0;
   if(!st->woody_stun&&st->woody_visual.priority>=4)memset(&st->woody_visual,0,sizeof st->woody_visual);
   memset(&st->neighbor_visual,0,sizeof(st->neighbor_visual));
   start_visual(&st->neighbor_visual,d,st->neighbor_room,-1,1,st->neighbor_facing<0?"slip3":"slip1","","",0,3);
   st->action_reaction=0;
   return 1;
  }
 }
 return 0;
}
static void neighbor_step(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){if(!st->has_neighbor||st->phase!=NFH_RT_PLAYING)return;if(st->gameplay_visuals&&st->neighbor_visual.priority>=3&&st->neighbor_visual.left&&st->chase_state==0)return;
 if(floor_reaction_before_chase(st,d,s))return;
 if(chase_neighbor(st,d,s))return;
 if(neighbor_alarm(st,d,s))return;
 if(!strcmp(d->id,"level_DIY")){routine_neighbor_step(st,d,s,diy_routine,sizeof(diy_routine)/sizeof(*diy_routine));return;}
 if(!strcmp(d->id,"level_hunter")){routine_neighbor_step(st,d,s,hunter_routine,sizeof(hunter_routine)/sizeof(*hunter_routine));return;}
 if(!strcmp(d->id,"level_laundry")){routine_neighbor_step(st,d,s,laundry_routine,sizeof(laundry_routine)/sizeof(*laundry_routine));return;}
 if(!strcmp(d->id,"level_fitness")){routine_neighbor_step(st,d,s,fitness_routine,sizeof(fitness_routine)/sizeof(*fitness_routine));return;}
 if(!strcmp(d->id,"level_pig")){routine_neighbor_step(st,d,s,pig_routine,sizeof(pig_routine)/sizeof(*pig_routine));return;}
 if(!strcmp(d->id,"level_barbecue")){routine_neighbor_step(st,d,s,barbecue_routine,sizeof(barbecue_routine)/sizeof(*barbecue_routine));return;}
 if(!strcmp(d->id,"level_art")){routine_neighbor_step(st,d,s,art_routine,sizeof(art_routine)/sizeof(*art_routine));return;}
 if(!strcmp(d->id,"level_suntan")){routine_neighbor_step(st,d,s,suntan_routine,sizeof(suntan_routine)/sizeof(*suntan_routine));return;}
 if(!strcmp(d->id,"level_peep")){peep_neighbor_step(st,d,s);return;}
 if(!strcmp(d->id,"level_sofa")){routine_neighbor_step(st,d,s,sofa_routine,sizeof(sofa_routine)/sizeof(*sofa_routine));return;}
 if(!strcmp(d->id,"level_mail")){routine_neighbor_step(st,d,s,mail_routine,sizeof(mail_routine)/sizeof(*mail_routine));return;}
 if(!strcmp(d->id,"level_pie")){routine_neighbor_step(st,d,s,pie_routine,sizeof(pie_routine)/sizeof(*pie_routine));return;}
 if(!strcmp(d->id,"level_piano")){routine_neighbor_step(st,d,s,piano_routine,sizeof(piano_routine)/sizeof(*piano_routine));return;}
 if(!strcmp(d->id,"level_bath")){routine_neighbor_step(st,d,s,bath_routine,sizeof(bath_routine)/sizeof(*bath_routine));return;}if(st->neighbor_event_index<st->neighbor_event_count){NfhRuntimeNeighborEvent*e=&st->neighbor_events[st->neighbor_event_index];
 st->neighbor_intent=e->object;
 if(st->gameplay_visuals&&st->neighbor_visual.left>0)return;
 if(e->object<0){
  int ri=e->target;
  if(ri>=0&&ri<d->recipe_count&&st->floor_placed[ri]&&!st->recipe_triggered[ri]){
   NfhGpiPoint p;if(nfh_runtime_find_hotspot(d,d->recipes[ri].target,"neighbor",&p)||nfh_runtime_find_hotspot(d,d->recipes[ri].target,"woody",&p)){
    int x=st->floor_placed_x[ri]+p.x;
    if(npc_abs(st->neighbor_x-x)>NFH_NPC_WALK_STEP){st->neighbor_x+=st->neighbor_x<x?NFH_NPC_WALK_STEP:-NFH_NPC_WALK_STEP;return;}
    st->neighbor_x=x;react_room(st,d,s,st->neighbor_room,-1);
   }
  }
  st->neighbor_event_index++;if(st->neighbor_event_index>=st->neighbor_event_count){st->neighbor_event_count=0;st->neighbor_event_index=0;st->patrol_timer=240;}return;
 }int current=current_object(st,e->object);const NfhGpiObject*o=&d->objects[current];if(e->action<0||e->action>=o->action_count){st->neighbor_event_index++;return;}NfhGpiPoint p;if(!nfh_runtime_find_hotspot(d,o->id,"neighbor",&p)&&!nfh_runtime_find_hotspot(d,o->id,"woody",&p)){st->neighbor_event_index++;return;}if(npc_abs(st->neighbor_x-p.x)>NFH_NPC_WALK_STEP){st->neighbor_x+=(st->neighbor_x<p.x)?NFH_NPC_WALK_STEP:-NFH_NPC_WALK_STEP;return;}st->neighbor_x=(float)p.x;const NfhGpiAction*a=&o->actions[e->action];strncpy(st->last_action,a->name,NFH_GPI_NAME_MAX-1);int duration=nfh_runtime_source_action_frames(d,o,a);if(duration<0)duration=atoi(a->time)>0?atoi(a->time)*5:30;st->action_frames=duration;if(st->gameplay_visuals)visual_action(&st->neighbor_visual,d,st->neighbor_room,e->object,1,o,a,duration,1);react_room(st,d,s,st->neighbor_room,e->object);if(e->target>=0&&e->target<d->object_count)st->active_object[e->object]=e->target;st->neighbor_event_index++;if(st->neighbor_event_index>=st->neighbor_event_count){st->neighbor_event_count=0;st->neighbor_event_index=0;st->patrol_timer=240;}return;}if(st->patrol_timer>0){--st->patrol_timer;return;}const NfhPcRoom*r=&s->rooms[st->neighbor_room];int choice=neighbor_next_route(st,d,s);if(choice<0){st->neighbor_visit_mask=1u<<st->neighbor_room;choice=neighbor_next_route(st,d,s);}if(choice>=0){const NfhPcEntity*route=&r->neighbors[choice];int dest=room_by_id(s,route->name);
 if(st->gameplay_visuals){NfhGpiPoint hp;st->neighbor_intent=object_id(d,route->door_in);if(nfh_runtime_find_hotspot(d,route->door_in,"neighbor",&hp)&&npc_abs(st->neighbor_x-hp.x)>NFH_NPC_WALK_STEP){st->neighbor_x+=st->neighbor_x<hp.x?NFH_NPC_WALK_STEP:-NFH_NPC_WALK_STEP;floor_contact(st,d,s);return;}}
 if(st->animate_doors&&door_is_reserved(s,&st->player_door,route))return;
 if(dest>=0){NfhGpiPoint spawn;float x=s->rooms[dest].path_start.x;if(nfh_runtime_find_hotspot(d,route->door_out,"neighbor_out",&spawn)||nfh_runtime_find_hotspot(d,route->door_out,"neighbor",&spawn))x=spawn.x;st->neighbor_previous=st->neighbor_room;st->neighbor_room=dest;st->neighbor_visit_mask|=1u<<dest;st->neighbor_x=x;prepare_neighbor_events(st,d,s,dest);if(!st->neighbor_event_count)react_room(st,d,s,dest,-1);}}if(!st->neighbor_event_count)st->patrol_timer=240;}
/* The original demo starts Woody outside the house and walks him left
   under STATE_LEVEL_START, rather than requiring manual offscreen movement.
   Only the PSP front end opts into this; XML coordinates are unchanged. */
int nfh_runtime_start_entry(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){
 if(!st||!d||!s||strncmp(d->id,"level_",6)||st->room!=d->start_room||strcmp(s->rooms[st->room].id,"fro"))return 0;
 for(int i=0;i<s->rooms[st->room].neighbor_count;i++)if(!strcmp(s->rooms[st->room].neighbors[i].name,"anc")){
  st->entry_active=1;st->entry_elapsed=0;st->gameplay_start_frame=st->frame;return 1;
 }
 return 0;
}
int nfh_runtime_play_frames(const NfhEpisodeRuntime*st){
 return !st||st->entry_active?0:st->frame-st->gameplay_start_frame;
}
int nfh_runtime_time_left(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){
 if(!st->time_limit_on||d->time_source_ticks<=0)return -1;
 /* 12 source ticks/second is inferred from 3600 ticks = five minutes.
    At 60 gameplay frames/sec each source tick spans 5 rendered updates. */
 int left=d->time_source_ticks*5-nfh_runtime_play_frames(st);return left<0?0:left;
}
int nfh_runtime_init(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){if(!st||!d||!s||d->room_count!=s->room_count||d->start_room<0||d->start_room>=s->room_count)return 0;memset(st,0,sizeof(*st));for(int i=0;i<NFH_GPI_MAX_OBJECTS;i++)st->active_object[i]=-1;st->phase=NFH_RT_PLAYING;st->alarm_room=-1;st->pet_alarm_room=-1;st->pet_visual_room=-1;st->neighbor_facing=1;st->neighbor_intent=-1;st->room=d->start_room;st->x=d->start_position.x;st->route_hint=-1;st->target_hint=-1;st->neighbor_room=st->room;st->neighbor_previous=-1;st->neighbor_visit_mask=1u<<st->room;st->patrol_timer=240;for(int i=0;i<s->room_count;i++)if(strcmp(d->rooms[i].id,s->rooms[i].id))return 0;for(int r=0;r<s->room_count;r++)for(int a=0;a<s->rooms[r].actor_count;a++)if(!strcmp(s->rooms[r].actors[a].name,"neighbor")){st->has_neighbor=1;st->neighbor_room=r;st->neighbor_visit_mask=1u<<r;st->neighbor_x=s->rooms[r].actors[a].position.x;st->patrol_timer=240;}for(int i=0;i<d->trick_count;i++){int found=0;for(int j=0;j<d->recipe_count;j++)if(recipe_maps_trick(&d->recipes[j],d->tricks[i].name)){found=1;break;}if(!found)st->unsupported_tricks++;}for(int j=0;j<d->recipe_count;j++)if(d->recipes[j].trick&&!d->recipes[j].reachable)st->unsupported_tricks++;if(source_walk_tutorial(d))st->unsupported_tricks=0;activate_room_triggers(st,d,s);return 1;}
void nfh_runtime_step(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,NfhRuntimeInput in){if(!st||!d||!s)return;if(in==NFH_RT_CANCEL&&(st->phase==NFH_RT_WON||st->phase==NFH_RT_CAUGHT||st->phase==NFH_RT_BELOW_QUOTA)){int time_mode=st->time_limit_on;nfh_runtime_init(st,d,s);st->time_limit_on=time_mode;return;}if(in==NFH_RT_PAUSE&&(st->phase==NFH_RT_PLAYING||st->phase==NFH_RT_PAUSED)){st->phase=st->phase==NFH_RT_PAUSED?NFH_RT_PLAYING:NFH_RT_PAUSED;return;}if(st->phase!=NFH_RT_PLAYING)return;
 if(st->auto_finish_pending){++st->frame;if(st->frame-st->score_changed_frame>=96)st->phase=NFH_RT_WON;return;}
 const int entry_tick=st->entry_active;
 const float input_start_x=st->x;const int input_start_room=st->room;
 if(st->woody_visual.left>0)--st->woody_visual.left;
 if(st->neighbor_visual.left>0)--st->neighbor_visual.left;
 if(st->woody_stun>0){
  --st->woody_stun;
  if(!st->woody_stun&&!st->chase_state&&st->woody_visual.priority==4){
   /* A short repeated fear clip can outlive the source alarm by a few ticks.
      End pet-only fear at the alarm boundary; a real chase retains its lock. */
   memset(&st->woody_visual,0,sizeof st->woody_visual);
  }else if(!st->woody_visual.left&&st->woody_stun>0)start_visual(&st->woody_visual,d,st->room,-1,0,st->pet_visual_direction<0?"fear1_loop":"fear3_loop","","",st->woody_stun,4);
 }
 int chain_tick=st->pickup_stage||st->prank_pending;
 if(st->pickup_stage)pickup_advance(st,d);
 if(st->prank_pending){
  if(st->prank_room!=st->room||st->woody_stun||st->chase_state||st->woody_visual.priority>1)st->prank_pending=0;
  else if(st->woody_visual.left<=0){int clicked=st->prank_clicked,primary=st->prank_primary,roomarg=st->prank_room_arg;st->prank_pending=0;apply_recipes_now(st,d,clicked,roomarg?s->rooms[st->room].id:"",primary,1,st->prank_recipe);}
 }
 const int input_locked=st->gameplay_visuals&&!entry_tick&&(chain_tick||st->pickup_stage||st->prank_pending||st->woody_stun||st->woody_visual.left||st->chase_state);
 if(input_locked){in=NFH_RT_NONE;st->door_queued=NFH_RT_NONE;}
 /* Original demo locks Woody into fear immediately upon discovery.
    Keep that state while the neighbor finishes the catch approach. */
 if(st->gameplay_visuals&&(st->chase_state==1||st->chase_state==2)&&!st->woody_stun&&!st->woody_visual.left){
  start_visual(&st->woody_visual,d,st->room,-1,0,st->x<st->neighbor_x?"fear3_loop":"fear1_loop","","",0,4);
 }
 if(entry_tick){++st->entry_elapsed;in=st->room==d->start_room&&!st->player_door.left?NFH_RT_WALK_LEFT:NFH_RT_NONE;st->sneaking=0;}
 if(st->animate_doors){
  if(st->player_door.left>0){
   /* Contextual UP/DOWN must not become a queued reverse traversal on the
      destination side. A held vertical key is consumed until released. */
   if(in==NFH_RT_MOVE_UP||in==NFH_RT_MOVE_DOWN){st->door_vertical_guard=in;st->door_queued=NFH_RT_NONE;}
   else if(in==NFH_RT_NONE){st->door_vertical_guard=0;}
   else if(!st->door_pending_exit)st->door_queued=in;
   in=NFH_RT_NONE;--st->player_door.left;if(!st->player_door.left)activate_room_triggers(st,d,s);
  }else{
   if(st->door_vertical_guard){if((int)in==st->door_vertical_guard)in=NFH_RT_NONE;else st->door_vertical_guard=0;}
   if(st->door_queued!=NFH_RT_NONE){if(!input_locked&&in==NFH_RT_NONE)in=st->door_queued;st->door_queued=NFH_RT_NONE;}
  }
 }
 if(st->hidden && (in==NFH_RT_WALK_LEFT||in==NFH_RT_WALK_RIGHT||in==NFH_RT_MOVE_UP||in==NFH_RT_MOVE_DOWN)) in=NFH_RT_NONE;
  if(in==NFH_RT_WALK_LEFT||in==NFH_RT_WALK_RIGHT){
    int side=in==NFH_RT_WALK_LEFT?-1:1;
    if(directional_route(st,d,s,1,side)) in=NFH_RT_NONE;
    else in=side<0?NFH_RT_LEFT:NFH_RT_RIGHT;
  } else if(in==NFH_RT_MOVE_UP||in==NFH_RT_MOVE_DOWN){
    directional_route(st,d,s,0,in==NFH_RT_MOVE_UP?-1:1);
    in=NFH_RT_NONE;
  }
  if(in==NFH_RT_HIDE){
    if(st->hidden)st->hidden=0;
    else {
     int best=-1,bd=43;
     for(int i=0;i<d->object_count;i++){
      int dist=object_distance(st,d,s,i);
      if(dist<bd && object_has_flag(&d->objects[current_object(st,i)],"hideout")){best=i;bd=dist;}
     }
     if(best>=0)st->hidden=1;
    }
  } else if(in==NFH_RT_INSPECT && !st->hidden){
    int oi=-1,od=999;
    nearest_object(st,d,s,&oi,&od);
    if(oi>=0&&od<=42) {st->target_hint=oi;set_action(st,&d->objects[current_object(st,oi)]);}
  }
/* Square with inventory active: apply selected item to a nearby source object
   when its XML combination matches; otherwise attempt the room/floor recipe. */
if(in==NFH_RT_USE_ITEM&&st->inventory_count&&!st->hidden&&!strcmp(d->id,"level_hunter")&&!strcmp(st->inventory[st->selected_item].name,"dogwhistle")){
 for(int r=0;r<s->room_count;r++)if(pet_in_room(s,r)==35){if(st->gameplay_visuals){pet_begin_wake(st,d,s,r,35);woody_action(st,d,-1,NULL,"","whistle");}else{st->pet_alarm_room=r;st->pet_alarm_frames=175;st->pet_cooldown=415;st->alarm_room=r;st->alarm_search=0;st->peep_wait=0;}break;}
 in=NFH_RT_NONE;
}
if(in==NFH_RT_USE_ITEM&&st->inventory_count&&!st->hidden){
 int oi=-1,od=999;nearest_object(st,d,s,&oi,&od);
 if(st->target_hint>=0&&object_distance(st,d,s,st->target_hint)<=42){oi=st->target_hint;od=object_distance(st,d,s,oi);}
 int matched=0;
 if(oi>=0&&od<=42)for(int q=0;q<d->recipe_count;q++)if(recipe_matches(st,d,q,oi,"")){matched=1;break;}
 if(!matched&&st->target_hint<0){
  int best=43;for(int j=0;j<d->object_count;j++){int dist=object_distance(st,d,s,j);if(dist>=best)continue;
   for(int q=0;q<d->recipe_count;q++)if(recipe_matches(st,d,q,j,"")){oi=j;best=dist;matched=1;break;}
  }
 }
 if(matched)apply_recipes(st,d,oi,"",0);else apply_recipes(st,d,-1,s->rooms[st->room].id,0);
}
if(in==NFH_RT_FLOOR&&st->inventory_count&&!st->hidden)apply_recipes(st,d,-1,s->rooms[st->room].id,0);
if(in==NFH_RT_LEFT){st->x=woody_next_x(st->x,-1,st->sneaking);st->target_hint=-1;st->route_hint=-1;}if(in==NFH_RT_RIGHT){st->x=woody_next_x(st->x,1,st->sneaking);st->target_hint=-1;st->route_hint=-1;}const NfhPcRoom*r=&s->rooms[st->room];float lo=r->path_start.x<r->path_end.x?r->path_start.x:r->path_end.x,hi=r->path_start.x>r->path_end.x?r->path_start.x:r->path_end.x;if(st->x<lo)st->x=lo;if(st->x>hi)st->x=hi;if(in==NFH_RT_NEXT_ITEM&&st->inventory_count)st->selected_item=(st->selected_item+1)%st->inventory_count;if(in==NFH_RT_PREV_ITEM&&st->inventory_count)st->selected_item=(st->selected_item+st->inventory_count-1)%st->inventory_count;if(in==NFH_RT_TARGET_NEXT)cycle_target(st,d,s,1);if(in==NFH_RT_TARGET_PREV)cycle_target(st,d,s,-1);
 if(in==NFH_RT_ROUTE_NEXT||in==NFH_RT_ROUTE_PREV){cycle_route(st,d,s,in==NFH_RT_ROUTE_NEXT?1:-1);}
 if(in==NFH_RT_INTERACT||in==NFH_RT_PRIMARY){int primary=in==NFH_RT_PRIMARY;int oi=-1,od=999,ri=-1,rd=999;nearest_object(st,d,s,&oi,&od);nearest_route(st,d,s,&ri,&rd);if(st->target_hint>=0&&object_distance(st,d,s,st->target_hint)<=42){oi=st->target_hint;od=object_distance(st,d,s,oi);}int explicit_route=st->route_hint>=0&&route_distance(st,d,s,st->route_hint)<=42;if(explicit_route){ri=st->route_hint;rd=route_distance(st,d,s,ri);}if(!(primary&&st->hidden)&&ri>=0&&rd<=42&&(explicit_route||oi<0||(st->target_hint<0&&rd<od))){route_player(st,d,s,ri);}else if(oi>=0&&od<=42){int effective=current_object(st,oi);NfhGpiObject*o=&((NfhGameplayEpisode*)d)->objects[effective];if(st->hidden&&primary){}else if(object_has_flag(o,"hideout")){if(!primary)st->hidden=!st->hidden;}else if(o->content_count&&st->opened[oi]<2){pickup_begin(st,d,oi,effective);}else if(!primary||primary_object_action(st,d,oi,s->rooms[st->room].id)){set_action(st,o);apply_recipes(st,d,oi,s->rooms[st->room].id,primary);}}else if(!primary&&st->inventory_count){for(int ri2=0;ri2<d->recipe_count;ri2++){const NfhGpiRecipe*rec=&d->recipes[ri2];int room_condition=0,item_ok=0;for(int j=0;j<rec->ingredient_count;j++){if(!strcmp(rec->ingredients[j].name,s->rooms[st->room].id))room_condition=1;if(nfh_runtime_item_count(st,rec->ingredients[j].name)>0)item_ok=1;}if(room_condition&&item_ok){apply_recipes(st,d,-1,s->rooms[st->room].id,0);break;}}}}
 /* Held movement against a wall is not noise: original wake is based on movement, not a key press. */
 int moved_in_room=st->room==input_start_room&&!st->player_door.left&&st->x!=input_start_x;
 pet_noise(st,d,s,moved_in_room||in==NFH_RT_INTERACT||in==NFH_RT_PRIMARY||in==NFH_RT_USE_ITEM||in==NFH_RT_FLOOR);
 if(!st->player_door.left)walk_tutorial_step(st,d,s);
 if(st->action_frames>0) --st->action_frames;
 ++st->frame;
 int door_nr=st->neighbor_room;float door_nx=st->neighbor_x;
 /* Original intro activates the neighbor 154 ticks after auto entry begins. */
 if(!entry_tick||st->entry_elapsed>=154){if(st->neighbor_door.left>0)--st->neighbor_door.left;else {neighbor_step(st,d,s);if(st->animate_doors&&st->neighbor_room!=door_nr){int r=door_route_for(d,s,door_nr,st->neighbor_room,door_nx);begin_door(&st->neighbor_door,d,s,door_nr,st->neighbor_room,r,1);}if(st->neighbor_room==door_nr&&st->neighbor_x!=door_nx)st->neighbor_facing=st->neighbor_x>door_nx?1:-1;}}
 if(entry_tick){if(st->room!=d->start_room&&!st->player_door.left){st->entry_active=0;st->gameplay_start_frame=st->frame;st->door_queued=NFH_RT_NONE;}return;}
 if(st->door_pending_exit&&!st->player_door.left){st->door_pending_exit=0;st->phase=st->score>=d->min_quota?NFH_RT_WON:NFH_RT_BELOW_QUOTA;return;}
 if(st->npc_sleeping&&st->room==st->neighbor_room&&!st->hidden&&!st->sneaking&&(in==NFH_RT_LEFT||in==NFH_RT_RIGHT||in==NFH_RT_INTERACT||in==NFH_RT_PRIMARY||in==NFH_RT_USE_ITEM||in==NFH_RT_FLOOR)){if(st->gameplay_visuals&&!strcmp(d->id,"level_pig"))clear_pig_sleep(st,d);else {st->npc_sleeping=0;st->peep_wait=0;}if(st->gameplay_visuals){st->chase_state=2;st->chase_timer=600;}else st->phase=NFH_RT_CAUGHT;}
 if(st->phase==NFH_RT_PLAYING){anger_step(st,d);if(st->gameplay_visuals)complete_check(st,d);}
 if(!st->gameplay_visuals&&st->has_neighbor&&!st->npc_sleeping&&!st->hidden&&!st->player_door.left&&!st->neighbor_door.left&&st->room==st->neighbor_room&&abs((int)(st->x-st->neighbor_x))<55)st->phase=NFH_RT_CAUGHT;
 if(st->phase==NFH_RT_PLAYING&&nfh_runtime_time_left(st,d)==0){
   st->phase=st->score>=d->min_quota?NFH_RT_WON:NFH_RT_BELOW_QUOTA;st->result_by_timer=1;
 }
}

/* collect_contents takes every available entry at once. Mirror item_add's
   capacity check without touching inventory or opened[] while painting. */
static int prompt_pickups(const NfhEpisodeRuntime*st,const NfhGpiObject*o,NfhContextPrompt*p){
 int slots=st->inventory_count; p->pickup_count=0;
 for(int i=0;i<o->content_count&&i<NFH_GPI_MAX_CONTENTS;i++){
  const NfhGpiContent*c=&o->contents[i];
  if(c->count<=0)continue;
  int exists=nfh_runtime_item_count(st,c->name)>0;
  for(int j=0;j<p->pickup_count;j++)if(!strcmp(p->pickup[j]->name,c->name))exists=1;
  if(!exists){if(slots>=NFH_RT_MAX_ITEMS)continue;++slots;}
  p->pickup[p->pickup_count++]=c;
 }
 return p->pickup_count;
}
/* Match the input resolver first, then only name a selected inventory item
   if it participates in an executable recipe at that exact target. */
static int prompt_selected_recipe(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int clicked,const char*room_id){
 if(st->selected_item<0||st->selected_item>=st->inventory_count)return 0;
 const char*selected=st->inventory[st->selected_item].name;
 int current=current_object(st,clicked);
 for(int q=0;q<d->recipe_count;q++)if(recipe_matches(st,d,q,clicked,room_id)){
  const NfhGpiRecipe*rec=&d->recipes[q];
  for(int j=0;j<rec->ingredient_count;j++){
   const char*id=rec->ingredients[j].name;
   if(strcmp(id,selected))continue;
   if((current>=0&&!strcmp(id,d->objects[current].id))||!strcmp(id,room_id))continue;
   if(nfh_runtime_item_count(st,id)>0)return 1;
  }
 }
 return 0;
}
int nfh_runtime_prompts(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int inv,NfhContextPrompt out[3]){
 if(!st||!d||!s||!out||st->entry_active||st->player_door.left||st->pickup_stage||st->prank_pending||st->auto_finish_pending||st->phase!=NFH_RT_PLAYING||st->room<0||st->room>=s->room_count)return 0;
 int n=0,oi=-1,od=999,ri=-1,rd=999;
 nearest_object(st,d,s,&oi,&od);nearest_route(st,d,s,&ri,&rd);
 const int inspect=oi, inspect_dist=od;
 const NfhPcRoom*r=&s->rooms[st->room];
 if(st->hidden){out[n++]=(NfhContextPrompt){.button=1,.action=NFH_CTX_LEAVE,.target=NULL};return n;}
 if(st->target_hint>=0&&object_distance(st,d,s,st->target_hint)<=42){oi=st->target_hint;od=object_distance(st,d,s,oi);}
 int explicit_route=st->route_hint>=0&&route_distance(st,d,s,st->route_hint)<=42;
 if(explicit_route){ri=st->route_hint;rd=route_distance(st,d,s,ri);}
 int hide=-1,hd=43;
 for(int i=0;i<d->object_count;i++){int dist=object_distance(st,d,s,i);if(dist<hd&&object_has_flag(&d->objects[current_object(st,i)],"hideout")){hide=i;hd=dist;}}
 if(ri>=0&&rd<=42&&(explicit_route||oi<0||(st->target_hint<0&&rd<od))){
   if(!st->animate_doors||!door_is_reserved(s,&st->neighbor_door,&r->neighbors[ri]))out[n++]=(NfhContextPrompt){.button=0,.action=NFH_CTX_DOOR,.target=r->neighbors[ri].door_in};
 }else if(oi>=0&&od<=42){
   const NfhGpiObject*o=&d->objects[current_object(st,oi)];
   if(primary_object_action(st,d,oi,r->id)){
     int act=NFH_CTX_USE;
     if(o->content_count&&st->opened[oi]<2)act=NFH_CTX_TAKE;
     else if(o->stdaction_count&&!strcmp(o->stdactions[0],"use"))act=NFH_CTX_USE;
     else if(o->stdaction_count&&!strcmp(o->stdactions[0],"open"))act=NFH_CTX_OPEN;
     if(o->stdaction_count||o->action_count||o->content_count){
       NfhContextPrompt p={.button=0,.action=act,.target=o->id};
       if(act!=NFH_CTX_TAKE||prompt_pickups(st,o,&p))out[n++]=p;
     }
   }
 }
 if(hide>=0)out[n++]=(NfhContextPrompt){.button=1,.action=NFH_CTX_HIDE,.target=d->objects[current_object(st,hide)].id};
 if(!inv){if(inspect>=0&&inspect_dist<=42)out[n++]=(NfhContextPrompt){.button=2,.action=NFH_CTX_LOOK,.target=d->objects[current_object(st,inspect)].id};}
 else if(st->inventory_count&&st->selected_item>=0&&st->selected_item<st->inventory_count){
   int matched=0;
   if(!strcmp(d->id,"level_hunter")&&!strcmp(st->inventory[st->selected_item].name,"dogwhistle")){out[n++]=(NfhContextPrompt){.button=2,.action=NFH_CTX_USE_ITEM,.item=st->inventory[st->selected_item].name};return n;}
   if(oi>=0&&od<=42)for(int q=0;q<d->recipe_count;q++)if(recipe_matches(st,d,q,oi,"")){matched=1;break;}
   if(!matched&&st->target_hint<0){int best=43;for(int j=0;j<d->object_count;j++){int dist=object_distance(st,d,s,j);if(dist>=best)continue;for(int q=0;q<d->recipe_count;q++)if(recipe_matches(st,d,q,j,"")){oi=j;best=dist;matched=1;break;}}}
   if(matched && prompt_selected_recipe(st,d,oi,""))out[n++]=(NfhContextPrompt){.button=2,.action=NFH_CTX_USE_ITEM,.target=d->objects[current_object(st,oi)].id,.item=st->inventory[st->selected_item].name};
   else if(!matched && prompt_selected_recipe(st,d,-1,r->id))out[n++]=(NfhContextPrompt){.button=2,.action=NFH_CTX_USE_ITEM,.target=r->id,.item=st->inventory[st->selected_item].name,.use_floor=1};
 }
 return n;
}
