#include <stdlib.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>
#include <assert.h>
typedef uint32_t g2dColor;
enum { GU_PSM_8888,GU_PSM_T8,GU_PSM_T4,GU_PSM_4444,GU_PSM_5650,GU_PSM_5551 };
typedef struct { int format,tw,th; g2dColor* data; bool swizzled; } g2dImage;
static void _g2dSwizzle(g2dImage *tex) {
    int width_in_bytes = 0;
    if (tex->format == GU_PSM_8888) {
        width_in_bytes = tex->tw * 4;
    } else if (tex->format == GU_PSM_T8) {
        width_in_bytes = tex->tw;
    } else if (tex->format == GU_PSM_T4) {
        width_in_bytes = tex->tw / 2;
    } else if (tex->format == GU_PSM_4444 || tex->format == GU_PSM_5650 || tex->format == GU_PSM_5551) {
        width_in_bytes = tex->tw * 2;
    } else {
        return; // Неизвестный формат
    }

    /* Swizzle addresses complete 16-byte by 8-row tiles. A 16x4 RGBA
       texture previously wrote 176 bytes beyond its allocation. Keep
       partial tiles linear (GU supports this); never mark them swizzled. */
    if (width_in_bytes < 16 || width_in_bytes % 16 || tex->th < 8 || tex->th % 8) return;

    unsigned char *tmp = (unsigned char *)malloc(width_in_bytes * tex->th);
    if (!tmp) {
        // Логируем ошибку, но не прерываем выполнение
        #ifdef DEBUG
        printf("_g2dSwizzle: Failed to allocate memory\n");
        #endif
        return;
    }

    unsigned char *in = (unsigned char *)tex->data;
    int row_blocks = width_in_bytes / 16;

    for (int j = 0; j < tex->th; j++) {
        for (int i = 0; i < row_blocks; i++) {
            int blockx = i;
            int blocky = j / 8;
            int y = j % 8;
            unsigned char *dest = tmp + (blocky * row_blocks * 128) + (blockx * 128) + (y * 16);
            memcpy(dest, in + (j * width_in_bytes) + (i * 16), 16);
        }
    }

    free(tex->data);
    tex->data = (g2dColor *)tmp;
    tex->swizzled = true;
}
int main(void){
 int dims[][2]={{16,4},{16,8},{16,32},{16,64},{16,128},{32,16},{32,32},{32,64},{32,128},{32,256},{64,16},{64,32},{64,64},{64,128},{64,256},{64,512},{128,16},{128,32},{128,64},{128,128},{128,256},{256,32},{256,64},{256,128},{256,256},{256,512},{512,32},{512,64},{512,128},{512,256},{512,512}};
 int tested=0,linear=0,swiz=0;
 for(size_t k=0;k<sizeof(dims)/sizeof(*dims);k++) for(int f=0;f<6;f++){
  g2dImage t={.format=f,.tw=dims[k][0],.th=dims[k][1]};
  int stride=f==GU_PSM_8888?t.tw*4:f==GU_PSM_T8?t.tw:f==GU_PSM_T4?t.tw/2:t.tw*2;
  if(!stride) continue;
  size_t n=(size_t)stride*t.th; t.data=malloc(n); assert(t.data);
  unsigned char *original=malloc(n);assert(original);
  for(size_t j=0;j<n;j++)original[j]=((j/13)^(j*7))&255;
  memcpy(t.data,original,n);_g2dSwizzle(&t);tested++;
  unsigned char *out=(unsigned char*)t.data;
  if(stride<16||stride%16||t.th<8||t.th%8){assert(!t.swizzled);assert(!memcmp(out,original,n));linear++;}
  else {assert(t.swizzled);swiz++;for(int y=0;y<t.th;y++)for(int x=0;x<stride;x++){size_t pos=(y/8)*(stride/16)*128+(x/16)*128+(y%8)*16+x%16;assert(pos<n);assert(out[pos]==original[y*stride+x]);}}
  free(t.data);free(original);
 }
 printf("PASS actual _g2dSwizzle: %d padded-size/format cases, %d linear, %d swizzled\n",tested,linear,swiz);
}
