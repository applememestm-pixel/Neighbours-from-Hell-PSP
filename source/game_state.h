#ifndef NFH_GAME_STATE_H
#define NFH_GAME_STATE_H
typedef enum { NFH_ROOM_FRO, NFH_ROOM_ANC, NFH_ROOM_KIT, NFH_ROOM_LIR, NFH_ROOM_TOI } NfhRoom;
typedef enum { NFH_PLAYING, NFH_PAUSED, NFH_WON, NFH_CAUGHT } NfhPhase;
typedef enum { NFH_ACT_NONE, NFH_ACT_LEFT, NFH_ACT_RIGHT, NFH_ACT_INTERACT, NFH_ACT_CANCEL, NFH_ACT_PAUSE } NfhAction;
enum { NFH_ITEM_EGG=1u, NFH_ITEM_FARTBAG=2u, NFH_ITEM_SUPERGLUE=4u };
enum { NFH_TRICK_MICROWAVE=1u, NFH_TRICK_ANTENNA=2u, NFH_TRICK_BINOCULARS=4u, NFH_TRICK_SOFA=8u, NFH_TRICK_ALL=15u };
typedef struct {
 NfhRoom room, neighbor_room; float x,neighbor_x; NfhPhase phase;
 unsigned inventory,score,prank_count,pranks_ready,pranks_triggered,tick,neighbor_timer,neighbor_reaction;
 unsigned egg_available,fartbag_available,glue_available,microwave_dirty,hidden,last_direction;
} NfhGameState;
void nfh_game_init(NfhGameState *g);
void nfh_game_update(NfhGameState *g,NfhAction action);
void nfh_game_restart(NfhGameState *g);
const char *nfh_room_name(NfhRoom room);
#endif
