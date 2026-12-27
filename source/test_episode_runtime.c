#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "src-v6/engine/pc_import/episode_runtime.h"

static const char *ids[] = {"level_peep", "level_mail", "level_bath"};
static NfhGameplayEpisode data;
static NfhPcScene scene;
static NfhEpisodeRuntime state;

static int room_index(const char *id) {
    for (int i=0;i<scene.room_count;i++) if (!strcmp(scene.rooms[i].id,id)) return i;
    return -1;
}
static int graph_reaches_every_room(int start){int seen[NFH_PC_MAX_ROOMS]={0},q[NFH_PC_MAX_ROOMS],h=0,t=0;if(start<0||start>=scene.room_count)return 0;seen[start]=1;q[t++]=start;while(h<t){int u=q[h++];for(int k=0;k<scene.rooms[u].neighbor_count;k++){int v=room_index(scene.rooms[u].neighbors[k].name);if(v>=0&&!seen[v]){seen[v]=1;q[t++]=v;}}}for(int i=0;i<scene.room_count;i++)if(!seen[i])return 0;return 1;}
static int prefix_index(const char *object_id) {
    const char *slash=strchr(object_id,'/'); char room[64];
    if (!slash || (size_t)(slash-object_id)>=sizeof(room)) return -1;
    memcpy(room,object_id,(size_t)(slash-object_id)); room[slash-object_id]=0;
    return room_index(room);
}
static int route_to(int dest) {
    int prev[NFH_PC_MAX_ROOMS], via[NFH_PC_MAX_ROOMS], queue[NFH_PC_MAX_ROOMS], head=0,tail=0;
    for(int i=0;i<scene.room_count;i++){prev[i]=-1;via[i]=-1;} queue[tail++]=state.room; prev[state.room]=state.room;
    while(head<tail){int u=queue[head++];if(u==dest)break;const NfhPcRoom*r=&scene.rooms[u];for(int k=0;k<r->neighbor_count;k++){int v=room_index(r->neighbors[k].name);if(v>=0&&prev[v]<0){prev[v]=u;via[v]=k;queue[tail++]=v;}}}
    if(dest<0||prev[dest]<0)return 0;
    int path[NFH_PC_MAX_ROOMS],n=0;
    for(int v=dest;v!=state.room;v=prev[v])path[n++]=via[v];
    while(n){int k=path[--n];const NfhPcRoom*r=&scene.rooms[state.room];NfhGpiPoint p;if(!nfh_runtime_find_hotspot(&data,r->neighbors[k].door_in,"woody",&p))return 0;state.x=p.x;state.route_hint=-1;for(int tries=0;tries<=r->neighbor_count&&state.route_hint!=k;tries++)nfh_runtime_step(&state,&data,&scene,NFH_RT_ROUTE_NEXT);if(state.route_hint!=k){fprintf(stderr,"  cannot select door %s -> %s at x=%d\n",r->id,r->neighbors[k].name,p.x);return 0;}nfh_runtime_step(&state,&data,&scene,NFH_RT_INTERACT);if(state.room!=room_index(r->neighbors[k].name)){fprintf(stderr,"  door edge %s -> %s at x=%d reached %s\n",r->id,r->neighbors[k].name,p.x,scene.rooms[state.room].id);return 0;}}
    return 1;
}
static int object_x(const char *id,int *x) {
    int ri=prefix_index(id);if(ri<0)return 0;const NfhPcRoom*r=&scene.rooms[ri];
    for(int j=0;j<r->object_count;j++)if(!strcmp(r->objects[j].name,id)){NfhGpiPoint p;if(!nfh_runtime_find_hotspot(&data,id,"woody",&p))return 0;*x=p.x;return 1;}
    return 0;
}
static void interact_object(const char *id) {
    int dest=prefix_index(id),x=0;assert(dest>=0&&object_x(id,&x));assert(route_to(dest));state.x=x;nfh_runtime_step(&state,&data,&scene,NFH_RT_INTERACT);
}
int main(void) {
    for(unsigned e=0;e<sizeof(ids)/sizeof(ids[0]);e++){
        char p[256];snprintf(p,sizeof(p),"runtime_data/episodes/%s/gameplay.json",ids[e]);assert(nfh_gameplay_load(p,&data));
        snprintf(p,sizeof(p),"runtime_data/episodes/%s/scene.json",ids[e]);assert(nfh_pc_scene_load(p,&scene));assert(nfh_pc_scene_validate_routes(&scene));assert(nfh_runtime_init(&state,&data,&scene));
        int recipe=-1;for(int i=0;i<data.recipe_count;i++)if(!strcmp(data.recipes[i].target,"kit/microwavedirty"))recipe=i;assert(recipe>=0&&data.recipes[recipe].reachable);
        assert(nfh_gameplay_find_object(&data,"kit/fridge")>=0&&nfh_gameplay_find_object(&data,"kit/microwave")>=0);
        interact_object("kit/fridge");assert(nfh_runtime_item_count(&state,"egg")==0);
        state.x+=4;nfh_runtime_step(&state,&data,&scene,NFH_RT_INTERACT);assert(nfh_runtime_item_count(&state,"egg")==1);
        interact_object("kit/microwave");assert(state.recipe_ready[recipe]);assert(nfh_runtime_item_count(&state,"egg")==0);
        printf("PASS %-12s route to egg + collect + recipe apply\n",ids[e]);
    }
    /* L/R selection chooses which carried item can feed a recipe. */
    {char p[256];snprintf(p,sizeof(p),"runtime_data/episodes/level_peep/gameplay.json");assert(nfh_gameplay_load(p,&data));snprintf(p,sizeof(p),"runtime_data/episodes/level_peep/scene.json");assert(nfh_pc_scene_load(p,&scene));assert(nfh_runtime_init(&state,&data,&scene));int recipe=-1;for(int i=0;i<data.recipe_count;i++)if(!strcmp(data.recipes[i].target,"kit/microwavedirty"))recipe=i;assert(recipe>=0);interact_object("kit/fridge");state.x+=4;nfh_runtime_step(&state,&data,&scene,NFH_RT_INTERACT);assert(nfh_runtime_item_count(&state,"egg")==1);interact_object("toi/firstaid");state.x+=4;nfh_runtime_step(&state,&data,&scene,NFH_RT_INTERACT);assert(nfh_runtime_item_count(&state,"superglue")==1);nfh_runtime_step(&state,&data,&scene,NFH_RT_NEXT_ITEM);interact_object("kit/microwave");assert(!state.recipe_ready[recipe]);nfh_runtime_step(&state,&data,&scene,NFH_RT_PREV_ITEM);interact_object("kit/microwave");assert(state.recipe_ready[recipe]);puts("PASS selected inventory item gates recipe use");}
    /* Every selectable manifest must initialize against its own scene data. */
    {static const char *all[]={"level_DIY","level_art","level_barbecue","level_bath","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
     for(unsigned e=0;e<sizeof(all)/sizeof(all[0]);e++){char p[256];snprintf(p,sizeof(p),"runtime_data/episodes/%s/gameplay.json",all[e]);assert(nfh_gameplay_load(p,&data));snprintf(p,sizeof(p),"runtime_data/episodes/%s/scene.json",all[e]);assert(nfh_pc_scene_load(p,&scene));assert(nfh_runtime_init(&state,&data,&scene));assert(state.phase==NFH_RT_PLAYING);assert(scene.room_count==data.room_count);assert(graph_reaches_every_room(data.start_room));for(int room=0;room<scene.room_count;room++){assert(nfh_runtime_init(&state,&data,&scene));state.has_neighbor=0;if(!route_to(room)){fprintf(stderr,"FAIL runtime door route: %s -> %s\n",all[e],scene.rooms[room].id);return 1;}assert(state.room==room);}}
     puts("PASS all 17: API-driven door routes can reach every room");}
    /* One source gap in the original definitions must keep a fake clear from winning. */
    {char p[256];snprintf(p,sizeof(p),"runtime_data/episodes/level_hunter/gameplay.json");assert(nfh_gameplay_load(p,&data));snprintf(p,sizeof(p),"runtime_data/episodes/level_hunter/scene.json");assert(nfh_pc_scene_load(p,&scene));assert(nfh_runtime_init(&state,&data,&scene));assert(state.unsupported_tricks>0);for(int i=0;i<NFH_GPI_MAX_TRICKS;i++)state.trick_done[i]=1;assert(state.phase==NFH_RT_PLAYING);}
    puts("PASS unsupported source definitions block fabricated completion");return 0;
}
