#ifndef NFH_EPISODE_RUNTIME_H
#define NFH_EPISODE_RUNTIME_H
#include "gameplay_import.h"
#include "pc_scene.h"
#define NFH_RT_MAX_ITEMS 64
#define NFH_RT_MAX_NEIGHBOR_EVENTS 16
typedef enum { NFH_RT_PLAYING,NFH_RT_PAUSED,NFH_RT_WON,NFH_RT_CAUGHT,NFH_RT_BELOW_QUOTA } NfhRuntimePhase;
typedef enum { NFH_RT_NONE,NFH_RT_LEFT,NFH_RT_RIGHT,NFH_RT_INTERACT,NFH_RT_NEXT_ITEM,NFH_RT_PREV_ITEM,NFH_RT_PAUSE,NFH_RT_CANCEL,NFH_RT_ROUTE_NEXT,NFH_RT_ROUTE_PREV,NFH_RT_TARGET_NEXT,NFH_RT_TARGET_PREV,NFH_RT_FLOOR,NFH_RT_WALK_LEFT,NFH_RT_WALK_RIGHT,NFH_RT_MOVE_UP,NFH_RT_MOVE_DOWN,NFH_RT_HIDE,NFH_RT_INSPECT,NFH_RT_USE_ITEM,NFH_RT_PRIMARY } NfhRuntimeInput;
typedef struct { char name[NFH_GPI_NAME_MAX]; int count; } NfhRuntimeItem;
typedef struct { short object,action,target; } NfhRuntimeNeighborEvent;
typedef enum {NFH_PET_SLEEP,NFH_PET_WAKE,NFH_PET_BARK,NFH_PET_FALL_ASLEEP,NFH_PET_FEED_WAIT,NFH_PET_EAT,NFH_PET_HOT,NFH_PET_FIRE,NFH_PET_WHINE} NfhPetPhase;
typedef struct { int left,total,room,base,priority; char actor[64],object[64],object_anim[64]; } NfhActorVisual;
typedef struct { int from,to,route,src_kind,dst_kind,leave_frames,enter_frames,total,left; unsigned serial; } NfhDoorTransit;
typedef struct {
 NfhRuntimePhase phase;
 unsigned neighbor_visit_mask;
 int room,neighbor_room,neighbor_previous,has_neighbor,hidden,route_hint,target_hint,opened[NFH_GPI_MAX_OBJECTS],used[NFH_GPI_MAX_OBJECTS];
 int active_object[NFH_GPI_MAX_OBJECTS];
 unsigned char dynamic_object[NFH_GPI_MAX_OBJECTS];
 int piano_phone_return,bath_filled,bath_used;
 int sneaking,alarm_room,alarm_search,pet_alarm_room,pet_alarm_frames,pet_cooldown;
 int pending_poison,pending_cookie,pending_nitro,npc_sleeping,pending_fuel,pending_extinguisher,pending_growth;
 int pending_vacuum,pending_soap,pending_book;
 int pending_polish,pending_pipe,pending_fuse,diy_water_prepared,diy_heat_prepared;
 int tutorial_step,peep_stage,peep_wait,peep_anim,peep_duration;
 int pending_candle,pending_laxative,contact_sofa;
 int pending_aftershave,pending_grease;
 int time_limit_on,result_by_timer;
 int angry_cooldown,angry_logic,breakdown_frames,breakdowns;float angry;
 int floor_placed_x[NFH_GPI_MAX_RECIPES];
 unsigned char floor_placed[NFH_GPI_MAX_RECIPES];
 int neighbor_event_count,neighbor_event_index;
 NfhRuntimeNeighborEvent neighbor_events[NFH_RT_MAX_NEIGHBOR_EVENTS];
 int recipe_ready[NFH_GPI_MAX_RECIPES],recipe_triggered[NFH_GPI_MAX_RECIPES],trick_done[NFH_GPI_MAX_TRICKS];
 int inventory_count,selected_item,score,frame,patrol_timer,action_frames,unsupported_tricks;
 float x,neighbor_x;
 char last_action[NFH_GPI_NAME_MAX];
 NfhRuntimeItem inventory[NFH_RT_MAX_ITEMS];
 /* Visual transit is enabled by the PSP front end, and explicitly by transit QA. */
 int animate_doors,door_pending_exit;NfhRuntimeInput door_queued;NfhDoorTransit player_door,neighbor_door;
 /* Native demo auto-walk from canonical XML spawn; timer begins at control. */
 int entry_active,entry_elapsed,gameplay_start_frame;
 /* Actual action presentation and bounded real-play detection. */
 int gameplay_visuals,woody_stun,neighbor_facing,chase_state,chase_timer,neighbor_intent,action_reaction;
 NfhActorVisual woody_visual,neighbor_visual;
 /* Source pet visual stages, separate from movement/chase and score. */
 int pet_visual_room,pet_visual_kind,pet_visual_phase,pet_visual_left,pet_visual_total,pet_visual_direction,pet_visual_hot;
 /* One-action storage choreography and deferred prank placement. Appended
    to keep the v55 debug readback layout stable for existing fields. */
 int pickup_stage,pickup_base,pickup_effective,pickup_room;
 int prank_pending,prank_clicked,prank_room,prank_primary,prank_room_arg;
 int score_changed_frame,auto_finish_pending,door_vertical_guard;
 int pet_alarm_kind,prank_recipe;
 int raw_score;

} NfhEpisodeRuntime;
/* Reference leveldata contains original 12 Hz durations (inferred from manual's
   five/six-minute season). Gameplay updates once per nominal 60 Hz vblank. */
/* Exact local PC registration duration, in 60Hz frames; -1 if unmatched. */
int nfh_runtime_source_action_frames(const NfhGameplayEpisode*,const NfhGpiObject*,const NfhGpiAction*);
int nfh_runtime_time_left(const NfhEpisodeRuntime*,const NfhGameplayEpisode*);
int nfh_runtime_start_entry(NfhEpisodeRuntime*,const NfhGameplayEpisode*,const NfhPcScene*);
int nfh_runtime_play_frames(const NfhEpisodeRuntime*);
/* Shared clock for simultaneous source ENTER and destination LEAVE. */
int nfh_runtime_door_frame(const NfhDoorTransit*,int source);
int nfh_runtime_init(NfhEpisodeRuntime *state,const NfhGameplayEpisode *data,const NfhPcScene *scene);
void nfh_runtime_step(NfhEpisodeRuntime *state,const NfhGameplayEpisode *data,const NfhPcScene *scene,NfhRuntimeInput input);
int nfh_runtime_item_count(const NfhEpisodeRuntime *state,const char *name);
int nfh_runtime_find_hotspot(const NfhGameplayEpisode *data,const char *object_id,const char *hotspot_name,NfhGpiPoint *out);
const char *nfh_runtime_pet_clip(const NfhEpisodeRuntime*);
int nfh_runtime_logical_tricks(const NfhGameplayEpisode*,const NfhEpisodeRuntime*);
int nfh_runtime_wc_running(const NfhEpisodeRuntime*,const NfhGameplayEpisode*);
int nfh_runtime_reachable_tricks(const NfhGameplayEpisode *data);
typedef enum { NFH_CTX_NONE,NFH_CTX_LOOK,NFH_CTX_OPEN,NFH_CTX_TAKE,NFH_CTX_USE,NFH_CTX_HIDE,NFH_CTX_LEAVE,NFH_CTX_DOOR,NFH_CTX_USE_ITEM } NfhContextAction;
typedef struct { int button,action; const char *target; int pickup_count; const NfhGpiContent *pickup[NFH_GPI_MAX_CONTENTS]; const char *item; int use_floor; } NfhContextPrompt;
/* 0 cross, 1 circle, 2 square. Read-only view of actual input resolution. */
int nfh_runtime_prompts(const NfhEpisodeRuntime*,const NfhGameplayEpisode*,const NfhPcScene*,int inventory_open,NfhContextPrompt out[3]);
#endif
