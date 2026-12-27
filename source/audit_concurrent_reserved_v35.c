#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "src-v6/engine/pc_import/episode_runtime.h"
static NfhGameplayEpisode d;static NfhPcScene s;static NfhEpisodeRuntime st;
static int ri(const char*id){for(int i=0;i<s.room_count;i++)if(!strcmp(s.rooms[i].id,id))return i;return -1;}
static int edge_for(int r,int dir){NfhPcRoom*a=&s.rooms[r];int x=a->path_start.x,y=a->path_end.x;return dir<0?(x<y?x:y):(x>y?x:y);}
static int classify(int r,int k,int *dir,int *hp){
 NfhPcRoom*a=&s.rooms[r];int dest=ri(a->neighbors[k].name);NfhPcRoom*b=&s.rooms[dest];NfhGpiPoint p;
 if(!nfh_runtime_find_hotspot(&d,a->neighbors[k].door_in,"woody",&p))return -1;
 *hp=p.x;int dy=b->offset.y-a->offset.y,dx=b->offset.x-a->offset.x;
 int vertical=p.y<a->path_start.y-16||abs(dy)>abs(dx);
 *dir=vertical?(dy<0?-1:1):(dx<0?-1:1);
 if(vertical)return 0;return abs(edge_for(r,*dir)-p.x)<43?1:2;
}
static void fresh(int room,int x){nfh_runtime_init(&st,&d,&s);st.has_neighbor=0;st.animate_doors=1;st.room=room;st.x=x;st.score=200;}
static int do_route(int r,int k,int cls,int dir,int hp,int *early,int *explicit_prompt){
 int dst=ri(s.rooms[r].neighbors[k].name);
 if(cls==2){
  /* Walk through the interior door's proximity without automatically leaving. */
  int from=(int)st.x;
  nfh_runtime_step(&st,&d,&s,dir<0?NFH_RT_WALK_LEFT:NFH_RT_WALK_RIGHT);
  if(st.room!=r){(*early)++;return 0;}
  if(abs((int)st.x-hp)>24){for(int j=0;j<100&&abs((int)st.x-hp)>4;j++)nfh_runtime_step(&st,&d,&s,st.x<hp?NFH_RT_WALK_RIGHT:NFH_RT_WALK_LEFT);}
  if(st.room!=r)return 0;
  /* Same input path as UP/DOWN+R followed by X; no state write. */
  for(int j=0;j<30&&st.route_hint!=k;j++)nfh_runtime_step(&st,&d,&s,NFH_RT_ROUTE_NEXT);
  NfhContextPrompt prompts[3];int n=nfh_runtime_prompts(&st,&d,&s,0,prompts);for(int j=0;j<n;j++)if(prompts[j].action==NFH_CTX_DOOR)(*explicit_prompt)++;
  (void)from;nfh_runtime_step(&st,&d,&s,NFH_RT_INTERACT);
 }else {
  NfhRuntimeInput in=cls==0?(dir<0?NFH_RT_MOVE_UP:NFH_RT_MOVE_DOWN):(dir<0?NFH_RT_WALK_LEFT:NFH_RT_WALK_RIGHT);
  for(int j=0;j<50&&st.room==r&&st.phase==NFH_RT_PLAYING;j++){
   float x=st.x;nfh_runtime_step(&st,&d,&s,in);
   if(cls==1&&st.room!=r&&(x+4*dir-edge_for(r,dir))*dir<=0)(*early)++;
  }
 }
 return st.room==dst&&st.player_door.left>0;
}
static int timing_count=0,frame_samples=0,min_ticks=9999,max_ticks=0,total_old=0,total_new=0;
static int verify_clock(void){
 const NfhDoorTransit initial=st.player_door;
 static const int ent[]={19,16,10},lv[]={25,24,26};
 if(initial.src_kind<0||initial.src_kind>2||initial.dst_kind<0||initial.dst_kind>2)return 0;
 int sf=ent[initial.src_kind],df=lv[initial.dst_kind],total=(sf>df?sf:df)*5;
 if(initial.total!=total||initial.left!=total||initial.leave_frames!=sf||initial.enter_frames!=df)return 0;
 const float landing=st.x;const int dest=st.room;
 for(int elapsed=0;elapsed<total;elapsed++){
  if(st.player_door.left!=total-elapsed||st.room!=dest||st.x!=landing||nfh_runtime_door_frame(&st.player_door,1)!=(elapsed/5<sf?elapsed/5:sf-1)||nfh_runtime_door_frame(&st.player_door,0)!=(elapsed/5<df?elapsed/5:df-1))return 0;
  ++frame_samples;nfh_runtime_step(&st,&d,&s,NFH_RT_NONE);
 }
 if(st.player_door.left!=0||nfh_runtime_door_frame(&st.player_door,1)!=-1||nfh_runtime_door_frame(&st.player_door,0)!=-1)return 0;
 timing_count++;if(total<min_ticks)min_ticks=total;if(total>max_ticks)max_ticks=total;
 total_old+=(sf+df)*5;total_new+=total;return 1;
}
int main(void){
 const char*ids[]={"level_DIY","level_art","level_barbecue","level_bath","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
 int total[3]={0},pass[3]={0},reverse[3]={0},early=0,explicit_prompt=0,reserved=0,npc_count=0,npc_kinds[3]={0};
 for(int e=0;e<17;e++){char p[256];snprintf(p,sizeof p,"runtime_data/episodes/%s/gameplay.json",ids[e]);if(!nfh_gameplay_load(p,&d))return 1;snprintf(p,sizeof p,"runtime_data/episodes/%s/scene.json",ids[e]);if(!nfh_pc_scene_load(p,&s))return 1;
  for(int r=0;r<s.room_count;r++)for(int k=0;k<s.rooms[r].neighbor_count;k++){
   NfhPcEntity*q=&s.rooms[r].neighbors[k];int dst=ri(q->name),dir,hp,cl=classify(r,k,&dir,&hp);if(cl<0)return 2;total[cl]++;
   NfhGpiPoint out;if(!nfh_runtime_find_hotspot(&d,q->door_out,"woody_out",&out)&&!nfh_runtime_find_hotspot(&d,q->door_out,"woody",&out))return 3;
   int rk=-1;for(int j=0;j<s.rooms[dst].neighbor_count;j++){NfhPcEntity*z=&s.rooms[dst].neighbors[j];if(!strcmp(z->name,s.rooms[r].id)&&!strcmp(z->door_in,q->door_out)&&!strcmp(z->door_out,q->door_in)){rk=j;break;}}if(rk<0)return 4;
   fresh(r,hp);st.neighbor_door=(NfhDoorTransit){.from=dst,.to=r,.route=rk,.total=999,.left=999};
   int dummy_prompt=0;if(do_route(r,k,cl,dir,hp,&early,&dummy_prompt)||st.room!=r||st.player_door.left){printf("FAIL reserved %s %d>%d\n",ids[e],r,dst);return 8;}reserved++;
   fresh(r,hp);int a=do_route(r,k,cl,dir,hp,&early,&explicit_prompt);if(a)a=verify_clock();pass[cl]+=a;
   fresh(dst,out.x);int d2,h2,c2=classify(dst,rk,&d2,&h2);int b=do_route(dst,rk,c2,d2,h2,&early,&explicit_prompt);if(b)b=verify_clock();reverse[cl]+=b;
   if(!a||!b)printf("FAIL %s %s>%s type=%d direct=%d back=%d pos=%0.0f\n",ids[e],s.rooms[r].id,s.rooms[dst].id,cl,a,b,st.x);
  }
  nfh_runtime_init(&st,&d,&s);st.animate_doors=1;st.hidden=1;unsigned last=0;int prior_left=0;
  if(st.has_neighbor)for(int f=0;f<24000&&st.phase==NFH_RT_PLAYING;f++){
   nfh_runtime_step(&st,&d,&s,NFH_RT_NONE);NfhDoorTransit*t=&st.neighbor_door;
   if(t->serial!=last){static const int ent[]={20,20,12},lv[]={20,20,23};last=t->serial;
    int src=t->src_kind,dst=t->dst_kind;if(src<0||src>2||dst<0||dst>2||t->leave_frames!=ent[src]||t->enter_frames!=lv[dst]||t->total!=(ent[src]>lv[dst]?ent[src]:lv[dst])*5||t->left!=t->total||st.neighbor_room!=t->to){printf("FAIL NPC start %s\n",ids[e]);return 9;}
    npc_kinds[src]++;npc_count++;
   }else if(prior_left>0&&t->left!=prior_left-1){printf("FAIL NPC countdown %s\n",ids[e]);return 10;}
   if(t->left>0&&(nfh_runtime_door_frame(t,1)<0||nfh_runtime_door_frame(t,0)<0||st.neighbor_room!=t->to))return 11;
   prior_left=t->left;
  }
  if(!strcmp(ids[e],"level_peep")){
   int room=ri("kit"),n=0;fresh(room,330);
   while(st.x>298&&n++<30)nfh_runtime_step(&st,&d,&s,NFH_RT_WALK_LEFT);
   if(st.room!=room||st.x<294||st.x>298){printf("FAIL microwave room=%d x=%f\n",st.room,st.x);return 5;}
   printf("PASS microwave actual hotspot x=%.0f room=%s\n",st.x,s.rooms[st.room].id);
  }
 }
 int all=0,ok=0,back=0;for(int i=0;i<3;i++){printf("CLASS %d %d/%d reverse=%d/%d\n",i,pass[i],total[i],reverse[i],total[i]);all+=total[i];ok+=pass[i];back+=reverse[i];}
 printf("TOTAL %d direct=%d reverse=%d premature=%d explicit_prompt_count=%d\n",all,ok,back,early,explicit_prompt);
 printf("CLOCK %d transfers %d visual ticks min=%d max=%d sequential=%d concurrent=%d\n",timing_count,frame_samples,min_ticks,max_ticks,total_old,total_new);printf("RESERVED %d/%d NPC_ACTUAL_TRANSITS=%d kinds=%d/%d/%d\n",reserved,all,npc_count,npc_kinds[0],npc_kinds[1],npc_kinds[2]);return ok==all&&back==all&&!early&&timing_count==all*2&&reserved==all&&npc_kinds[0]&&npc_kinds[1]&&npc_kinds[2]?0:7;
}
