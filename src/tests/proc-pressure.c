#define _GNU_SOURCE
#include "../processes.h"
#include <assert.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <unistd.h>

static int denied;
DIR *__real_opendir(const char *);
DIR *__wrap_opendir(const char *path) {
  if (denied) {
    errno = EACCES;
    return NULL;
  }
  return __real_opendir(path);
}
static void sample(void) {
  proc_collect();
  proc_publish();
  proc_acquire();
}
static uint64_t self(void) {
  for (uint64_t i = 0; i < vt_count(); i++)
    if (vt_field(i, PF_PID, 0) == (uint64_t)getpid())
      return i;
  return UINT64_MAX;
}
int main(int argc, char **argv) {
  unsetenv("HYPRLAND_INSTANCE_SIGNATURE");
  if (argc > 1 && argv[1][0] == 'f') {
    assert(!setrlimit(RLIMIT_NOFILE, &(struct rlimit){64, 64}));
    int fd;
    do {
      fd = open("/dev/null", O_RDONLY);
      assert(fd >= 0);
    } while (fd < 57);
    for (int k = 0; k < 3; k++) {
      sample();
      assert(self() != UINT64_MAX);
      int spare = open("/dev/null", O_RDONLY);
      assert(spare >= 0);
      close(spare);
    }
    puts("ok: descriptor pressure does not truncate snapshots");
  } else {
    sample();
    sample();
    uint64_t index = self();
    assert(index != UINT64_MAX && vt_field(index, PF_CPU, 0) != UINT64_MAX);
    denied = 1;
    sample();
    assert(!vt_count() && !vt_field(index, PF_ACTIONS, 0));
    denied = 0;
    sample();
    assert(self() != UINT64_MAX && vt_field(self(), PF_CPU, 0) == UINT64_MAX);
    puts("ok: failed enumeration invalidates the list and resets rates");
  }
  proc_shutdown();
}
