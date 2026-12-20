#include "../ui/source/observed.h"
#include <assert.h>
int main(void){
    FILE *f=tmpfile();assert(f);
    fputs("v=13 program=0400FF500E34A001 flags=00\n"
          "v=13 program=0400FF500E34A000 flags=00\n"
          "program=0400FF500E34A001 flags=00\n"
          "program=0 flags=00\nprogram=zzzzzzzzzzzzzzzz\n",f);
    rewind(f);uint64_t ids[4];unsigned n=observed_programs(f,ids,4);fclose(f);
    assert(n==2&&ids[0]==UINT64_C(0x0400FF500E34A001)&&ids[1]==UINT64_C(0x0400FF500E34A000));
    puts("Observed runtime IDs available before build history/attachment; duplicates removed");
}
