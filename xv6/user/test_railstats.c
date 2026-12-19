#include "kernel/types.h"
#include "kernel/railstats.h"
#include "user/user.h"

void
show(char *tag, struct railstats *s)
{
  printf("%s | total=%d run=%d running=%d sleep=%d zomb=%d disp=%d ticks=%u\n",
         tag, s->total_procs, s->runnable, s->running,
         s->sleeping, s->zombie, s->dispatches, s->ticks_now);
}

int
main(void)
{
  struct railstats s;
  getrailstats(&s);
  show("Before", &s);

  for(int i = 0; i < 3; i++) {
    if(fork() == 0) {
      volatile int x = 0;
      for(int j = 0; j < 20000000; j++)
        x++;
      exit(0);
    }
  }

  getrailstats(&s);
  show("During", &s);

  for(int i = 0; i < 3; i++)
    wait(0);

  getrailstats(&s);
  show("After ", &s);
  exit(0);
}