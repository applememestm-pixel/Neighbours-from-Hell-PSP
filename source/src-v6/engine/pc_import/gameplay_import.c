#include "gameplay_import.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../json/cJSON.h"

static int cp(char*d,size_t cap,const cJSON*v){if(!cJSON_IsString(v)||!v->valuestring||!cap)return 0;size_t n=strlen(v->valuestring);if(n>=cap)return 0;memcpy(d,v->valuestring,n+1);return 1;}
static int opt(char*d,size_t cap,const cJSON*v){if(!v||cJSON_IsNull(v)){d[0]=0;return 1;}return cp(d,cap,v);}
static int num(const cJSON*v,int*out){if(!cJSON_IsNumber(v)||v->valuedouble<-2147483647.0||v->valuedouble>2147483647.0)return 0;*out=(int)v->valuedouble;return 1;}
static int strnum(const cJSON*v,int*out){if(!cJSON_IsString(v)||!v->valuestring)return 0;char*e;long n=strtol(v->valuestring,&e,10);if(e==v->valuestring||*e||n<-2147483647L||n>2147483647L)return 0;*out=(int)n;return 1;}
static int point(const cJSON*v,NfhGpiPoint*p){return cJSON_IsArray(v)&&cJSON_GetArraySize(v)==2&&num(cJSON_GetArrayItem(v,0),&p->x)&&num(cJSON_GetArrayItem(v,1),&p->y);}
static const cJSON*key(const cJSON*o,const char*k){return cJSON_GetObjectItemCaseSensitive(o,k);}
static int object(const cJSON*n,NfhGpiObject*out){
 memset(out,0,sizeof(*out));if(!cp(out->id,sizeof(out->id),key(n,"id"))||!cp(out->kind,sizeof(out->kind),key(n,"kind")))return 0;
 if(!opt(out->gfx,sizeof(out->gfx),key(n,"gfx")))return 0;
 const cJSON*a=key(n,"hotspots");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)>NFH_GPI_MAX_HOTSPOTS)return 0;
 for(const cJSON*x=a->child;x;x=x->next){NfhGpiHotspot*h=&out->hotspots[out->hotspot_count];if(!cp(h->name,sizeof(h->name),key(x,"name"))||!point(key(x,"offset_pc"),&h->offset))return 0;++out->hotspot_count;}
 a=key(n,"contents");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)>NFH_GPI_MAX_CONTENTS)return 0;
 for(const cJSON*x=a->child;x;x=x->next){NfhGpiContent*c=&out->contents[out->content_count];if(!cp(c->name,sizeof(c->name),key(x,"name"))||!num(key(x,"count"),&c->count))return 0;++out->content_count;}
 a=key(n,"flags");if(cJSON_IsArray(a)){if(cJSON_GetArraySize(a)>NFH_GPI_MAX_STD_ACTIONS)return 0;for(const cJSON*x=a->child;x;x=x->next){if(!cp(out->flags[out->flag_count],NFH_GPI_NAME_MAX,x))return 0;++out->flag_count;}}
 a=key(n,"stdactions");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)>NFH_GPI_MAX_STD_ACTIONS)return 0;
 for(const cJSON*x=a->child;x;x=x->next){if(!cp(out->stdactions[out->stdaction_count],NFH_GPI_NAME_MAX,key(x,"name")))return 0;++out->stdaction_count;}
 a=key(n,"actions");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)>NFH_GPI_MAX_ACTIONS)return 0;
 for(const cJSON*x=a->child;x;x=x->next){NfhGpiAction*z=&out->actions[out->action_count];if(!cp(z->name,sizeof(z->name),key(x,"name"))||!opt(z->actor,sizeof(z->actor),key(x,"actor"))||!opt(z->actor_anim,sizeof(z->actor_anim),key(x,"actoranim"))||!opt(z->object_anim,sizeof(z->object_anim),key(x,"objanim"))||!opt(z->actor_next_anim,sizeof(z->actor_next_anim),key(x,"actornextanim"))||!opt(z->object_next_anim,sizeof(z->object_next_anim),key(x,"objnextanim"))||!opt(z->time,sizeof(z->time),key(x,"time")))return 0;const cJSON*v=key(x,"noise");if(v&&!strnum(v,&z->noise))return 0;++out->action_count;}
 return 1;
}
int nfh_gameplay_find_room(const NfhGameplayEpisode*d,const char*id){if(!d||!id)return -1;for(int i=0;i<d->room_count;i++)if(!strcmp(d->rooms[i].id,id))return i;return -1;}
int nfh_gameplay_find_object(const NfhGameplayEpisode*d,const char*id){if(!d||!id)return -1;for(int i=0;i<d->object_count;i++)if(!strcmp(d->objects[i].id,id))return i;return -1;}
int nfh_gameplay_load(const char*path,NfhGameplayEpisode*out){
 FILE*f;long size;char*text;cJSON*root=NULL;int ok=0;if(!path||!out)return 0;memset(out,0,sizeof(*out));
 f=fopen(path,"rb");if(!f)return 0;if(fseek(f,0,SEEK_END)|| (size=ftell(f))<=0||size>4*1024*1024||fseek(f,0,SEEK_SET)){fclose(f);return 0;}
 text=(char*)malloc((size_t)size+1);if(!text){fclose(f);return 0;}if(fread(text,1,(size_t)size,f)!=(size_t)size){free(text);fclose(f);return 0;}fclose(f);text[size]=0;root=cJSON_Parse(text);free(text);if(!cJSON_IsObject(root))goto done;
 if(!cp(out->id,sizeof(out->id),key(root,"id"))||!num(key(root,"angry_time"),&out->angry_time))goto done;
 if(key(root,"time_source_ticks")&&(!num(key(root,"time_source_ticks"),&out->time_source_ticks)||out->time_source_ticks<0||out->time_source_ticks>100000))goto done;
 if(key(root,"min_quota")&&(!num(key(root,"min_quota"),&out->min_quota)||out->min_quota<1||out->min_quota>100))goto done;
 const cJSON*a=key(root,"inventory_sources");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)>NFH_GPI_MAX_INVENTORY_SOURCES)goto done;for(const cJSON*x=a->child;x;x=x->next){if(!cp(out->inventory_sources[out->inventory_source_count],NFH_GPI_NAME_MAX,x))goto done;++out->inventory_source_count;}
 a=key(root,"rooms");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)<=0||cJSON_GetArraySize(a)>NFH_GPI_MAX_ROOMS)goto done;
 for(const cJSON*x=a->child;x;x=x->next){NfhGpiRoom*r=&out->rooms[out->room_count];if(!cp(r->id,sizeof(r->id),key(x,"id"))||!point(cJSON_GetArrayItem(key(x,"walk_path_pc"),0),&r->path_start)||!point(cJSON_GetArrayItem(key(x,"walk_path_pc"),1),&r->path_end)||!point(key(x,"offset_pc"),&r->offset))goto done;
  const cJSON*ids=key(x,"object_ids");if(!cJSON_IsArray(ids)||cJSON_GetArraySize(ids)>NFH_GPI_MAX_OBJECTS)goto done;for(const cJSON*v=ids->child;v;v=v->next){if(!cp(r->object_ids[r->object_count],NFH_GPI_NAME_MAX,v))goto done;++r->object_count;}++out->room_count;
 }
 const char*objkeys[]={"objects","generic_objects"};for(int k=0;k<2;k++){a=key(root,objkeys[k]);if(!cJSON_IsArray(a)||out->object_count+cJSON_GetArraySize(a)>NFH_GPI_MAX_OBJECTS)goto done;for(const cJSON*x=a->child;x;x=x->next){if(!object(x,&out->objects[out->object_count]))goto done;++out->object_count;}}
 a=key(root,"combinations");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)>NFH_GPI_MAX_RECIPES)goto done;
 for(const cJSON*x=a->child;x;x=x->next){NfhGpiRecipe*r=&out->recipes[out->recipe_count];if(!cp(r->target,sizeof(r->target),key(x,"target")))goto done;r->trick=cJSON_IsString(key(x,"trick"))&&!strcmp(key(x,"trick")->valuestring,"true");const cJSON*attr=key(x,"attributes");r->wrong=cJSON_IsString(key(attr,"wrong"))&&!strcmp(key(attr,"wrong")->valuestring,"true");const cJSON*v=key(x,"reachable");r->reachable=cJSON_IsTrue(v);const cJSON*ins=key(x,"ingredients");if(!cJSON_IsArray(ins)||cJSON_GetArraySize(ins)>NFH_GPI_MAX_INGREDIENTS)goto done;for(const cJSON*y=ins->child;y;y=y->next){NfhGpiIngredient*i=&r->ingredients[r->ingredient_count];if(!cp(i->name,sizeof(i->name),key(y,"name")))goto done;i->remove=cJSON_IsString(key(y,"remove"))&&!strcmp(key(y,"remove")->valuestring,"true");++r->ingredient_count;}++out->recipe_count;}
 a=key(root,"tricks");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)>NFH_GPI_MAX_TRICKS)goto done;for(const cJSON*x=a->child;x;x=x->next){NfhGpiTrick*t=&out->tricks[out->trick_count];if(!cp(t->name,sizeof(t->name),key(x,"name")))goto done;const cJSON*q=key(x,"quota");if(!cJSON_IsArray(q)||cJSON_GetArraySize(q)!=4)goto done;for(int j=0;j<4;j++)if(!num(cJSON_GetArrayItem(q,j),&t->quota[j]))goto done;++out->trick_count;}
 a=key(root,"triggers");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)>NFH_GPI_MAX_TRIGGERS)goto done;for(const cJSON*x=a->child;x;x=x->next){NfhGpiTrigger*t=&out->triggers[out->trigger_count];if(!opt(t->object,sizeof(t->object),key(x,"object"))||!opt(t->position,sizeof(t->position),key(x,"position"))||!opt(t->type,sizeof(t->type),key(x,"type"))||!opt(t->actor,sizeof(t->actor),key(x,"actor"))||!opt(t->behavior,sizeof(t->behavior),key(x,"behavior")))goto done;++out->trigger_count;}
 a=key(root,"woody_starts");if(!cJSON_IsArray(a)||cJSON_GetArraySize(a)<=0)goto done;const cJSON*start=cJSON_GetArrayItem(a,0);char start_id[NFH_GPI_NAME_MAX];if(!cp(start_id,sizeof(start_id),key(start,"room"))||!point(key(start,"position_pc"),&out->start_position))goto done;out->start_room=nfh_gameplay_find_room(out,start_id);if(out->start_room<0)goto done;
 ok=1;
done:cJSON_Delete(root);return ok;
}
