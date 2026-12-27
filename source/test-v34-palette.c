#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef uint32_t g2dColor;typedef uint16_t u16;
static int reference(g2dColor color, g2dColor *palette, int *pal_count, int max_colors) {
    for (int i = 0; i < *pal_count; i++) {
        if (palette[i] == color) return i;
    }
    if (*pal_count < max_colors) {
        palette[*pal_count] = color;
        return (*pal_count)++;
    }
    return 0; // Возвращаем 0, если палитра переполнена
}

/* Exact insertion-order palette mapping with a bounded 512-slot index.
 * Empty slot is zero; palette index N is stored as N+1.
 * Overflow still maps unrepresentable colors to index 0 as in v33. */
static int optimized(g2dColor color, g2dColor *palette, int *pal_count, int max_colors, u16 index[512]) {
    unsigned int hash = (unsigned int)color;
    hash ^= hash >> 16; hash *= 0x7feb352du; hash ^= hash >> 15;
    unsigned int slot = hash & 511u;
    for (unsigned int probes=0; probes<512; ++probes,slot=(slot+1u)&511u) {
        int entry=index[slot];
        if (entry) {
            if (palette[entry-1]==color) return entry-1;
            continue;
        }
        if (*pal_count>=max_colors) return 0;
        int result=*pal_count;
        palette[result]=color; index[slot]=(u16)(result+1); ++*pal_count;
        return result;
    }
    return 0;
}

static size_t total;static void compare(g2dColor *colors,size_t n,int max) {
 g2dColor a[256]={0},b[256]={0};u16 table[512]={0};int ac=0,bc=0;
 for(size_t i=0;i<n;i++){int x=reference(colors[i],a,&ac,max),y=optimized(colors[i],b,&bc,max,table);assert(x==y);assert(ac==bc);}
 assert(!memcmp(a,b,sizeof(a)));total+=n;
}
int main(int argc,char **argv){
 for(int i=1;i<argc;i++){FILE*f=fopen(argv[i],"rb");assert(f);fseek(f,0,SEEK_END);long sz=ftell(f);rewind(f);assert(sz>0&&sz%4==0);g2dColor *p=malloc(sz);assert(p&&fread(p,1,sz,f)==(size_t)sz);fclose(f);compare(p,sz/4,256);compare(p,sz/4,16);free(p);printf("PASS %s\n",argv[i]);}
 size_t n=262144;g2dColor*p=malloc(n*4);assert(p);uint32_t seed=1234567;
 for(size_t i=0;i<n;i++){seed=seed*1664525u+1013904223u;p[i]=(i%4==0)?seed:(uint32_t)((i*4096)%1024000);}
 compare(p,n,256);compare(p,n,16);memset(p,0,n*4);compare(p,n,256);free(p);
 printf("PASS bit-identical indices + 256-entry palettes: %zu samples (CLUT8/4, including overflow and transparent color)\n",total);
}
