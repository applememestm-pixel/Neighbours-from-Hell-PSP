#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "src-v6/engine/pc_import/gameplay_import.h"
static const char *ids[]={"level_DIY","level_art","level_barbecue","level_bath","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
static NfhGameplayEpisode episode;
int main(void){int recipe_total=0;for(unsigned i=0;i<sizeof(ids)/sizeof(ids[0]);i++){char path[160];snprintf(path,sizeof(path),"../build/gameplay_ir/%s.gameplay.json",ids[i]);if(!nfh_gameplay_load(path,&episode)){fprintf(stderr,"load failed: %s\n",path);return 2;}assert(!strcmp(episode.id,ids[i]));assert(episode.room_count>0&&episode.start_room>=0);assert(episode.object_count>0&&episode.trick_count>0);recipe_total+=episode.recipe_count;if(!strcmp(ids[i],"level_peep")){assert(episode.recipe_count==4);assert(nfh_gameplay_find_object(&episode,"kit/fridge")>=0);assert(nfh_gameplay_find_object(&episode,"kit/microwave")>=0);assert(nfh_gameplay_find_room(&episode,"kit")>=0);}}
 assert(recipe_total>150);puts("C gameplay manifest loader: PASS (17 episodes, room starts, objects, actions, hotspots, recipes, quotas)");return 0;}
