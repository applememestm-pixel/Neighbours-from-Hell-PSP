#include <assert.h>
#include <stdio.h>
#include "menu_nav.h"
int main(void){assert(nfh_episode_grid_step(0,0)==0);assert(nfh_episode_grid_step(5,1)==5);assert(nfh_episode_grid_step(6,0)==6);assert(nfh_episode_grid_step(0,2)==0);assert(nfh_episode_grid_step(0,3)==6);assert(nfh_episode_grid_step(12,3)==12);assert(nfh_episode_grid_step(16,1)==16);assert(nfh_episode_grid_step(16,2)==10);assert(nfh_episode_grid_step(11,3)==11);assert(nfh_episode_grid_step(99,3)==16);puts("episode grid navigation: PASS (17 cells, 6 columns, boundary-safe)");return 0;}
