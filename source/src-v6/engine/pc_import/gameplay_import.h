#ifndef NFH_GAMEPLAY_IMPORT_H
#define NFH_GAMEPLAY_IMPORT_H
#define NFH_GPI_MAX_ROOMS 16
#define NFH_GPI_MAX_OBJECTS 128
#define NFH_GPI_MAX_INVENTORY_SOURCES 64
#define NFH_GPI_MAX_HOTSPOTS 16
#define NFH_GPI_MAX_CONTENTS 8
#define NFH_GPI_MAX_ACTIONS 32
#define NFH_GPI_MAX_STD_ACTIONS 8
#define NFH_GPI_MAX_ROUTES 16
#define NFH_GPI_MAX_RECIPES 128
#define NFH_GPI_MAX_INGREDIENTS 8
#define NFH_GPI_MAX_TRIGGERS 64
#define NFH_GPI_MAX_TRICKS 64
#define NFH_GPI_NAME_MAX 64

typedef struct { int x,y; } NfhGpiPoint;
typedef struct { char name[NFH_GPI_NAME_MAX]; NfhGpiPoint offset; } NfhGpiHotspot;
typedef struct { char name[NFH_GPI_NAME_MAX]; int count; } NfhGpiContent;
typedef struct { char name[NFH_GPI_NAME_MAX],actor[NFH_GPI_NAME_MAX],actor_anim[NFH_GPI_NAME_MAX],actor_next_anim[NFH_GPI_NAME_MAX],object_anim[NFH_GPI_NAME_MAX],object_next_anim[NFH_GPI_NAME_MAX],time[16]; int noise; } NfhGpiAction;
typedef struct { char id[NFH_GPI_NAME_MAX],kind[16],gfx[NFH_GPI_NAME_MAX]; int hotspot_count,content_count,action_count,stdaction_count,flag_count; NfhGpiHotspot hotspots[NFH_GPI_MAX_HOTSPOTS]; NfhGpiContent contents[NFH_GPI_MAX_CONTENTS]; NfhGpiAction actions[NFH_GPI_MAX_ACTIONS]; char stdactions[NFH_GPI_MAX_STD_ACTIONS][NFH_GPI_NAME_MAX]; char flags[NFH_GPI_MAX_STD_ACTIONS][NFH_GPI_NAME_MAX]; } NfhGpiObject;
typedef struct { char name[NFH_GPI_NAME_MAX]; int remove; } NfhGpiIngredient;
typedef struct { char target[NFH_GPI_NAME_MAX]; int trick,wrong,reachable,ingredient_count; NfhGpiIngredient ingredients[NFH_GPI_MAX_INGREDIENTS]; } NfhGpiRecipe;
typedef struct { char name[NFH_GPI_NAME_MAX]; int quota[4]; } NfhGpiTrick;
typedef struct { char object[NFH_GPI_NAME_MAX],position[24],type[24],actor[NFH_GPI_NAME_MAX],behavior[NFH_GPI_NAME_MAX]; } NfhGpiTrigger;
typedef struct { char id[NFH_GPI_NAME_MAX]; NfhGpiPoint offset,path_start,path_end; int object_count,route_count; char object_ids[NFH_GPI_MAX_OBJECTS][NFH_GPI_NAME_MAX]; } NfhGpiRoom;
typedef struct { char id[NFH_GPI_NAME_MAX]; int time_source_ticks,min_quota,angry_time,room_count,object_count,recipe_count,trick_count,trigger_count,inventory_source_count,start_room; char inventory_sources[NFH_GPI_MAX_INVENTORY_SOURCES][NFH_GPI_NAME_MAX]; NfhGpiPoint start_position; NfhGpiRoom rooms[NFH_GPI_MAX_ROOMS]; NfhGpiObject objects[NFH_GPI_MAX_OBJECTS]; NfhGpiRecipe recipes[NFH_GPI_MAX_RECIPES]; NfhGpiTrick tricks[NFH_GPI_MAX_TRICKS]; NfhGpiTrigger triggers[NFH_GPI_MAX_TRIGGERS]; } NfhGameplayEpisode;
/* Load one normalized gameplay IR file. Returns 1 only when bounded parsing succeeds. */
int nfh_gameplay_load(const char *path,NfhGameplayEpisode *out);
int nfh_gameplay_find_room(const NfhGameplayEpisode *data,const char *id);
int nfh_gameplay_find_object(const NfhGameplayEpisode *data,const char *id);
#endif
