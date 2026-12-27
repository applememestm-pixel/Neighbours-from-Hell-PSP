#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "src-v6/engine/pc_import/episode_runtime.h"
static NfhGameplayEpisode d;static NfhPcScene s;static NfhEpisodeRuntime st;
static void load(const char*id){
 char p[200];snprintf(p,sizeof p,"runtime_data/episodes/%s/gameplay.json",id);assert(nfh_gameplay_load(p,&d));
 snprintf(p,sizeof p,"runtime_data/episodes/%s/scene.json",id);assert(nfh_pc_scene_load(p,&s));assert(nfh_runtime_init(&st,&d,&s));
}
static int room(const char*id){for(int i=0;i<s.room_count;i++)if(!strcmp(s.rooms[i].id,id))return i;return -1;}
static void walk(float x){
 for(int f=0;f<1000&&abs((int)(st.x-x))>4;f++)nfh_runtime_step(&st,&d,&s,st.x<x?NFH_RT_RIGHT:NFH_RT_LEFT);
 assert(abs((int)(st.x-x))<=4);
}
static void route(const char*dest){
 int old=st.room, di=room(dest),which=-1;const NfhPcRoom*r=&s.rooms[old];
 for(int i=0;i<r->neighbor_count;i++)if(!strcmp(r->neighbors[i].name,dest))which=i;
 assert(which>=0);NfhGpiPoint h;assert(nfh_runtime_find_hotspot(&d,r->neighbors[which].door_in,"woody",&h));walk(h.x);
 int dx=s.rooms[di].offset.x-r->offset.x,dy=s.rooms[di].offset.y-r->offset.y;
 int v=h.y<r->path_start.y-16||abs(dy)>abs(dx);
 NfhRuntimeInput in=v?(dy<0?NFH_RT_MOVE_UP:NFH_RT_MOVE_DOWN):(dx<0?NFH_RT_WALK_LEFT:NFH_RT_WALK_RIGHT);
 for(int i=0;i<=r->neighbor_count&&st.route_hint!=which;i++)nfh_runtime_step(&st,&d,&s,NFH_RT_ROUTE_NEXT);
 assert(st.route_hint==which);
 for(int i=0;i<10&&st.room==old;i++)nfh_runtime_step(&st,&d,&s,in);
 assert(st.room==di);
}
static void sign(void){
 const NfhPcRoom*r=&s.rooms[st.room];NfhGpiPoint h;const NfhGpiTrigger*t=&d.triggers[st.tutorial_step];
 assert(nfh_runtime_find_hotspot(&d,t->object,"woody",&h));
 for(int j=0;j<r->object_count;j++)if(!strcmp(r->objects[j].name,t->object)){walk(h.x+r->objects[j].position.x);return;}
 assert(0);
}
int main(void){
 load("tutorial_1");assert(st.tutorial_step==0&&st.unsupported_tricks==0);
 sign();assert(st.tutorial_step==1);
 route("lir");assert(st.tutorial_step==2);
 sign();assert(st.tutorial_step==3);
 route("anc");assert(st.tutorial_step==4);
 sign();assert(st.tutorial_step==5);
 route("fro");assert(st.tutorial_step==6&&st.phase==NFH_RT_WON&&st.score==100);
 puts("PASS tutorial_1: all six source HAL triggers via walking and directional doors, score 100");
 load("tutorial_3");
 int base=nfh_gameplay_find_object(&d,"anc/ark_dummy"),actual=nfh_gameplay_find_object(&d,"anc/ark");
 assert(base>=0&&actual>=0&&st.active_object[base]==actual&&!st.inventory_count);
 nfh_runtime_step(&st,&d,&s,NFH_RT_INTERACT);assert(st.opened[base]==1&&!st.inventory_count);
 nfh_runtime_step(&st,&d,&s,NFH_RT_INTERACT);assert(nfh_runtime_item_count(&st,"marbles")==1);
 route("kit");walk(520);int ri=-1;
 for(int i=0;i<d.recipe_count;i++)if(!strcmp(d.recipes[i].target,"kit/marbles"))ri=i;
 assert(ri>=0);int place=(int)st.x;
 nfh_runtime_step(&st,&d,&s,NFH_RT_FLOOR);assert(st.recipe_ready[ri]&&st.floor_placed[ri]&&st.floor_placed_x[ri]==place&&!nfh_runtime_item_count(&st,"marbles"));
 route("anc");NfhGpiPoint h;assert(nfh_runtime_find_hotspot(&d,"anc/wardrobe","woody",&h));walk(h.x);nfh_runtime_step(&st,&d,&s,NFH_RT_HIDE);assert(st.hidden);
 for(int f=0;f<6000&&st.phase==NFH_RT_PLAYING;f++)nfh_runtime_step(&st,&d,&s,NFH_RT_NONE);
 assert(st.phase==NFH_RT_WON&&st.recipe_triggered[ri]&&st.score==100);
 puts("PASS tutorial_3: source ark -> actual marbles -> floor at player x -> wardrobe -> neighbor nearobj triggers score 100");
 return 0;
}
