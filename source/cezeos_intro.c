#include "cezeos_intro.h"
#include "engine/graphics/g2d.h"
#include <pspkernel.h>
#include <pspctrl.h>
#include <math.h>
#include <stdio.h>

typedef struct { int sx,sy,w,h,x,y; float dx,dy,start,duration; } IntroPiece;
#include "cezeos_pieces.h"
static float ease(float t) {
    if(t<=0) return 0;
    if(t>=1) return 1;
    return t*t*(3-2*t);
}
int cezeos_intro_play(const char *atlas_path, unsigned int *consumed) {
    *consumed=0;
    g2dImage *atlas=g2d_LoadImage(atlas_path,G2D_RGBA8888);
    if(!atlas){printf("NFH_STUDIO missing\n");return 0;}
    printf("NFH_STUDIO begin\n");
    int reported=0;
    const SceUInt64 begin=sceKernelGetSystemTimeWide();
    for(;;) {
        SceCtrlData pad={0};
        int ok=sceCtrlPeekBufferPositive(&pad,1);
        float t=(float)(sceKernelGetSystemTimeWide()-begin)*1e-6f;
        if(ok>0 && (pad.Buttons & (PSP_CTRL_CROSS|PSP_CTRL_START))){*consumed=pad.Buttons&(PSP_CTRL_CROSS|PSP_CTRL_START);printf("NFH_STUDIO skip mask=%u ms=%d\n",*consumed,(int)(t*1000));break;}
        if(t>=4.8f){printf("NFH_STUDIO natural ms=%d\n",(int)(t*1000));break;}
        const float fade=1-ease((t-4.15f)/.6f);
        g2d_Clear(G2D_RGB(2,6,5));
        for(unsigned int i=0;i<sizeof(pieces)/sizeof(pieces[0]);++i) {
            const IntroPiece *p=pieces+i;
            const float q=ease((t-p->start)/p->duration);
            const int alpha=(int)(255*q*fade+.5f);
            if(alpha<=0) continue;
            int x=(int)lroundf(p->x+(1-q)*p->dx),y=(int)lroundf(p->y+(1-q)*p->dy);
            g2d_DrawImageExt(atlas,x,y,p->w,p->h,WHITE,p->sx,p->sy,p->w,p->h,0,alpha,G2D_UP_LEFT);
        }
        g2d_Flip(G2D_VSYNC);
        if(!reported && t>=2.6f){printf("NFH_STUDIO assembled ms=%d\n",(int)(t*1000));reported=1;}
    }
    g2d_FlushBatch();
    g2d_FreeImage(atlas);
    return 1;
}
