#include "kernel/types.h"
#include "user/user.h"

#define TEST_TICKS 160

struct result {
  int nice;
  uint64 work;
};

static void
worker(int start_fd, int result_fd, int nice)
{
  uint deadline;
  struct result result = {0};
  volatile uint64 work = 0;

  if (setnice(getpid(), nice) != 0 ||
      read(start_fd, &deadline, sizeof(deadline)) != sizeof(deadline))
    exit(1);
  while ((int)(deadline - (uint)uptime()) > 0) {
    for (int i = 0; i < 1024; i++)
      work++;
  }
  result.nice = nice;
  result.work = work;
  exit(write(result_fd, &result, sizeof(result)) != sizeof(result));
}

int
main(void)
{
  int pid = getpid();
  if (setnice(pid, -21) != -1 || setnice(pid, 20) != -1 ||
      setnice(0, 0) != -1 || setnice(0x7fffffff, 0) != -1 ||
      setnice(pid, -20) != 0 || setnice(pid, 19) != 0 ||
      setnice(pid, 0) != 0) {
    fprintf(2, "cfstest: setnice validation failed\n");
    exit(1);
  }
  printf("cfstest: setnice validation PASS\n");

  int start[2], results[2];
  if (pipe(start) < 0 || pipe(results) < 0) {
    fprintf(2, "cfstest: pipe failed\n");
    exit(1);
  }

  int spawned = 0;
  for (; spawned < 2; spawned++) {
    int child = fork();
    if (child < 0)
      break;
    if (child == 0) {
      close(start[1]);
      close(results[0]);
      worker(start[0], results[1], spawned == 0 ? 0 : 5);
      exit(1);
    }
  }

  close(start[0]);
  close(results[1]);
  uint deadline = (uint)uptime() + TEST_TICKS;
  uint starts[2] = {deadline, deadline};
  int ok = spawned == 2 &&
           write(start[1], starts, sizeof(starts)) == sizeof(starts);
  close(start[1]);

  uint64 work0 = 0, work5 = 0;
  for (int i = 0; ok && i < 2; i++) {
    struct result result;
    if (read(results[0], &result, sizeof(result)) != sizeof(result))
      ok = 0;
    else if (result.nice == 0)
      work0 = result.work;
    else if (result.nice == 5)
      work5 = result.work;
    else
      ok = 0;
  }
  close(results[0]);
  for (int i = 0; i < spawned; i++) {
    int status;
    if (wait(&status) < 0 || status != 0)
      ok = 0;
  }
  if (!ok || work0 == 0 || work5 == 0) {
    fprintf(2, "cfstest: workload failed\n");
    exit(1);
  }

  uint64 ratio = 100 * work0 / work5;
  printf("cfstest: nice=0 work=%lu; nice=5 work=%lu\n", work0, work5);
  printf("cfstest: work ratio x100=%lu (CFS target 306, RR target 100 on 1 CPU)\n",
         ratio);
  exit(0);
}
