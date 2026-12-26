#include "layout.h"
#include <assert.h>
#include <stdio.h>
static u16 code[0x1c000/2];
int main(void) {
    assert(!layout365(NULL,sizeof code));
    assert(!layout365(code,sizeof code));
    // BL @0x6428 to 0x109ec, B.W @0x64c0 to 0x109ec
    code[0x6428/2]=0xf00a;code[0x642a/2]=0xfae0;
    assert(!layout365(code,sizeof code));
    code[0x64c0/2]=0xf00a;code[0x64c2/2]=0xba94;
    assert(layout365(code,sizeof code));
    assert(!layout365(code,0x6500));
    code[0x64c2/2]++;
    assert(!layout365(code,sizeof code));
    puts("OK layout gate: empty, undersized, partial, matching and mismatched synthetic code");
}
