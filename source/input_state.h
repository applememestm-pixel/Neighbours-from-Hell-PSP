#ifndef NFH_INPUT_STATE_H
#define NFH_INPUT_STATE_H
#include <stdint.h>
typedef struct {
 uint32_t held, pressed, released, analog;
 unsigned repeat_ticks;
} NfhInputState;
static inline void nfh_input_sample(NfhInputState *s, int valid, uint32_t buttons,
 unsigned x, unsigned y, uint32_t left, uint32_t right, uint32_t up, uint32_t down) {
 s->pressed=s->released=0;
 if (!valid) return;
 uint32_t analog=0;
 if(x < ((s->analog&left)?104u:85u)) analog|=left;
 if(x > ((s->analog&right)?151u:170u)) analog|=right;
 if(y < ((s->analog&up)?104u:85u)) analog|=up;
 if(y > ((s->analog&down)?151u:170u)) analog|=down;
 s->analog=analog;
 uint32_t held=buttons|analog;
 s->pressed=held&~s->held;
 s->released=s->held&~held;
 s->held=held;
}
static inline uint32_t nfh_input_menu(NfhInputState *s, uint32_t dirs) {
 uint32_t step=s->pressed&dirs;
 if (!(s->held&dirs)||step) s->repeat_ticks=0;
 else if (++s->repeat_ticks>=18 && (s->repeat_ticks-18)%6==0)
     step|=s->held&dirs;
 return step;
}
#endif
