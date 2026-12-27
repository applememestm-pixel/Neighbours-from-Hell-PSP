#include <pspkernel.h>
#include <pspaudio.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
/* 22.05 kHz mono local PCM. Disk reader and high-priority mixer are
   independent; audio callback never opens or reads a file. */
#define RING_SAMPLES 49152
#define CHUNK_SAMPLES 8192
#define OUT_SAMPLES 1024
#define MONO_SAMPLES (OUT_SAMPLES/2)
#define VOICES 4
#define EVENTS 16
#define SFX_POOL 112000
static volatile int alive,mode,one_shot;
static volatile unsigned shot_serial;
static int reader_tid=-1,mixer_tid=-1,guard=-1;
static short ring[RING_SAMPLES] __attribute__((aligned(64)));
static short chunk[CHUNK_SAMPLES] __attribute__((aligned(64)));
static short out[OUT_SAMPLES*2] __attribute__((aligned(64)));
static short mono[MONO_SAMPLES] __attribute__((aligned(64)));
static short effects[SFX_POOL] __attribute__((aligned(64)));
static int effects_offset[7],effects_length[7];
static unsigned read_at,write_at,used,ring_generation;
static int stream_ready,stream_ended;
static unsigned stream_serial;
static int stream_shot;
static int events[EVENTS];static unsigned event_r,event_w,event_used;
static unsigned blocks,underruns,stream_switches,opens,menu_requests,menu_started,dropped,io_errors,output_errors,min_buffer;
static const char *music_files[]={
 "audio/titel.pcm","audio/ingame1_normal.pcm","audio/ingame2_normal.pcm",
 "audio/ingame1_fast.pcm","audio/ingame2_fast.pcm","audio/ingame1_slow.pcm","audio/ingame2_slow.pcm",
 "audio/jingle_caught.pcm","audio/jingle_failed.pcm","audio/jingle_joke.pcm","audio/jingle_levelstart.pcm","audio/jingle_success_normal.pcm","audio/jingle_success_perfect.pcm"
};
static const char *sfx_files[]={"audio/sfx_but1.pcm","audio/sfx_door_open1.pcm","audio/sfx_give_take1.pcm","audio/sfx_install1.pcm","audio/sfx_illegal.pcm","audio/sfx_but_hover1.pcm","audio/sfx_door_close1.pcm"};
static void take(void){sceKernelWaitSema(guard,1,NULL);}
static void give(void){sceKernelSignalSema(guard,1);}
static void ring_write(const short *src,unsigned n){
 unsigned first=RING_SAMPLES-write_at;if(first>n)first=n;
 memcpy(ring+write_at,src,first*sizeof(short));memcpy(ring,src+first,(n-first)*sizeof(short));
 write_at=(write_at+n)%RING_SAMPLES;used+=n;
}
static unsigned ring_read(short *dst,unsigned n){
 if(n>used)n=used;unsigned first=RING_SAMPLES-read_at;if(first>n)first=n;
 memcpy(dst,ring+read_at,first*sizeof(short));memcpy(dst+first,ring,(n-first)*sizeof(short));
 read_at=(read_at+n)%RING_SAMPLES;used-=n;return n;
}
static void load_sfx(void){
 int offset=0;for(int i=0;i<7;i++){effects_offset[i]=offset;effects_length[i]=0;FILE*f=fopen(sfx_files[i],"rb");
  if(!f){io_errors++;continue;}size_t n=fread(effects+offset,sizeof(short),SFX_POOL-offset,f);
  if(!feof(f)||ferror(f)){io_errors++;fclose(f);continue;}fclose(f);effects_length[i]=(int)n;offset+=(int)n;
 }printf("NFH_AUDIO_CACHE samples=%d files=7\n",offset);
}
static int reader(SceSize sz,void*arg){
 (void)sz;(void)arg;FILE*f=NULL;int current=-1;unsigned serial_seen=0;
 while(alive){
  take();int shot=one_shot,want=shot>=0?7+shot:mode;unsigned serial=shot_serial;unsigned free_n=RING_SAMPLES-used;int ended=stream_ended;give();
  if(want<0||want>=13)want=0;
  if(want!=current||(shot>=0&&serial!=serial_seen)){
   if(f)fclose(f);f=fopen(music_files[want],"rb");current=want;serial_seen=serial;
   take();read_at=write_at=used=0;stream_ready=0;stream_ended=0;stream_shot=shot;stream_serial=serial;ring_generation++;stream_switches++;if(f)opens++;else io_errors++;give();
   if(f)printf("NFH_AUDIO_OPEN %s\n",music_files[want]);else printf("NFH_AUDIO_MISSING %s\n",music_files[want]);
   continue;
  }
  if(!f||ended||free_n<CHUNK_SAMPLES){sceKernelDelayThread(2500);continue;}
  unsigned n=fread(chunk,sizeof(short),CHUNK_SAMPLES,f);
  if(n<CHUNK_SAMPLES&&shot<0){
   if(ferror(f)){clearerr(f);take();io_errors++;give();}
   rewind(f);n+=fread(chunk+n,sizeof(short),CHUNK_SAMPLES-n,f);
  }
  take();
  if(n)ring_write(chunk,n);
  if(shot>=0&&n<CHUNK_SAMPLES){stream_ended=1;if(ferror(f))io_errors++;}
  if(used>=CHUNK_SAMPLES*2||stream_ended)stream_ready=1;
  give();
  if(!n)sceKernelDelayThread(10000);
 }
 if(f)fclose(f);return 0;
}
typedef struct {int id,pos,next;} Voice;
static void activate(Voice*v,int id){
 int slot=-1;
 if(id==0||id==5)for(int i=0;i<VOICES;i++)if(v[i].id==id){slot=i;break;}
 if(slot<0)for(int i=0;i<VOICES;i++)if(v[i].id<0){slot=i;break;}
 if(slot<0){slot=0;for(int i=0;i<VOICES;i++)if(v[i].pos>v[slot].pos)slot=i;}
 v[slot]=(Voice){id,0,-1};
}
static short limit_sample(int x){if(x>32767)return 32767;if(x< -32768)return -32768;return (short)x;}
static int mixer(SceSize sz,void*arg){
 (void)sz;(void)arg;int ch=sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL,OUT_SAMPLES,PSP_AUDIO_FORMAT_STEREO);
 if(ch<0){printf("NFH_AUDIO_MIX_RESERVE_FAIL %d\n",ch);return 0;}
 Voice vv[VOICES];for(int i=0;i<VOICES;i++)vv[i]=(Voice){-1,0,-1};
 unsigned gen=0;int had_audio=0;
 while(alive){
  unsigned n=0;take();
  if(gen!=ring_generation){gen=ring_generation;had_audio=0;}
  while(event_used){int id=events[event_r];event_r=(event_r+1)%EVENTS;event_used--;if(effects_length[id]){activate(vv,id);if(id==0||id==5)menu_started++;}}
  if(stream_ready){
   if(used>=MONO_SAMPLES){n=ring_read(mono,MONO_SAMPLES);had_audio=1;if(stream_shot<0&&used<min_buffer)min_buffer=used;}
   else if(stream_ended){n=ring_read(mono,MONO_SAMPLES);}
   else if(had_audio){underruns++;stream_ready=0;}
   if(stream_ended&&!used&&stream_shot>=0&&one_shot==stream_shot&&shot_serial==stream_serial)one_shot=-1;
  }
  give();
  if(n<MONO_SAMPLES)memset(mono+n,0,(MONO_SAMPLES-n)*sizeof(short));
  for(unsigned i=0;i<MONO_SAMPLES;i++){
   int sample=(int)mono[i]*0x4800/32768;
   for(int j=0;j<VOICES;j++){Voice*v=&vv[j];if(v->id<0)continue;
    if(v->pos>=effects_length[v->id]){v->id=v->next;v->next=-1;v->pos=0;}
    if(v->id>=0&&v->pos<effects_length[v->id])sample+=(int)effects[effects_offset[v->id]+v->pos++]*0x4800/32768;
   }
   short s=limit_sample(sample);out[i*4]=out[i*4+1]=out[i*4+2]=out[i*4+3]=s;
  }
  int rc=sceAudioOutputPannedBlocking(ch,0x8000,0x8000,out);blocks++;
  if(rc<0){output_errors++;sceKernelDelayThread(12000);}
 }
 sceAudioChRelease(ch);return 0;
}
void music_start(void){
 mode=0;one_shot=-1;shot_serial=0;read_at=write_at=used=ring_generation=0;event_r=event_w=event_used=0;stream_ready=stream_ended=0;
 blocks=underruns=stream_switches=opens=menu_requests=menu_started=dropped=io_errors=output_errors=0;min_buffer=RING_SAMPLES;
 guard=sceKernelCreateSema("nfh_audio_guard",0,1,1,NULL);if(guard<0){printf("NFH_AUDIO_GUARD_FAIL\n");return;}
 load_sfx();alive=1;
 reader_tid=sceKernelCreateThread("nfh_audio_reader",reader,0x22,0x5000,PSP_THREAD_ATTR_USER,0);
 if(reader_tid>=0)sceKernelStartThread(reader_tid,0,0);
 mixer_tid=sceKernelCreateThread("nfh_audio_mixer",mixer,0x18,0x4000,PSP_THREAD_ATTR_USER,0);
 if(mixer_tid>=0)sceKernelStartThread(mixer_tid,0,0);
}
void music_select(int v){if(v<0||v>6)v=0;if(guard>=0&&v!=mode){take();mode=v;give();}}
void music_jingle(int v){if(v>=0&&v<=5&&guard>=0){take();one_shot=v;++shot_serial;give();}}
void sfx_play(int v){
 if(v<0||v>=7||guard<0)return;take();if(v==0||v==5)menu_requests++;
 if(event_used==EVENTS){event_r=(event_r+1)%EVENTS;event_used--;dropped++;}
 events[event_w]=v;event_w=(event_w+1)%EVENTS;event_used++;give();
}
void music_stop(void){
 alive=0;if(reader_tid>=0){sceKernelWaitThreadEnd(reader_tid,0);sceKernelDeleteThread(reader_tid);reader_tid=-1;}
 if(mixer_tid>=0){sceKernelWaitThreadEnd(mixer_tid,0);sceKernelDeleteThread(mixer_tid);mixer_tid=-1;}
 if(guard>=0){sceKernelDeleteSema(guard);guard=-1;}
 printf("NFH_AUDIO_STATS blocks=%u underruns=%u switches=%u opens=%u menu_requests=%u menu_started=%u dropped=%u io_errors=%u output_errors=%u min_samples=%u\n",blocks,underruns,stream_switches,opens,menu_requests,menu_started,dropped,io_errors,output_errors,min_buffer);
}
