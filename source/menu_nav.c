#include "menu_nav.h"
int nfh_episode_grid_step(int selected,int direction){if(selected<0)selected=0;if(selected>16)selected=16;int col=selected%6;switch(direction){case 0:if(col>0)selected--;break;case 1:if(col<5&&selected<16)selected++;break;case 2:if(selected>=6)selected-=6;break;case 3:if(selected+6<17)selected+=6;break;default:break;}return selected;}
