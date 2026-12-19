#include "kernel/types.h"
#include "user/user.h"

int
main(void)
{
  printf("Initial online: %d | free: %d\n", trackcap(4, 0), trackcap(0, 0));
  printf("Banker request 2 (safe): free=%d\n", trackcap(2, 2));
  printf("Banker request 2 (0 reserve): res=%d\n", trackcap(2, 2));
  printf("Simulate fault (cap=3): online=%d | free=%d\n",
         trackcap(1, 3), trackcap(0, 0));
  printf("Banker request 1 during fault: res=%d\n", trackcap(2, 1));
  printf("Release 1: free=%d\n", trackcap(3, 1));
  printf("Banker request 1 (safe): free=%d\n", trackcap(2, 1));
  printf("Invalid fault below active (cap=1): res=%d\n", trackcap(1, 1));
  printf("Release 2: free=%d\n", trackcap(3, 2));
  printf("Restore online (cap=4): online=%d | free=%d\n",
         trackcap(1, 4), trackcap(0, 0));
  exit(0);
}