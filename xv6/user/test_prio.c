#include "kernel/types.h"
#include "user/user.h"

void
spin(void)
{
  volatile int k = 0;
  for(int j = 0; j < 40000000; j++)
    k++;
}

int
main(void)
{
  int prios[6] = {2, 2, 2, 10, 10, 10};

  printf("Default priority: %d\n", getprio());
  printf("Set invalid priority (99): %d\n", setprio(99));
  printf("Set valid priority (10): %d\n", setprio(10));

  int start = uptime();
  for(int i = 0; i < 6; i++) {
    int pid = fork();
    if(pid == 0) {
      setprio(prios[i]);
      spin();
      printf("Train PID %d | prio %d | done tick %d\n",
             getpid(), getprio(), uptime() - start);
      exit(0);
    }
  }

  setprio(5);
  for(int i = 0; i < 6; i++)
    wait(0);

  printf("test_prio complete\n");
  exit(0);
}