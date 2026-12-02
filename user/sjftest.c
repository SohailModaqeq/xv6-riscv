#include "kernel/types.h"
#include "user/user.h"

#define TEST_TICKS 120

int
main(void)
{
  int gate[2];
  if (pipe(gate) < 0) {
    fprintf(2, "sjftest: pipe failed\n");
    exit(1);
  }

  int spawned = 0;
  for (; spawned < 2; spawned++) {
    int pid = fork();
    if (pid < 0)
      break;
    if (pid == 0) {
      uint deadline;
      close(gate[1]);
      if (read(gate[0], &deadline, sizeof(deadline)) != sizeof(deadline))
        exit(1);
      close(gate[0]);
      while ((int)(deadline - (uint)uptime()) > 0)
        ;
      exit(0);
    }
  }

  close(gate[0]);
  uint deadline = (uint)uptime() + TEST_TICKS;
  uint starts[2] = {deadline, deadline};
  int ok = spawned == 2 &&
           write(gate[1], starts, sizeof(starts)) == sizeof(starts);
  close(gate[1]);
  for (int i = 0; i < spawned; i++) {
    int status;
    if (wait(&status) < 0 || status != 0)
      ok = 0;
  }
  printf("sjftest: %s\n", ok ? "workload finished" : "workload failed");
  exit(!ok);
}
