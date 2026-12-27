#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src-v6/engine/pc_import/episode_runtime.h"
static NfhGameplayEpisode d;static NfhPcScene s;static NfhEpisodeRuntime st;
static int ri(const char*id){for(int i=0;i<s.room_count;i++)if(!strcmp(s.rooms[i].id,id))return i;return -1;}
static const char*dirstr(NfhRuntimeInput in){return in==NFH_RT_MOVE_UP?"UP":in==NFH_RT_MOVE_DOWN?"DOWN":in==NFH_RT_WALK_LEFT?"LEFT":"RIGHT";}
static NfhRuntimeInput direction(int r,int k){NfhPcRoom*a=&s.rooms[r];int dest=ri(a->neighbors[k].name);NfhPcRoom*b=&s.rooms[dest];NfhGpiPoint p;nfh_runtime_find_hotspot(&d,a->neighbors[k].door_in,"woody",&p);int dy=b->offset.y-a->offset.y,dx=b->offset.x-a->offset.x;int vertical=p.y<a->path_start.y-16||abs(dy)>abs(dx);return vertical?(dy<0?NFH_RT_MOVE_UP:NFH_RT_MOVE_DOWN):(dx<0?NFH_RT_WALK_LEFT:NFH_RT_WALK_RIGHT);}
static void fresh(int room,int x){nfh_runtime_init(&st,&d,&s);st.has_neighbor=0;st.animate_doors=1;st.room=room;st.x=x;st.score=200;}
int main(void){const char*ids[]={"level_DIY","level_art","level_barbecue","level_bath","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};int count=0,direct=0,reverse=0,animated=0,queued=0,queue_expected=0;
 for(int e=0;e<17;e++){char p[256];snprintf(p,sizeof p,"runtime_data/episodes/%s/gameplay.json",ids[e]);if(!nfh_gameplay_load(p,&d))return 1;snprintf(p,sizeof p,"runtime_data/episodes/%s/scene.json",ids[e]);if(!nfh_pc_scene_load(p,&s))return 1;
  for(int r=0;r<s.room_count;r++)for(int k=0;k<s.rooms[r].neighbor_count;k++){NfhPcRoom*a=&s.rooms[r];NfhPcEntity*q=&a->neighbors[k];int dest=ri(q->name),rk=-1;NfhGpiPoint start,out,rev;
   if(!nfh_runtime_find_hotspot(&d,q->door_in,"woody",&start))return 2;
   if(!nfh_runtime_find_hotspot(&d,q->door_out,"woody_out",&out)&&!nfh_runtime_find_hotspot(&d,q->door_out,"woody",&out))return 3;
   for(int j=0;j<s.rooms[dest].neighbor_count;j++){NfhPcEntity*b=&s.rooms[dest].neighbors[j];if(!strcmp(b->name,a->id)&&!strcmp(b->door_in,q->door_out)&&!strcmp(b->door_out,q->door_in)){rk=j;break;}}
   if(rk<0)return 4;
   nfh_runtime_find_hotspot(&d,s.rooms[dest].neighbors[rk].door_in,"woody",&rev);
   NfhRuntimeInput in=direction(r,k),back=direction(dest,rk);fresh(r,start.x);nfh_runtime_step(&st,&d,&s,in);int yes=st.room==dest;count++;direct+=yes;
   if(st.player_door.left>0){animated++;
    if(strcmp(s.rooms[dest].id,"fro")&&strncmp(ids[e],"tutorial_",9)){
     queue_expected++;nfh_runtime_step(&st,&d,&s,back);
     for(int z=0;z<500&&st.room==dest&&st.phase==NFH_RT_PLAYING;z++)nfh_runtime_step(&st,&d,&s,NFH_RT_NONE);
     if(st.room==r)queued++;else printf("QUEUE_FAIL %s %s->%s\n",ids[e],a->id,s.rooms[dest].id);
    }
   }else printf("NO_ANIM %s %s->%s %s %s\n",ids[e],a->id,s.rooms[dest].id,q->door_in,q->door_out);

   fresh(dest,out.x);int steps=0;while(steps++<24&&st.room==dest&&st.phase==NFH_RT_PLAYING)nfh_runtime_step(&st,&d,&s,back);
   int ret=st.room==r;reverse+=ret;
   if(!yes||!ret)printf("FAIL %s %s/%s->%s/%s %s=%d reverse %s=%d spawn=%d return_hotspot=%d gap=%d dest=%s x=%.0f\n",ids[e],a->id,q->door_in,s.rooms[dest].id,q->door_out,dirstr(in),yes,dirstr(back),ret,out.x,rev.x,abs(out.x-rev.x),s.rooms[st.room].id,st.x);
  }
 }
 printf("TOTAL edges=%d direct=%d reverse=%d animated=%d queued_reverse=%d/%d\n",count,direct,reverse,animated,queued,queue_expected);return 0;
}
