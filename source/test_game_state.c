#include "game_state.h"
#include <assert.h>
#include <stdio.h>
static void move_to(NfhGameState*g,float x){while(g->x<x-4)nfh_game_update(g,NFH_ACT_RIGHT);while(g->x>x+4)nfh_game_update(g,NFH_ACT_LEFT);}
static void interact_at(NfhGameState*g,float x){move_to(g,x);nfh_game_update(g,NFH_ACT_INTERACT);}
static void enter_anc(NfhGameState*g){interact_at(g,400);assert(g->room==NFH_ROOM_ANC);}
static void full_episode(void){
 NfhGameState g;nfh_game_init(&g);nfh_game_update(&g,NFH_ACT_PAUSE);assert(g.phase==NFH_PAUSED);unsigned tick=g.tick;nfh_game_update(&g,NFH_ACT_NONE);assert(g.tick==tick);nfh_game_update(&g,NFH_ACT_PAUSE);assert(g.phase==NFH_PLAYING);
 enter_anc(&g);interact_at(&g,640);assert(g.inventory&NFH_ITEM_FARTBAG);interact_at(&g,400);assert(g.room==NFH_ROOM_TOI);interact_at(&g,405);assert(g.inventory&NFH_ITEM_SUPERGLUE);interact_at(&g,552);assert(g.room==NFH_ROOM_ANC);interact_at(&g,483);assert(g.room==NFH_ROOM_KIT);
 interact_at(&g,640);assert(g.inventory&NFH_ITEM_EGG);interact_at(&g,298);assert(g.microwave_dirty&&!(g.inventory&NFH_ITEM_EGG));interact_at(&g,680);assert(g.pranks_ready&NFH_TRICK_BINOCULARS);assert(!(g.inventory&NFH_ITEM_SUPERGLUE));
 interact_at(&g,483);assert(g.room==NFH_ROOM_ANC);interact_at(&g,386);assert(g.hidden);
 while(g.neighbor_room!=NFH_ROOM_KIT&&g.tick<1200)nfh_game_update(&g,NFH_ACT_NONE);
 assert(g.neighbor_room==NFH_ROOM_KIT);
 interact_at(&g,483);assert(g.room==NFH_ROOM_KIT&&!g.hidden);interact_at(&g,400);assert(g.room==NFH_ROOM_LIR);interact_at(&g,200);assert(g.pranks_ready&NFH_TRICK_ANTENNA);interact_at(&g,425);assert(g.pranks_ready&NFH_TRICK_SOFA);assert(!(g.inventory&NFH_ITEM_FARTBAG));
 interact_at(&g,483);assert(g.room==NFH_ROOM_ANC);interact_at(&g,386);assert(g.hidden);
 for(int i=0;i<1000&&g.phase==NFH_PLAYING;i++)nfh_game_update(&g,NFH_ACT_NONE);
 assert(g.phase==NFH_WON&&g.pranks_triggered==NFH_TRICK_ALL&&g.prank_count==4&&g.score==91);
 nfh_game_update(&g,NFH_ACT_CANCEL);assert(g.phase==NFH_PLAYING&&g.prank_count==0&&g.room==NFH_ROOM_FRO);
}
static void caught_and_restart(void){NfhGameState g;nfh_game_init(&g);enter_anc(&g);interact_at(&g,483);assert(g.room==NFH_ROOM_KIT);interact_at(&g,640);interact_at(&g,298);for(int i=0;i<1200&&g.phase==NFH_PLAYING;i++)nfh_game_update(&g,NFH_ACT_NONE);assert(g.phase==NFH_CAUGHT);nfh_game_update(&g,NFH_ACT_CANCEL);assert(g.phase==NFH_PLAYING&&g.room==NFH_ROOM_FRO);}
int main(void){full_episode();caught_and_restart();puts("level_peep deterministic flow: PASS (routes, 3 inventory items, 4 recipes, patrol, detection, win, caught, pause, restart)");return 0;}
