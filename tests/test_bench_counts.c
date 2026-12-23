#include <assert.h>
#include "can_bench.h"

int main(void){
 static bench_t live;
 bench_reset(&live,true);
 live.unique=9;
 live.high=12;
 live.bad=2;
 live.duplicates=3;
 live.reordered=4;
 live.out_of_range=5;
 bench_counts_t saved=bench_counts(&live);
 bench_reset(&live,false);
 assert(saved.enabled && saved.unique==9 && saved.high==12);
 assert(saved.bad==2 && saved.duplicates==3 && saved.reordered==4 && saved.out_of_range==5);
 bench_print_counts(&saved);
 return 0;
}
