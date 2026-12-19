#ifndef RAILSTATS_H
#define RAILSTATS_H

struct railstats {
  int total_procs;
  int runnable;
  int running;
  int sleeping;
  int zombie;
  int dispatches;
  unsigned int ticks_now;
};

#endif