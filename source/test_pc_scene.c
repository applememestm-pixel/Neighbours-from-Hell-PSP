#include <stdio.h>
#include <string.h>
#include "src-v6/engine/pc_import/pc_scene.h"

int main(int argc, char **argv) {
    static const char *ids[] = {"level_DIY","level_art","level_barbecue","level_bath","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
    char path[512];
    int total_rooms = 0, total_routes = 0;
    if (argc != 2) { fprintf(stderr, "usage: %s runtime_data/episodes\n", argv[0]); return 2; }
    for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i) {
        NfhPcScene scene;
        snprintf(path, sizeof(path), "%s/%s/scene.json", argv[1], ids[i]);
        if (!nfh_pc_scene_load(path, &scene) || strcmp(scene.id, ids[i]) != 0) {
            fprintf(stderr, "FAIL %s\n", ids[i]); return 1;
        }
        total_rooms += scene.room_count;
        total_routes += nfh_pc_scene_route_count(&scene);
        printf("PASS %-16s rooms=%d routes=%d world=%dx%d\n", scene.id, scene.room_count, nfh_pc_scene_route_count(&scene), scene.world_size.x, scene.world_size.y);
    }
    printf("PASS all %zu scenes, %d rooms, %d reciprocal routes\n", sizeof(ids) / sizeof(ids[0]), total_rooms, total_routes);
    return total_rooms == 106 && total_routes == 210 ? 0 : 1;
}
