#include "startup.h"
#include "engine/graphics/g2d.h"
#include <pspkernel.h>
#include <pspctrl.h>
#include <stdio.h>
int nfh_english=0;
static unsigned read_buttons(unsigned *masked){
 SceCtrlData p={0};
 if(sceCtrlPeekBufferPositive(&p,1)<=0)return 0;
 *masked &= p.Buttons;
 return p.Buttons & ~*masked;
}
static int draw_screen(g2dImage *im){
 if(!im)return 0;
 g2d_Clear(BLACK);g2d_DrawImage(im,0,0,WHITE,0,255,G2D_UP_LEFT);return 1;
}
int nfh_startup(unsigned *consumed,volatile int *running){
 FILE *f=fopen("runtime_data/language-v30.cfg","r");
 if(f){int ch=fgetc(f);fclose(f);nfh_english=(ch=='e');}
 int chosen=nfh_english; /* 0 Russian; 1 English, persist default. */
 unsigned old=0, buttons=0;
 g2dImage *selector=g2d_LoadImage("assets_converted/studio/languages.png",G2D_RGBA8888);
 if(!selector){printf("NFH_LANGUAGE missing assets\n");return 0;}
 printf("NFH_LANGUAGE open default=%s\n",chosen?"en":"ru");
 while(*running){
  buttons=read_buttons(consumed);unsigned hit=buttons&~old;old=buttons;
  if(hit&PSP_CTRL_UP)chosen=1;
  if(hit&PSP_CTRL_DOWN)chosen=0;
  if(hit&(PSP_CTRL_CROSS|PSP_CTRL_START)){
   *consumed|=buttons&(PSP_CTRL_CROSS|PSP_CTRL_START);break;
  }
  draw_screen(selector);g2d_DrawRectFilled(150,chosen?104:144,6,24,G2D_RGB(119,205,156),255);
  g2d_Flip(G2D_VSYNC);
 }
 g2d_FlushBatch();g2d_FreeImage(selector);
 if(!*running)return 0;
 nfh_english=chosen;
 f=fopen("runtime_data/language-v30.cfg","w");
 if(f){fprintf(f,"%s\n",chosen?"en":"ru");fclose(f);}
 printf("NFH_LANGUAGE chosen=%s\n",chosen?"en":"ru");
 g2dImage *warn=g2d_LoadImage(chosen?"assets_converted/studio/warning_en.png":"assets_converted/studio/warning_ru.png",G2D_RGBA8888);
 if(!warn){printf("NFH_WARNING missing\n");return 0;}
 printf("NFH_WARNING open language=%s\n",chosen?"en":"ru");
 SceUInt64 begin=sceKernelGetSystemTimeWide();old=0;
 while(*running){
  unsigned elapsed=(unsigned)((sceKernelGetSystemTimeWide()-begin)/1000);
  buttons=read_buttons(consumed);unsigned hit=buttons&~old;old=buttons;
  if((hit&(PSP_CTRL_CROSS|PSP_CTRL_START)) && elapsed>=350){
   *consumed|=buttons&(PSP_CTRL_CROSS|PSP_CTRL_START);
   printf("NFH_WARNING skip ms=%u\n",elapsed);break;
  }
  if(elapsed>=10500){printf("NFH_WARNING natural ms=%u\n",elapsed);break;}
  draw_screen(warn);g2d_DrawRectFilled(0,269,(int)(480*elapsed/10500),3,WHITE,255);g2d_Flip(G2D_VSYNC);
 }
 g2d_FlushBatch();g2d_FreeImage(warn);return *running;
}
