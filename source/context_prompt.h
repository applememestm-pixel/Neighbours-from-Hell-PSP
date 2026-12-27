#include "prompt_font.h"
#include "prompt_names.h"
#include "prompt_with.h"
static const char* prompt_name(const char*id){
 if(!id)return "";
 for(unsigned i=0;i<sizeof(prompt_names)/sizeof(prompt_names[0]);i++)if(!strcmp(prompt_names[i].ep,gameplay.id)&&!strcmp(prompt_names[i].id,id))return nfh_english?prompt_names[i].en:prompt_names[i].ru;
 return nfh_english?"object":"предмет";
}
static const char* prompt_use_target(const NfhContextPrompt*p){
 if(p->use_floor)return nfh_english?"the floor":"пол";
 if(!p->target)return "";
 if(!nfh_english)for(unsigned i=0;i<sizeof(prompt_with)/sizeof(prompt_with[0]);i++)
  if(!strcmp(prompt_with[i].ep,gameplay.id)&&!strcmp(prompt_with[i].id,p->target))return prompt_with[i].ru;
 return prompt_name(p->target);
}
static unsigned prompt_utf8(const char**p){
 const unsigned char*s=(const unsigned char*)*p;unsigned k=*s++;if(k>=0xC0&&k<0xE0&&(*s&0xC0)==0x80)k=((k&31)<<6)|(*s++&63);else if(k>=0xE0){while((*s&0xC0)==0x80)s++;k='?';}*p=(const char*)s;return k;
}
static int prompt_text(g2dImage*font,int x,int y,const char*text,int limit,unsigned color,int draw){
 int width=0;
 while(*text){unsigned k=prompt_utf8(&text);const unsigned short*g=NULL;for(unsigned j=0;j<sizeof(prompt_glyphs)/sizeof(prompt_glyphs[0]);j++)if(prompt_glyphs[j][0]==k){g=prompt_glyphs[j];break;}
  if(!g)continue;int w=g[3]>0?g[3]:4;if(width+w>limit)return width;
  if(draw)g2d_DrawImageExt(font,x+width,y,16,20,color,g[1],g[2],16,20,0,255,G2D_UP_LEFT);width+=w;
 }return width;
}
static void draw_context_prompts(void){
 NfhContextPrompt p[3];int n=nfh_runtime_prompts(&state,&gameplay,&scene,inventory_open,p);
 if(!n||wardrobe_anim_active)return;
 if(!prompt_font)prompt_font=load_parity("prompt_font.png",G2D_RGBA8888);
 if(!prompt_font)return;
 const char*ru[]={"","Осмотреть","Открыть","Взять","Использовать","Спрятаться","Выйти","Идти в","На"};
 const char*en[]={"","Inspect","Open","Take","Use","Hide","Leave","Go to","Use on"};
 char labels[3][128];int widths[3],total=0;
 for(int i=0;i<n;i++){const char*action=(nfh_english?en:ru)[p[i].action];const char*name=prompt_name(p[i].target);
  if(p[i].action==NFH_CTX_HIDE||p[i].action==NFH_CTX_LEAVE)name="";
  if(p[i].action==NFH_CTX_TAKE && p[i].pickup_count){
   size_t used=0;int fit=1;
   int w=snprintf(labels[i],sizeof(labels[i]),"%s ",action);if(w<0||(size_t)w>=sizeof(labels[i]))fit=0;else used=(size_t)w;
   for(int j=0;j<p[i].pickup_count&&fit;j++){
    const NfhGpiContent*c=p[i].pickup[j];const char*item=prompt_name(c->name);
    w=c->count>1?snprintf(labels[i]+used,sizeof(labels[i])-used,"%s%d x %s",j?", ":"",c->count,item):snprintf(labels[i]+used,sizeof(labels[i])-used,"%s%s",j?", ":"",item);
    if(w<0||(size_t)w>=sizeof(labels[i])-used)fit=0;else used+=(size_t)w;
   }
   if(!fit)snprintf(labels[i],sizeof(labels[i]),"%s",nfh_english?"Take contents":"Взять содержимое");
  }else if(p[i].action==NFH_CTX_USE_ITEM&&p[i].item){
   const char*item=prompt_name(p[i].item),*target=prompt_use_target(&p[i]);
   if(*target)snprintf(labels[i],sizeof(labels[i]),nfh_english?"Use %s with %s":"Использовать %s на %s",item,target);
   else snprintf(labels[i],sizeof(labels[i]),nfh_english?"Use %s":"Использовать %s",item);
  }else snprintf(labels[i],sizeof(labels[i]),"%s%s%s",action,*name?" ":"",name);
  widths[i]=prompt_text(prompt_font,0,0,labels[i],240,WHITE,0)+23;total+=widths[i];
 }
 // Up to three distinct actions; fit the HUD's 280px band, with a second
 // line for longer translated labels (inventory starts at y=235).
 int x=75,y=211;
 for(int i=0;i<n;i++){
  int maxw=265;
  if(total>265&&n==2){x=75;y=195+i*17;}
  else if(total>265&&n==3){x=i==1?207:75;y=i<2?195:212;maxw=i<2?132:265;}
  else {maxw=336-x;}
  if(p[i].action==NFH_CTX_TAKE && prompt_text(prompt_font,0,0,labels[i],999,WHITE,0)>maxw-19 && p[i].pickup_count>1){
   snprintf(labels[i],sizeof(labels[i]),"%s",nfh_english?"Take items":"Взять вещи");
  }
  if(p[i].action==NFH_CTX_USE_ITEM&&p[i].item&&prompt_text(prompt_font,0,0,labels[i],999,WHITE,0)>maxw-19){
   const char*item=prompt_name(p[i].item),*target=prompt_use_target(&p[i]);
   /* Same meaning in compact HUD, retaining BOTH selected item and target. */
   if(*target)snprintf(labels[i],sizeof(labels[i]),nfh_english?"%s + %s":"%s на %s",item,target);
  }
  int sx=p[i].button==1?23:0,sy=p[i].button==2?23:0;
  crop(game_buttons,x,y+2,17,17,sx,sy,23,23);
  unsigned color=i==0?0xFF50DFFF:WHITE;
  prompt_text(prompt_font,x+19,y,labels[i],maxw-19,color,1);
  x+=widths[i];
 }
}
