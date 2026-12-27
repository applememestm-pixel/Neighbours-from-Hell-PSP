#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "src-v6/engine/pc_import/episode_visuals.h"
#include "src-v6/engine/pc_import/gameplay_import.h"
#include "src-v6/engine/pc_import/pc_scene.h"
static const char *ids[]={"level_DIY","level_art","level_barbecue","level_bath","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
static NfhVisualEpisode v;static NfhPcScene s;static NfhGameplayEpisode g;
int main(void){int tile_total=0,object_total=0,frame_total=0;for(unsigned e=0;e<sizeof(ids)/sizeof(ids[0]);e++){char p[256];snprintf(p,sizeof(p),"runtime_data/episodes/%s/visuals.json",ids[e]);assert(nfh_visual_load(p,&v));assert(!strcmp(v.id,ids[e]));assert(v.world_w>0&&v.world_h>0&&v.house_count>0&&v.woody_count>0);for(int i=0;i<v.house_count;i++){FILE*f=fopen(v.house[i].file,"rb");assert(f);fclose(f);}for(int i=0;i<v.woody_count;i++){FILE*f=fopen(v.woody[i].file,"rb");assert(f);fclose(f);}for(int i=0;i<v.neighbor_count;i++){FILE*f=fopen(v.neighbor[i].file,"rb");assert(f);fclose(f);}snprintf(p,sizeof(p),"runtime_data/episodes/%s/scene.json",ids[e]);assert(nfh_pc_scene_load(p,&s));snprintf(p,sizeof(p),"runtime_data/episodes/%s/gameplay.json",ids[e]);assert(nfh_gameplay_load(p,&g));for(int r=0;r<s.room_count;r++)for(int j=0;j<s.rooms[r].object_count;j++){int vi=nfh_visual_find_object(&v,s.rooms[r].objects[j].name);if(vi>=0){FILE*f=fopen(v.objects[vi].still.file,"rb");assert(f);fclose(f);object_total++;}}tile_total+=v.house_count;frame_total+=v.neighbor_count;printf("PASS %-16s house=%d object_sprites=%d neighbor_frames=%d\n",ids[e],v.house_count,object_total, v.neighbor_count);}
printf("PASS visual resource paths: tiles=%d objects=%d neighbor frames=%d\n",tile_total,object_total,frame_total);return 0;}
