#include <assert.h>
#include "input_state.h"
enum { L=1,R=2,U=4,D=8,X=16,O=32 };
int main(void){
 NfhInputState s={0};
 nfh_input_sample(&s,1,0,128,128,L,R,U,D); assert(!s.held);
 nfh_input_sample(&s,1,X,0,255,L,R,U,D);assert(s.pressed==(X|L|D));
 nfh_input_sample(&s,1,X,95,160,L,R,U,D);assert(s.held==(X|L|D)&&!s.pressed);
 nfh_input_sample(&s,0,0,128,128,L,R,U,D);assert(!s.released&&!s.pressed);
 nfh_input_sample(&s,1,L,128,128,L,R,U,D);assert(s.released==(X|D)&&s.held==L);
 nfh_input_sample(&s,1,0,128,128,L,R,U,D);assert(s.released==L&&!s.held);
 nfh_input_sample(&s,1,0,255,0,L,R,U,D);assert(s.pressed==(R|U));
 assert(nfh_input_menu(&s,L|R|U|D)==(R|U));
 nfh_input_sample(&s,1,0,255,0,L,R,U,D);
 for(int i=0;i<17;i++)assert(!nfh_input_menu(&s,L|R|U|D));
 assert(nfh_input_menu(&s,L|R|U|D)==(R|U));
 return 0;
}
