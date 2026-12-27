#ifndef NFH_PC_SCENE_H
#define NFH_PC_SCENE_H

#define NFH_PC_MAX_ROOMS 16
#define NFH_PC_MAX_FLOORS 8
#define NFH_PC_MAX_DOORS 8
#define NFH_PC_MAX_OBJECTS 16
#define NFH_PC_MAX_ACTORS 4
#define NFH_PC_MAX_NEIGHBORS 8
#define NFH_PC_NAME_MAX 64

typedef struct { int x, y; } NfhPcPoint;
typedef struct {
    NfhPcPoint offset, size, hotspot;
    int has_hotspot, has_wall, wall;
} NfhPcFloor;
typedef struct {
    char name[NFH_PC_NAME_MAX];
    char gfx[NFH_PC_NAME_MAX];
    char door_in[NFH_PC_NAME_MAX];
    char door_out[NFH_PC_NAME_MAX];
    NfhPcPoint position;
    int has_position, layer, has_layer, costs, has_costs, visible, has_visible;
} NfhPcEntity;
typedef struct {
    char id[NFH_PC_NAME_MAX];
    NfhPcPoint offset, path_start, path_end;
    int floor_count, door_count, object_count, actor_count, neighbor_count;
    NfhPcFloor floors[NFH_PC_MAX_FLOORS];
    NfhPcEntity doors[NFH_PC_MAX_DOORS];
    NfhPcEntity objects[NFH_PC_MAX_OBJECTS];
    NfhPcEntity actors[NFH_PC_MAX_ACTORS];
    NfhPcEntity neighbors[NFH_PC_MAX_NEIGHBORS];
} NfhPcRoom;
typedef struct {
    char id[NFH_PC_NAME_MAX];
    NfhPcPoint world_size;
    int angry_time, room_count, global_object_count;
    NfhPcRoom rooms[NFH_PC_MAX_ROOMS];
} NfhPcScene;

/* Load one generated scene.json into a bounded PC-coordinate scene definition. */
int nfh_pc_scene_load(const char *path, NfhPcScene *out);
/* Check route destinations and both ends of every room-to-room door link. */
int nfh_pc_scene_validate_routes(const NfhPcScene *scene);
int nfh_pc_scene_route_count(const NfhPcScene *scene);

#endif
