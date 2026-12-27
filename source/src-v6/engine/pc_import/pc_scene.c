#include "pc_scene.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../json/cJSON.h"

static int copy_text(char *dst, size_t cap, const cJSON *v) {
    size_t n;
    if (!cJSON_IsString(v) || v->valuestring == NULL || cap == 0) return 0;
    n = strlen(v->valuestring);
    if (n >= cap) return 0;
    memcpy(dst, v->valuestring, n + 1);
    return 1;
}
static int optional_text(char *dst, size_t cap, const cJSON *v) {
    if (v == NULL) { dst[0] = '\0'; return 1; }
    return copy_text(dst, cap, v);
}
static int number(const cJSON *v, int *out) {
    if (!cJSON_IsNumber(v) || v->valuedouble < -2147483647.0 || v->valuedouble > 2147483647.0) return 0;
    *out = (int)v->valuedouble;
    return 1;
}
static int integer_text(const cJSON *v, int *out) {
    char *end;
    long n;
    if (!cJSON_IsString(v) || v->valuestring == NULL) return 0;
    n = strtol(v->valuestring, &end, 10);
    if (end == v->valuestring || *end != '\0' || n < -2147483647L || n > 2147483647L) return 0;
    *out = (int)n;
    return 1;
}
static int point(const cJSON *v, NfhPcPoint *out) {
    return cJSON_IsArray(v) && cJSON_GetArraySize(v) == 2 &&
        number(cJSON_GetArrayItem(v, 0), &out->x) && number(cJSON_GetArrayItem(v, 1), &out->y);
}
static int boolean_text(const cJSON *v, int *out) {
    if (!cJSON_IsString(v) || v->valuestring == NULL) return 0;
    if (strcmp(v->valuestring, "true") == 0) { *out = 1; return 1; }
    if (strcmp(v->valuestring, "false") == 0) { *out = 0; return 1; }
    return 0;
}
static int entity(const cJSON *item, NfhPcEntity *out) {
    const cJSON *attrs = cJSON_GetObjectItemCaseSensitive(item, "attributes");
    const cJSON *v;
    memset(out, 0, sizeof(*out));
    if (!cJSON_IsObject(attrs)) return 0;
    v = cJSON_GetObjectItemCaseSensitive(attrs, "name");
    if (v && !copy_text(out->name, sizeof(out->name), v)) return 0;
    if (!optional_text(out->gfx, sizeof(out->gfx), cJSON_GetObjectItemCaseSensitive(attrs, "gfx"))) return 0;
    if (!optional_text(out->door_in, sizeof(out->door_in), cJSON_GetObjectItemCaseSensitive(attrs, "doorin"))) return 0;
    if (!optional_text(out->door_out, sizeof(out->door_out), cJSON_GetObjectItemCaseSensitive(attrs, "doorout"))) return 0;
    v = cJSON_GetObjectItemCaseSensitive(attrs, "position_pc");
    if (v) { if (!point(v, &out->position)) return 0; out->has_position = 1; }
    v = cJSON_GetObjectItemCaseSensitive(attrs, "layer");
    if (v) { if (!integer_text(v, &out->layer)) return 0; out->has_layer = 1; }
    v = cJSON_GetObjectItemCaseSensitive(attrs, "costs");
    if (v) { if (!integer_text(v, &out->costs)) return 0; out->has_costs = 1; }
    v = cJSON_GetObjectItemCaseSensitive(attrs, "visible");
    if (v) { if (!boolean_text(v, &out->visible)) return 0; out->has_visible = 1; }
    return 1;
}
static int find_room(const NfhPcScene *scene, const char *id) {
    for (int i = 0; i < scene->room_count; ++i) if (strcmp(scene->rooms[i].id, id) == 0) return i;
    return -1;
}
static int has_door(const NfhPcRoom *room, const char *name) {
    for (int i = 0; i < room->door_count; ++i) if (strcmp(room->doors[i].name, name) == 0) return 1;
    return 0;
}
int nfh_pc_scene_route_count(const NfhPcScene *scene) {
    int count = 0;
    if (scene == NULL) return 0;
    for (int i = 0; i < scene->room_count; ++i) count += scene->rooms[i].neighbor_count;
    return count;
}
int nfh_pc_scene_validate_routes(const NfhPcScene *scene) {
    if (scene == NULL || scene->room_count <= 0) return 0;
    for (int i = 0; i < scene->room_count; ++i) {
        const NfhPcRoom *room = &scene->rooms[i];
        for (int j = 0; j < room->neighbor_count; ++j) {
            const NfhPcEntity *route = &room->neighbors[j];
            int dest_index = find_room(scene, route->name);
            int reciprocal = 0;
            if (dest_index < 0 || route->door_in[0] == '\0' || route->door_out[0] == '\0' || !has_door(room, route->door_in)) return 0;
            const NfhPcRoom *dest = &scene->rooms[dest_index];
            if (!has_door(dest, route->door_out)) return 0;
            for (int k = 0; k < dest->neighbor_count; ++k) {
                const NfhPcEntity *back = &dest->neighbors[k];
                if (strcmp(back->name, room->id) == 0 && strcmp(back->door_in, route->door_out) == 0 && strcmp(back->door_out, route->door_in) == 0) reciprocal = 1;
            }
            if (!reciprocal) return 0;
        }
    }
    return 1;
}

int nfh_pc_scene_load(const char *path, NfhPcScene *out) {
    FILE *fp;
    long size;
    char *text;
    cJSON *root = NULL;
    cJSON *files, *level_file, *layout, *rooms, *global_objects;
    int ok = 0;
    if (path == NULL || out == NULL) return 0;
    memset(out, 0, sizeof(*out));
    fp = fopen(path, "rb");
    if (fp == NULL) return 0;
    if (fseek(fp, 0, SEEK_END) != 0 || (size = ftell(fp)) <= 0 || size > 4 * 1024 * 1024 || fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return 0; }
    text = (char *)malloc((size_t)size + 1);
    if (text == NULL) { fclose(fp); return 0; }
    if (fread(text, 1, (size_t)size, fp) != (size_t)size) { free(text); fclose(fp); return 0; }
    fclose(fp); text[size] = '\0';
    root = cJSON_Parse(text); free(text);
    if (!cJSON_IsObject(root)) goto done;
    if (!copy_text(out->id, sizeof(out->id), cJSON_GetObjectItemCaseSensitive(root, "id"))) goto done;
    files = cJSON_GetObjectItemCaseSensitive(root, "files");
    level_file = cJSON_GetObjectItemCaseSensitive(files, "level.xml");
    layout = cJSON_GetObjectItemCaseSensitive(level_file, "scene_layout");
    if (!cJSON_IsObject(layout)) goto done;
    if (!point(cJSON_GetObjectItemCaseSensitive(layout, "world_size_pc"), &out->world_size)) goto done;
    if (!number(cJSON_GetObjectItemCaseSensitive(layout, "angry_time"), &out->angry_time)) goto done;
    rooms = cJSON_GetObjectItemCaseSensitive(layout, "rooms");
    if (!cJSON_IsArray(rooms)) goto done;
    out->room_count = cJSON_GetArraySize(rooms);
    if (out->room_count <= 0 || out->room_count > NFH_PC_MAX_ROOMS) goto done;
    global_objects = cJSON_GetObjectItemCaseSensitive(layout, "global_objects");
    out->global_object_count = cJSON_IsArray(global_objects) ? cJSON_GetArraySize(global_objects) : 0;
    for (int i = 0; i < out->room_count; ++i) {
        const cJSON *src = cJSON_GetArrayItem(rooms, i);
        NfhPcRoom *dst = &out->rooms[i];
        const cJSON *v, *walk, *arr;
        if (!copy_text(dst->id, sizeof(dst->id), cJSON_GetObjectItemCaseSensitive(src, "id"))) goto done;
        if (!point(cJSON_GetObjectItemCaseSensitive(src, "offset_pc"), &dst->offset)) goto done;
        walk = cJSON_GetObjectItemCaseSensitive(src, "walk_path_pc");
        if (!cJSON_IsArray(walk) || cJSON_GetArraySize(walk) != 2 || !point(cJSON_GetArrayItem(walk, 0), &dst->path_start) || !point(cJSON_GetArrayItem(walk, 1), &dst->path_end)) goto done;
        arr = cJSON_GetObjectItemCaseSensitive(src, "floors");
        if (!cJSON_IsArray(arr) || (dst->floor_count = cJSON_GetArraySize(arr)) > NFH_PC_MAX_FLOORS) goto done;
        for (int k = 0; k < dst->floor_count; ++k) {
            const cJSON *attrs = cJSON_GetObjectItemCaseSensitive(cJSON_GetArrayItem(arr, k), "attributes");
            NfhPcFloor *floor = &dst->floors[k];
            if (!cJSON_IsObject(attrs) || !point(cJSON_GetObjectItemCaseSensitive(attrs, "offset_pc"), &floor->offset) || !point(cJSON_GetObjectItemCaseSensitive(attrs, "size_pc"), &floor->size)) goto done;
            v = cJSON_GetObjectItemCaseSensitive(attrs, "hotspot_pc");
            if (v) { if (!point(v, &floor->hotspot)) goto done; floor->has_hotspot = 1; }
            v = cJSON_GetObjectItemCaseSensitive(attrs, "wall");
            if (v) { if (!boolean_text(v, &floor->wall)) goto done; floor->has_wall = 1; }
        }
#define LOAD_ENTITIES(field, countfield, key, maxcount) \
        arr = cJSON_GetObjectItemCaseSensitive(src, key); \
        if (!cJSON_IsArray(arr) || (dst->countfield = cJSON_GetArraySize(arr)) > maxcount) goto done; \
        for (int k = 0; k < dst->countfield; ++k) if (!entity(cJSON_GetArrayItem(arr, k), &dst->field[k])) goto done
        LOAD_ENTITIES(doors, door_count, "doors", NFH_PC_MAX_DOORS);
        LOAD_ENTITIES(objects, object_count, "objects", NFH_PC_MAX_OBJECTS);
        LOAD_ENTITIES(actors, actor_count, "actors", NFH_PC_MAX_ACTORS);
        LOAD_ENTITIES(neighbors, neighbor_count, "neighbors", NFH_PC_MAX_NEIGHBORS);
#undef LOAD_ENTITIES
    }
    ok = nfh_pc_scene_validate_routes(out);
done:
    cJSON_Delete(root);
    if (!ok) memset(out, 0, sizeof(*out));
    return ok;
}
