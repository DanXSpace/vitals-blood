#define _GNU_SOURCE
#include <assert.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/swap.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static long ms(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static int psi(char *file) {
  FILE *f = fopen(file, "r");
  int a, b;
  assert(f && fscanf(f, "some avg10=%d.%d", &a, &b) == 2);
  fclose(f);
  return 100 * a + b;
}
static void record(char *phase) {
  static long total, idle;
  long v[8], sum = 0, memory, free_kb, available;
  FILE *f = fopen("/proc/stat", "r");
  assert(f && fscanf(f, "cpu") == 0);
  for (int i = 0; i < 8; i++) {
    assert(fscanf(f, "%ld", &v[i]) == 1);
    sum += v[i];
  }
  fclose(f);
  f = fopen("/proc/meminfo", "r");
  assert(f && fscanf(f, "MemTotal: %ld kB MemFree: %ld kB MemAvailable: %ld",
                     &memory, &free_kb, &available) == 3);
  fclose(f);
  long dt = sum - total, rest = v[3] + v[4];
  if (total && dt > 0)
    printf("TRACE,%s,%ld,%ld,%d,%d,%d,%ld\n", phase, ms(),
           100 - (100 * (rest - idle) + dt / 2) / dt, psi("/proc/pressure/cpu"),
           psi("/proc/pressure/memory"), psi("/proc/pressure/io"),
           10000 * available / memory);
  total = sum;
  idle = rest;
}
static void load(char mode) {
  if (mode == 'c')
    for (;;)
      asm volatile("" ::: "memory");
  if (mode == 'i') {
    int fd = open("/dev/vda", O_RDONLY | O_DIRECT);
    static char data[65536] __attribute__((aligned(4096)));
    assert(fd >= 0);
    for (;;)
      assert(pread(fd, data, sizeof data, 0) == sizeof data);
  }
  size_t n = 320UL << 20;
  volatile char *p =
      mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
  assert(p != MAP_FAILED);
  for (;;)
    for (size_t i = 0; i < n; i += 4096)
      p[i]++;
}
static void phase(char *name, int seconds, int tasks) {
  pid_t ids[2];
  for (int i = 0; i < tasks; i++) {
    ids[i] = fork();
    assert(ids[i] >= 0);
    if (!ids[i]) {
      load(name[0]);
      _exit(1);
    }
  }
  for (int i = 0; i < seconds; i++) {
    sleep(1);
    record(name);
  }
  for (int i = 0; i < tasks; i++) {
    int status;
    assert(kill(ids[i], SIGKILL) == 0 &&
           waitpid(ids[i], &status, 0) == ids[i] && WIFSIGNALED(status) &&
           WTERMSIG(status) == SIGKILL);
  }
}
int main(void) {
  if (getpid() != 1)
    return 1;
  setbuf(stdout, NULL);
  assert(!mount("proc", "/proc", "proc", 0, NULL));
  assert(!mount("devtmpfs", "/dev", "devtmpfs", 0, NULL));
  assert(swapon("/dev/vdb", 0) == 0);
  record("start");
  phase("quiet", 4, 0);
  phase("memory", 30, 1);
  phase("recover1", 70, 0);
  phase("io", 25, 1);
  phase("recover2", 55, 0);
  phase("cpu", 72, 2);
  phase("recover3", 55, 0);
  puts("COMPLETE");
  reboot(RB_POWER_OFF);
}
