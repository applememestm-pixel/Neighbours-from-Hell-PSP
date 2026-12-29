#include "episode_runtime.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "../../../action_timing_v41.h"
static int action_time(const NfhGameplayEpisode*d,const char*object,const char*name){
 if(!name||!name[0]||!strcmp(name,"inv")||!strcmp(name,"ms"))return 0;
 int fallback=0;
 for(unsigned i=0;i<sizeof(action_timings_v41)/sizeof(*action_timings_v41);i++){const NfhActionTiming*a=&action_timings_v41[i];if(strcmp(a->object,object)||strcmp(a->name,name))continue;if(!strcmp(a->episode,d->id))return (int)a->n*5;if(!strcmp(a->episode,"generic"))fallback=(int)a->n*5;}
 return fallback;
}
static void start_visual(NfhActorVisual*v,const NfhGameplayEpisode*d,int room,int base,int npc,const char*actor,const char*object,const char*object_anim,int duration,int priority){
 if(v->left>0&&v->priority>priority)return;
 const char*who=npc?"neighbor":"woody";
 int a=action_time(d,who,actor),b=action_time(d,object?object:"",object_anim);
 if(!a&&!b)return;
 memset(v,0,sizeof(*v));v->room=room;v->base=base;v->priority=priority;
 if(a||(!strcmp(actor?actor:"","inv")&&b))snprintf(v->actor,sizeof(v->actor),"%s",actor);
 if(b){snprintf(v->object,sizeof(v->object),"%s",object);snprintf(v->object_anim,sizeof(v->object_anim),"%s",object_anim);}
 int native=a>b?a:b;v->total=v->left=duration>native?duration:native;
 // No long frozen input due to source action time; the clip is the native duration.
 if(!npc&&v->total>native)v->total=v->left=native;
}
static void visual_action(NfhActorVisual*v,const NfhGameplayEpisode*d,int room,int base,int npc,const NfhGpiObject*o,const NfhGpiAction*a,int duration,int priority){
 if(!a)return;
 const char*obj=o->gfx[0]?o->gfx:o->id;
 if(!action_time(d,obj,a->object_anim))obj=o->id;
 start_visual(v,d,room,base,npc,a->actor_anim,obj,a->object_anim,duration,priority);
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
  st->trick_done[0]=1;st->score=d->tricks[0].quota[0];st->phase=NFH_RT_WON;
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
static void cycle_route(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int direction){const NfhPcRoom*r=&s->rooms[st->room];if(!r->neighbor_count)return;int selected=st->route_hint;if(selected<0||selected>=r->neighbor_count||route_distance(st,d,s,selected)>24){int distance=999;nearest_route(st,d,s,&selected,&distance);if(selected<0||distance>24)return;st->route_hint=selected;return;}for(int step=1;step<=r->neighbor_count;step++){int next=(selected+direction*step)%r->neighbor_count;if(next<0)next+=r->neighbor_count;if(route_distance(st,d,s,next)<=24){st->route_hint=next;return;}}}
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
 float next=st->x+direction*(st->sneaking?2.0f:4.0f);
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
 if(best>=0){
  if(!horizontal&&distance>8)st->x+=(st->x<best_x?1.0f:-1.0f)*(st->sneaking?2.0f:4.0f);
  else route_player(st,d,s,best);
  return 1;
 }
 return 0;
}
static int object_has_flag(const NfhGpiObject*o,const char*flag){for(int i=0;i<o->flag_count;i++)if(!strcmp(o->flags[i],flag))return 1;return 0;}
static int target_ready(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const char*name){for(int i=0;i<d->recipe_count;i++)if(st->recipe_ready[i]&&!strcmp(d->recipes[i].target,name))return 1;return 0;}
static int current_object(const NfhEpisodeRuntime*st,int oi){if(oi<0)return -1;return st->active_object[oi]>=0?st->active_object[oi]:oi;}
static int recipe_matches(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int ri,int clicked,const char*room_id){const NfhGpiRecipe*r=&d->recipes[ri];if(r->wrong||!r->reachable||st->recipe_ready[ri])return 0;int object_used=0,selected_used=0,needs_item=0;int current=current_object(st,clicked);for(int i=0;i<r->ingredient_count;i++){const NfhGpiIngredient*x=&r->ingredients[i];if(current>=0&&!strcmp(x->name,d->objects[current].id)){object_used=1;continue;}if(!strcmp(x->name,room_id)){object_used=1;continue;}if(target_ready(st,d,x->name)){object_used=1;continue;}if(nfh_runtime_item_count(st,x->name)>0){needs_item=1;if(st->inventory_count&&!strcmp(x->name,st->inventory[st->selected_item].name))selected_used=1;continue;}return 0;}return object_used&&(!needs_item||selected_used);}
/* Primary button cannot silently consume an inventory item. */
static int primary_recipe_matches(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int ri,int clicked,const char*room_id){
 if(!recipe_matches(st,d,ri,clicked,room_id))return 0;
 int current=current_object(st,clicked);const NfhGpiRecipe*r=&d->recipes[ri];
 for(int i=0;i<r->ingredient_count;i++){
  const char*id=r->ingredients[i].name;
  if((current>=0&&!strcmp(id,d->objects[current].id))||!strcmp(id,room_id)||target_ready(st,d,id))continue;
  if(nfh_runtime_item_count(st,id)>0)return 0;
 }
 return 1;
}
static int primary_object_action(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int oi,const char*room_id){
 if(oi<0)return 0;
 const NfhGpiObject*o=&d->objects[current_object(st,oi)];
 if(object_has_flag(o,"hideout"))return 0;
 if(o->content_count&&st->opened[oi]<2)return 1;
 for(int i=0;i<o->stdaction_count;i++)if(!strcmp(o->stdactions[i],"use")||!strcmp(o->stdactions[i],"open")||!strcmp(o->stdactions[i],"take"))return 1;
 for(int r=0;r<d->recipe_count;r++)if(primary_recipe_matches(st,d,r,oi,room_id))return 1;
 return 0;
}
static void apply_recipes(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int clicked,const char*room_id,int primary_only){
 /* Game XML defines reversible valve-object states. Perform exactly one
    declared transition per controller interaction, rather than chaining both. */
 if(!strcmp(d->id,"level_DIY")&&clicked>=0){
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
 int changed;do{changed=0;int current=current_object(st,clicked);for(int ri=0;ri<d->recipe_count;ri++)if((primary_only?primary_recipe_matches(st,d,ri,clicked,room_id):recipe_matches(st,d,ri,clicked,room_id))){const NfhGpiRecipe*r=&d->recipes[ri];st->recipe_ready[ri]=1;changed=1;
  if(st->gameplay_visuals){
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
 for(int i=0;i<r->ingredient_count;i++)if(!strcmp(r->ingredients[i].name,room_id)&&strchr(r->target,'/')){
  st->floor_placed[ri]=1;st->floor_placed_x[ri]=(int)st->x;break;
 }for(int i=0;i<r->ingredient_count;i++){const NfhGpiIngredient*x=&r->ingredients[i];if(x->remove&&nfh_runtime_item_count(st,x->name)>0)item_remove(st,x->name,1);if(x->remove&&clicked>=0&&current>=0&&!strcmp(x->name,d->objects[current].id))st->used[clicked]=1;}if(clicked>=0&&strchr(r->target,'/')){int target=nfh_gameplay_find_object(d,r->target);if(target>=0)st->active_object[clicked]=target;
  if(!strcmp(d->id,"level_DIY")&&!strcmp(r->target,"bas/water")){int outlet=object_id(d,"bas/outlet_no_water");if(outlet>=0)st->active_object[outlet]=object_id(d,"bas/outlet");}
 }if(!strchr(r->target,'/'))item_add(st,r->target,1);current=current_object(st,clicked);}}while(changed);}
static void collect_contents(NfhEpisodeRuntime*st,const NfhGpiObject*o,int oi){for(int i=0;i<o->content_count;i++){if(item_add(st,o->contents[i].name,o->contents[i].count))st->opened[oi]=2;}}
static void set_action(NfhEpisodeRuntime*st,const NfhGpiObject*o){if(o->stdaction_count){strncpy(st->last_action,o->stdactions[0],NFH_GPI_NAME_MAX-1);st->action_frames=30;}for(int i=0;i<o->action_count;i++)if(!strcmp(o->actions[i].actor,"woody")){strncpy(st->last_action,o->actions[i].name,NFH_GPI_NAME_MAX-1);int n=atoi(o->actions[i].time);st->action_frames=n>0?n*60:30;return;}}
static int recipe_room(const NfhGameplayEpisode*d,const NfhPcScene*s,int ri){int room=named_room(s,d->recipes[ri].target);if(room>=0)return room;for(int j=0;j<d->recipes[ri].ingredient_count;j++){room=named_room(s,d->recipes[ri].ingredients[j].name);if(room>=0)return room;}return -1;}
static void complete_check(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){if(strncmp(d->id,"tutorial_",9)||st->unsupported_tricks)return;if(st->gameplay_visuals&&st->neighbor_visual.left>0&&st->neighbor_visual.priority>=2)return;for(int i=0;i<d->trick_count;i++)if(!st->trick_done[i])return;st->phase=NFH_RT_WON;}
static int same_actor_hotspot(const NfhGameplayEpisode*d,const char*a,const char*b){NfhGpiPoint x,y;if(!nfh_runtime_find_hotspot(d,a,"neighbor",&x)&&!nfh_runtime_find_hotspot(d,a,"woody",&x))return 0;if(!nfh_runtime_find_hotspot(d,b,"neighbor",&y)&&!nfh_runtime_find_hotspot(d,b,"woody",&y))return 0;return x.x==y.x&&x.y==y.y;}
static int neighbor_action_index(const NfhGpiObject*o){for(int i=0;i<o->action_count;i++)if(!strcmp(o->actions[i].actor,"neighbor")&&strcmp(o->actions[i].name,"enter")&&strcmp(o->actions[i].name,"leave"))return i;return -1;}
static int action_state_score(const char*action,const char*state){const char*s=strchr(state,'/');if(!s)return 0;s++;int score=0;char token[64];size_t n=0;for(const char*p=action;*p;p++){if(*p=='_'){if(n){token[n]=0;if(strstr(s,token))score+=3;n=0;}}else if(n+1<sizeof(token))token[n++]=*p;}if(n){token[n]=0;if(strstr(s,token))score+=3;}return score;}
static int neighbor_state_candidate(const NfhGameplayEpisode*d,const char*room,const NfhGpiObject*current,int action){int best=-1,best_score=-1;for(int ri=0;ri<d->recipe_count;ri++){const NfhGpiRecipe*r=&d->recipes[ri];if(r->wrong||!r->reachable||!r->trick)continue;for(int j=0;j<r->ingredient_count;j++){const char*name=r->ingredients[j].name;if(!strchr(name,'/'))continue;int oi=nfh_gameplay_find_object(d,name);size_t room_len=strlen(room);if(oi<0||strncmp(name,room,room_len)||name[room_len]!='/')continue;if(!same_actor_hotspot(d,current->id,name))continue;int score=action_state_score(current->actions[action].name,name);if(score>best_score){best=oi;best_score=score;}}}return best;}
/* Match the demo's 12 Hz anger logic: 53 logic ticks of hold, then
 * -0.36 per logic tick. A trick while already angry starts the UI counter;
 * at 130 render frames the original adds exactly +3. Freeze with gameplay. */
static void count_trick(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int trick){
 if(trick<0||trick>=d->trick_count||st->trick_done[trick])return;
 st->trick_done[trick]=1;st->score+=d->tricks[trick].quota[0];
 if(!strncmp(d->id,"level_",6)){if(st->angry>0)st->breakdown_frames=130;st->angry=100.0f;st->angry_cooldown=53;}
}
static void anger_step(NfhEpisodeRuntime*st){
 if(++st->angry_logic==5){st->angry_logic=0;
  if(st->angry_cooldown>0)--st->angry_cooldown;else if(st->angry>0){st->angry-=0.36f;if(st->angry<0)st->angry=0;}
 }
 if(st->breakdown_frames>0&&!--st->breakdown_frames){++st->breakdowns;st->score+=3;}
}
static void react_room(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int room,int event_object){for(int i=0;i<d->recipe_count;i++){if(!st->recipe_ready[i]||st->recipe_triggered[i]||!d->recipes[i].trick)continue;int target_room=recipe_room(d,s,i);if(target_room>=0&&target_room!=room)continue;int has_trigger=0,permitted=0;for(int j=0;j<d->trigger_count;j++){const NfhGpiTrigger*t=&d->triggers[j];if(strcmp(t->object,d->recipes[i].target))continue;has_trigger=1;if(t->actor[0]&&strcmp(t->actor,"neighbor"))continue;if(!strcmp(t->position,"room")){permitted=1;continue;}if(!strcmp(t->position,"nearobj")){NfhGpiPoint p;if((nfh_runtime_find_hotspot(d,t->object,"neighbor",&p)||nfh_runtime_find_hotspot(d,t->object,"woody",&p))&&abs((int)st->neighbor_x-(p.x+(st->floor_placed[i]?st->floor_placed_x[i]:0)))<=55)permitted=1;}}
  if(!has_trigger){int target=nfh_gameplay_find_object(d,d->recipes[i].target);if(event_object==-1||(event_object>=0&&target>=0&&current_object(st,event_object)==target))permitted=1;}
  if(st->floor_placed[i]&&event_object!=-2&&event_object!=-1)continue;
  if(!permitted) continue;
  st->recipe_triggered[i]=1;int trick=trick_for_target(d,d->recipes[i].target);count_trick(st,d,trick);
  if(st->gameplay_visuals){
   if(st->floor_placed[i]){
    st->neighbor_x=(float)st->floor_placed_x[i];
    start_visual(&st->neighbor_visual,d,st->neighbor_room,-1,1,st->neighbor_facing<0?"slip3":"slip1","","",0,3);
    st->action_reaction=1;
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
 int dx=hp.x-(int)st->neighbor_x;if(abs(dx)>3){st->neighbor_x+=dx<0?-3:3;return;}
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
   if(st->gameplay_visuals){const NfhGpiObject*o=&d->objects[effective];const NfhGpiAction*a=find_action(o,"neighbor",k==MICROWAVE?"clean":"repair");if(a)visual_action(&st->neighbor_visual,d,st->neighbor_room,base,1,o,a,st->peep_wait,2);else start_visual(&st->neighbor_visual,d,st->neighbor_room,base,1,"shout0","","",0,2);st->action_reaction=0;}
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
static const NfhActivity sofa_routine[]={
 {"lir/sofa","sit_remo",800},{"kit/microwave",NULL,0},{"kit/beer","take",60},
 {"lir/tv",NULL,0},{"lir/sofa","sit_beer",480},{"toi/toilet","shit_with_paper",180}
};
static const NfhActivity mail_routine[]={
 {"kit/microwave",NULL,0},{"kit/candlebox","take",60},{"kit/cake","celebrate",680},
 {"anc/mum",NULL,0},{"anc/mailbox","search_mailbox",480},{"toi/toilet",NULL,100}
};
static const NfhActivity pie_routine[]={
 {"kit/microwave","cook",945},{"kit/whippedcream","put_cream",90},{"toi/aftershave","take",120},
 {"toi/grease","take",120},{"toi/basin","shave",180},{"toi/toilet",NULL,100},{"anc/mum",NULL,0}
};
/* Reconstructed routines from original XML object action chains, plus briefing.
   Piano football becomes available only after window reaction (fly_into_kitchen).
   Phone house trigger interrupts the active activity and resumes it after answering.
   Bath starts filling from the described tub_empty/give then returns after book/candy/pudding. */
static const NfhActivity piano_routine[]={
 {"lir/score","play_piano_normally",355},{"kit/window","shout",480},
 {"kit/football","kick",100},{"kit/microwave",NULL,0},{"anc/flower","sniff",100},
 {"anc/mum",NULL,0},{"toi/toilet",NULL,80}
};
static const NfhActivity bath_routine[]={
 {"toi/tub_empty","give",15},{"lir/book","read_book",565},{"lir/candy","eat_candy",120},
 {"kit/milkbottle","make_pudding",450},{"kit/microwave",NULL,0},{"anc/mum",NULL,0},
 {"toi/toilet",NULL,100},{"toi/shower","take_towel",240}
};
static const NfhActivity art_routine[]={
 {"bed/camera","flash",480},{"bal/picture_empty","paint_nonsense",235},{"bal/dove_free",NULL,30},
 {"lir/footstool","sculpt",420},{"kit/stool",NULL,30},{"kit/potterswheel","potter",420}
};
static const NfhActivity suntan_routine[]={
 {"toi/toothbrushset","brush_teeth",240},{"kit/coffeebox","make_coffee",235},
 {"bal/ewer",NULL,60},{"anc/flower","water",100},{"bal/foldingchair","sunbath",700}
};
/* Original Pig and BBQ object actions define these causal sequences.
   HAL routine order is reconstructed; source action time retained when numeric. */
static const NfhActivity pig_routine[]={
 {"kit/cookiebox","take",360},{"chili","give",150},{"kit/babybottle","take",120},
 {"anc/pig","feed",180},{"bed/teeth_empty","give",60},{"bed/bed","sleep",1495},
 {"bed/alarmclock","ring",90},{"bed/teeth_empty","take",150}
};
static const NfhActivity barbecue_routine[]={
 {"kit/meatbowl","take",480},{"bal/beer","take",90},{"bal/barbecue","pour_beer",350},
 {"bed/extinguisher","take",100},{"bal/barbecue","extinguish",120},
 {"bal/spray","spray",100},{"bal/plant","fight",120},{"lir/table","eat",400},{"lir/wine","drink",180}
};
static const NfhActivity laundry_routine[]={
 {"bas/washingmachine","wash",295},{"bas/tumbledrier","dry",145},{"bas/outlet",NULL,80},
 {"bal/noclothes","putclothes",90},{"wor/fishfood","take",80},{"wor/aquarium","feed",450},
 {"bal/noclothes","take",100},{"bed/ironingboard","give",80},{"kit/detergent","take",160},
 {"lir/vacuum","take",80},{"lir/carpet","vacuum",450},{"bed/ironingboard","iron",355}
};
static const NfhActivity fitness_routine[]={
 {"wor/aquarium","feed",400},{"wor/book","take",80},{"lir/mat","make_yoga",350},
 {"anc/skippingrope","take",235},{"bas/outlet",NULL,80},{"bas/expander","train",300},
 {"bas/barbell","use_barbell",300},{"kit/mixer","mix",115},{"lir/hometrainer","train",235},
 {"bed/trampoline","jump",355}
};
static const NfhActivity diy_routine[]={
 {"lir/stoolkit","build",260},{"lir/pieces","assemble",140},{"anc/fuse","get_fuse",150},
 {"wor/ladder","drill",400},{"bal/anglegrinder","grind",300},{"bas/valve_on","switch_off",100},
 {"toi/basin_flooded","repair",300},{"bas/heatvalve_off","switch_on",140},{"kit/heater","vent",350},
 {"bas/outlet_no_water",NULL,200}
};
static const NfhActivity hunter_routine[]={
 {"lir/records","search_record",115},{"lir/lockedphono","open",70},{"lir/tabacbox","take",180},
 {"kit/polish","take",100},{"wor/cups","polish",355},{"bed/hat","take",150},
 {"bed/medalbox","take",140},{"bal/woodhorn","take",300},{"bas/gun","take",260},
 {"bas/outlet",NULL,80},{"lir/lockedphono","put_record",400}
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
 int before=st->score;
 for(int i=0;i<d->recipe_count;i++)if(st->floor_placed[i]&&st->recipe_ready[i]&&!st->recipe_triggered[i]&&recipe_room(d,s,i)==st->neighbor_room){
  const char*target=d->recipes[i].target;int found=0;for(int k=0;k<d->trigger_count;k++)
   if(!strcmp(d->triggers[k].object,target)&&!strcmp(d->triggers[k].actor,"neighbor")&&!strcmp(d->triggers[k].position,"nearobj"))found=1;
  if(found&&abs((int)st->neighbor_x-st->floor_placed_x[i])<=36)react_room(st,d,s,st->neighbor_room,-2);
 }
 return st->score!=before;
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
 if(abs((int)st->neighbor_x-hp.x)>3){st->neighbor_x+=st->neighbor_x<hp.x?3:-3;floor_contact(st,d,s);return 0;}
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
 default:return "sleep";
 }
}
static const char *pet_name(const NfhEpisodeRuntime*st){return st->pet_visual_kind==35?"dog":"chili";}
static void pet_set_phase(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int phase,int duration){
 st->pet_visual_phase=phase;
 int native=action_time(d,pet_name(st),nfh_runtime_pet_clip(st));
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
 st->pet_cooldown=st->pet_visual_total+kind*5+action_time(d,pet_name(st),"fallasleep")+240;
}
static int pet_begin_feed(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,int room,int hot){
 st->pet_visual_kind=22;st->pet_visual_room=room;st->pet_visual_hot=hot;st->pet_visual_direction=1;
 int give=action_time(d,"neighbor","give");if(give<=0)give=80;
 pet_set_phase(st,d,NFH_PET_FEED_WAIT,give);
 int wait=give+action_time(d,"chili","eat_cookie")+action_time(d,"chili","fallasleep");
 if(hot){int fire=action_time(d,"chili","spit_fire"),burn=action_time(d,"neighbor","burn");wait+=action_time(d,"chili","before_fire")+(fire>burn?fire:burn);}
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
  st->alarm_room=st->pet_visual_room;st->alarm_search=0;st->peep_wait=0;
  if(st->room==st->pet_visual_room&&!st->hidden&&!st->player_door.left){
   st->woody_stun=st->pet_alarm_frames;memset(&st->woody_visual,0,sizeof(st->woody_visual));
   start_visual(&st->woody_visual,d,st->room,-1,0,st->pet_visual_direction<0?"fear1":"fear3","","",0,4);
  }
  break;
 case NFH_PET_BARK:pet_set_phase(st,d,NFH_PET_FALL_ASLEEP,0);break;
 case NFH_PET_FEED_WAIT:pet_set_phase(st,d,NFH_PET_EAT,0);break;
 case NFH_PET_EAT:pet_set_phase(st,d,st->pet_visual_hot?NFH_PET_HOT:NFH_PET_FALL_ASLEEP,0);break;
 case NFH_PET_HOT:
  pet_set_phase(st,d,NFH_PET_FIRE,0);
  award_one(st,d,"kit/cookiebox_hot");st->action_reaction=0;
  start_visual(&st->neighbor_visual,d,st->pet_visual_room,-1,1,"burn","","",0,3);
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
 if(!pet||st->sneaking||st->hidden||!movement_or_action||st->pet_cooldown>0)return;
 if(st->gameplay_visuals){pet_begin_wake(st,d,s,st->room,pet);return;}
 st->pet_alarm_room=st->room;st->pet_alarm_frames=pet*5;st->pet_cooldown=pet*5+240;
 st->alarm_room=st->room;st->alarm_search=0;st->peep_wait=0;
}
enum { NFH_PIG_BED_ENTER=10,NFH_PIG_BED_LOOP=11,NFH_PIG_BED_ALARM=12,NFH_PIG_BED_LEAVE=13 };
static void clear_pig_sleep(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d){
 if(strcmp(d->id,"level_pig"))return;
 int b=object_id(d,"bed/bed");if(b>=0)st->active_object[b]=-1;
 st->npc_sleeping=0;st->peep_wait=0;st->peep_anim=0;if(st->peep_stage==6)st->peep_stage=7;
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
  st->action_reaction=0;st->peep_anim=NFH_PIG_BED_ALARM;st->peep_stage=7;
 }else if(st->peep_anim==NFH_PIG_BED_ALARM){
  ticks=pig_bed_action(st,d,b,o,"leave",1);st->peep_anim=NFH_PIG_BED_LEAVE;
 }else{clear_pig_sleep(st,d);return 1;}
 st->peep_wait=st->peep_duration=ticks>0?ticks:1;return 1;
}
static int neighbor_alarm(NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s){
 if(st->alarm_room<0)return 0;
 if(st->npc_sleeping&&!strcmp(d->id,"level_pig"))clear_pig_sleep(st,d);
 if(st->neighbor_room!=st->alarm_room){npc_go_to(st,d,s,st->alarm_room);return 1;}
 if(st->room==st->alarm_room&&!st->hidden&&!st->player_door.left){if(st->gameplay_visuals){st->chase_state=2;st->chase_timer=600;st->alarm_room=-1;}else st->phase=NFH_RT_CAUGHT;return 1;}
 if(++st->alarm_search>=120){st->alarm_room=-1;st->alarm_search=0;}
 return 1;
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
 if(pig&&!strcmp(activity->id,"chili"))target=room_by_id(s,"lir");
 /* Skip detour for extinguisher if grill did not catch fire. */
 if(bbq&&(st->peep_stage==3||st->peep_stage==4)&&!st->pending_fuel){st->peep_stage=5;return;}
 if(pig&&st->npc_sleeping&&st->peep_stage==6){st->npc_sleeping=0;}
 if(base<0||target<0)return;
 st->neighbor_intent=base;
 NfhGpiPoint hp;
 if(st->neighbor_room!=target){
  int ri=neighbor_route_to(st,d,s,target);if(ri<0)return;
  const NfhPcEntity*door=&s->rooms[st->neighbor_room].neighbors[ri];
  if(!nfh_runtime_find_hotspot(d,door->door_in,"neighbor",&hp))return;
  if(abs((int)st->neighbor_x-hp.x)>3){st->neighbor_x+=st->neighbor_x<hp.x?3:-3;floor_contact(st,d,s);return;}
  int dest=room_by_id(s,door->name);if(dest<0||(st->animate_doors&&door_is_reserved(s,&st->player_door,door))||!nfh_runtime_find_hotspot(d,door->door_out,"neighbor_out",&hp))return;
  st->neighbor_room=dest;st->neighbor_x=hp.x;st->peep_wait=24;return;
 }
 int cur=current_object(st,base);
 if(!nfh_runtime_find_hotspot(d,d->objects[cur].id,"neighbor",&hp)&&!nfh_runtime_find_hotspot(d,d->objects[cur].id,"woody",&hp))return;
 if(pig&&!strcmp(activity->id,"chili"))for(int i=0;i<s->rooms[target].actor_count;i++)if(!strcmp(s->rooms[target].actors[i].name,"chili"))hp.x+=s->rooms[target].actors[i].position.x;
 if(abs((int)st->neighbor_x-hp.x)>3){st->neighbor_x+=st->neighbor_x<hp.x?3:-3;floor_contact(st,d,s);return;}
 st->neighbor_x=hp.x;if(floor_contact(st,d,s)&&st->gameplay_visuals)return;
 const NfhGpiObject*o=&d->objects[cur];int action=xml_action(o,activity->normal_action),wait=activity->normal_wait,pet_wait=0;
 /* Candle prank needs BOTH the source pickup of the explosive candle and the
    subsequent cake action (put_tnt/light_tnt/celebrate_boom). */
 if(diy&&!strcmp(activity->id,"anc/fuse")){
  if(target_ready(st,d,"anc/fuse"))st->pending_fuse=1;
  if(action>=0)st->active_object[base]=object_id(d,"anc/no_fuse");
 }else if(diy&&!strcmp(activity->id,"wor/ladder")){
  if(st->pending_fuse&&xml_action(&d->objects[base],"touch_electricity")>=0){award_one(st,d,"anc/fuse");st->pending_fuse=0;}
  if(cur!=base&&xml_action(o,"drill_break")>=0){award_one(st,d,"wor/ladder_cut");action=xml_action(o,"drill_break");st->active_object[base]=-1;wait=120;}
 }else if(diy&&!strcmp(activity->id,"bas/valve_on")){
  if(action>=0)st->active_object[base]=object_id(d,"bas/valve_off");
 }else if(diy&&!strcmp(activity->id,"toi/basin_flooded")){
  if(st->diy_water_prepared&&action>=0){award_one(st,d,"toi/basin_flooded");st->diy_water_prepared=0;}
  st->active_object[base]=object_id(d,"toi/basin");
 }else if(diy&&!strcmp(activity->id,"bas/heatvalve_off")){
  if(action>=0||st->diy_heat_prepared)st->active_object[base]=object_id(d,"bas/heatvalve_on");
 }else if(diy&&!strcmp(activity->id,"kit/heater")){
  if(st->diy_heat_prepared&&action>=0){award_one(st,d,"kit/heater_hot");st->diy_heat_prepared=0;}
 }else if(diy&&!strcmp(activity->id,"bal/anglegrinder")&&cur!=base){
  if(action>=0&&xml_action(o,"repair")>=0){award_one(st,d,"bal/anglegrinder_manipulated");st->active_object[base]=-1;}
 }else if(hunt&&!strcmp(activity->id,"lir/lockedphono")){
  if(st->peep_stage==1&&cur==base&&action>=0){st->active_object[base]=object_id(d,"lir/phono_open");int pipe=object_id(d,"lir/tabacbox");if(pipe>=0)st->dynamic_object[pipe]=1;}
  else if(st->peep_stage==10&&cur!=base&&action>=0){if(!strcmp(o->id,"lir/phono_nail")&&xml_action(o,"play")>=0){award_one(st,d,"lir/phono_nail");action=xml_action(o,"play");}st->active_object[base]=-1;}
 }else if(hunt&&!strcmp(activity->id,"lir/tabacbox")){
  int actor=object_id(d,"neighbor");if(cur!=base&&action>=0&&actor>=0&&xml_action(&d->objects[actor],"smokepipe_explosive")>=0)award_one(st,d,"lir/tabacbox_explosive");
  st->active_object[base]=-1;
 }else if(hunt&&!strcmp(activity->id,"kit/polish")){
  st->pending_polish=cur!=base&&action>=0;st->active_object[base]=-1;
 }else if(hunt&&!strcmp(activity->id,"wor/cups")){
  if(st->pending_polish&&xml_action(o,"blackpolish")>=0){award_one(st,d,"kit/blackpolish");action=xml_action(o,"blackpolish");st->pending_polish=0;}
 }else if(hunt&&(!strcmp(activity->id,"bed/hat")||!strcmp(activity->id,"bed/medalbox")||!strcmp(activity->id,"bal/woodhorn")||!strcmp(activity->id,"bas/gun"))){
  int actor=object_id(d,"neighbor");if(cur!=base&&actor>=0&&action>=0){
   /* Named fictional animation states from the original game, not real-world behavior. */
   const char*act=!strcmp(activity->id,"bed/hat")?"riphat":!strcmp(activity->id,"bed/medalbox")?"ratdance":!strcmp(activity->id,"bal/woodhorn")?"blowballoon":!strcmp(o->id,"bas/gun_loaded_plugged")?"shoot_loaded_plugged":!strcmp(o->id,"bas/gun_loaded")?"shoot_loaded":NULL;
   if(act&&xml_action(&d->objects[actor],act)>=0){award_one(st,d,o->id);if(st->gameplay_visuals)visual_action(&st->neighbor_visual,d,st->neighbor_room,-1,1,&d->objects[actor],&d->objects[actor].actions[xml_action(&d->objects[actor],act)],0,3);st->active_object[base]=-1;wait=130;}
  }
 }else if(((laundry||fitness||hunt)&&!strcmp(activity->id,"bas/outlet"))||(diy&&!strcmp(activity->id,"bas/outlet_no_water"))){
  int actor=object_id(d,"neighbor");if(cur!=base&&actor>=0&&xml_action(&d->objects[actor],"electroshock")>=0&&xml_action(o,"repair")>=0){award_one(st,d,"bas/electrotrap");action=xml_action(o,"repair");st->active_object[base]=-1;}
 }else if(laundry&&!strcmp(activity->id,"bal/noclothes")){
  if(st->peep_stage==3&&cur==base&&xml_action(o,"putclothes")>=0)st->active_object[base]=object_id(d,"bal/clothes");
  else if(st->peep_stage==6&&cur!=base){
   if(!strcmp(o->id,"bal/clothes_food")&&xml_action(o,"repair")>=0){award_one(st,d,"bal/clothes_food");action=xml_action(o,"repair");}
   st->active_object[base]=-1;
  }
 }else if(laundry&&!strcmp(activity->id,"bed/ironingboard")){
  if(st->peep_stage==7&&cur==base&&action>=0)st->active_object[base]=object_id(d,"bed/ironingboard_clothes");
  else if(st->peep_stage==11&&cur!=base){
   if(!strcmp(o->id,"bed/ironingboard_burn")&&xml_action(o,"repair")>=0&&xml_action(o,"look_clothes")>=0){award_one(st,d,"bed/ironingboard_burn");action=xml_action(o,"look_clothes");}
   st->active_object[base]=-1;
  }
 }else if(laundry&&!strcmp(activity->id,"wor/fishfood")){
  st->pending_soap=cur!=base&&action>=0;st->active_object[base]=-1;
 }else if(laundry&&!strcmp(activity->id,"wor/aquarium")){
  if(st->pending_soap&&xml_action(o,"feedsoap")>=0){award_one(st,d,"wor/fishfood_soap");action=xml_action(o,"feedsoap");st->pending_soap=0;}
 }else if(laundry&&!strcmp(activity->id,"lir/vacuum")){
  st->pending_vacuum=cur!=base&&action>=0;st->active_object[base]=-1;
 }else if(laundry&&!strcmp(activity->id,"lir/carpet")){
  if(cur!=base&&st->pending_vacuum&&xml_action(o,"vacuum_hole")>=0&&xml_action(o,"vacuum_explode")>=0){award_one(st,d,"lir/vacuum_hole");st->pending_vacuum=0;action=xml_action(o,"vacuum_explode");}
  if(cur!=base)st->active_object[base]=-1;
 }else if(fitness&&!strcmp(activity->id,"wor/aquarium")){
  int foods=object_id(d,"wor/fishfood");
  if(foods>=0&&st->active_object[foods]>=0&&xml_action(o,"feed_steroid")>=0){award_one(st,d,"wor/fishfood_steroid");action=xml_action(o,"feed_steroid");st->active_object[foods]=-1;}
 }else if(fitness&&!strcmp(activity->id,"wor/book")){
  st->pending_book=cur!=base&&action>=0;st->active_object[base]=-1;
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
  st->pending_nitro=cur!=base&&action>=0;st->active_object[base]=-1;
 }else if(pig&&!strcmp(activity->id,"anc/pig")){
  int actor=object_id(d,"neighbor");
  if(st->pending_nitro&&actor>=0&&xml_action(&d->objects[actor],"bottle_explode")>=0){award_one(st,d,"kit/babybottle_nitro");st->pending_nitro=0;wait=120;}
  if(cur!=base&&xml_action(o,"catch_pig")>=0){award_one(st,d,"anc/pigout");action=xml_action(o,"catch_pig");st->active_object[base]=-1;}
 }else if(pig&&!strcmp(activity->id,"bed/teeth_empty")){
  if(st->peep_stage==4&&cur==base&&action>=0)st->active_object[base]=object_id(d,"bed/teeth");
  else if(st->peep_stage==7&&cur!=base&&action>=0){if(!strcmp(o->id,"bed/teeth_tabasco"))award_one(st,d,"bed/teeth_tabasco");st->active_object[base]=-1;}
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
  if(st->peep_stage==2&&st->pending_fuel&&xml_action(o,"pour_fuel")>=0){award_one(st,d,"bal/fuelbeer");action=xml_action(o,"pour_fuel");st->active_object[base]=object_id(d,"bal/barbecue_burn");wait=120;}
  else if(st->peep_stage==4&&cur!=base&&xml_action(o,"extinguish")>=0){if(st->pending_extinguisher&&xml_action(o,"extinguish_explo")>=0){award_one(st,d,"bed/extinguisher_knotted");action=xml_action(o,"extinguish_explo");}st->pending_extinguisher=st->pending_fuel=0;st->active_object[base]=-1;}
 }else if(bbq&&!strcmp(activity->id,"bed/extinguisher")){
  st->pending_extinguisher=cur!=base&&action>=0;st->active_object[base]=-1;
 }else if(bbq&&!strcmp(activity->id,"bal/spray")){
  st->pending_growth=cur!=base&&xml_action(o,"growspray")>=0;st->active_object[base]=-1;
 }else if(bbq&&!strcmp(activity->id,"bal/plant")){
  if(st->pending_growth&&xml_action(o,"grow")>=0&&xml_action(o,"fight")>=0){award_one(st,d,"bal/growspray");action=xml_action(o,"fight");st->pending_growth=0;st->active_object[base]=object_id(d,"bal/plant_dead");}
 }else if(bbq&&!strcmp(activity->id,"lir/table")){
  int chair=object_id(d,"lir/chair");if(chair>=0&&st->active_object[chair]>=0&&xml_action(o,"cry")>=0&&xml_action(o,"repair")>=0){award_one(st,d,"lir/chair_pins");action=xml_action(o,"cry");st->active_object[chair]=-1;}
 }else if(!strcmp(d->id,"level_art")&&!strcmp(activity->id,"bal/picture_empty")&&cur==base){
  int painted=object_id(d,"bal/picture");if(painted>=0&&xml_action(o,"paint_nonsense")>=0)st->active_object[base]=painted;
 }else if(!strcmp(d->id,"level_art")&&!strcmp(activity->id,"bal/dove_free")){
  int aux=object_id(d,"aux");if(aux>=0&&st->active_object[aux]==base){award_one(st,d,"bal/dove_free");st->dynamic_object[base]=1;}
 }else if(!strcmp(d->id,"level_suntan")&&!strcmp(activity->id,"toi/toothbrushset")&&cur!=base){
  int actor=object_id(d,"neighbor");if(actor>=0&&xml_action(&d->objects[actor],"brush_black_teeth")>=0){award_one(st,d,"toi/shoebrushset");st->active_object[base]=-1;wait=120;}
 }else if(!strcmp(d->id,"level_suntan")&&!strcmp(activity->id,"bal/ewer")&&cur!=base){
  int actor=object_id(d,"neighbor");if(actor>=0&&xml_action(&d->objects[actor],"water_to_death")>=0)st->pending_poison=1;
 }else if(!strcmp(d->id,"level_suntan")&&!strcmp(activity->id,"anc/flower")&&st->pending_poison){
  int actor=object_id(d,"neighbor");if(actor>=0&&xml_action(&d->objects[actor],"water_to_death")>=0){award_one(st,d,"anc/deadflower");st->pending_poison=0;st->active_object[base]=object_id(d,"anc/deadflower");wait=120;}
 }else if(!strcmp(d->id,"level_suntan")&&!strcmp(activity->id,"bal/foldingchair")){
  int cream=object_id(d,"bal/suncream");if(cream>=0&&st->active_object[cream]>=0&&xml_action(o,"sunbath")>=0){
   const NfhGpiObject*normal=&d->objects[base];if(xml_action(normal,"sunbath_cream_sweet")>=0&&xml_action(normal,"beeattack")>=0){award_one(st,d,"bal/suncream_sweet");st->active_object[cream]=-1;wait=180;}
  }
  if(cur!=base&&xml_action(o,"repair")>=0){award_one(st,d,"bal/foldingchair_pins");st->active_object[base]=-1;wait=120;}
 }else if(!strcmp(d->id,"level_piano")&&phone_interrupt){
  if(xml_action(o,"phone")>=0){award_one(st,d,"anc/phone");for(int i=0;i<d->recipe_count;i++)if(!strcmp(d->recipes[i].target,"anc/phoneringing")){st->recipe_triggered[i]=1;st->recipe_ready[i]=0;}st->active_object[base]=-1;action=xml_action(o,"phone");}
 }else if(!strcmp(d->id,"level_piano")&&!strcmp(activity->id,"kit/window")){
  int ball=object_id(d,"kit/football");if(ball>=0&&!st->dynamic_object[ball]){
   int ok=0;for(int i=0;i<d->objects[ball].action_count;i++)if(!strcmp(d->objects[ball].actions[i].name,"fly_into_kitchen"))ok=1;
   if(ok)st->dynamic_object[ball]=1;
  }
 }else if(!strcmp(d->id,"level_bath")&&!strcmp(activity->id,"toi/tub_empty")){
  int tub=object_id(d,"toi/tub");if(tub>=0&&cur==base&&xml_action(o,"give")>=0){st->active_object[base]=tub;st->bath_filled=1;}
 }else if(!strcmp(d->id,"level_bath")&&!strcmp(activity->id,"toi/shower")){
  int tub=object_id(d,"toi/tub_empty"),towel=object_id(d,"toi/towel");
  if(tub>=0&&st->active_object[tub]>=0&&!strcmp(d->objects[st->active_object[tub]].id,"toi/tub_hair")&&xml_action(o,"show_hair")>=0){award_one(st,d,"toi/tub_hair");st->active_object[tub]=object_id(d,"toi/tub");action=xml_action(o,"show_hair");}
  if(towel>=0&&st->active_object[towel]>=0&&!strcmp(d->objects[st->active_object[towel]].id,"toi/dirtytowel")&&xml_action(o,"show_black")>=0){award_one(st,d,"toi/dirtytowel");st->active_object[towel]=-1;action=xml_action(o,"show_black");}
 }else if(!strcmp(activity->id,"kit/candlebox")&&cur!=base){st->pending_candle=1;st->active_object[base]=-1;action=xml_action(o,"take");}
 else if(!strcmp(activity->id,"kit/cake")&&st->pending_candle&&xml_action(o,"celebrate_boom")>=0){
  award_one(st,d,"kit/candlebox_boom");st->pending_candle=0;action=xml_action(o,"celebrate_boom");wait=120;
 }else if(!strcmp(d->id,"level_pie")&&!strcmp(activity->id,"toi/aftershave")&&cur!=base){
   st->pending_aftershave=1;st->active_object[base]=-1;action=xml_action(o,"take");
 }else if(!strcmp(d->id,"level_pie")&&!strcmp(activity->id,"toi/grease")&&cur!=base){
   st->pending_grease=1;st->active_object[base]=-1;action=xml_action(o,"take");
 }else if(!strcmp(d->id,"level_pie")&&!strcmp(activity->id,"toi/basin")){
   if(st->pending_aftershave&&xml_action(o,"shave_glue")>=0){award_one(st,d,"toi/aftershave_glue");st->pending_aftershave=0;action=xml_action(o,"shave_glue");}
   if(st->pending_grease&&xml_action(o,"grow_hair")>=0){award_one(st,d,"toi/grease_exchanged");st->pending_grease=0;action=xml_action(o,"grow_hair");}
 }else if(!strcmp(d->id,"level_pie")&&!strcmp(activity->id,"kit/whippedcream")&&cur!=base){
   int actor=object_id(d,"neighbor");
   if(actor>=0&&xml_action(o,"put_cream")>=0&&xml_action(&d->objects[actor],"eat_foam")>=0){award_one(st,d,"kit/foamcream");st->active_object[base]=-1;action=xml_action(o,"put_cream");wait=120;}
 }else if(!strcmp(activity->id,"kit/beer")&&cur!=base){st->pending_laxative=1;st->active_object[base]=-1;action=xml_action(o,"take");}
 else{
  if(!strcmp(activity->id,"lir/sofa")&&st->peep_stage==4&&st->pending_laxative&&xml_action(o,"sit_beer")>=0){
   award_one(st,d,"kit/laxativebeer");st->pending_laxative=0;
  }
  if(cur!=base){
   int special=xml_action(o,"play_piano_offkey");if(special<0)special=xml_action(o,"eat_bathcandy");if(special<0)special=xml_action(o,"read_stickybook");if(special<0)special=xml_action(o,"make_foampudding");if(special<0)special=xml_action(o,"flash");if(special<0)special=xml_action(o,"potter_fast");if(special<0)special=xml_action(o,"sculpt");if(special<0)special=xml_action(o,"fall");if(special<0)special=xml_action(o,"repair");if(special<0)special=xml_action(o,"take_trap");if(special<0)special=xml_action(o,"clean");if(special>=0)action=special;
   if(action>=0){react_room(st,d,s,st->neighbor_room,base);
    if(!strcmp(d->id,"level_art")&&!strcmp(activity->id,"bal/picture_empty"))st->active_object[base]=object_id(d,"bal/picture");else st->active_object[base]=-1;wait=120;}

  }
  if(!strcmp(activity->id,"toi/toilet")&&!strcmp(d->id,"level_sofa")){
   int paper=object_id(d,"toi/paperbracket");
   if(paper>=0&&st->opened[paper]==2&&xml_action(o,"nopaper")>=0){award_one(st,d,"toiletpaper");action=xml_action(o,"nopaper");}
  }
 }
 if(action>=0){const NfhGpiAction*a=&o->actions[action];int t=atoi(a->time);if(t>0)wait=t*5;strncpy(st->last_action,a->name,NFH_GPI_NAME_MAX-1);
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
 st->peep_duration=st->peep_wait=wait;if(!phone_interrupt)st->peep_stage=(st->peep_stage+1)%count;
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
  start_visual(&st->neighbor_visual,d,st->neighbor_room,-1,1,dx<0?"discover3":"discover1","","",0,4);
  if(!st->woody_stun){memset(&st->woody_visual,0,sizeof st->woody_visual);start_visual(&st->woody_visual,d,st->room,-1,0,dx<0?"fear3":"fear1","","",0,4);}
  st->door_queued=NFH_RT_NONE;
  return 1;
 }
 if(st->chase_state==1){if(st->neighbor_visual.left)return 1;st->chase_state=2;}
 if(--st->chase_timer<=0||st->hidden){
  st->chase_state=0;st->chase_timer=0;
  if(!st->woody_stun&&st->woody_visual.priority>=4)memset(&st->woody_visual,0,sizeof st->woody_visual);
  start_visual(&st->neighbor_visual,d,st->neighbor_room,-1,1,"search","","",0,3);return 1;
 }
 if(!here){if(st->room!=st->neighbor_room)npc_go_to(st,d,s,st->room);return 1;}
 if(abs(dx)>30){st->neighbor_facing=dx<0?-1:1;st->neighbor_x+=dx<0?-6.0f:6.0f;return 1;}
 st->chase_state=3;memset(&st->neighbor_visual,0,sizeof(st->neighbor_visual));
 start_visual(&st->neighbor_visual,d,st->neighbor_room,-1,1,dx<0?"kill3":"kill1","","",0,4);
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
   st->neighbor_x=(float)st->floor_placed_x[i];st->chase_state=0;st->chase_timer=0;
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
    if(abs((int)st->neighbor_x-x)>3){st->neighbor_x+=st->neighbor_x<x?3.0f:-3.0f;return;}
    st->neighbor_x=x;react_room(st,d,s,st->neighbor_room,-1);
   }
  }
  st->neighbor_event_index++;if(st->neighbor_event_index>=st->neighbor_event_count){st->neighbor_event_count=0;st->neighbor_event_index=0;st->patrol_timer=240;}return;
 }int current=current_object(st,e->object);const NfhGpiObject*o=&d->objects[current];if(e->action<0||e->action>=o->action_count){st->neighbor_event_index++;return;}NfhGpiPoint p;if(!nfh_runtime_find_hotspot(d,o->id,"neighbor",&p)&&!nfh_runtime_find_hotspot(d,o->id,"woody",&p)){st->neighbor_event_index++;return;}if(abs((int)st->neighbor_x-p.x)>3){st->neighbor_x+=(st->neighbor_x<p.x)?3.0f:-3.0f;return;}st->neighbor_x=(float)p.x;const NfhGpiAction*a=&o->actions[e->action];strncpy(st->last_action,a->name,NFH_GPI_NAME_MAX-1);int duration=atoi(a->time);st->action_frames=duration>0?duration*60:30;if(st->gameplay_visuals)visual_action(&st->neighbor_visual,d,st->neighbor_room,e->object,1,o,a,duration*5,1);react_room(st,d,s,st->neighbor_room,e->object);if(e->target>=0&&e->target<d->object_count)st->active_object[e->object]=e->target;st->neighbor_event_index++;if(st->neighbor_event_index>=st->neighbor_event_count){st->neighbor_event_count=0;st->neighbor_event_index=0;st->patrol_timer=240;}return;}if(st->patrol_timer>0){--st->patrol_timer;return;}const NfhPcRoom*r=&s->rooms[st->neighbor_room];int choice=neighbor_next_route(st,d,s);if(choice<0){st->neighbor_visit_mask=1u<<st->neighbor_room;choice=neighbor_next_route(st,d,s);}if(choice>=0){const NfhPcEntity*route=&r->neighbors[choice];int dest=room_by_id(s,route->name);
 if(st->gameplay_visuals){NfhGpiPoint hp;st->neighbor_intent=object_id(d,route->door_in);if(nfh_runtime_find_hotspot(d,route->door_in,"neighbor",&hp)&&abs((int)st->neighbor_x-hp.x)>3){st->neighbor_x+=st->neighbor_x<hp.x?3:-3;floor_contact(st,d,s);return;}}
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
 const int entry_tick=st->entry_active;
 if(st->woody_visual.left>0)--st->woody_visual.left;
 if(st->neighbor_visual.left>0)--st->neighbor_visual.left;
 if(st->woody_stun>0){--st->woody_stun;if(!st->woody_visual.left&&st->woody_stun>0)start_visual(&st->woody_visual,d,st->room,-1,0,st->pet_visual_direction<0?"fear1_loop":"fear3_loop","","",st->woody_stun,4);}
 const int input_locked=st->gameplay_visuals&&!entry_tick&&(st->woody_stun||st->woody_visual.left||st->chase_state);
 if(input_locked){in=NFH_RT_NONE;st->door_queued=NFH_RT_NONE;}
 /* Original demo locks Woody into fear immediately upon discovery.
    Keep that state while the neighbor finishes the catch approach. */
 if(st->gameplay_visuals&&(st->chase_state==1||st->chase_state==2)&&!st->woody_stun&&!st->woody_visual.left){
  start_visual(&st->woody_visual,d,st->room,-1,0,st->x<st->neighbor_x?"fear3_loop":"fear1_loop","","",0,4);
 }
 if(entry_tick){++st->entry_elapsed;in=st->room==d->start_room&&!st->player_door.left?NFH_RT_WALK_LEFT:NFH_RT_NONE;st->sneaking=0;}
 if(st->animate_doors){if(st->player_door.left>0){if(in!=NFH_RT_NONE&&!st->door_pending_exit)st->door_queued=in;in=NFH_RT_NONE;--st->player_door.left;if(!st->player_door.left)activate_room_triggers(st,d,s);}else if(st->door_queued!=NFH_RT_NONE){if(!input_locked&&in==NFH_RT_NONE)in=st->door_queued;st->door_queued=NFH_RT_NONE;}}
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
if(in==NFH_RT_LEFT){st->x-=st->sneaking?2:4;st->target_hint=-1;st->route_hint=-1;}if(in==NFH_RT_RIGHT){st->x+=st->sneaking?2:4;st->target_hint=-1;st->route_hint=-1;}const NfhPcRoom*r=&s->rooms[st->room];float lo=r->path_start.x<r->path_end.x?r->path_start.x:r->path_end.x,hi=r->path_start.x>r->path_end.x?r->path_start.x:r->path_end.x;if(st->x<lo)st->x=lo;if(st->x>hi)st->x=hi;if(in==NFH_RT_NEXT_ITEM&&st->inventory_count)st->selected_item=(st->selected_item+1)%st->inventory_count;if(in==NFH_RT_PREV_ITEM&&st->inventory_count)st->selected_item=(st->selected_item+st->inventory_count-1)%st->inventory_count;if(in==NFH_RT_TARGET_NEXT)cycle_target(st,d,s,1);if(in==NFH_RT_TARGET_PREV)cycle_target(st,d,s,-1);
 if(in==NFH_RT_ROUTE_NEXT||in==NFH_RT_ROUTE_PREV){cycle_route(st,d,s,in==NFH_RT_ROUTE_NEXT?1:-1);}
 if(in==NFH_RT_INTERACT||in==NFH_RT_PRIMARY){int primary=in==NFH_RT_PRIMARY;int oi=-1,od=999,ri=-1,rd=999;nearest_object(st,d,s,&oi,&od);nearest_route(st,d,s,&ri,&rd);if(st->target_hint>=0&&object_distance(st,d,s,st->target_hint)<=42){oi=st->target_hint;od=object_distance(st,d,s,oi);}int explicit_route=st->route_hint>=0&&route_distance(st,d,s,st->route_hint)<=24;if(explicit_route){ri=st->route_hint;rd=route_distance(st,d,s,ri);}if(!(primary&&st->hidden)&&ri>=0&&rd<=24&&(explicit_route||oi<0||(st->target_hint<0&&rd<od))){route_player(st,d,s,ri);}else if(oi>=0&&od<=42){int effective=current_object(st,oi);NfhGpiObject*o=&((NfhGameplayEpisode*)d)->objects[effective];if(st->hidden&&primary){}else if(object_has_flag(o,"hideout")){if(!primary)st->hidden=!st->hidden;}else if(o->content_count&&st->opened[oi]<2){if(object_has_flag(o,"container")&&!st->opened[oi]){st->opened[oi]=1;if(st->gameplay_visuals)woody_action(st,d,oi,o,"open","use_mid");}else {collect_contents(st,o,oi);if(st->gameplay_visuals)woody_action(st,d,oi,o,"take","take0");}}else if(!primary||primary_object_action(st,d,oi,s->rooms[st->room].id)){set_action(st,o);apply_recipes(st,d,oi,s->rooms[st->room].id,primary);}}else if(!primary&&st->inventory_count){for(int ri2=0;ri2<d->recipe_count;ri2++){const NfhGpiRecipe*rec=&d->recipes[ri2];int room_condition=0,item_ok=0;for(int j=0;j<rec->ingredient_count;j++){if(!strcmp(rec->ingredients[j].name,s->rooms[st->room].id))room_condition=1;if(nfh_runtime_item_count(st,rec->ingredients[j].name)>0)item_ok=1;}if(room_condition&&item_ok)apply_recipes(st,d,-1,s->rooms[st->room].id,0);}}}
 pet_noise(st,d,s,in==NFH_RT_LEFT||in==NFH_RT_RIGHT||in==NFH_RT_INTERACT||in==NFH_RT_PRIMARY||in==NFH_RT_USE_ITEM||in==NFH_RT_FLOOR);
 if(!st->player_door.left)walk_tutorial_step(st,d,s);
 if(st->action_frames>0) --st->action_frames;
 ++st->frame;
 int door_nr=st->neighbor_room;float door_nx=st->neighbor_x;
 /* Original intro activates the neighbor 154 ticks after auto entry begins. */
 if(!entry_tick||st->entry_elapsed>=154){if(st->neighbor_door.left>0)--st->neighbor_door.left;else {neighbor_step(st,d,s);if(st->animate_doors&&st->neighbor_room!=door_nr){int r=door_route_for(d,s,door_nr,st->neighbor_room,door_nx);begin_door(&st->neighbor_door,d,s,door_nr,st->neighbor_room,r,1);}if(st->neighbor_room==door_nr&&st->neighbor_x!=door_nx)st->neighbor_facing=st->neighbor_x>door_nx?1:-1;}}
 if(entry_tick){if(st->room!=d->start_room&&!st->player_door.left){st->entry_active=0;st->gameplay_start_frame=st->frame;st->door_queued=NFH_RT_NONE;}return;}
 if(st->door_pending_exit&&!st->player_door.left){st->door_pending_exit=0;st->phase=st->score>=d->min_quota?NFH_RT_WON:NFH_RT_BELOW_QUOTA;return;}
 if(st->npc_sleeping&&st->room==st->neighbor_room&&!st->hidden&&!st->sneaking&&(in==NFH_RT_LEFT||in==NFH_RT_RIGHT||in==NFH_RT_INTERACT||in==NFH_RT_PRIMARY||in==NFH_RT_USE_ITEM||in==NFH_RT_FLOOR)){if(st->gameplay_visuals&&!strcmp(d->id,"level_pig"))clear_pig_sleep(st,d);else {st->npc_sleeping=0;st->peep_wait=0;}if(st->gameplay_visuals){st->chase_state=2;st->chase_timer=600;}else st->phase=NFH_RT_CAUGHT;}
 if(st->phase==NFH_RT_PLAYING){anger_step(st);if(st->gameplay_visuals)complete_check(st,d);}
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
   if((current>=0&&!strcmp(id,d->objects[current].id))||!strcmp(id,room_id)||target_ready(st,d,id))continue;
   if(nfh_runtime_item_count(st,id)>0)return 1;
  }
 }
 return 0;
}
int nfh_runtime_prompts(const NfhEpisodeRuntime*st,const NfhGameplayEpisode*d,const NfhPcScene*s,int inv,NfhContextPrompt out[3]){
 if(!st||!d||!s||!out||st->entry_active||st->player_door.left||st->phase!=NFH_RT_PLAYING||st->room<0||st->room>=s->room_count)return 0;
 int n=0,oi=-1,od=999,ri=-1,rd=999;
 nearest_object(st,d,s,&oi,&od);nearest_route(st,d,s,&ri,&rd);
 const int inspect=oi, inspect_dist=od;
 const NfhPcRoom*r=&s->rooms[st->room];
 if(st->hidden){out[n++]=(NfhContextPrompt){.button=1,.action=NFH_CTX_LEAVE,.target=NULL};return n;}
 if(st->target_hint>=0&&object_distance(st,d,s,st->target_hint)<=42){oi=st->target_hint;od=object_distance(st,d,s,oi);}
 int explicit_route=st->route_hint>=0&&route_distance(st,d,s,st->route_hint)<=24;
 if(explicit_route){ri=st->route_hint;rd=route_distance(st,d,s,ri);}
 int hide=-1,hd=43;
 for(int i=0;i<d->object_count;i++){int dist=object_distance(st,d,s,i);if(dist<hd&&object_has_flag(&d->objects[current_object(st,i)],"hideout")){hide=i;hd=dist;}}
 if(ri>=0&&rd<=24&&(explicit_route||oi<0||(st->target_hint<0&&rd<od))){
   if(!st->animate_doors||!door_is_reserved(s,&st->neighbor_door,&r->neighbors[ri]))out[n++]=(NfhContextPrompt){.button=0,.action=NFH_CTX_DOOR,.target=r->neighbors[ri].door_in};
 }else if(oi>=0&&od<=42){
   const NfhGpiObject*o=&d->objects[current_object(st,oi)];
   if(primary_object_action(st,d,oi,r->id)){
     int act=NFH_CTX_USE;
     if(o->content_count&&st->opened[oi]<2)act=object_has_flag(o,"container")&&!st->opened[oi]?NFH_CTX_OPEN:NFH_CTX_TAKE;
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
