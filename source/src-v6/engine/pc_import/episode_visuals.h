#ifndef NFH_EPISODE_VISUALS_H
#define NFH_EPISODE_VISUALS_H
#define NFH_VIS_MAX_TILES 16
#define NFH_VIS_MAX_OBJECTS 128
#define NFH_VIS_MAX_FRAMES 16
#define NFH_VIS_PATH_MAX 256
#define NFH_VIS_NAME_MAX 64
typedef struct { char file[NFH_VIS_PATH_MAX]; int x,y,w,h; } NfhVisualFrame;
typedef struct { char name[NFH_VIS_NAME_MAX]; NfhVisualFrame still; } NfhVisualObject;
typedef struct {
 char id[NFH_VIS_NAME_MAX]; int world_w,world_h;
 int house_count,object_count,woody_count,neighbor_count;
 NfhVisualFrame house[NFH_VIS_MAX_TILES];
 NfhVisualObject objects[NFH_VIS_MAX_OBJECTS];
 NfhVisualFrame woody[NFH_VIS_MAX_FRAMES],neighbor[NFH_VIS_MAX_FRAMES];
} NfhVisualEpisode;
int nfh_visual_load(const char *path,NfhVisualEpisode *out);
int nfh_visual_find_object(const NfhVisualEpisode *data,const char *name);
#endif
