#include <pspgu.h>
#include <pspkernel.h>
#include <pspctrl.h>
#include <pspinit.h>
#include <pspiofilemgr.h>
#include <pspsysmem.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <malloc.h>
#include <stdint.h>
#include <zlib.h>
#include <string.h>
void music_start(void); void music_select(int); void music_jingle(int); void sfx_play(int); void music_stop(void);
#include "src-v6/engine/graphics/g2d.h"
#include "src-v6/engine/pc_import/pc_scene.h"
#include "src-v6/engine/pc_import/gameplay_import.h"
#include "src-v6/engine/pc_import/episode_runtime.h"
#include "src-v6/engine/pc_import/episode_visuals.h"
#include "menu_nav.h"
#include "startup.h"
#include "brief_heights_en.h"
#include "input_state.h"
#include "parity_assets.h"
#include "peep_anim.h"
#include "house_anim_v24.h"
#include "door_anim_v31.h"
#include "sneak_anim_v31.h"
#include "wardrobe_anim_v31.h"
#include "action_assets_v41.h"
#include "action_page_sizes_v44.h"
static g2dImage *source_doors[3],*pet_sprites[4],*door_anim_tex[6],*woody_sneak_tex;
static g2dImage *peep_actor_sheets[3];
#define NFH_ACTION_CACHE 6
#define NFH_ACTION_BUDGET (2u*1024u*1024u)
static g2dImage *action_pages[NFH_ACTION_CACHE],*intent_art;
static int action_page_ids[NFH_ACTION_CACHE]={-1,-1,-1,-1,-1,-1};
static unsigned action_page_stamps[NFH_ACTION_CACHE],action_stamp,action_draw_serial;
static unsigned action_page_draw[NFH_ACTION_CACHE],action_page_bytes[NFH_ACTION_CACHE],action_cache_bytes,action_cache_peak,action_cache_hits,action_cache_misses,action_cache_frame_misses,action_cache_failures;

PSP_MODULE_INFO("NFH Season1",0,1,0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_VFPU|THREAD_ATTR_USER);
static volatile int running=1;
static int exit_cb(int a,int b,void*p){(void)a;(void)b;(void)p;running=0;return 0;}
static int cb_thread(SceSize a,void*p){(void)a;(void)p;int id=sceKernelCreateCallback("exit",exit_cb,NULL);sceKernelRegisterExitCallback(id);sceKernelSleepThreadCB();return 0;}
static void callbacks(void){int id=sceKernelCreateThread("callbacks",cb_thread,0x11,0xFA0,0,NULL);if(id>=0)sceKernelStartThread(id,0,NULL);}
static const char *episode_ids[]={"level_DIY","level_art","level_barbecue","level_bath","level_fitness","level_hunter","level_laundry","level_mail","level_peep","level_piano","level_pie","level_pig","level_sofa","level_suntan","tutorial_1","tutorial_2","tutorial_3"};
static NfhPcScene scene;static NfhGameplayEpisode gameplay;static NfhEpisodeRuntime state;static NfhVisualEpisode visual;
#define NFH_OBJECT_CACHE 48
typedef struct { g2dImage *image; int visual_index; unsigned long stamp; } NfhObjectCacheEntry;
static g2dImage *house[NFH_VIS_MAX_TILES],*woody_frame,*neighbor_frame;
static int woody_frame_index=-1,neighbor_frame_index=-1;
static g2dImage *wardrobe_anim_image;
static int wardrobe_anim_active=0,wardrobe_anim_entering=0;
static NfhRuntimeInput wardrobe_queued=NFH_RT_NONE;
static unsigned wardrobe_anim_start=0;
static NfhObjectCacheEntry object_cache[NFH_OBJECT_CACHE];
static unsigned long cache_stamp=0,texture_live_bytes=0,texture_peak_bytes=0,texture_decode_peak_bytes=0;
static int inventory_open,input_errors;
static int selected=14,active=-1,menu=1,menu_page=0,page_selected=0;static int time_limit_enabled=1;static g2dImage *time_option;static unsigned completed=0;static unsigned best_score[17],best_tricks[17];static int result_choice=1,result_pressed=-1;static g2dImage *result_bg,*result_btn;
static char load_status[120]="DATA READY";
static void log_heap(const char *stage);
static void warm_level_rendering(void);
static g2dImage *tracked_load_image(const char *path);
static void free_tracked_image(g2dImage **slot);
enum { UI_MAIN=0, UI_EPISODES=1, UI_PAUSE=2, UI_CREDITS=3 };
static g2dImage *ui_bg,*ui_btn,*ui_detail,*ui_brief,*record_digits,*record_blank;
static int ui_loaded=-1,detail_loaded=-1,menu_choice_down=-1;
static g2dImage *selector_base,*selector_cards[2],*selector_briefs[2];
static int selector_cache_status=0;
static void drop_selector_cache(void);
static float brief_scroll=0,brief_target=0;
static int stick_x=0,stick_y=0;
static g2dImage *prompt_font;
static g2dImage *game_hud,*game_items1,*game_items2,*game_buttons,*woody_atlas,*neighbor_atlas,*tutorial_art,*game_sign,*game_digits,*game_angry,*game_progress;
/* Presentation only: score/win/record all remain state.score authoritative.
   PC Peep and Sofa show yellow unapplied delta above green rising digits.
   Exact subframe cadence unmeasured; 96 nominal frames is within observed
   <=~2.16s visual settle window. Paused gameplay time freezes the tween. */
static int hud_score_display,hud_score_from,hud_score_target,hud_score_start,hud_anger_phase=-1;
static int start_held=0;
static int tutorial_art_index=-1;
static int profile_draw=0;
static unsigned profile_loads,profile_door_loads;
static unsigned long long profile_load_us,draw_total_us,draw_max_us;
static unsigned draw_n,draw_hist[8];
static int player_walking=0,player_facing=-1,neighbor_walking=0,neighbor_facing=-1;
static unsigned player_anim_tick=0,neighbor_anim_tick=0;
static float camera_offset_x=0,camera_offset_y=0;
static g2dImage *load_parity(const char*name,g2dTexFormat fmt){
 char path[160];snprintf(path,sizeof(path),"assets_converted/parity/%s",name);
 g2dImage *im=NULL;
 unsigned long long started=sceKernelGetSystemTimeWide();
 if(nfh_english){char en[160];snprintf(en,sizeof(en),"assets_converted/parity/en/%s",name);im=g2d_LoadImage(en,fmt);if(im)goto loaded;}
 im=g2d_LoadImage(path,fmt);
 loaded:;
 if(profile_draw){unsigned long long elapsed=sceKernelGetSystemTimeWide()-started;profile_loads++;profile_load_us+=elapsed;if(!strncmp(name,"door_",5))profile_door_loads++;printf("NFH_FRAME_LOAD frame=%u kind=parity name=%s us=%llu\n",state.frame,name,elapsed);}
 if(!im)printf("NFH_PARITY_ASSET_FAILED %s\n",path);
 return im;
}
static void drop_image(g2dImage **im){if(*im){g2d_FreeImage(*im);*im=NULL;}}
static void free_menu_art(void){
 drop_image(&record_digits);drop_image(&record_blank);drop_image(&ui_bg);drop_image(&ui_btn);drop_image(&ui_detail);drop_image(&ui_brief);ui_loaded=detail_loaded=-1;
}
static void load_menu_art(void){
 FILE*f=fopen("runtime_data/episodes/level_peep/scene.json","rb");
 if(f){strcpy(load_status,"DATA READY - 17 SCENES");fclose(f);}else strcpy(load_status,"DATA MISSING - CWD/APP FOLDER");
 ui_loaded=-1;
}
/* Common atlases are identical in all episodes. Keep this bounded working
   set across selector and retry; free every level-specific sprite immediately. */
static void free_level_art(void){
 drop_image(&woody_sneak_tex);
 for(int i=0;i<4;i++)drop_image(&pet_sprites[i]);
 for(int i=0;i<3;i++)drop_image(&peep_actor_sheets[i]);
 drop_image(&tutorial_art);tutorial_art_index=-1;
 drop_image(&game_sign);
}
static void cancel_action_prefetch(void);
static void free_game_art(void){
 cancel_action_prefetch();
 for(int k=0;k<NFH_ACTION_CACHE;k++){drop_image(&action_pages[k]);action_page_ids[k]=-1;action_page_stamps[k]=0;action_page_draw[k]=action_page_bytes[k]=0;}action_cache_bytes=action_cache_peak=action_cache_hits=action_cache_misses=action_cache_frame_misses=action_cache_failures=0;drop_image(&intent_art);
 free_level_art();drop_selector_cache();
 for(int i=0;i<3;i++)drop_image(&source_doors[i]);
 for(int i=0;i<6;i++)drop_image(&door_anim_tex[i]);
 drop_image(&prompt_font);drop_image(&game_hud);drop_image(&game_items1);drop_image(&game_items2);drop_image(&game_buttons);
 drop_image(&woody_atlas);drop_image(&neighbor_atlas);drop_image(&game_digits);drop_image(&game_angry);drop_image(&game_progress);
}
static unsigned long common_atlas_bytes(void){
 const g2dImage *const common[]={game_hud,game_items1,game_items2,game_buttons,woody_atlas,neighbor_atlas,game_digits,game_angry,game_progress,prompt_font,source_doors[0],source_doors[1],source_doors[2],door_anim_tex[0],door_anim_tex[1],door_anim_tex[2],door_anim_tex[3],door_anim_tex[4],door_anim_tex[5]};
 unsigned long n=0;for(unsigned i=0;i<sizeof(common)/sizeof(common[0]);i++){const g2dImage *t=common[i];if(!t)continue;unsigned long px=(unsigned long)t->tw*t->th;n+=t->format==GU_PSM_T8?px+1024:t->format==GU_PSM_T4?px/2+1024:t->format==GU_PSM_4444?px*2:px*4;}
 return n;
}
static void load_game_art(void){
 if(!game_hud)game_hud=load_parity("ingameui.png",G2D_CLUT8);
 if(!game_items1)game_items1=load_parity("items1.png",G2D_CLUT8);
 if(!game_items2)game_items2=load_parity("items2.png",G2D_CLUT8);
 if(!game_buttons)game_buttons=load_parity("buttons.png",G2D_CLUT8);
 if(active==14&&!game_sign)game_sign=load_parity("sign.png",G2D_CLUT8);
 if(!game_digits)game_digits=load_parity("digits.png",G2D_RGBA8888);
 if(!game_angry)game_angry=load_parity("angrybar.png",G2D_RGBA8888);
 if(!game_progress)game_progress=load_parity("progressbar.png",G2D_RGBA8888);
 if(!woody_atlas)woody_atlas=load_parity("woody.png",G2D_CLUT8);
 if(state.has_neighbor&&!neighbor_atlas)neighbor_atlas=load_parity("neighbor.png",G2D_CLUT8);
}
static void tiny_text(int x,int y,const char*s,unsigned color);
static void img(g2dImage*t,int x,int y,int w,int h){if(t&&w>0&&h>0)g2d_DrawImageExt(t,x,y,w,h,WHITE,0,0,t->w,t->h,0,255,G2D_UP_LEFT);}
/* Match the fan demo: render original house art at half scale and follow Woody. */
static float camera_scale=0.50f;
static float camera_x=0.0f,camera_y=0.0f;
static int sx(float x){return (int)(x*camera_scale-camera_x);}
static int sy(float y){return (int)(y*camera_scale-camera_y);}
static void world_img(g2dImage*t,float x,float y,float w,float h){int x0=sx(x),y0=sy(y),x1=sx(x+w),y1=sy(y+h);g2d_DrawImageNearest(t,x0,y0,x1-x0,y1-y0);}
static unsigned long texture_bytes(const g2dImage *im){if(!im)return 0;return (unsigned long)im->tw*(unsigned long)im->th*(im->format==GU_PSM_4444?2u:4u);}
static void free_tracked_image(g2dImage **slot){if(slot&&*slot){unsigned long b=texture_bytes(*slot);texture_live_bytes=texture_live_bytes>=b?texture_live_bytes-b:0;g2d_FreeImage(*slot);*slot=NULL;}}
static g2dImage *tracked_load_image(const char *path){unsigned long long started=sceKernelGetSystemTimeWide();g2dImage *im=g2d_LoadImage(path,G2D_RGBA8888);if(profile_draw){unsigned long long elapsed=sceKernelGetSystemTimeWide()-started;profile_loads++;profile_load_us+=elapsed;printf("NFH_FRAME_LOAD frame=%u kind=object name=%s us=%llu\n",state.frame,path,elapsed);}if(im){unsigned long b=texture_bytes(im),decode=(unsigned long)im->tw*(unsigned long)im->th*8u;texture_live_bytes+=b;if(texture_live_bytes>texture_peak_bytes)texture_peak_bytes=texture_live_bytes;if(texture_live_bytes-b+decode>texture_decode_peak_bytes)texture_decode_peak_bytes=texture_live_bytes-b+decode;}return im;}
static void free_episode_gfx(void){cancel_action_prefetch();draw_n=0;draw_total_us=draw_max_us=0;memset(draw_hist,0,sizeof draw_hist);for(int k=0;k<NFH_ACTION_CACHE;k++){drop_image(&action_pages[k]);action_page_ids[k]=-1;action_page_stamps[k]=0;action_page_draw[k]=action_page_bytes[k]=0;}action_cache_bytes=action_cache_peak=action_cache_hits=action_cache_misses=action_cache_frame_misses=action_cache_failures=0;for(int i=0;i<NFH_VIS_MAX_TILES;i++)free_tracked_image(&house[i]);free_tracked_image(&woody_frame);free_tracked_image(&neighbor_frame);free_tracked_image(&wardrobe_anim_image);wardrobe_queued=NFH_RT_NONE;wardrobe_anim_active=0;woody_frame_index=neighbor_frame_index=-1;for(int i=0;i<NFH_OBJECT_CACHE;i++){free_tracked_image(&object_cache[i].image);object_cache[i].visual_index=-1;object_cache[i].stamp=0;}}
static int load_required_image(g2dImage **slot,const char *path){*slot=tracked_load_image(path);if(!*slot){FILE*f=fopen(path,"rb");if(!f)snprintf(load_status,sizeof(load_status),"FILE MISSING: %.82s",path);else{fclose(f);snprintf(load_status,sizeof(load_status),"IMAGE DECODE/OOM: %.78s",path);}free_episode_gfx();return 0;}return 1;}
static int load_episode_gfx(void){free_episode_gfx();texture_peak_bytes=texture_live_bytes;texture_decode_peak_bytes=texture_live_bytes;for(int i=0;i<visual.house_count;i++)if(!load_required_image(&house[i],visual.house[i].file))return 0;strncpy(load_status,"DATA READY - HOUSE TILES READY; SPRITES STREAMED",sizeof(load_status)-1);return 1;}
static g2dImage *get_actor_frame(int neighbor,int index){g2dImage **slot=neighbor?&neighbor_frame:&woody_frame;int *old=neighbor?&neighbor_frame_index:&woody_frame_index;NfhVisualFrame *frames=neighbor?visual.neighbor:visual.woody;int count=neighbor?visual.neighbor_count:visual.woody_count;if(index<0||index>=count)return NULL;if(*old!=index){free_tracked_image(slot);if(!load_required_image(slot,frames[index].file))return NULL;*old=index;}return *slot;}
#include "idle_empty_v37.h"
static g2dImage *get_object_image(int vi){if(vi<0||vi>=visual.object_count)return NULL;for(unsigned j=0;j<sizeof(idle_empty_actor_stills)/sizeof(idle_empty_actor_stills[0]);j++)if(!strcmp(visual.objects[vi].still.file,idle_empty_actor_stills[j]))return NULL;for(int i=0;i<NFH_OBJECT_CACHE;i++)if(object_cache[i].image&&object_cache[i].visual_index==vi){object_cache[i].stamp=++cache_stamp;return object_cache[i].image;}int slot=-1;unsigned long oldest=~0ul;for(int i=0;i<NFH_OBJECT_CACHE;i++){if(!object_cache[i].image){slot=i;break;}if(object_cache[i].stamp<oldest){oldest=object_cache[i].stamp;slot=i;}}if(slot<0)return NULL;free_tracked_image(&object_cache[slot].image);object_cache[slot].visual_index=-1;const char*path=visual.objects[vi].still.file;object_cache[slot].image=tracked_load_image(path);if(!object_cache[slot].image){printf("NFH_OBJECT_DECODE_FAIL %s\n",path);return NULL;}object_cache[slot].visual_index=vi;object_cache[slot].stamp=++cache_stamp;return object_cache[slot].image;}
static void load_timer_preference(void){
 FILE*f=fopen("runtime_data/timer-v47.cfg","rb");int value=1;if(f){if(fscanf(f,"%d",&value)==1&&(value==0||value==1))time_limit_enabled=value;fclose(f);}
 printf("NFH_TIMER_PREFERENCE enabled=%d source=%s\n",time_limit_enabled,f?"v47":"default");
}
static void save_timer_preference(void){FILE*f=fopen("runtime_data/timer-v47.cfg","wb");if(f){fprintf(f,"%d\n",time_limit_enabled);fclose(f);}}
static void save_campaign(void){
 FILE *f=fopen("runtime_data/campaign-v19.tmp","wb");if(!f)return;
 int ok=fprintf(f,"NFHC3 %u %d\n",completed,active)>=0;
 for(int i=0;i<17;i++)if(fprintf(f,"%u %u\n",best_score[i],best_tricks[i])<0)ok=0;
 if(fclose(f)||!ok)return;
 if(rename("runtime_data/campaign-v19.tmp","runtime_data/campaign-v19.sav")!=0){
  remove("runtime_data/campaign-v19.bak");
  if(rename("runtime_data/campaign-v19.sav","runtime_data/campaign-v19.bak")==0 &&
   rename("runtime_data/campaign-v19.tmp","runtime_data/campaign-v19.sav")!=0)
     rename("runtime_data/campaign-v19.bak","runtime_data/campaign-v19.sav");
 }
}
static void load_campaign(void){
 unsigned c=0;int a=-1;
 FILE*f=fopen("runtime_data/campaign-v19.sav","rb");if(!f)f=fopen("runtime_data/campaign-v19.bak","rb");
 if(f){unsigned score[17],tricks[17];int ok=fscanf(f,"NFHC3 %u %d",&c,&a)==2;for(int i=0;i<17&&ok;i++)ok=fscanf(f,"%u %u",&score[i],&tricks[i])==2&&score[i]<=200&&tricks[i]<64;fclose(f);if(ok){for(int i=0;i<17;i++)if(score[i]>100)score[i]=100;memcpy(best_score,score,sizeof(score));memcpy(best_tricks,tricks,sizeof(tricks));completed=c;if(a>=0&&a<17)selected=a;return;}}
 f=fopen("runtime_data/campaign.sav","rb");if(f){if(fscanf(f,"NFHC2 %u %d",&c,&a)==2){completed=c;if(a>=0&&a<17)selected=a;}fclose(f);}
}
static int load_episode(int index){char p[160];FILE*f;if(index<0||index>=17){strcpy(load_status,"BAD EPISODE INDEX");return 0;}printf("NFH_LOAD begin id=%s\n",episode_ids[index]);snprintf(p,sizeof(p),"runtime_data/episodes/%s/scene.json",episode_ids[index]);f=fopen(p,"rb");if(!f){snprintf(load_status,sizeof(load_status),"MISSING: %.95s",p);return 0;}fclose(f);if(!nfh_pc_scene_load(p,&scene)){strncpy(load_status,"INVALID SCENE JSON",sizeof(load_status)-1);printf("NFH_LOAD bad scene %s\n",p);return 0;}printf("NFH_LOAD scene id=%s rooms=%d\n",episode_ids[index],scene.room_count);if(!nfh_pc_scene_validate_routes(&scene)){strncpy(load_status,"SCENE ROUTES INVALID",sizeof(load_status)-1);return 0;}snprintf(p,sizeof(p),"runtime_data/episodes/%s/gameplay.json",episode_ids[index]);f=fopen(p,"rb");if(!f){snprintf(load_status,sizeof(load_status),"MISSING: %.95s",p);return 0;}fclose(f);if(!nfh_gameplay_load(p,&gameplay)||gameplay.room_count!=scene.room_count||!nfh_runtime_init(&state,&gameplay,&scene)){strncpy(load_status,"GAMEPLAY JSON INVALID",sizeof(load_status)-1);printf("NFH_LOAD bad gameplay %s\n",p);return 0;}if(gameplay.min_quota<1){strcpy(load_status,"NO EPISODE QUOTA");return 0;}printf("NFH_LOAD gameplay tricks=%d recipes=%d\n",gameplay.trick_count,gameplay.recipe_count);snprintf(p,sizeof(p),"runtime_data/episodes/%s/visuals.json",episode_ids[index]);f=fopen(p,"rb");if(!f){snprintf(load_status,sizeof(load_status),"MISSING: %.95s",p);return 0;}fclose(f);if(!nfh_visual_load(p,&visual)||strcmp(visual.id,episode_ids[index])||visual.world_w!=scene.world_size.x||visual.world_h!=scene.world_size.y){strncpy(load_status,"VISUAL MANIFEST INVALID",sizeof(load_status)-1);printf("NFH_LOAD bad visuals %s\n",p);return 0;}camera_scale=0.50f;printf("NFH_CAMERA follow scale=%.3f world=%dx%d\n",camera_scale,visual.world_w,visual.world_h);printf("NFH_LOAD visuals tiles=%d objects=%d woody=%d neighbor=%d\n",visual.house_count,visual.object_count,visual.woody_count,visual.neighbor_count);printf("NFH_LOAD textures begin\n");free_menu_art();free_level_art();drop_image(&result_bg);drop_image(&result_btn);printf("NFH_COMMON_CACHE bytes=%lu\n",common_atlas_bytes());int gfx_ok=load_episode_gfx();if(!gfx_ok&&!strncmp(load_status,"IMAGE DECODE/OOM",16)&&common_atlas_bytes()){free_game_art();printf("NFH_COMMON_CACHE evicted for low memory\n");gfx_ok=load_episode_gfx();}if(!gfx_ok){printf("NFH_LOAD textures failed: %s\n",load_status);load_menu_art();return 0;}state.time_limit_on=time_limit_enabled;state.animate_doors=1;state.gameplay_visuals=1;int entry=nfh_runtime_start_entry(&state,&gameplay,&scene);printf("NFH_ENTRY_BEGIN episode=%s room=%d x=%.0f auto=%d npc_room=%d npc_x=%.0f\n",episode_ids[index],state.room,state.x,entry,state.neighbor_room,state.neighbor_x);active=index;menu=0;inventory_open=0;hud_score_display=hud_score_from=hud_score_target=hud_score_start=0;hud_anger_phase=-1;camera_offset_x=camera_offset_y=0;player_walking=neighbor_walking=0;player_anim_tick=neighbor_anim_tick=0;load_game_art();warm_level_rendering();log_heap("after-scene");printf("NFH_RUNTIME_READY id=%s rooms=%d tricks=%d recipes=%d house_tiles=%d object_art=%d neighbor_frames=%d unsupported=%d tex_live=%lu tex_peak=%lu tex_decode_peak_est=%lu object_lru=%d\n",episode_ids[index],scene.room_count,episode_tricks[active],gameplay.recipe_count,visual.house_count,visual.object_count,visual.neighbor_count,state.unsupported_tricks,texture_live_bytes,texture_peak_bytes,texture_decode_peak_bytes,NFH_OBJECT_CACHE);return 1;}
static unsigned glyph3(char c){switch(c){case '%':return 0x52A5;case 'A':return 0x5BEA;case 'B':return 0x3AEB;case 'C':return 0x624E;case 'D':return 0x3B6B;case 'E':return 0x72CF;case 'F':return 0x12CF;case 'G':return 0x6B4E;case 'H':return 0x5BED;case 'I':return 0x7497;case 'J':return 0x2B24;case 'K':return 0x5AED;case 'L':return 0x7249;case 'M':return 0x5BFD;case 'N':return 0x5FFD;case 'O':return 0x2B6A;case 'P':return 0x12EB;case 'Q':return 0x6F6A;case 'R':return 0x5AEB;case 'S':return 0x388E;case 'T':return 0x2497;case 'U':return 0x7B6D;case 'V':return 0x2B6D;case 'W':return 0x5FED;case 'X':return 0x5AAD;case 'Y':return 0x24AD;case 'Z':return 0x72A7;case '0':return 0x7B6F;case '1':return 0x749A;case '2':return 0x72A3;case '3':return 0x38A3;case '4':return 0x49ED;case '5':return 0x38CF;case '6':return 0x2ACE;case '7':return 0x24A7;case '8':return 0x2AAA;case '9':return 0x39AA;case '_':return 0x7000;case '-':return 0x01C0;default:return 0;}}
static void tiny_text(int x,int y,const char*s,unsigned color){for(;*s;s++,x+=4){unsigned b=glyph3((*s>='a'&&*s<='z')?(char)(*s-'a'+'A'):*s);for(int row=0;row<5;row++)for(int col=0;col<3;col++)if(b&(1u<<(row*3+col)))g2d_DrawRectFilled(x+col,y+row,1,1,color,255);}}
static float clampf(float x,float lo,float hi){return x<lo?lo:x>hi?hi:x;}
static void crop(g2dImage*t,int x,int y,int w,int h,int srcx,int srcy,int srcw,int srch){
 if(t&&w>0&&h>0)g2d_DrawImageExt(t,x,y,w,h,WHITE,srcx,srcy,srcw,srch,0,255,G2D_UP_LEFT);
}
static void switch_menu_page(int page){
 menu_page=page;page_selected=0;menu_choice_down=-1;brief_scroll=brief_target=0;
}
/* Lossless crop atlases for 17 cards, two palettes for briefings.
   Cache reused across menus and levels; existing low-memory path evicts it. */
static void drop_selector_cache(void){
 drop_image(&selector_base);for(int i=0;i<2;i++){drop_image(&selector_cards[i]);drop_image(&selector_briefs[i]);}selector_cache_status=0;
}
static int ensure_selector_cache(void){
 if(selector_cache_status)return selector_cache_status>0;
 unsigned long long started=sceKernelGetSystemTimeWide();unsigned long bytes=0;
 selector_base=load_parity("detail_0.png",G2D_RGBA8888);
 for(int i=0;i<2;i++){
  char path[48];snprintf(path,sizeof(path),"selector_cards_%d.png",i);selector_cards[i]=load_parity(path,G2D_RGBA8888);
  snprintf(path,sizeof(path),"selector_briefs_%d.png",i);selector_briefs[i]=load_parity(path,G2D_CLUT8);
 }
 if(!selector_base||!selector_cards[0]||!selector_cards[1]||!selector_briefs[0]||!selector_briefs[1]){drop_selector_cache();selector_cache_status=-1;printf("NFH_SELECTOR_CACHE fallback\n");return 0;}
 bytes=texture_bytes(selector_base);
 for(int i=0;i<2;i++)bytes+=texture_bytes(selector_cards[i])+(unsigned long)selector_briefs[i]->tw*selector_briefs[i]->th+1024;
 selector_cache_status=1;
 printf("NFH_SELECTOR_CACHE ready bytes=%lu elapsed_us=%llu\n",bytes,sceKernelGetSystemTimeWide()-started);return 1;
}
static void draw_selector_detail(int ep){
 int cp=ep/12,ci=ep%12,cx=(ci%3)*156+1,cy=(ci/3)*110+1;
 img(selector_base,240,0,240,272);
 crop(selector_cards[cp],253,29,154,99,cx,cy,154,99);
 crop(selector_cards[cp],300,242,19,6,cx,cy+101,19,6);
}
static void draw_selector_brief(int ep){
 int bp=ep/9,bi=ep%9,cx=(bi%3)*159+1,cy=(bi/3)*142+1;
 crop(selector_briefs[bp],253,129,157,80,cx,cy+(int)brief_scroll,157,80);
}
static void ensure_menu_art(void){
 if(ui_loaded!=menu_page){
  free_menu_art();ui_loaded=menu_page;
  switch(menu_page){
   case UI_MAIN:ui_bg=load_parity("main.png",G2D_RGBA8888);ui_btn=load_parity("main_buttons.png",G2D_RGBA8888);break;
   case UI_EPISODES:ui_bg=load_parity("selector.png",G2D_RGBA8888);ui_btn=load_parity("icons.png",G2D_RGBA8888);ensure_selector_cache();record_digits=load_parity("record_digits.png",G2D_RGBA8888);record_blank=load_parity("record_blank.png",G2D_RGBA8888);break;
   case UI_PAUSE:ui_bg=load_parity("pause.png",G2D_RGBA8888);ui_btn=load_parity("pause_buttons.png",G2D_RGBA8888);break;
   case UI_CREDITS:ui_bg=load_parity("credits.png",G2D_RGBA8888);break;
  }
 }
 int ep=menu_page==UI_PAUSE?active:selected;
 if((menu_page==UI_PAUSE||menu_page==UI_EPISODES)&&ep>=0&&ep<17&&detail_loaded!=ep){
  drop_image(&ui_detail);drop_image(&ui_brief);detail_loaded=ep;brief_scroll=brief_target=0;
  if(menu_page!=UI_EPISODES||selector_cache_status!=1){
    char file[40];snprintf(file,sizeof(file),"detail_%d.png",ep);ui_detail=load_parity(file,G2D_RGBA8888);
    snprintf(file,sizeof(file),"brief_%d.png",ep);ui_brief=load_parity(file,G2D_RGBA8888);
  }
 }
}
static int slot_for(int ep){for(int i=0;i<17;i++)if(episode_order[i]==ep)return i;return 0;}
static int grid_move(int ep,int dx,int dy){
 int a=slot_for(ep),best=a;int x=episode_slots[a][0],y=episode_slots[a][1],score=100000;
 for(int i=0;i<17;i++){
  if(i==a)continue;
  int xx=episode_slots[i][0]-x,yy=episode_slots[i][1]-y;
  if(dx){if(yy||xx*dx<=0)continue;int k=abs(xx);if(k<score){best=i;score=k;}}
  else {if(yy*dy<=0)continue;int k=abs(yy)*100+abs(xx);if(k<score){best=i;score=k;}}
 }
 return episode_order[best];
}
static void draw_menu_choice(int index,int x,int y){
 int st=page_selected==index?(menu_choice_down==index?2:1):0;
 crop(ui_btn,x,y,150,24,st*150,index*24,150,24);
}
static void hud_number(int,int,const char*,int);
static int menu_profile_ep=-1,menu_profile_page=-1;
static void draw_menu(void){
 int change=(menu_profile_page!=menu_page||menu_profile_ep!=selected);unsigned long long begin=sceKernelGetSystemTimeWide();
 ensure_menu_art();unsigned long long art_us=sceKernelGetSystemTimeWide()-begin;g2d_Clear(BLACK);
 if(menu_page==UI_MAIN){
  img(ui_bg,0,0,480,272);
  for(int i=0;i<3;i++)draw_menu_choice(i,173,130+i*25);
  if(!time_option)time_option=load_parity("time_option.png",G2D_RGBA8888);crop(time_option,148,211,200,20,0,time_limit_enabled?20:0,200,20);
 }else if(menu_page==UI_EPISODES||menu_page==UI_PAUSE){
  img(ui_bg,0,0,menu_page==UI_PAUSE?240:480,272);
  int ep=menu_page==UI_PAUSE?active:selected;
  if(ep>=0&&ep<17){
   if(menu_page==UI_EPISODES&&selector_cache_status==1)draw_selector_detail(ep);else img(ui_detail,240,0,240,272);
   if(best_score[ep]||best_tricks[ep]){
    if(!record_digits)record_digits=load_parity("record_digits.png",G2D_RGBA8888);
    if(!record_blank)record_blank=load_parity("record_blank.png",G2D_RGBA8888);
    crop(record_blank,262,237,97,14,0,0,97,14);
    char rec[24];const char*symbols="0123456789%/";
    for(int q=0;q<2;q++){if(q)snprintf(rec,sizeof(rec),"%u%%",best_score[ep]);else snprintf(rec,sizeof(rec),"%u/%d",best_tricks[ep],episode_tricks[ep]);
     int len=strlen(rec);for(int i=0;i<len;i++){const char*c=strchr(symbols,rec[i]);if(c)crop(record_digits,(q?353:319)-(len-i)*6,237,7,12,(c-symbols)*7,0,7,12);}
    }
   }
   int max=(nfh_english?brief_heights_en[ep]:brief_heights[ep])-80;if(max<0)max=0;
   if(abs(stick_y)>65)brief_target=clampf(brief_target-clampf(stick_y,-10,10),0,max);
   if(fabsf(brief_scroll-brief_target)<1)brief_scroll=brief_target;else brief_scroll+=(brief_target-brief_scroll)*0.8f;
   if(menu_page==UI_EPISODES&&selector_cache_status==1)draw_selector_brief(ep);else crop(ui_brief,253,129,157,80,0,(int)brief_scroll,157,80);
   if(menu_page==UI_EPISODES){
    int done=0;
    for(int i=0;i<17;i++)if(completed&(1u<<episode_order[i])){
     done++;int completed_ep=episode_order[i],cell=completed_ep*3+1;
     crop(ui_btn,episode_slots[i][0],episode_slots[i][1],40,29,(cell%6)*40,(cell/6)*29,40,29);
    }
    int slot=slot_for(ep),cell=ep*3+(menu_choice_down==ep?2:1);
    crop(ui_btn,episode_slots[slot][0],episode_slots[slot][1],40,29,(cell%6)*40,(cell/6)*29,40,29);
    int x=episode_slots[slot][0],y=episode_slots[slot][1];unsigned sel=G2D_RGB(248,220,85);
    g2d_DrawRectFilled(x,y,40,1,sel,255);g2d_DrawRectFilled(x,y+28,40,1,sel,255);
    g2d_DrawRectFilled(x,y,1,29,sel,255);g2d_DrawRectFilled(x+39,y,1,29,sel,255);
    for(int i=0;i<17;i++)if(completed&(1u<<episode_order[i])){
      int x0=episode_slots[i][0]+27,y0=episode_slots[i][1]+2;
      g2d_DrawRectFilled(x0,y0,10,10,G2D_RGB(17,80,49),255);
      g2d_DrawRectFilled(x0+2,y0+5,2,2,WHITE,255);g2d_DrawRectFilled(x0+3,y0+6,2,2,WHITE,255);
      g2d_DrawRectFilled(x0+5,y0+4,2,3,WHITE,255);g2d_DrawRectFilled(x0+7,y0+2,1,3,WHITE,255);
    }
    char count[10];snprintf(count,sizeof(count),"%d/17",done);int px=226-(int)strlen(count)*8;
    for(const char*c=count;*c;c++,px+=8){
      unsigned bits=*c=='/'?0x12A4:glyph3(*c);for(int row=0;row<5;row++)for(int col=0;col<3;col++)if(bits&(1u<<(row*3+col)))g2d_DrawRectFilled(px+2*col,3+2*row,2,2,WHITE,255);
    }
    g2d_DrawRectFilled(175,16,52,3,G2D_RGB(65,91,91),255);
    if(done)g2d_DrawRectFilled(175,16,52*done/17,3,G2D_RGB(125,225,157),255);
   }
  }
  if(menu_page==UI_PAUSE){for(int i=0;i<4;i++)draw_menu_choice(i,74,77+i*25);crop(game_buttons,395,250,23,23,23,0,23,23);}
 }else img(ui_bg,0,0,480,272);
 if(!ui_bg)tiny_text(8,252,load_status,0xFF80D0FF);
 g2d_Flip(G2D_VSYNC);
 if(change)printf("NFH_MENU_PROFILE page=%d episode=%d art_us=%llu first_frame_us=%llu cache=%d completed=%u\n",menu_page,selected,art_us,sceKernelGetSystemTimeWide()-begin,selector_cache_status,completed&0x1ffffu);
 menu_profile_page=menu_page;menu_profile_ep=selected;
}
static void update_camera(void){
 if(state.room<0||state.room>=scene.room_count)return;
 const NfhPcRoom*r=&scene.rooms[state.room];float px=state.x;
 const NfhDoorTransit*t=&state.player_door;
 float world_x=r->offset.x+px,world_y=r->offset.y+r->path_start.y;
 int in_door=t->left>0&&t->from>=0&&t->from<scene.room_count;
 if(in_door){
  const NfhPcRoom*source=&scene.rooms[t->from];NfhGpiPoint hp;const NfhPcEntity*q=&source->neighbors[t->route];
  if(nfh_runtime_find_hotspot(&gameplay,q->door_in,"woody",&hp)){
   /* Original demo: horizontal camera approaches the destination every
      vblank (0.95 retention), vertical waits until destination frame 10
      then approaches it with 0.92 retention. Both sprites share the clock. */
   const int elapsed=t->total-t->left,vertical=t->src_kind==2;
   int camera_frames=vertical?elapsed-50:elapsed;if(camera_frames<0)camera_frames=0;
   float distance=1.0f-powf(vertical?0.92f:0.95f,(float)camera_frames);
   const float source_x=source->offset.x+hp.x,source_y=source->offset.y+source->path_start.y;
   world_x=source_x+(world_x-source_x)*distance;world_y=source_y+(world_y-source_y)*distance;
  }
 }
 float wx=world_x*camera_scale-53.0f;
 float wy=world_y*camera_scale-44.0f;
 float max_x=visual.world_w*camera_scale-480.0f,max_y=visual.world_h*camera_scale-221.0f;
 if(max_x<0)max_x=0;if(max_y<0)max_y=0;
 int x=stick_x,y=stick_y;if(state.phase!=NFH_RT_PLAYING||menu||state.entry_active){x=y=0;}
 if(abs(x)<=65&&abs(y)<=65)x=y=0;
 if(fabsf(camera_offset_x-x)<1)camera_offset_x=x;else camera_offset_x+=(x-camera_offset_x)*0.35f;
 if(fabsf(camera_offset_y-y)<1)camera_offset_y=y;else camera_offset_y+=(y-camera_offset_y)*0.35f;
 float tx=clampf(clampf(wx-186,0,max_x)+camera_offset_x,0,max_x);
 float ty=clampf(clampf(wy-110,0,max_y)+camera_offset_y,0,max_y);
 if(state.entry_active){/* Original intro camera extra eases from -limits to zero, 10 px/vblank. */tx=clampf(tx+fminf(0.0f,-max_x+state.entry_elapsed*10.0f),0,max_x);ty=clampf(ty+fminf(0.0f,-max_y+state.entry_elapsed*10.0f),0,max_y);}
 if(state.frame<=1||in_door){camera_x=tx;camera_y=ty;}
 else {camera_x+=fabsf(tx-camera_x)<0.25f?tx-camera_x:(tx-camera_x)*0.25f;camera_y+=fabsf(ty-camera_y)<0.25f?ty-camera_y:(ty-camera_y)*0.25f;}
 camera_x=clampf(camera_x,0,max_x);camera_y=clampf(camera_y,0,max_y);
}
static void draw_house(void){for(int i=0;i<visual.house_count;i++){NfhVisualFrame*f=&visual.house[i];world_img(house[i],f->x,f->y,f->w,f->h);}}
static int wardrobe_room(void){for(int i=0;i<scene.room_count;i++)if(!strcmp(scene.rooms[i].id,"anc"))return i;return -1;}
static int near_wardrobe(void){int room=wardrobe_room();NfhGpiPoint p;if(room<0||state.room!=room||!nfh_runtime_find_hotspot(&gameplay,"anc/wardrobe","woody",&p))return 0;float d=state.x-p.x;if(d<0)d=-d;return d<=48;}
static void start_wardrobe_animation(int entering){
 if(!wardrobe_anim_image)wardrobe_anim_image=tracked_load_image("assets_converted/parity/wardrobe_anim.png");
 wardrobe_anim_active=wardrobe_anim_image!=NULL;wardrobe_anim_entering=entering;wardrobe_anim_start=state.frame;wardrobe_queued=NFH_RT_NONE;
 printf("NFH_WARDROBE start entering=%d frame=%u loaded=%d\n",entering,state.frame,wardrobe_anim_active);
}
static void update_wardrobe_animation(void){
 if(wardrobe_anim_active&&(state.frame-wardrobe_anim_start>=100||state.room!=wardrobe_room())){
   wardrobe_anim_active=0;printf("NFH_WARDROBE end frame=%u hidden=%d\n",state.frame,state.hidden);
 }
}
static void draw_wardrobe_animation(void){
 if(!wardrobe_anim_active||!wardrobe_anim_image)return;
 unsigned step=(state.frame-wardrobe_anim_start)/5;if(step>=20)return;
 int fi=wardrobe_anim_entering?(int)step:19-(int)step,room=wardrobe_room();if(room<0)return;
 const short *f=wardrobe_frames[fi];const NfhPcRoom *r=&scene.rooms[room];
 crop(wardrobe_anim_image,sx(r->offset.x+f[4]),sy(r->offset.y+f[5]),f[2],f[3],f[0],f[1],f[2],f[3]);
}
static void wardrobe_autotest_tick(void){
#ifdef NFH_AUTOTEST_WARDROBE
 static int phase=0;
 if(active!=8)return;
 if(phase==0&&state.frame==30){int r=wardrobe_room();if(r>=0){state.room=r;state.x=386;state.hidden=0;if(near_wardrobe()){int old=state.hidden;nfh_runtime_step(&state,&gameplay,&scene,NFH_RT_INTERACT);if(state.hidden!=old)start_wardrobe_animation(old?0:1);printf("NFH_WARDROBE_TEST enter frame=%u hidden=%d\n",state.frame,state.hidden);}phase=1;}}
 else if(phase==1&&state.frame==90){if(near_wardrobe()){int old=state.hidden;nfh_runtime_step(&state,&gameplay,&scene,NFH_RT_INTERACT);if(state.hidden!=old)start_wardrobe_animation(old?0:1);printf("NFH_WARDROBE_TEST leave frame=%u hidden=%d\n",state.frame,state.hidden);}phase=2;}
#endif
}
static const NfhActionClip *find_action_clip(const char*object,const char*name){
 if(!object||!name||!name[0])return NULL;const NfhActionClip*fallback=NULL;
 for(unsigned i=0;i<sizeof(action_clips_v41)/sizeof(*action_clips_v41);i++){const NfhActionClip*c=&action_clips_v41[i];if(strcmp(c->object,object)||strcmp(c->name,name))continue;if(!strcmp(c->episode,gameplay.id))return c;if(!strcmp(c->episode,"generic"))fallback=c;}
 return fallback;
}
static unsigned p44_u16(const unsigned char*p){return (unsigned)p[0]|((unsigned)p[1]<<8);}
static unsigned p44_u32(const unsigned char*p){return (unsigned)p[0]|((unsigned)p[1]<<8)|((unsigned)p[2]<<16)|((unsigned)p[3]<<24);}
static g2dImage *load_p44_action_page(int page,unsigned expected){
 char path[64];snprintf(path,sizeof(path),"actions_v44/a%04d.p44",page);
 FILE*f=fopen(path,"rb");if(!f)return NULL;
 unsigned char h[16];if(fread(h,1,sizeof h,f)!=sizeof h||memcmp(h,"P44A",4)){fclose(f);return NULL;}
 unsigned w=p44_u16(h+4),height=p44_u16(h+6),size=p44_u32(h+8),crc=p44_u32(h+12);
 if(w<16||w>512||height<8||height>512||(w&(w-1))||(height&(height-1))||w*height*2!=expected||!size||size>expected+1024){fclose(f);return NULL;}
 unsigned char*z=malloc(size);g2dImage*tex=calloc(1,sizeof *tex);unsigned char*raw=memalign(16,expected);
 if(!z||!tex||!raw){free(z);free(tex);free(raw);fclose(f);return NULL;}
 if(fread(z,1,size,f)!=size){free(z);free(tex);free(raw);fclose(f);return NULL;}fclose(f);
 uLongf n=expected;int rc=uncompress(raw,&n,z,size);free(z);
 if(rc!=Z_OK||n!=expected||crc32(0,raw,n)!=crc){free(raw);free(tex);return NULL;}
 tex->tw=tex->w=(int)w;tex->th=tex->h=(int)height;tex->ratio=(float)w/height;
 tex->swizzled=true;tex->can_blend=true;tex->data=raw;tex->format=GU_PSM_4444;
 sceKernelDcacheWritebackRange(raw,expected);
 return tex;
}
static int action_empty_slot(void){for(int i=0;i<NFH_ACTION_CACHE;i++)if(!action_pages[i])return i;return -1;}
static int action_evict_unpinned(void){
 int k=-1;for(int i=0;i<NFH_ACTION_CACHE;i++)if(action_pages[i]&&action_page_draw[i]!=action_draw_serial&&(k<0||action_page_stamps[i]<action_page_stamps[k]))k=i;
 if(k<0)return 0;
 // Never free a texture referenced by this frame's pending GU display list.
 drop_image(&action_pages[k]);action_cache_bytes-=action_page_bytes[k];action_page_ids[k]=-1;action_page_bytes[k]=action_page_draw[k]=action_page_stamps[k]=0;return 1;
}
static g2dImage* action_page(int page){
 if(page<0||(unsigned)page>=sizeof(action_page_sizes_v44)/sizeof(*action_page_sizes_v44))return NULL;
 for(int i=0;i<NFH_ACTION_CACHE;i++)if(action_pages[i]&&action_page_ids[i]==page){action_cache_hits++;action_page_stamps[i]=++action_stamp;action_page_draw[i]=action_draw_serial;return action_pages[i];}
 /* Real visible frame wins over speculative I/O. No partial texture may enter GU. */
 cancel_action_prefetch();
 action_cache_misses++;action_cache_frame_misses++;unsigned bytes=action_page_sizes_v44[page];
 while(action_empty_slot()<0||action_cache_bytes+bytes>NFH_ACTION_BUDGET){
  if(!action_evict_unpinned()){action_cache_failures++;printf("NFH_ACTION_CACHE_PINNED frame=%u page=%d bytes=%u need=%u\n",state.frame,page,action_cache_bytes,bytes);return NULL;}
 }
 int k=action_empty_slot();unsigned long long started=sceKernelGetSystemTimeWide();
 action_pages[k]=load_p44_action_page(page,bytes);
 // Retry once by freeing another *previous-frame* page if heap pressure prevents allocation.
 if(!action_pages[k]&&action_evict_unpinned())action_pages[k]=load_p44_action_page(page,bytes);
 unsigned long long us=sceKernelGetSystemTimeWide()-started;
 if(profile_draw){profile_loads++;profile_load_us+=us;}
 if(!action_pages[k]){action_cache_failures++;printf("NFH_ACTION_ASSET_FAILED actions_v44/a%04d.p44 bytes=%u cache=%u\n",page,bytes,action_cache_bytes);return NULL;}
 action_page_ids[k]=page;action_page_stamps[k]=++action_stamp;action_page_draw[k]=action_draw_serial;action_page_bytes[k]=bytes;action_cache_bytes+=bytes;
 if(action_cache_bytes>action_cache_peak)action_cache_peak=action_cache_bytes;
 printf("NFH_ACTION_PAGE_LOAD frame=%u page=%d us=%llu mode=p44 bytes=%u cache=%u peak=%u\n",state.frame,page,us,bytes,action_cache_bytes,action_cache_peak);
 return action_pages[k];
}
/* Prefetch pet alarm assets while loading the scene, rather than decoding
   both actor and dog pages on the first bark frame. In a busy level the
   ordinary LRU may evict some of these; wake-phase lookahead recovers only
   the needed direction, one page on a frame that did not already miss. */
static int first_action_page(const char*object,const char*name){
 const NfhActionClip*c=find_action_clip(object,name);if(!c)return -1;
 for(unsigned i=0;i<c->n;i++)if(action_frames_v41[c->start+i].page>=0)return action_frames_v41[c->start+i].page;
 return -1;
}
static int cached_action_page(int page){
 for(int i=0;i<NFH_ACTION_CACHE;i++)if(action_pages[i]&&action_page_ids[i]==page)return 1;
 return 0;
}
static int prewarm_pet_page(const char*object,const char*name){int p=first_action_page(object,name);return p<0||cached_action_page(p)?0:action_page(p)!=NULL;}
static void prewarm_level_pet(void){
 const char*pet=NULL;for(int r=0;r<scene.room_count&&!pet;r++)for(int i=0;i<scene.rooms[r].actor_count;i++){
  const char*n=scene.rooms[r].actors[i].name;if(!strcmp(n,"dog")||!strcmp(n,"chili")){pet=n;break;}
 }
 if(!pet)return;
 unsigned long long started=sceKernelGetSystemTimeWide();int pages=0;
 pages+=prewarm_pet_page(pet,"bark1");pages+=prewarm_pet_page(pet,"bark3");
 pages+=prewarm_pet_page("woody","fear1");pages+=prewarm_pet_page("woody","fear3");
 pages+=prewarm_pet_page(pet,"wakeup");pages+=prewarm_pet_page(pet,"sleep");
 /* Same texture would otherwise be decoded on first L+arrow in a pet room
    (78ms real guest trace). It is level-local and freed on exit as before. */
 if(!woody_sneak_tex)woody_sneak_tex=load_parity("woody_sneak.png",G2D_RGBA8888);
 printf("NFH_PET_PREWARM episode=%s pages=%d cache=%u budget=%u sneak_bytes=%lu us=%llu\n",episode_ids[active],pages,action_cache_bytes,NFH_ACTION_BUDGET,texture_bytes(woody_sneak_tex),sceKernelGetSystemTimeWide()-started);
}
/* Bounded foreground streaming: one 8KiB compressed chunk per cache-hit
   frame. The pending raw texture reserves a slot and counts against the same
   budget. Only complete CRC-verified pages are published. Visible misses
   discard partial work and use the original synchronous path. */
#define NFH_PREFETCH_CHUNK 8192u
typedef struct {
 int page, initialized; FILE *file; z_stream z; unsigned char *raw;
 unsigned expected, remaining, width, height, crc, running_crc, written;
 unsigned long long total_us; unsigned slices; unsigned char input[NFH_PREFETCH_CHUNK];
} ActionPrefetch;
static ActionPrefetch ap={.page=-1};
static void cancel_action_prefetch(void){
 if(ap.initialized)inflateEnd(&ap.z);
 if(ap.file)fclose(ap.file);
 free(ap.raw);memset(&ap,0,sizeof ap);ap.page=-1;
}
static int begin_action_prefetch(int page){
 unsigned expected=action_page_sizes_v44[page];
 /* Include the staging input buffer in the raw-cache reservation. */
 if(expected+NFH_PREFETCH_CHUNK+1u>NFH_ACTION_BUDGET)return 0;
 while(action_empty_slot()<0||action_cache_bytes+expected+NFH_PREFETCH_CHUNK+1u>NFH_ACTION_BUDGET)
  if(!action_evict_unpinned())return 0;
 char path[64];snprintf(path,sizeof path,"actions_v44/a%04d.p44",page);
 ap.file=fopen(path,"rb");if(!ap.file)return 0;setvbuf(ap.file,NULL,_IONBF,0);
 unsigned char h[16];if(fread(h,1,sizeof h,ap.file)!=sizeof h||memcmp(h,"P44A",4))goto bad;
 ap.width=p44_u16(h+4);ap.height=p44_u16(h+6);ap.remaining=p44_u32(h+8);ap.crc=p44_u32(h+12);
 if(ap.width<16||ap.width>512||ap.height<8||ap.height>512||(ap.width&(ap.width-1))||(ap.height&(ap.height-1))||ap.width*ap.height*2!=expected||!ap.remaining||ap.remaining>expected+1024)goto bad;
 ap.raw=memalign(16,expected+1u);if(!ap.raw)goto bad;
 memset(&ap.z,0,sizeof ap.z);if(inflateInit(&ap.z)!=Z_OK)goto bad;
 ap.initialized=1;ap.page=page;ap.expected=expected;ap.running_crc=crc32(0,NULL,0);
 ap.z.next_out=ap.raw;ap.z.avail_out=expected+1u;
 return 1;
 bad:cancel_action_prefetch();return 0;
}
static int try_action_lookahead(int page,const char*clip,const char*reason){
 if(page<0||(unsigned)page>=sizeof(action_page_sizes_v44)/sizeof(*action_page_sizes_v44)||cached_action_page(page)||action_cache_frame_misses)return 0;
 unsigned long long t=sceKernelGetSystemTimeWide();
 /* The active prediction is re-evaluated every frame by its caller. */
 if(ap.page>=0&&ap.page!=page)cancel_action_prefetch();
 if(ap.page<0&&!begin_action_prefetch(page))return 0;
 unsigned n=ap.remaining>NFH_PREFETCH_CHUNK?NFH_PREFETCH_CHUNK:ap.remaining;
 if(!n||fread(ap.input,1,n,ap.file)!=n)goto bad;
 ap.remaining-=n;ap.z.next_in=ap.input;ap.z.avail_in=n;
 int rc=inflate(&ap.z,Z_NO_FLUSH);
 unsigned written=(unsigned)ap.z.total_out;
 if(written>ap.expected||written<ap.written||ap.z.avail_in)goto bad;
 ap.running_crc=crc32(ap.running_crc,ap.raw+ap.written,written-ap.written);ap.written=written;
 if(rc!=Z_OK&&rc!=Z_STREAM_END)goto bad;
 if(rc==Z_STREAM_END){
  if(ap.remaining||ap.written!=ap.expected||ap.running_crc!=ap.crc)goto bad;
  int k=action_empty_slot();if(k<0)goto bad;
  g2dImage*tex=calloc(1,sizeof *tex);if(!tex)goto bad;
  tex->tw=tex->w=(int)ap.width;tex->th=tex->h=(int)ap.height;tex->ratio=(float)ap.width/ap.height;
  tex->swizzled=true;tex->can_blend=true;tex->data=ap.raw;tex->format=GU_PSM_4444;
  sceKernelDcacheWritebackRange(ap.raw,ap.expected);
  action_pages[k]=tex;action_page_ids[k]=page;action_page_stamps[k]=++action_stamp;
  action_page_draw[k]=0;action_page_bytes[k]=ap.expected;action_cache_bytes+=ap.expected;
  if(action_cache_bytes>action_cache_peak)action_cache_peak=action_cache_bytes;
  ap.raw=NULL;
 }else if(!ap.remaining)goto bad;
 unsigned long long dt=sceKernelGetSystemTimeWide()-t;ap.total_us+=dt;++ap.slices;
 if(profile_draw){++profile_loads;profile_load_us+=dt;}
 if(rc==Z_STREAM_END){
  printf("NFH_PET_LOOKAHEAD frame=%d page=%d clip=%s reason=%s us=%llu slices=%u cache=%u\n",state.frame,page,clip,reason,ap.total_us,ap.slices,action_cache_bytes);
  cancel_action_prefetch();
 }
 return 1;
 bad:printf("NFH_PREFETCH_ABORT frame=%u page=%d\n",state.frame,page);cancel_action_prefetch();return 0;
}
/* Upcoming page of an actual playing multi-page clip, not speculative all-level
   preload. Inspect at most three source ticks (15 game frames) ahead. */
static int next_playing_page(const NfhActionClip*c,const NfhActorVisual*v){
 if(!c||v->left<=0||!c->n||v->room<0||v->room>=scene.room_count)return 0;
 int t=(v->total-v->left)/5;if(t<0)t=0;
 int now=t;if(now>=(int)c->n)now=c->loop?now%(int)c->n:(int)c->n-1;
 const NfhActionFrame*f=&action_frames_v41[c->start+(unsigned)now];const NfhPcRoom*r=&scene.rooms[v->room];
 float x=r->offset.x+f->ox,y=r->offset.y+f->oy;
 if(!strcmp(c->object,"neighbor")){x+=state.neighbor_x-460;y+=r->path_start.y-425;}
 else if(!strcmp(c->object,"woody")){x+=state.x-463;y+=r->path_start.y-419;}
 else if(!strcmp(c->object,"dog")||!strcmp(c->object,"chili")){
  int dog=!strcmp(c->object,"dog");for(int j=0;j<r->actor_count;j++)if(!strcmp(r->actors[j].name,c->object)){x+=r->actors[j].position.x-(dog?473:475);y+=r->actors[j].position.y-(dog?435:405);break;}
 }
 /* Don't stream another room's offscreen animation solely for lookahead. */
 if(f->page>=0&&(sx(x)+f->w<-32||sx(x)>512||sy(y)+f->h<-32||sy(y)>224))return 0;
 for(int d=1;d<=3;d++){int n=t+d;if(n>=(int)c->n){if(!c->loop)break;n%=c->n;}
  int p=action_frames_v41[c->start+(unsigned)n].page;
  if(p>=0&&!cached_action_page(p)&&try_action_lookahead(p,c->name,"active-next"))return 1;
 }
 return 0;
}
static void prefetch_pet_wake(void){
 if(action_cache_frame_misses)return;
 /* Most urgent: the next page of NPC/actor action already in flight. */
 if(next_playing_page(find_action_clip("neighbor",state.neighbor_visual.actor),&state.neighbor_visual))return;
 if(next_playing_page(find_action_clip(state.neighbor_visual.object,state.neighbor_visual.object_anim),&state.neighbor_visual))return;
 if(next_playing_page(find_action_clip("woody",state.woody_visual.actor),&state.woody_visual))return;
 const char*pet=state.pet_visual_kind==35?"dog":"chili";int l=state.pet_visual_direction<0;
 const char*o[6]={0},*a[6]={0};int n=0;const char*reason="pet-transition";
 if(state.pet_visual_phase==NFH_PET_WAKE&&state.pet_visual_left>5){
  o[n]=pet;a[n++]=l?"bark3":"bark1";o[n]="woody";a[n++]=l?"fear1":"fear3";o[n]="woody";a[n++]=l?"fear1_loop":"fear3_loop";o[n]=pet;a[n++]="fallasleep";
 }else if(state.has_neighbor&&!state.hidden&&!state.player_door.left&&
          ((state.room==state.neighbor_room&&((state.neighbor_door.left>5&&state.pet_alarm_room==state.room&&state.pet_cooldown>0)||state.chase_state==1||state.chase_state==2))||
           (state.room!=state.neighbor_room&&state.pet_alarm_room==state.room&&state.pet_cooldown>0&&state.alarm_room==state.room&&
            state.pet_visual_phase==NFH_PET_SLEEP&&!state.woody_stun))){
  /* A distant alarm prediction waits until pet and Woody fear settled: the
     six-slot cache should not thrash active bark/fear pages. Actual arrival
     and chase remain urgent even during pet activity.
     Actual alarm route is already committed to Woody's room and spawn x.
     Warm only the predicted direction; do not change detection or AI. A
     later direction reversal is handled by the bounded LRU and next tick. */
  float arrival=state.neighbor_x;int predicted=state.room==state.neighbor_room;
  if(!predicted){const NfhPcRoom*r=&scene.rooms[state.neighbor_room];
   for(int j=0;j<r->neighbor_count;j++)if(!strcmp(r->neighbors[j].name,scene.rooms[state.room].id)){
    NfhGpiPoint hp;if(nfh_runtime_find_hotspot(&gameplay,r->neighbors[j].door_out,"neighbor_out",&hp)||nfh_runtime_find_hotspot(&gameplay,r->neighbors[j].door_out,"neighbor",&hp)){arrival=hp.x;predicted=1;break;}
   }
  }
  if(!predicted){cancel_action_prefetch();return;}
  int left=state.x<arrival;reason="alarm-chase";
  if(!state.chase_state){o[n]="neighbor";a[n++]=left?"discover3":"discover1";o[n]="woody";a[n++]=left?"fear3":"fear1";}
  o[n]="neighbor";a[n++]=left?"kill3":"kill1";o[n]="neighbor";a[n++]=left?"mr3":"mr1";o[n]="woody";a[n++]=left?"fear3_loop":"fear1_loop";
 }else if(state.alarm_room>=0&&!state.alarm_search){
  reason="pet-scold";o[n]="neighbor";a[n++]="shout0";o[n]=state.pet_alarm_kind==35?"dog":"chili";a[n++]="poor1";o[n]=o[n-1];a[n++]="poor3";
 }else if(!strcmp(gameplay.id,"level_sofa")&&state.pending_laxative){
  reason="laxative-approach";o[n]="neighbor";a[n++]="mrwc1";o[n]="neighbor";a[n++]="mrwc3";
 }else if(!strcmp(gameplay.id,"level_pig")){
  if(state.pet_visual_phase==NFH_PET_FEED_WAIT&&state.pet_visual_left>5){o[n]="chili";a[n++]="eat_cookie";}
  if((state.pet_visual_phase==NFH_PET_FEED_WAIT||state.pet_visual_phase==NFH_PET_EAT||state.pet_visual_phase==NFH_PET_HOT)&&state.pet_visual_hot&&state.pet_visual_left>5){
   if(state.pet_visual_phase!=NFH_PET_HOT){o[n]="chili";a[n++]="before_fire";}
   o[n]="chili";a[n++]="spit_fire";o[n]="neighbor";a[n++]="burn";
  }
  if(state.pet_visual_phase>=NFH_PET_FEED_WAIT&&n<6&&state.pet_visual_left>5){o[n]="chili";a[n++]="fallasleep";}
  if(state.pet_visual_phase==NFH_PET_SLEEP&&state.neighbor_intent>=0&&state.neighbor_intent<gameplay.object_count&&!strcmp(gameplay.objects[state.neighbor_intent].id,"chili")){
   /* Intent is set before the NPC walks to the bird. All ordinary feeding
      pages can be warmed here, not on the first give/eat/sleep frames. */
   reason="feed-approach";o[n]="neighbor";a[n++]="give";o[n]="chili";a[n++]="eat_cookie";o[n]="chili";a[n++]="fallasleep";
  }
 }
 /* One compressed chunk max per cache-hit frame; no extra startup load. */
 for(int i=0;i<n;i++){int p=first_action_page(o[i],a[i]);if(p<0||cached_action_page(p))continue;if(try_action_lookahead(p,a[i],reason))return;}
 cancel_action_prefetch();
}
static const NfhActionClip* actor_object_clip(const NfhActorVisual*v){
 if(v->left<=0||v->room<0||v->room>=scene.room_count||!v->object_anim[0])return NULL;
 return find_action_clip(v->object,v->object_anim);
}
static int draw_action_clip(const NfhActionClip*c,const NfhActorVisual*v,int actor){
 if(!c||!c->n)return 0;
 int tick=(v->total-v->left)/5;if(tick<0)tick=0;
 /* Original auto interval is endpoint index ×5, not frame count ×5.
    Show the authored endpoint on the final rendered subframe, without
    delaying the next action or changing source loop duration. */
 if(c->n>1&&v->left==1&&v->total==((int)c->n-1)*5)tick=(int)c->n-1;
 if(tick>=(int)c->n)tick=c->loop?tick%(int)c->n:(int)c->n-1;
 const NfhActionFrame*f=&action_frames_v41[c->start+(unsigned)tick];
 if(f->page<0)return 1; /* source XML intentionally blank frame */
 const NfhPcRoom*r=&scene.rooms[v->room];float x=r->offset.x+f->ox,y=r->offset.y+f->oy;
 if(actor==1){x+=state.x-463;y+=r->path_start.y-419;}
 else if(actor==2){x+=state.neighbor_x-460;y+=r->path_start.y-425;}
 else if(!strcmp(c->object,"dog")||!strcmp(c->object,"chili")){
  int dog=!strcmp(c->object,"dog");for(int j=0;j<r->actor_count;j++)if(!strcmp(r->actors[j].name,c->object)){
   x+=r->actors[j].position.x-(dog?473:475);y+=r->actors[j].position.y-(dog?435:405);break;
  }
 }
 if(sx(x)+f->w<=0||sx(x)>=480||sy(y)+f->h<=0||sy(y)>=192)return 1;
 g2dImage*page=action_page(f->page);if(!page)return 0;
 crop(page,sx(x),sy(y),f->w,f->h,f->x,f->y,f->w,f->h);
 return 1;
}
static int draw_actor_action(const NfhActorVisual*v,int actor){
 if(v->left<=0||v->room<0||v->room>=scene.room_count)return 0;
 if(!strcmp(v->actor,"inv"))return actor_object_clip(v)!=NULL;
 return draw_action_clip(find_action_clip(actor==1?"woody":"neighbor",v->actor),v,actor);
}
/* The source take clips often contain only Woody. Keep the authored
   last open-object frame through the whole take, in the same layer/owner,
   rather than showing a closed fridge or cabinet behind the hand. */
static const NfhActionClip* pickup_open_clip(void){
 if(state.pickup_stage!=2||state.pickup_effective<0||state.pickup_effective>=gameplay.object_count||actor_object_clip(&state.woody_visual))return NULL;
 const NfhGpiObject*o=&gameplay.objects[state.pickup_effective];
 for(int i=0;i<o->action_count;i++){const NfhGpiAction*a=&o->actions[i];if(strcmp(a->actor,"woody")||strcmp(a->name,"open")||!a->object_anim[0]||!strcmp(a->object_anim,"ms"))continue;
  const NfhActionClip*c=find_action_clip(o->gfx[0]?o->gfx:o->id,a->object_anim);if(!c)c=find_action_clip(o->id,a->object_anim);if(c&&c->n&&action_frames_v41[c->start+c->n-1].page>=0)return c;
 }return NULL;
}
static int action_replaces_object(int room,int base){
 if(state.pickup_room==room&&state.pickup_base==base&&pickup_open_clip())return 1;
 return (state.woody_visual.room==room&&state.woody_visual.base==base&&actor_object_clip(&state.woody_visual))||(state.neighbor_visual.room==room&&state.neighbor_visual.base==base&&actor_object_clip(&state.neighbor_visual));
}
/* Draw passes mirror original layer ownership: layer-1 fixed props before
   active back doors; pets and floor items are behind same-layer side leaves;
   layer-2 foreground furniture above doors, then free actors. */
enum { OBJ_BELOW=0, OBJ_PET_FLOOR=1, OBJ_ABOVE=2, OBJ_TOP=3 };
static int scene_object_pass(int room,const char*id){
 if(room<0||room>=scene.room_count||!id)return OBJ_ABOVE;
 const NfhPcRoom*r=&scene.rooms[room];
 for(int j=0;j<r->object_count;j++)if(!strcmp(r->objects[j].name,id))return r->objects[j].has_layer?(r->objects[j].layer<2?OBJ_BELOW:r->objects[j].layer>2?OBJ_TOP:OBJ_ABOVE):OBJ_ABOVE;
 return OBJ_ABOVE;
}
static int action_object_pass(const NfhActorVisual*v,const NfhActionClip*c){
 if(!c)return -1;
 if(!strcmp(c->object,"dog")||!strcmp(c->object,"chili")||!strcmp(c->object,"aux"))return OBJ_PET_FLOOR;
 if(v->base>=0&&v->base<gameplay.object_count)return scene_object_pass(v->room,gameplay.objects[v->base].id);
 return scene_object_pass(v->room,c->object);
}
static void draw_action_objects(int pass){
 const NfhActionClip*w=actor_object_clip(&state.woody_visual),*n=actor_object_clip(&state.neighbor_visual);
 if(!state.player_door.left&&action_object_pass(&state.woody_visual,w)==pass)draw_action_clip(w,&state.woody_visual,0);
 const NfhActionClip*open=pickup_open_clip();if(open&&!state.player_door.left){NfhActorVisual held={.left=1,.total=(int)open->n*5,.room=state.pickup_room,.base=state.pickup_base};if(action_object_pass(&held,open)==pass)draw_action_clip(open,&held,0);}
 if(!state.neighbor_door.left&&action_object_pass(&state.neighbor_visual,n)==pass)draw_action_clip(n,&state.neighbor_visual,0);
}
#include "source_intent_icons_pc.h"
#include "intent_bounds_v60.h"
static void draw_neighbor_intent(void){
 if(!state.has_neighbor||state.neighbor_room<0||state.neighbor_room>=scene.room_count)return;
 int known=state.neighbor_intent>=0&&state.neighbor_intent<gameplay.object_count;
 const char*logical=state.chase_state?"noise":state.alarm_room>=0?(state.pet_alarm_kind==35?"dog_shout":"chili_shout"):state.neighbor_visual.priority>=2&&state.neighbor_visual.left?"shout":state.npc_sleeping&&strcmp(gameplay.id,"level_pig")?"sleep":state.npc_sleeping&&state.peep_anim<12?"sleep":known?nfh_source_intent_target(gameplay.id,gameplay.objects[state.neighbor_intent].id):NULL;
 if(!logical&&!known)return;
 if(!logical)logical="noise"; /* genuinely unknown stage; source common icon */
 const char*n=nfh_source_intent_gfx(gameplay.id,logical);
 if(!n)n=nfh_source_intent_gfx(gameplay.id,"noise");
 if(!n)return;
 const NfhIntentArt*a=NULL;
 for(unsigned i=0;i<sizeof(action_intents_v41)/sizeof(*action_intents_v41);i++)if(!strcmp(action_intents_v41[i].name,n)){a=&action_intents_v41[i];break;}
 if(!a)return;if(!intent_art)intent_art=g2d_LoadImage("actions_v41/intent.png",G2D_RGBA8888);if(!intent_art)return;
 static int last_ep=-1,last_object=-1;static unsigned last_frame=0;static const char*last_gfx=NULL;
 if(last_ep!=active||last_object!=state.neighbor_intent||state.frame<last_frame||!last_gfx||strcmp(last_gfx,n)){
  printf("NFH_THOUGHT episode=%s frame=%u target=%s logical=%s gfx=%s\n",gameplay.id,state.frame,known?gameplay.objects[state.neighbor_intent].id:"",logical,n);
  last_ep=active;last_object=state.neighbor_intent;last_gfx=n;
 }last_frame=state.frame;

 /* The original HUD already contains the neighbor's empty thought bubble.
    Fill it irrespective of camera or room, like the reference game. */
 const unsigned char*b=intent_bounds_v60[a-action_intents_v41];
 int w=34,h=(b[3]*34+b[2]/2)/b[2];if(h>26){h=26;w=(b[2]*26+b[3]/2)/b[3];}
 crop(intent_art,27-w/2,211-h/2,w,h,a->x+b[0],a->y+b[1],b[2],b[3]);
}
/* Exact source authored idle object loops, not generic procedural motion.
 * Existing actor action owns the object first; the normal room/dynamic pass
 * then draws one idle frame instead of the imported fallback still. */
static int draw_idle_object(int room,const char*id){
 const NfhActionClip*c=find_action_clip(id,"ms");
 if(!c||!c->loop||c->n<2)return 0;
 NfhActorVisual v={0};v.room=room;v.total=(int)c->n*5;v.left=v.total-(int)(state.frame%(unsigned)v.total);
 return draw_action_clip(c,&v,0);
}
/* Original local XML: these item-only overlays have nonblank ms and an
 * explicitly blank empty animation. After successful pickup the baked
 * furniture remains; the removed item must no longer be drawn. */
static int source_blank_after_pickup(const char*ep,const char*id){
 return ((!strcmp(ep,"level_DIY")||!strcmp(ep,"level_fitness")||!strcmp(ep,"level_laundry"))&&!strcmp(id,"bas/workbench"))
  ||(!strcmp(ep,"level_fitness")&&(!strcmp(id,"bal/saw")||!strcmp(id,"bas/carstuff")))
  ||(!strcmp(ep,"level_hunter")&&!strcmp(id,"bas/rat"))
  ||(!strcmp(ep,"level_laundry")&&!strcmp(id,"bal/shovel"))
  ||(!strcmp(ep,"level_pig")&&!strcmp(id,"bal/cactus"));
}
/* Source-authored container states: an empty ms means the initial art is
 * baked into the room. Never draw an empty/open fallback before pickup.
 * Active actor/open clips have priority; the settled source state owns one
 * overlay (or explicitly none). Logical id is used so gfx aliases work. */
static int draw_container_state(int room,int base,const char*id){
 if(base<0)return 0;
 const char*name=state.opened[base]>=2?"container_empty":"container_ms";
 const NfhActionClip*c=find_action_clip(id,name);
 if(!c)return 0;
 NfhActorVisual v={0};v.room=room;v.total=(int)c->n*5;
 v.left=v.total-(c->loop?(int)(state.frame%(unsigned)v.total):v.total-1);
 draw_action_clip(c,&v,0);
 return 1;
}
/* Verified blank source ms overlays (the room's original background is
 * already complete), and exact source variant art absent from old import. */
static int draw_scene_default(int room,const char*id){
 const NfhActionClip*c=find_action_clip(id,"scene_ms");if(!c)return 0;
 NfhActorVisual v={.room=room,.total=5,.left=5};draw_action_clip(c,&v,0);return 1;
}
static void draw_room_objects(int foreground){for(int room=0;room<scene.room_count;room++){const NfhPcRoom*r=&scene.rooms[room];float ox=(float)r->offset.x,oy=(float)r->offset.y;for(int i=0;i<r->object_count;i++){/* Source layer2 furniture precedes side doors; higher layers remain above. */int layer=r->objects[i].has_layer?(r->objects[i].layer<2?0:r->objects[i].layer==2?1:2):0;if(layer!=foreground)continue;int duplicate=0;for(int k=0;k<i;k++)if(!strcmp(r->objects[k].name,r->objects[i].name)&&r->objects[k].has_layer==r->objects[i].has_layer&&r->objects[k].layer==r->objects[i].layer){duplicate=1;break;}if(duplicate)continue;if(wardrobe_anim_active&&!strcmp(r->objects[i].name,"anc/wardrobe"))continue;
 if((active==8||active==12)&&state.peep_wait>0&&((state.peep_anim==1||state.peep_anim==2)&&!strcmp(r->objects[i].name,"lir/sofa")))continue;int base=nfh_gameplay_find_object(&gameplay,r->objects[i].name);if(base>=0&&action_replaces_object(room,base))continue;int effective=(base>=0&&state.active_object[base]>=0)?state.active_object[base]:base;const char*id=effective>=0?gameplay.objects[effective].id:r->objects[i].name;if(active==14&&strstr(id,"/sign"))continue;
  if(draw_container_state(room,base,id))continue;
  /* The 13 original fridge definitions have blank ms AND empty
     frames; the imported still is solely the authored open graphic.
     Do not paint it over the baked closed backdrop before opening or
     after pickup. Active action clips already own their own pixels. */
  if(base>=0&&effective==base&&!strcmp(id,"kit/fridge")&&state.opened[base]!=1)continue;
  if(base>=0&&effective==base&&state.opened[base]>=2&&source_blank_after_pickup(gameplay.id,id))continue;
  if(base>=0&&strstr(r->objects[i].name,"/ark_dummy")&&!state.opened[base])continue;
  if(draw_scene_default(room,id))continue;
  if(draw_idle_object(room,id))continue;
  int vi=nfh_visual_find_object(&visual,id);if(vi<0)continue;NfhVisualFrame*f=&visual.objects[vi].still;int x=sx(ox+f->x),y=sy(oy+f->y),w=(int)(f->w*camera_scale),h=(int)(f->h*camera_scale);if(x+w<=0||x>=480||y+h<=0||y>=272)continue;g2dImage *sprite=get_object_image(vi);if(!sprite)continue;img(sprite,x,y,w,h);}}}
static void draw_dynamic_objects(int pass){
 for(int i=0;i<gameplay.object_count;i++)if(state.dynamic_object[i]){
  int oi=state.active_object[i]>=0?state.active_object[i]:i;
  const char*id=gameplay.objects[i].id;const char*slash=strchr(id,'/');if(!slash)continue;
  for(int j=0;j<scene.room_count;j++)if(strlen(scene.rooms[j].id)==(size_t)(slash-id)&&!strncmp(scene.rooms[j].id,id,slash-id)){
   /* Like fixed room props, a dynamic object's action clip owns its pixels
      while active; do not leave the underlying static sprite visible. */
   if(action_replaces_object(j,i))break;
   int depth=(!strcmp(id,"bal/dove_free")||!strcmp(id,"kit/football"))?OBJ_PET_FLOOR:scene_object_pass(j,id);
   if(depth!=pass)break;
   /* The fixed room pass is the one owner of a placed entity. */
   int placed=0;for(int k=0;k<scene.rooms[j].object_count;k++)if(!strcmp(scene.rooms[j].objects[k].name,id)){placed=1;break;}
   if(placed)break;
   if(draw_scene_default(j,gameplay.objects[oi].id))break;
   if(draw_idle_object(j,gameplay.objects[oi].id))break;
   int vi=nfh_visual_find_object(&visual,gameplay.objects[oi].id);if(vi<0)break;
   NfhVisualFrame*f=&visual.objects[vi].still;const NfhPcRoom*r=&scene.rooms[j];g2dImage*img0=get_object_image(vi);if(img0)img(img0,sx(r->offset.x+f->x),sy(r->offset.y+f->y),(int)(f->w*camera_scale),(int)(f->h*camera_scale));break;
  }
 }
}
/* Recipe-ready is a historical game-state flag, not sprite ownership.
   Room variants already render through active_object; dynamic results use
   dynamic_object, aux actors have a dedicated pass. Only placed floor props
   have no scene owner and belong in this pass, until contact consumes them. */
static void draw_recipe_results(void){
 for(int ri=0;ri<gameplay.recipe_count;ri++){
  if(!state.floor_placed[ri]||!state.recipe_ready[ri]||state.recipe_triggered[ri])continue;
  int vi=nfh_visual_find_object(&visual,gameplay.recipes[ri].target);
  if(vi<0){
   int oi=nfh_gameplay_find_object(&gameplay,gameplay.recipes[ri].target);
   if(oi>=0){
    const char*alias=gameplay.objects[oi].gfx;
    if(!strcmp(alias,"anc/marbles")||!strcmp(alias,"kit/groundbanana")||!strcmp(alias,"toi/groundsoap"))
     vi=nfh_visual_find_object(&visual,alias);
   }
  }
  if(vi<0)continue;
  g2dImage*sprite=get_object_image(vi);if(!sprite)continue;
  const char*slash=strchr(gameplay.recipes[ri].target,'/');if(!slash)continue;
  char room_id[NFH_GPI_NAME_MAX];size_t n=(size_t)(slash-gameplay.recipes[ri].target);
  if(n>=sizeof(room_id))continue;memcpy(room_id,gameplay.recipes[ri].target,n);room_id[n]=0;
  int room=-1;for(int j=0;j<scene.room_count;j++)if(!strcmp(scene.rooms[j].id,room_id)){room=j;break;}
  if(room<0)continue;
  NfhVisualFrame*f=&visual.objects[vi].still;NfhPcRoom*r=&scene.rooms[room];
  int x=sx(r->offset.x+f->x+state.floor_placed_x[ri]),y=sy(r->offset.y+f->y+r->path_start.y-10);
  img(sprite,x,y,(int)(f->w*camera_scale),(int)(f->h*camera_scale));
 }
}
static int visual_door_kind(const char*id){
 int oi=nfh_gameplay_find_object(&gameplay,id);if(oi<0)return -1;const char*gfx=gameplay.objects[oi].gfx;
 if(strstr(gfx,"doorleft"))return 0;if(strstr(gfx,"doorright"))return 1;if(strstr(gfx,"doorback"))return 2;return -1;
}
static void play_door_frame_sound(const NfhDoorTransit*t,int actor){
 if(t->left<=0)return;
 int elapsed=t->total-t->left;if(elapsed%5)return;int i=elapsed/5;
 for(int source=1;source>=0;--source){
  int k=(source?t->src_kind:t->dst_kind)*2+actor;if(k<0||k>=6)continue;const DoorPack*p=&door_packs[k];
  if(i<0||i>=(source?p->enter_n:p->leave_n))continue;
  int snd=(source?p->enter_sfx:p->leave_sfx)[i];
  if(snd>=0){sfx_play(snd);printf("NFH_DOOR_SFX actor=%s source=%d frame=%d id=%d\n",actor?"neighbor":"woody",source,i,snd);}
 }
}
/* Identify ownership without drawing: static doors must all be drawn first,
   then layer-1 furniture, then both animated endpoints, then foreground art. */
static int door_endpoint(const NfhDoorTransit*t,int room,const char*name){
 if(t->left<=0||t->from<0||t->from>=scene.room_count||t->route<0||t->route>=scene.rooms[t->from].neighbor_count)return 0;
 const NfhPcEntity*q=&scene.rooms[t->from].neighbors[t->route];
 if(room==t->from&&!strcmp(name,q->door_in))return 1;
 if(room==t->to&&!strcmp(name,q->door_out))return 2;
 return 0;
}
static int active_door(const NfhDoorTransit*t,int room,const char*name,int actor){
 int endpoint=door_endpoint(t,room,name);
 if(!endpoint)return 0;
 int leaving=endpoint==1;
 int kind=leaving?t->src_kind:t->dst_kind;int pk=kind*2+actor;if(pk<0||pk>=6)return 0;
 if(!door_anim_tex[pk])door_anim_tex[pk]=load_parity(door_packs[pk].name,G2D_RGBA8888);
 if(!door_anim_tex[pk])return 0;
 const DoorPack*pack=&door_packs[pk];int index=nfh_runtime_door_frame(t,leaving);
 int n=leaving?pack->enter_n:pack->leave_n;const unsigned char*seq=leaving?pack->enter:pack->leave;
 if(index>=n)index=n-1;if(index<0)index=0;
 const DoorFrame*f=&pack->frames[seq[index]];const NfhPcRoom*r=&scene.rooms[room];
 for(int j=0;j<r->door_count;j++)if(!strcmp(r->doors[j].name,name)){
  const NfhPcEntity*door=&r->doors[j];crop(door_anim_tex[pk],sx(r->offset.x+door->position.x+f->ox),sy(r->offset.y+door->position.y+f->oy),f->w,f->h,f->sx,f->sy,f->w,f->h);return 1;
 }return 0;
}
static const char*static_door_files[]={"room_doorleft.png","room_doorright.png","room_doorback.png"};
static void draw_demo_doors(int active_pass,int foreground){
 for(int r=0;r<scene.room_count;r++)for(int i=0;i<scene.rooms[r].door_count;i++){
  const NfhPcEntity*door=&scene.rooms[r].doors[i];int kind=visual_door_kind(door->name);if(kind<0||kind>=3)continue;
  /* Source layer 2 side leaves must occlude layer2 animals. Back/layer1
     doors remain behind foreground pets. Preserve source orientation fallback. */
  int front=door->has_layer?door->layer>=2:kind!=2;if(front!=foreground)continue;
  int pe=door_endpoint(&state.player_door,r,door->name),ne=door_endpoint(&state.neighbor_door,r,door->name);
  if(active_pass){if(pe)active_door(&state.player_door,r,door->name,0);else if(ne)active_door(&state.neighbor_door,r,door->name,1);continue;}
  if(pe||ne)continue;
  if(!source_doors[kind])source_doors[kind]=load_parity(static_door_files[kind],G2D_RGBA8888);
  const short*f=source_door_rects[kind];const NfhPcRoom*room=&scene.rooms[r];g2dImage*t=source_doors[kind];
  if(t)img(t,sx(room->offset.x+door->position.x+f[0]),sy(room->offset.y+door->position.y+f[1]),(int)((t->w+1)*camera_scale),(int)((t->h+1)*camera_scale));
 }
}
/* All normal door transit atlases and initial room art are preloaded before
   the first rendered game frame. These exact-color common textures survive
   retries/selector changes and are evicted by the existing OOM recovery. */
static void warm_level_rendering(void){
 unsigned long long started=sceKernelGetSystemTimeWide();
 unsigned kinds=0;int doors=0,objects=0;
 for(int r=0;r<scene.room_count;r++)for(int i=0;i<scene.rooms[r].door_count;i++){int k=visual_door_kind(scene.rooms[r].doors[i].name);if(k>=0&&k<3)kinds|=1u<<k;}
 for(int k=0;k<3;k++)if(kinds&(1u<<k)){
  if(!source_doors[k])source_doors[k]=load_parity(static_door_files[k],G2D_RGBA8888);
  for(int a=0;a<=state.has_neighbor;a++){int n=k*2+a;if(!door_anim_tex[n])door_anim_tex[n]=load_parity(door_packs[n].name,G2D_RGBA8888);doors+=door_anim_tex[n]!=NULL;}
 }
 for(int r=0;r<scene.room_count;r++)for(int i=0;i<scene.rooms[r].object_count;i++){
  const char *name=scene.rooms[r].objects[i].name;int base=nfh_gameplay_find_object(&gameplay,name);
  int effective=(base>=0&&state.active_object[base]>=0)?state.active_object[base]:base;
  int vi=nfh_visual_find_object(&visual,effective>=0?gameplay.objects[effective].id:name);
  if(vi>=0&&get_object_image(vi))objects++;
 }
 if(!prompt_font)prompt_font=load_parity("prompt_font.png",G2D_RGBA8888);
 if(active==8||active==12)for(int p=0;p<3;p++){static const char *f[]={"npc_sofa.png","npc_sofa1.png","npc_binoculars.png"};if(!peep_actor_sheets[p])peep_actor_sheets[p]=load_parity(f[p],G2D_CLUT8);}
 prewarm_level_pet();
 printf("NFH_PREWARM episode=%s door_packs=%d room_objects=%d common_bytes=%lu tracked_bytes=%lu elapsed_us=%llu\n",episode_ids[active],doors,objects,common_atlas_bytes(),texture_live_bytes,sceKernelGetSystemTimeWide()-started);
}
static void draw_pets(void){
 static const char *files[]={"chili_sleep.png","chili_bark1.png","dog_sleep.png","dog_bark1.png"};
 static const short *rects[]={chili_sleep,chili_bark1,dog_sleep,dog_bark1};
 for(int r=0;r<scene.room_count;r++){const NfhPcRoom*room=&scene.rooms[r];for(int j=0;j<room->actor_count;j++){const NfhPcEntity*a=&room->actors[j];
  if(!strcmp(a->name,"aux")&&!strcmp(gameplay.id,"level_art")){
   int aux=nfh_gameplay_find_object(&gameplay,"aux");
   if(aux>=0&&!action_replaces_object(r,aux)){
    int effective=state.active_object[aux];
    /* Before the neighbor releases the dove, aux owns the pending variant.
       After release dynamic_object owns it. Never draw the two together. */
    if(effective<0||!state.dynamic_object[effective]){
     const char*id=effective<0?"bal/dove_tied":gameplay.objects[effective].id;
     int vi=nfh_visual_find_object(&visual,id);if(vi>=0){NfhVisualFrame*f=&visual.objects[vi].still;img(get_object_image(vi),sx(room->offset.x+f->x),sy(room->offset.y+f->y),(int)(f->w*camera_scale),(int)(f->h*camera_scale));}
    }
   }continue;
  }
  int base=!strcmp(a->name,"chili")?0:!strcmp(a->name,"dog")?2:-1;if(base<0)continue;
  const NfhActionClip*owned=actor_object_clip(&state.neighbor_visual);
  if(!state.neighbor_door.left&&owned&&state.neighbor_visual.room==r&&!strcmp(owned->object,a->name))continue;
  const NfhActionClip*wood=actor_object_clip(&state.woody_visual);
  if(!state.player_door.left&&wood&&state.woody_visual.room==r&&!strcmp(wood->object,a->name))continue;
  if(state.gameplay_visuals){
   const char*name=state.pet_visual_room==r?nfh_runtime_pet_clip(&state):"sleep";
   const NfhActionClip*c=find_action_clip(a->name,name);
   if(c){NfhActorVisual v={0};v.room=r;v.total=(int)c->n*5;v.left=v.total-(int)(state.frame%(unsigned)v.total);
    if(state.pet_visual_room==r&&state.pet_visual_phase!=NFH_PET_SLEEP&&state.pet_visual_phase!=NFH_PET_FEED_WAIT){v.total=state.pet_visual_total;v.left=state.pet_visual_left;}
    if(draw_action_clip(c,&v,0))continue;
   }
  }
  int k=base+(state.pet_alarm_room==r&&state.pet_alarm_frames>0);const short*f=rects[k];
  if(!pet_sprites[k])pet_sprites[k]=load_parity(files[k],G2D_RGBA8888);
  int fi=(state.frame/5)%f[5];
  crop(pet_sprites[k],sx(room->offset.x+a->position.x+f[0]),sy(room->offset.y+a->position.y+f[1]),(int)(f[2]*camera_scale),(int)(f[3]*camera_scale),(fi%f[4])*f[6],(fi/f[4])*f[7],f[6],f[7]);
 }}
}
static void draw_player(void){
 if(state.hidden||wardrobe_anim_active||state.player_door.left||state.chase_state==3||!woody_atlas)return;
 if(draw_actor_action(&state.woody_visual,1))return;
 const NfhPcRoom*r=&scene.rooms[state.room];
 if(player_walking&&state.sneaking){
  if(!woody_sneak_tex)woody_sneak_tex=load_parity("woody_sneak.png",G2D_RGBA8888);
  if(woody_sneak_tex){const short*f=woody_sneak_frames[(player_facing<0?11:0)+(player_anim_tick/5)%11];
   crop(woody_sneak_tex,sx(r->offset.x+state.x+f[4]),sy(r->offset.y+r->path_start.y+f[5]),f[2],f[3],f[0],f[1],f[2],f[3]);return;}
 }
 static const int idle_r[]={35,36,36,37,37,36,36,35},idle_l[]={41,41,42,42,43,43,42,42};int fi=player_walking?(player_facing<0?24:8)+(player_anim_tick/(state.sneaking?10:5))%8:(player_facing<0?idle_l:idle_r)[(player_anim_tick/5)%8];
 const short*f=woody_anim_frames[fi];
 float wx=(r->offset.x+state.x)*camera_scale-53,wy=(r->offset.y+r->path_start.y)*camera_scale-44;
 crop(woody_atlas,(int)(wx+f[4]-179-camera_x),(int)(wy+f[5]-165-camera_y),f[2],f[3],f[0],f[1],f[2],f[3]);
}
static void draw_neighbor(void){
 if(state.npc_sleeping||state.neighbor_door.left||!state.has_neighbor||!neighbor_atlas||state.neighbor_room<0||state.neighbor_room>=scene.room_count)return;
 if(draw_actor_action(&state.neighbor_visual,2))return;
 if((active==8||active==12)&&state.peep_anim&&state.peep_wait>0){
  int kind=state.peep_anim,pack=kind==4?3:kind;
  const unsigned char *order=NULL;const short (*frames)[7]=NULL;int count=0,px=0,py=0;
  if(kind==1){order=peep_sofa_sitcycle;count=sizeof(peep_sofa_sitcycle);frames=peep_sofa_frames;px=2;py=-53;}
  else if(kind==2){order=peep_sofa1_neighbour_surprise;count=sizeof(peep_sofa1_neighbour_surprise);frames=peep_sofa1_frames;px=2;py=-53;}
  else {order=kind==3?peep_binoculars_peep:peep_binoculars_peep_glue;count=kind==3?sizeof(peep_binoculars_peep):sizeof(peep_binoculars_peep_glue);frames=peep_binoculars_frames;px=309;py=-50;}
  if(!peep_actor_sheets[pack-1])peep_actor_sheets[pack-1]=load_parity(pack==1?"npc_sofa.png":pack==2?"npc_sofa1.png":"npc_binoculars.png",G2D_CLUT8);
  g2dImage *peep_actor_sheet=peep_actor_sheets[pack-1];
  if(peep_actor_sheet){int tick=(state.peep_duration-state.peep_wait)/5;if(tick>=count)tick=count-1;const short*f=frames[order[tick]];crop(peep_actor_sheet,px+f[4]-(int)camera_x,py+f[5]-(int)camera_y,f[2],f[3],f[0],f[1],f[2],f[3]);return;}
 }
 int wc=nfh_runtime_wc_running(&state,&gameplay)&&!state.chase_state&&state.alarm_room<0;
 if((wc||state.chase_state==2||(state.alarm_room>=0&&!state.alarm_search))&&neighbor_walking){
  const NfhActionClip*c=find_action_clip("neighbor",wc?(neighbor_facing<0?"mrwc3":"mrwc1"):(neighbor_facing<0?"mr3":"mr1"));
  if(c){NfhActorVisual v={0};v.room=state.neighbor_room;v.total=(int)c->n*5;v.left=v.total-(int)(neighbor_anim_tick%(unsigned)v.total);if(draw_action_clip(c,&v,2))return;}
 }
 const NfhPcRoom*r=&scene.rooms[state.neighbor_room];int fi=neighbor_walking?(neighbor_facing<0?24:8)+(neighbor_anim_tick/5)%8:(neighbor_facing<0?40:33)+(neighbor_anim_tick/5)%6;
 const short*f=neighbor_anim_frames[fi];
 float wx=(r->offset.x+state.neighbor_x)*camera_scale-53,wy=(r->offset.y+r->path_start.y)*camera_scale-44;
 crop(neighbor_atlas,(int)(wx+f[4]-179-camera_x),(int)(wy+f[5]-165-camera_y),f[2],f[3],f[0],f[1],f[2],f[3]);
}
static int item_sprite_index(const char*name){
 if(!strcmp(name,"toiletpaper"))name="wcpaper";
 for(unsigned i=0;i<sizeof(inventory_names)/sizeof(*inventory_names);i++)if(!strcmp(name,inventory_names[i]))return i;
 return -1;
}
static void draw_tutorial_sign(void){
 if(active!=14||!game_sign||state.tutorial_step>=gameplay.trigger_count)return;
 const NfhGpiTrigger*t=&gameplay.triggers[state.tutorial_step];
 if(strcmp(t->position,"nearobj"))return;
 int vi=nfh_visual_find_object(&visual,t->object);if(vi<0)return;
 const NfhVisualFrame*f=&visual.objects[vi].still;
 int room=-1;for(int i=0;i<scene.room_count;i++)if(!strncmp(t->object,scene.rooms[i].id,strlen(scene.rooms[i].id))&&t->object[strlen(scene.rooms[i].id)]=='/'){room=i;break;}if(room<0)return;
 const int frames[6][6]={{0,0,61,24,-1,-1},{61,0,54,22,2,0},{0,24,47,19,6,1},{47,24,41,17,9,2},{88,24,35,14,12,3},{0,43,27,12,16,4}};
 int fi=(state.frame/5)%12;if(fi>=6)fi=11-fi;
 const int*g=frames[fi];const NfhPcRoom*r=&scene.rooms[room];
 crop(game_sign,sx(r->offset.x+f->x)+g[4],sy(r->offset.y+f->y)+g[5],g[2],g[3],g[0],g[1],g[2],g[3]);
}
static void hud_number(int x,int y,const char*str,int row){
 const char*chars="0123456789%/:-";
 int len=strlen(str);x-=len*9;
 for(int i=0;i<len;i++){const char*q=strchr(chars,str[i]);if(q)crop(game_digits,x+i*9,y,16,22,(q-chars)*16,row*22,16,22);
  else if(str[i]=='+'&&row==1){g2d_DrawRectFilled(x+i*9+5,y+10,5,1,0xFF5DE3FF,255);g2d_DrawRectFilled(x+i*9+7,y+8,1,5,0xFF5DE3FF,255);}
 }
}
static void draw_score_hud(void){
 int play=nfh_runtime_play_frames(&state);
 int before=hud_score_display,old_target=hud_score_target;
 if(active>=14||state.score<hud_score_target){hud_score_display=hud_score_from=hud_score_target=state.score;hud_score_start=play;}
 else if(state.score!=hud_score_target){
  hud_score_from=hud_score_display;hud_score_target=state.score;hud_score_start=play;
 }
 int elapsed=play-hud_score_start;if(elapsed<0)elapsed=0;
 if(elapsed>=96)hud_score_display=hud_score_target;
 else hud_score_display=hud_score_from+(hud_score_target-hud_score_from)*elapsed/96;
 char buf[24];snprintf(buf,sizeof buf,"%d%%",hud_score_display);hud_number(414,247,buf,0);
 int pending=hud_score_target-hud_score_display;if(pending>0){snprintf(buf,sizeof buf,"+%d%%",pending);hud_number(414,235,buf,1);}
 if(before!=hud_score_display||old_target!=hud_score_target)
  printf("NFH_HUD_SCORE frame=%u authoritative=%d visible=%d pending=%d\n",state.frame,state.score,hud_score_display,pending);
}
/* Exact supplied PSP donor 49x24 UI atlas, native 49x12 crop and
   original PC Woody progressbar hotspot. Same authoritative prank timer. */
static void draw_prank_progress(void){
 static int last=-1,last_ep=-1;int active_progress=state.prank_pending&&state.woody_visual.total>0&&state.woody_visual.left>0&&!state.hidden&&state.woody_visual.priority==1;
 if(!active_progress){if(last>=0)printf("NFH_PRANK_PROGRESS end frame=%d\n",state.frame);last=-1;return;}
 if(state.room<0||state.room>=scene.room_count)return;
 const NfhPcRoom*r=&scene.rooms[state.room];int x=sx(r->offset.x+state.x-30),y=sy(r->offset.y+r->path_start.y-130);
 if(x<-49||x>=480||y>=192)return;if(x<0)x=0;if(x>431)x=431;if(y<1)y=1;if(y>179)y=179;
 int elapsed=state.woody_visual.total-state.woody_visual.left;if(elapsed<0)elapsed=0;
 int pct=100*elapsed/state.woody_visual.total,filled=49*elapsed/state.woody_visual.total;
 if(game_progress){
  g2d_DrawImageExt(game_progress,x,y,49,12,WHITE,0,0,49,12,0,235,G2D_UP_LEFT);
  if(filled>0)g2d_DrawImageExt(game_progress,x,y,filled,12,WHITE,0,12,filled,12,0,235,G2D_UP_LEFT);
 }
 char t[8];snprintf(t,sizeof t,"%d%%",pct);int tx=x+24-(int)strlen(t)*2;
 tiny_text(tx+1,y+4,t,BLACK);tiny_text(tx,y+3,t,WHITE);
 int bucket=pct/25;if(last_ep!=active||last!=bucket){printf("NFH_PRANK_PROGRESS frame=%d percent=%d elapsed=%d total=%d rect=%d,%d,49,12\n",state.frame,pct,elapsed,state.woody_visual.total,x,y);last=bucket;last_ep=active;}
}
#include "context_prompt.h"
static void draw_game(void){
 if(active<0)return;
 ++action_draw_serial;action_cache_frame_misses=0;profile_draw=1;profile_loads=profile_door_loads=0;profile_load_us=0;unsigned long long draw_started=sceKernelGetSystemTimeWide();
 load_game_art();update_camera();g2d_Clear(BLACK);draw_house();
 draw_demo_doors(0,0);draw_room_objects(0);draw_dynamic_objects(OBJ_BELOW);draw_action_objects(OBJ_BELOW);
 draw_demo_doors(1,0);
 /* Every actor/object sprite is owned by one pass; a side leaf is not
    overdrawn later by the dog, parrot, floor traps or their action sprites. */
 draw_dynamic_objects(OBJ_PET_FLOOR);draw_recipe_results();draw_pets();draw_action_objects(OBJ_PET_FLOOR);
 draw_room_objects(1);draw_dynamic_objects(OBJ_ABOVE);draw_action_objects(OBJ_ABOVE);
 draw_demo_doors(0,1);draw_demo_doors(1,1);
 draw_room_objects(2);draw_dynamic_objects(OBJ_TOP);draw_action_objects(OBJ_TOP);draw_wardrobe_animation();
 draw_tutorial_sign();draw_player();draw_neighbor();draw_prank_progress();
 crop(game_hud,0,192,480,80,0,0,480,80);draw_neighbor_intent();
 int count=nfh_runtime_logical_tricks(&gameplay,&state);
 char stats[20];snprintf(stats,sizeof(stats),"%d/%d",count,episode_tricks[active]);hud_number(474,232,stats,1);
 draw_score_hud();
 int left=nfh_runtime_time_left(&state,&gameplay);
 int seconds=left>=0?(left+59)/60:nfh_runtime_play_frames(&state)/60;
 snprintf(stats,sizeof(stats),"%02d:%02d",seconds/60,seconds%60);
 hud_number(438,203,stats,2);
 /* Emit exact visible timer changes for local regression testing; no per-frame logging. */
 static int hud_elapsed=-1,hud_timer_ep=-1,hud_timer_mode=-1;
 if(hud_elapsed!=seconds||hud_timer_ep!=active||hud_timer_mode!=(left>=0)){
  printf("NFH_HUD_TIMER episode=%s mode=%s value=%s frame=%d play=%d phase=%d\n",episode_ids[active],left>=0?"countdown":"elapsed",stats,state.frame,nfh_runtime_play_frames(&state),state.phase);
  hud_elapsed=seconds;hud_timer_ep=active;hud_timer_mode=left>=0;
 }
 int first=state.selected_item>=5?state.selected_item-4:0;
 for(int i=first;i<state.inventory_count&&i<first+5;i++){
  int item=item_sprite_index(state.inventory[i].name),x=99+(i-first)*45;
  if(item<0){tiny_text(x+2,249,state.inventory[i].name,0xFFFFFFFF);continue;}
  int st=inventory_open&&i==state.selected_item?0:1,cell=item*3+st,row=cell/11,col=cell%11;
  crop(row>=15?game_items2:game_items1,x,235,45,34,col*45,(row>=15?row-15:row)*34,45,34);
 }
 crop(game_buttons,319,257,16,16,23,23,23,23);
 int emotion=state.angry>0?(state.breakdown_frames>0?3:state.angry_cooldown>0?2:1):0;
 crop(game_hud,3,230,44,42,47*emotion,80,44,42);
 int anger_h=(int)(65.0f*state.angry/100.0f);if(anger_h>0)crop(game_angry,51,268-anger_h,16,anger_h,0,65-anger_h,16,anger_h);
 int meter_phase=state.angry>0?(state.angry_cooldown>0?2:1):0;
 if(meter_phase!=hud_anger_phase){printf("NFH_HUD_ANGER frame=%u phase=%d level_ticks=%d value=%.3f meter_px=%d\n",state.frame,meter_phase,gameplay.angry_time,state.angry,anger_h);hud_anger_phase=meter_phase;}

 snprintf(stats,sizeof(stats),"%d",state.breakdowns);hud_number(465,250,stats,1);
 if(start_held)crop(game_hud,450,208,20,20,480,0,20,20);
 if(active>=14 && active<=16 && state.phase==NFH_RT_PLAYING){
  int tip=-1;
  if(active==14 && state.tutorial_step<6) tip=state.tutorial_step;
  if(active==15 || active==16){
   int ark=nfh_gameplay_find_object(&gameplay,"anc/ark_dummy");
   if(ark<0) ark=nfh_gameplay_find_object(&gameplay,"anc/ark");
   if(ark>=0 && state.opened[ark]<2) tip=state.opened[ark]?7:6;
   else if(active==15 && nfh_runtime_item_count(&state,"marker")) tip=8;
   else if(nfh_runtime_item_count(&state,"marbles")) tip=9;
   else tip=state.hidden?11:10;
  }
  if(tip>=0){
   if(tutorial_art_index!=tip){drop_image(&tutorial_art);char p[32];snprintf(p,sizeof(p),"tutorial_%d.png",tip);tutorial_art=load_parity(p,G2D_RGBA8888);tutorial_art_index=tip;printf("NFH_TUTORIAL_HINT ep=%d step=%d loaded=%d\n",active,tip,tutorial_art!=NULL);}
   if(tutorial_art)img(tutorial_art,0,0,tutorial_art->w,tutorial_art->h);
  }
 }
 if(state.sneaking)tiny_text(337,216,"SNEAK",0xFF80FF80);
 else if(!inventory_open&&state.phase==NFH_RT_PLAYING)tiny_text(347,216,"L",0xFFB0B0B0);
 if(!state.player_door.left)draw_context_prompts();
 if(state.phase==NFH_RT_WON||state.phase==NFH_RT_CAUGHT||state.phase==NFH_RT_BELOW_QUOTA){
  if(!result_bg)result_bg=load_parity("result_bg.png",G2D_RGBA8888);
  if(!result_btn)result_btn=load_parity("result_btn.png",G2D_RGBA8888);
  crop(result_bg,103,18,275,198,0,state.phase==NFH_RT_WON?198:0,275,198);
  snprintf(stats,sizeof(stats),"%d/%d",count,episode_tricks[active]);hud_number(288,121,stats,1);
  snprintf(stats,sizeof(stats),"%d%%",state.score);hud_number(290,150,stats,0);
  for(int j=0;j<2;j++)crop(result_btn,196+76*j,172,72,16,72*j,(result_choice==j?16:0),72,16);
 }else if(state.phase!=NFH_RT_PLAYING){
  g2d_DrawRectFilled(88,84,304,72,state.phase==NFH_RT_WON?0xE0209050:(state.phase==NFH_RT_CAUGHT?0xE0A03030:0xE0203448),240);
  tiny_text(112,98,state.phase==NFH_RT_WON?"EPISODE CLEAR":(state.phase==NFH_RT_CAUGHT?"CAUGHT CIRCLE RETRY":"PAUSED"),0xFFFFFFFF);
 }
 g2d_Flip(G2D_VSYNC);
 prefetch_pet_wake();
 profile_draw=0;unsigned long long draw_elapsed=sceKernelGetSystemTimeWide()-draw_started;draw_total_us+=draw_elapsed;++draw_n;if(draw_elapsed>draw_max_us)draw_max_us=draw_elapsed;
 const unsigned cut[]={8333,16667,25000,33333,50000,66667,100000};int bin=0;while(bin<7&&draw_elapsed>cut[bin])++bin;++draw_hist[bin];
 if(!(state.frame%120))printf("NFH_DRAW_SUMMARY frame=%u count=%u total_us=%llu max_us=%llu hist=%u,%u,%u,%u,%u,%u,%u,%u\n",state.frame,draw_n,draw_total_us,draw_max_us,draw_hist[0],draw_hist[1],draw_hist[2],draw_hist[3],draw_hist[4],draw_hist[5],draw_hist[6],draw_hist[7]);
 if(profile_loads||draw_elapsed>33333)printf("NFH_FRAME_PROFILE episode=%s frame=%u entry=%d door=%d reads=%u door_reads=%u read_us=%llu draw_us=%llu\n",episode_ids[active],state.frame,state.entry_active,state.player_door.left,profile_loads,profile_door_loads,profile_load_us,draw_elapsed);
 if(action_cache_frame_misses||!(state.frame%120))printf("NFH_ACTION_CACHE frame=%u hits=%u misses=%u frame_misses=%u bytes=%u peak=%u budget=%u failures=%u\n",state.frame,action_cache_hits,action_cache_misses,action_cache_frame_misses,action_cache_bytes,action_cache_peak,NFH_ACTION_BUDGET,action_cache_failures);
 if(state.frame<=1)printf("NFH_FIRST_FRAME episode=%s frame=%d tick=%llu\n",episode_ids[active],state.frame,(unsigned long long)sceKernelGetSystemTimeWide());
}
static NfhRuntimeInput runtime_input(u32 hit, u32 held) {
 if(hit & PSP_CTRL_SELECT) return NFH_RT_PAUSE;
 if(state.phase!=NFH_RT_PLAYING) {
  if(hit & PSP_CTRL_CIRCLE) return state.phase==NFH_RT_PAUSED?NFH_RT_PAUSE:NFH_RT_CANCEL;
  if(hit & PSP_CTRL_CROSS && state.phase!=NFH_RT_PAUSED) return NFH_RT_CANCEL;
  return NFH_RT_NONE;
 }
 if(!state.inventory_count) inventory_open=0;
 if(hit & PSP_CTRL_TRIANGLE) { if(state.inventory_count) inventory_open=!inventory_open; return NFH_RT_NONE; }
 if(hit & PSP_CTRL_CIRCLE) return NFH_RT_HIDE;
 if(hit & PSP_CTRL_CROSS) return NFH_RT_PRIMARY;
 if(hit & PSP_CTRL_SQUARE) return inventory_open?NFH_RT_USE_ITEM:NFH_RT_INSPECT;
 if(!inventory_open && (held&(PSP_CTRL_UP|PSP_CTRL_DOWN)) && (hit&PSP_CTRL_RTRIGGER))return NFH_RT_ROUTE_NEXT;
 
 if(hit & PSP_CTRL_RTRIGGER) {
   if(inventory_open) return state.selected_item+1<state.inventory_count?NFH_RT_NEXT_ITEM:NFH_RT_NONE;
   return NFH_RT_TARGET_NEXT;
 }
 if((hit & PSP_CTRL_LTRIGGER)&&!(held&(PSP_CTRL_UP|PSP_CTRL_DOWN|PSP_CTRL_LEFT|PSP_CTRL_RIGHT))) {
   if(inventory_open) return state.selected_item>0?NFH_RT_PREV_ITEM:NFH_RT_NONE;
   return NFH_RT_TARGET_PREV;
 }
 if((held&(PSP_CTRL_UP|PSP_CTRL_DOWN))&&(held&PSP_CTRL_RTRIGGER))return NFH_RT_NONE;
 if(held & PSP_CTRL_UP) return NFH_RT_MOVE_UP;
 if(held & PSP_CTRL_DOWN) return NFH_RT_MOVE_DOWN;
 if(held & PSP_CTRL_LEFT) return NFH_RT_WALK_LEFT;
 if(held & PSP_CTRL_RIGHT) return NFH_RT_WALK_RIGHT;
 return NFH_RT_NONE;
}
static void set_app_directory(int argc,char **argv){const char*exe=NULL;const char*source="init";char path[256];if(argc>0&&argv&&argv[0]&&strchr(argv[0],'/')){exe=argv[0];source="argv0";}if(!exe)exe=sceKernelInitFileName();if(!exe||!*exe){printf("NFH_APPDIR no executable path; keep boot cwd\n");return;}size_t n=strlen(exe);if(n>=sizeof(path)){printf("NFH_APPDIR path too long\n");return;}memcpy(path,exe,n+1);char*slash=strrchr(path,'/');if(!slash){printf("NFH_APPDIR no parent in %s\n",path);return;}if(slash==path)slash[1]=0;else *slash=0;int rc=sceIoChdir(path);printf("NFH_APPDIR source=%s path=%s rc=%d\n",source,path,rc);}
static void log_heap(const char*stage){printf("NFH_MEM %s total=%lu max=%lu\n",stage,(unsigned long)sceKernelTotalFreeMemSize(),(unsigned long)sceKernelMaxFreeMemSize());}
static void leave_game(int page){
 printf("NFH_LEAVE_GAME begin episode=%d page=%d\n",active,page);save_campaign();printf("NFH_LEAVE_GAME save\n");free_episode_gfx();printf("NFH_LEAVE_GAME episode_gfx\n");free_level_art();printf("NFH_LEAVE_GAME retained common=%lu\n",common_atlas_bytes());free_menu_art();menu=1;selected=active;switch_menu_page(page);load_menu_art();printf("NFH_LEAVE_GAME complete page=%d\n",menu_page);
}
static void open_pause(void){
 menu=1;free_menu_art();switch_menu_page(UI_PAUSE);selected=active;load_menu_art();
 printf("NFH_PAUSE_OPEN episode=%d frame=%u\n",active,(unsigned)state.frame);
}
static void close_pause(void){
 menu=0;free_menu_art();menu_choice_down=-1;
 printf("NFH_PAUSE_RESUME episode=%d frame=%u\n",active,(unsigned)state.frame);
}
#include "cezeos_intro.h"
int main(int argc,char**argv){
 setvbuf(stdout,NULL,_IONBF,0);set_app_directory(argc,argv);callbacks();
 int cycle_rc=sceCtrlSetSamplingCycle(0), analog_rc=sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG), idle_rc=sceCtrlSetIdleCancelThreshold(25,25);
 printf("NFH_CTRL_INIT cycle=%d analog=%d idle=%d\n",cycle_rc,analog_rc,idle_rc);
 unsigned int intro_mask=0;g2dInit();cezeos_intro_play("assets_converted/studio/cezeos_atlas.png",&intro_mask);if(!nfh_startup(&intro_mask,&running)){sceKernelExitGame();return 0;}load_campaign();load_timer_preference();load_menu_art();music_start();
 printf("NFH_RUNTIME_MENU episodes=17 native viewport=480x272\n");
 SceCtrlLatch latch={0};sceCtrlReadLatch(&latch);
 SceCtrlData pad={0};NfhInputState ctrl={0};int last_active=-2,last_phase=-1,prev_stick_x=0,prev_stick_y=0;
 while(running){
  int sampled=sceCtrlPeekBufferPositive(&pad,1);
  if(sampled>0){stick_x=(int)pad.Lx-128;stick_y=(int)pad.Ly-128;}else {stick_x=stick_y=0;if(++input_errors==1)printf("NFH_CTRL_READ_FAIL %d\n",sampled);}
  /* Demo: analog is exclusively camera or briefing scroll. D-pad drives character and menus. */
  if(sampled>0) intro_mask &= pad.Buttons;
  nfh_input_sample(&ctrl,sampled>0,(pad.Buttons & ~intro_mask),128,128,PSP_CTRL_LEFT,PSP_CTRL_RIGHT,PSP_CTRL_UP,PSP_CTRL_DOWN);
  u32 hit=ctrl.pressed,release=ctrl.released,held=sampled>0?ctrl.held:0;int latch_n=sceCtrlReadLatch(&latch);
  if(menu&&latch_n>0){const u32 keys=PSP_CTRL_LEFT|PSP_CTRL_RIGHT|PSP_CTRL_UP|PSP_CTRL_DOWN|PSP_CTRL_CROSS|PSP_CTRL_CIRCLE|PSP_CTRL_START|PSP_CTRL_SELECT;hit|=latch.uiMake&keys&~intro_mask;release|=latch.uiBreak&keys&~intro_mask;}
  start_held=(held&PSP_CTRL_START)!=0;
  int track=0;
  if(!menu&&active>=0){int family=(active&1)?1:0;int quota=episode_quota[active];if(quota<30)quota=30;if(state.score>=quota*2/3)track=family?4:3;else if(gameplay.angry_time>0&&nfh_runtime_play_frames(&state)>gameplay.angry_time*40)track=family?6:5;else track=family?2:1;}
  music_select(track);
  if(!menu&&active>=0){if(active!=last_active){music_jingle(3);last_active=active;last_phase=state.phase;}if(last_phase!=(int)state.phase){if(state.phase==NFH_RT_CAUGHT)music_jingle(0);else if(state.phase==NFH_RT_BELOW_QUOTA)music_jingle(1);else if(state.phase==NFH_RT_WON){int done=nfh_runtime_logical_tricks(&gameplay,&state);music_jingle(done>=episode_tricks[active]?5:4);}last_phase=state.phase;}}
  if(menu){
   const u32 directions=PSP_CTRL_LEFT|PSP_CTRL_RIGHT|PSP_CTRL_UP|PSP_CTRL_DOWN;ctrl.pressed=hit;u32 nav=nfh_input_menu(&ctrl,directions);
   if(menu_page==UI_MAIN&&(hit&PSP_CTRL_SELECT)){time_limit_enabled=!time_limit_enabled;save_timer_preference();printf("NFH_TIMER_OPTION enabled=%d\n",time_limit_enabled);}
   int old_choice=menu_page==UI_EPISODES?selected:page_selected;
   if(menu_page==UI_EPISODES){
    if(nav&PSP_CTRL_LEFT)selected=grid_move(selected,-1,0);
    else if(nav&PSP_CTRL_RIGHT)selected=grid_move(selected,1,0);
    else if(nav&PSP_CTRL_UP)selected=grid_move(selected,0,-1);
    else if(nav&PSP_CTRL_DOWN)selected=grid_move(selected,0,1);
   }else if(menu_page==UI_MAIN||menu_page==UI_PAUSE){
    int max=menu_page==UI_MAIN?2:3;
    if(nav&PSP_CTRL_UP&&page_selected>0)page_selected--;
    else if(nav&PSP_CTRL_DOWN&&page_selected<max)page_selected++;
   }
   int choice=menu_page==UI_EPISODES?selected:page_selected;
   if(choice!=old_choice){menu_choice_down=-1;sfx_play(5);}
   if(hit&(PSP_CTRL_CROSS|PSP_CTRL_START)){menu_choice_down=choice;sfx_play(0);}
   if(hit&PSP_CTRL_CIRCLE)sfx_play(0);
   if(release&PSP_CTRL_CIRCLE){
    if(menu_page==UI_PAUSE)close_pause();
    else if(menu_page!=UI_MAIN)switch_menu_page(UI_MAIN);
   }else if(release&(PSP_CTRL_CROSS|PSP_CTRL_START)){
    int clicked=menu_choice_down;menu_choice_down=-1;
    if(clicked==choice){
     if(menu_page==UI_MAIN){if(choice==0)switch_menu_page(UI_EPISODES);else if(choice==1)switch_menu_page(UI_CREDITS);else running=0;}
     else if(menu_page==UI_EPISODES){if(load_episode(selected)){last_active=-2;} }
     else if(menu_page==UI_PAUSE){
      if(choice==0)close_pause();
      else if(choice==1){int ep=active;last_active=-2;load_episode(ep);}
      else if(choice==2)leave_game(UI_EPISODES);
      else leave_game(UI_MAIN);
     }else if(menu_page==UI_CREDITS)switch_menu_page(UI_MAIN);
    }
   }
   if(hit||release)printf("NFH_MENU page=%d choice=%d episode=%d menu=%d\n",menu_page,choice,selected,menu);
   if(menu&&running)draw_menu();
  }else{
   ctrl.repeat_ticks=0;
   if(state.phase==NFH_RT_WON||state.phase==NFH_RT_CAUGHT||state.phase==NFH_RT_BELOW_QUOTA){
    if(hit&PSP_CTRL_LEFT){result_choice=0;result_pressed=-1;}
    if(hit&PSP_CTRL_RIGHT){result_choice=1;result_pressed=-1;}
    if(hit&PSP_CTRL_CROSS)result_pressed=result_choice;
    if((release&PSP_CTRL_CROSS)&&result_pressed==result_choice){
     result_pressed=-1;if(result_choice==0){int ep=active;last_active=-2;load_episode(ep);}else leave_game(UI_EPISODES);
    }
    if(menu)draw_menu();else draw_game();continue;
   }
   if(hit&PSP_CTRL_START)sfx_play(0);
   if(release&PSP_CTRL_START){open_pause();draw_menu();}
   else {
    state.sneaking=!state.entry_active&&(held&PSP_CTRL_LTRIGGER)!=0;
    NfhRuntimeInput in=state.entry_active?NFH_RT_NONE:runtime_input(hit,held);
    int old_entry=state.entry_active;
    if(wardrobe_anim_active&&state.frame-wardrobe_anim_start<100){
      if(in!=NFH_RT_NONE)wardrobe_queued=in;
      in=NFH_RT_NONE;
    }else if(wardrobe_queued!=NFH_RT_NONE){
      if(in==NFH_RT_NONE)in=wardrobe_queued;
      wardrobe_queued=NFH_RT_NONE;
    }
    int old_room=state.room,old_inventory=state.inventory_count,old_score=state.score,old_hidden=state.hidden,old_neighbor_room=state.neighbor_room;
    int old_pickup=state.pickup_stage,old_prank=state.prank_pending,old_finish=state.auto_finish_pending;int old_wvis=state.woody_visual.left,old_nvis=state.neighbor_visual.left,old_chase=state.chase_state,old_stun=state.woody_stun,old_pet_phase=state.pet_visual_phase;
    int old_tricks=0;for(int j=0;j<gameplay.trick_count;j++)old_tricks+=!!state.trick_done[j];
    float old_x=state.x,old_neighbor_x=state.neighbor_x;unsigned old_pserial=state.player_door.serial,old_nserial=state.neighbor_door.serial;int old_pdoor=state.player_door.left,old_ndoor=state.neighbor_door.left,was_pw=player_walking,was_nw=neighbor_walking,old_pf=player_facing,old_nf=neighbor_facing;
    int wardrobe_interact=((in==NFH_RT_INTERACT||in==NFH_RT_HIDE)&&near_wardrobe());
    if(active==6&&state.frame==0)printf("NFH_LAUNDRY_FIRST_STEP before\n");
    nfh_runtime_step(&state,&gameplay,&scene,in);
    if(state.pickup_stage!=old_pickup)printf("NFH_PICKUP_STAGE frame=%d stage=%d base=%d inventory=%d opened=%d\n",state.frame,state.pickup_stage,state.pickup_base,state.inventory_count,state.pickup_base>=0&&state.pickup_base<gameplay.object_count?state.opened[state.pickup_base]:-1);
    if(state.prank_pending!=old_prank)printf("NFH_PRANK_STAGE frame=%d pending=%d inventory=%d clicked=%d\n",state.frame,state.prank_pending,state.inventory_count,state.prank_clicked);
    if(state.auto_finish_pending!=old_finish)printf("NFH_AUTO_FINISH frame=%d score=%d score_frame=%d\n",state.frame,state.score,state.score_changed_frame);
    if(state.woody_visual.left>0&&state.woody_visual.left>=old_wvis)printf("NFH_ACTION actor=woody anim=%s object=%s objanim=%s duration=%d frame=%d\n",state.woody_visual.actor,state.woody_visual.object,state.woody_visual.object_anim,state.woody_visual.total,state.frame);
    if(state.neighbor_visual.left>0&&state.neighbor_visual.left>=old_nvis)printf("NFH_ACTION actor=neighbor anim=%s object=%s objanim=%s duration=%d frame=%d\n",state.neighbor_visual.actor,state.neighbor_visual.object,state.neighbor_visual.object_anim,state.neighbor_visual.total,state.frame);
    if(state.pet_visual_phase!=old_pet_phase)printf("NFH_PET phase=%d clip=%s room=%d duration=%d frame=%d\n",state.pet_visual_phase,nfh_runtime_pet_clip(&state),state.pet_visual_room,state.pet_visual_total,state.frame);
    if(state.chase_state!=old_chase||(!old_stun&&state.woody_stun))printf("NFH_REACTION chase=%d stun=%d frame=%d\n",state.chase_state,state.woody_stun,state.frame);
    if(old_entry&&!state.entry_active)printf("NFH_ENTRY_READY episode=%s room=%d x=%.0f elapsed=%d play_frames=%d\n",episode_ids[active],state.room,state.x,state.entry_elapsed,nfh_runtime_play_frames(&state));
    if(active==6&&state.frame==1)printf("NFH_LAUNDRY_FIRST_STEP after\n");
    player_walking=state.room==old_room&&fabsf(state.x-old_x)>0.1f;
    if(player_walking)player_facing=state.x>old_x?1:-1;
    if(was_pw!=player_walking||old_pf!=player_facing)player_anim_tick=0;else player_anim_tick++;
    neighbor_walking=state.neighbor_room==old_neighbor_room&&fabsf(state.neighbor_x-old_neighbor_x)>0.1f;
    if(neighbor_walking)neighbor_facing=state.neighbor_x>old_neighbor_x?1:-1;
    if(was_nw!=neighbor_walking||old_nf!=neighbor_facing)neighbor_anim_tick=0;else neighbor_anim_tick++;
    if(old_pserial!=state.player_door.serial)printf("NFH_DOOR start actor=woody from=%d to=%d total=%d source=%d dest=%d\n",state.player_door.from,state.player_door.to,state.player_door.total,state.player_door.src_kind,state.player_door.dst_kind);
    if(state.player_door.left>0&&((state.player_door.total-state.player_door.left)==0||(state.player_door.total-state.player_door.left)==50||(state.player_door.total-state.player_door.left)==100))printf("NFH_DOOR_CONCURRENT actor=woody elapsed=%d source_frame=%d dest_frame=%d\n",state.player_door.total-state.player_door.left,nfh_runtime_door_frame(&state.player_door,1),nfh_runtime_door_frame(&state.player_door,0));
    if(old_nserial!=state.neighbor_door.serial)printf("NFH_DOOR start actor=neighbor from=%d to=%d total=%d source=%d dest=%d\n",state.neighbor_door.from,state.neighbor_door.to,state.neighbor_door.total,state.neighbor_door.src_kind,state.neighbor_door.dst_kind);
    if(state.neighbor_door.left>0&&((state.neighbor_door.total-state.neighbor_door.left)==0||(state.neighbor_door.total-state.neighbor_door.left)==50||(state.neighbor_door.total-state.neighbor_door.left)==100))printf("NFH_DOOR_CONCURRENT actor=neighbor elapsed=%d source_frame=%d dest_frame=%d\n",state.neighbor_door.total-state.neighbor_door.left,nfh_runtime_door_frame(&state.neighbor_door,1),nfh_runtime_door_frame(&state.neighbor_door,0));
    if(old_pdoor>0&&!state.player_door.left)printf("NFH_DOOR end actor=woody room=%d frame=%d\n",state.room,state.frame);
    if(old_ndoor>0&&!state.neighbor_door.left)printf("NFH_DOOR end actor=neighbor room=%d frame=%d\n",state.neighbor_room,state.frame);
    if(wardrobe_interact&&state.hidden!=old_hidden)start_wardrobe_animation(old_hidden?0:1);
    update_wardrobe_animation();
    int new_tricks=0;for(int j=0;j<gameplay.trick_count;j++)new_tricks+=!!state.trick_done[j];
    if(state.phase==NFH_RT_PLAYING&&!strncmp(gameplay.id,"level_",6)&&new_tricks>old_tricks)music_jingle(2);
    play_door_frame_sound(&state.player_door,0);play_door_frame_sound(&state.neighbor_door,1);
    if(state.room!=old_room&&!state.player_door.left)sfx_play(1);else if(state.inventory_count>old_inventory)sfx_play(2);else if(state.score>old_score&&new_tricks==old_tricks)sfx_play(3);else if((in==NFH_RT_INTERACT||in==NFH_RT_PRIMARY)&&new_tricks==old_tricks)sfx_play(4);
    if(state.phase==NFH_RT_WON||state.phase==NFH_RT_CAUGHT||state.phase==NFH_RT_BELOW_QUOTA){
      int tricks=nfh_runtime_logical_tricks(&gameplay,&state);
      result_choice=1;result_pressed=-1;
      if(state.phase==NFH_RT_WON){completed|=1u<<active;if((unsigned)state.score>best_score[active]||((unsigned)state.score==best_score[active]&&(unsigned)tricks>best_tricks[active])){best_score[active]=state.score;best_tricks[active]=tricks;}save_campaign();}
      printf("NFH_RESULT episode=%s phase=%d score=%d quota=%d tricks=%d best=%u breakdowns=%d timer=%d frame=%d left=%d raw=%d\n",episode_ids[active],state.phase,state.score,gameplay.min_quota,tricks,best_score[active],state.breakdowns,state.result_by_timer,state.frame,nfh_runtime_time_left(&state,&gameplay),state.raw_score);
    }
    draw_game();
    if((active==8||active==12||active==7||active==10||active==9||active==3||active==1||active==13||active==11||active==2||active==6||active==4||active==0||active==5)&&(hit||release||!(state.frame%30)||old_score!=state.score||old_room!=state.room))printf("NFH_FRAME f=%d w=%d,%.0f n=%d,%.0f step=%d wait=%d phase=%d score=%d items=%d sel=%d hidden=%d pet=%d alarm=%d sleep=%d\n",state.frame,state.room,state.x,state.neighbor_room,state.neighbor_x,state.peep_stage,state.peep_wait,state.phase,state.score,state.inventory_count,state.selected_item,state.hidden,state.pet_alarm_frames,state.alarm_room,state.npc_sleeping);
    if(hit||release)printf("NFH_GAME_INPUT room=%d x=%.1f input=%d phase=%d inventory=%d open=%d tutorial=%d\n",state.room,state.x,in,state.phase,state.inventory_count,inventory_open,state.tutorial_step);
    if(abs(stick_x-prev_stick_x)>25||abs(stick_y-prev_stick_y)>25)printf("NFH_CAMERA_INPUT stick=%d,%d actor=%.1f cam=%.1f,%.1f\n",stick_x,stick_y,state.x,camera_x,camera_y);
   }
  }
  prev_stick_x=stick_x;prev_stick_y=stick_y;
 }
 printf("NFH_SHUTDOWN requested\n");music_stop();save_campaign();drop_image(&result_bg);drop_image(&result_btn);drop_image(&time_option);free_episode_gfx();free_game_art();free_menu_art();g2dTerm();printf("NFH_SHUTDOWN completed\n");sceKernelExitGame();return 0;
}
