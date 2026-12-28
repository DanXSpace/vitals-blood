#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
int main(void) {
  if (getpid() != 1)
    return 1;
  assert(!mount("proc", "/proc", "proc", 0, NULL));
  assert(!mount("devtmpfs", "/dev", "devtmpfs", 0, NULL));
  assert(!mount("sysfs", "/sys", "sysfs", 0, NULL));
  mkdir("/dev/shm", 01777);
  assert(!mount("tmpfs", "/dev/shm", "tmpfs", 0, NULL));
  assert(!chown("/run/test", 1000, 1000));
  assert(!chmod("/run/test", 0700));
  pid_t child = fork();
  assert(child >= 0);
  if (!child) {
    assert(!setgid(1000) && !setuid(1000));
    execl("/usr/bin/bash", "bash", "/exercise", NULL);
    _exit(1);
  }
  for (int i = 0; i < 250 && access("/run/test/ready-for-s3", F_OK); i++)
    usleep(100000);
  if (!access("/run/test/ready-for-s3", F_OK)) {
    int fd = open("/sys/power/state", O_WRONLY);
    assert(fd >= 0 && write(fd, "mem", 3) == 3);
    close(fd);
    puts("Guest returned from sleep");
    fflush(stdout);
  }
  int status;
  while (wait(&status) != child) {
  }
  puts(status == 0 ? "GUEST PASS" : "GUEST FAIL");
  fflush(stdout);
  reboot(RB_POWER_OFF);
}
