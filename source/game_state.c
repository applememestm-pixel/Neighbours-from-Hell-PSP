#include "game_state.h"
#include <stdlib.h>
#include <string.h>
static float clampf(float x,float a,float b){return x<a?a:(x>b?b:x);}
void nfh_game_init(NfhGameState*g){memset(g,0,sizeof(*g));g->room=NFH_ROOM_FRO;g->x=380;g->neighbor_room=NFH_ROOM_LIR;g->neighbor_x=500;g->phase=NFH_PLAYING;g->egg_available=g->fartbag_available=g->glue_available=1;g->neighbor_timer=900;}
void nfh_game_restart(NfhGameState*g){nfh_game_init(g);}
const char*nfh_room_name(NfhRoom r){static const char*n[]={"FRO","ANC","KIT","LIR","TOI"};return(unsigned)r<5?n[r]:"?";}
static void enter(NfhGameState*g){
 if(g->room==NFH_ROOM_FRO&&abs((int)g->x-400)<=24){g->room=NFH_ROOM_ANC;g->x=552;g->hidden=0;return;}
 if(g->room==NFH_ROOM_ANC&&abs((int)g->x-483)<=24){g->room=NFH_ROOM_KIT;g->x=483;g->hidden=0;return;}
 if(g->room==NFH_ROOM_ANC&&abs((int)g->x-400)<=24){g->room=NFH_ROOM_TOI;g->x=552;g->hidden=0;return;}
 if(g->room==NFH_ROOM_KIT&&abs((int)g->x-483)<=24){g->room=NFH_ROOM_ANC;g->x=483;g->hidden=0;return;}
 if(g->room==NFH_ROOM_KIT&&abs((int)g->x-400)<=24){g->room=NFH_ROOM_LIR;g->x=552;g->hidden=0;return;}
 if(g->room==NFH_ROOM_LIR&&abs((int)g->x-552)<=24){g->room=NFH_ROOM_KIT;g->x=400;g->hidden=0;return;}
 if(g->room==NFH_ROOM_LIR&&abs((int)g->x-483)<=24){g->room=NFH_ROOM_ANC;g->x=483;g->hidden=0;return;}
 if(g->room==NFH_ROOM_TOI&&abs((int)g->x-552)<=24){g->room=NFH_ROOM_ANC;g->x=400;g->hidden=0;return;}
}
static void set_trick(NfhGameState*g,unsigned bit){if(!(g->pranks_ready&bit))g->pranks_ready|=bit;}
static void interact(NfhGameState*g){
 if(g->room==NFH_ROOM_ANC){
  if(abs((int)g->x-386)<=12){g->hidden=!g->hidden;return;}
  if(g->fartbag_available&&abs((int)g->x-640)<=44){g->fartbag_available=0;g->inventory|=NFH_ITEM_FARTBAG;return;}
  enter(g);return;
 }
 if(g->room==NFH_ROOM_KIT){
  if(g->egg_available&&abs((int)g->x-640)<=44){g->egg_available=0;g->inventory|=NFH_ITEM_EGG;return;}
  if(abs((int)g->x-298)<=44&&(g->inventory&NFH_ITEM_EGG)&&!g->microwave_dirty){g->inventory&=~NFH_ITEM_EGG;g->microwave_dirty=1;set_trick(g,NFH_TRICK_MICROWAVE);return;}
  if(abs((int)g->x-680)<=44&&(g->inventory&NFH_ITEM_SUPERGLUE)){g->inventory&=~NFH_ITEM_SUPERGLUE;set_trick(g,NFH_TRICK_BINOCULARS);return;}
  enter(g);return;
 }
 if(g->room==NFH_ROOM_LIR){
  if(abs((int)g->x-200)<=44){set_trick(g,NFH_TRICK_ANTENNA);return;}
  if(abs((int)g->x-425)<=44&&(g->inventory&NFH_ITEM_FARTBAG)){g->inventory&=~NFH_ITEM_FARTBAG;set_trick(g,NFH_TRICK_SOFA);return;}
  enter(g);return;
 }
 if(g->room==NFH_ROOM_TOI&&g->glue_available&&abs((int)g->x-405)<=44){g->glue_available=0;g->inventory|=NFH_ITEM_SUPERGLUE;return;}
 enter(g);
}
static void trigger_room(NfhGameState*g,unsigned bits){
 unsigned hit=g->pranks_ready&bits&~g->pranks_triggered;
 if(hit&NFH_TRICK_MICROWAVE)g->score+=16;
 if(hit&NFH_TRICK_ANTENNA)g->score+=20;
 if(hit&NFH_TRICK_BINOCULARS)g->score+=30;
 if(hit&NFH_TRICK_SOFA)g->score+=25;
 for(unsigned b=1;b<=NFH_TRICK_SOFA;b<<=1)if(hit&b)++g->prank_count;
 g->pranks_triggered|=hit;if(g->pranks_triggered==NFH_TRICK_ALL){g->phase=NFH_WON;return;}
 g->neighbor_reaction+=g->prank_count?1:0;
}
static void tick_neighbor(NfhGameState*g){
 if(g->neighbor_timer){--g->neighbor_timer;return;}
 if(g->neighbor_room==NFH_ROOM_LIR){trigger_room(g,NFH_TRICK_ANTENNA|NFH_TRICK_SOFA);if(g->phase==NFH_WON)return;g->neighbor_room=NFH_ROOM_KIT;g->neighbor_x=298;g->neighbor_timer=240;return;}
 trigger_room(g,NFH_TRICK_MICROWAVE|NFH_TRICK_BINOCULARS);if(g->phase==NFH_WON)return;g->neighbor_room=NFH_ROOM_LIR;g->neighbor_x=500;g->neighbor_timer=240;
}
void nfh_game_update(NfhGameState*g,NfhAction a){
 if(!g)return;
 if(a==NFH_ACT_CANCEL&&(g->phase==NFH_WON||g->phase==NFH_CAUGHT)){nfh_game_restart(g);return;}
 if(a==NFH_ACT_PAUSE&&(g->phase==NFH_PLAYING||g->phase==NFH_PAUSED)){g->phase=g->phase==NFH_PAUSED?NFH_PLAYING:NFH_PAUSED;return;}
 if(g->phase!=NFH_PLAYING)return;
 if(a==NFH_ACT_LEFT){g->x-=4;g->last_direction=0;}if(a==NFH_ACT_RIGHT){g->x+=4;g->last_direction=1;}
 if(g->room==NFH_ROOM_FRO)g->x=clampf(g->x,50,1840);else if(g->room==NFH_ROOM_ANC)g->x=clampf(g->x,100,840);else if(g->room==NFH_ROOM_KIT)g->x=clampf(g->x,276,688);else if(g->room==NFH_ROOM_LIR)g->x=clampf(g->x,184,770);else g->x=clampf(g->x,402,581);
 if(a==NFH_ACT_INTERACT)interact(g);
 ++g->tick;tick_neighbor(g);
 if(g->phase==NFH_PLAYING&&!g->hidden&&g->room==g->neighbor_room&&abs((int)(g->x-g->neighbor_x))<65)g->phase=NFH_CAUGHT;
}
