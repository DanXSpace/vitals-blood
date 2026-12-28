#include <assert.h>
#include <signal.h>
#include <stdio.h>
#include <sys/prctl.h>
#include <unistd.h>
int main(void) {
  if (access("/exercise", F_OK) || getppid() == 1)
    return 1;
  pid_t parent = getpid();
  for (int i = 0; i < 1000; i++) {
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
      prctl(PR_SET_PDEATHSIG, SIGTERM);
      if (getppid() != parent)
        return 1;
      pause();
      return 0;
    }
  }
  puts("READY");
  fflush(stdout);
  sleep(45);
}
