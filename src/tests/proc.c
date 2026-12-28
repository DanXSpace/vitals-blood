#define _GNU_SOURCE
#include "../processes.h"
#include <SDL3/SDL.h>
#include <assert.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

static char clipboard[512], file_uri[PATH_MAX * 3];
// Intercept the explicit desktop side effects without touching real clipboard
// contents.
bool SDL_SetClipboardText(const char *text) {
  return (size_t)snprintf(clipboard, sizeof clipboard, "%s", text) <
         sizeof clipboard;
}
bool SDL_OpenURL(const char *uri) {
  return (size_t)snprintf(file_uri, sizeof file_uri, "%s", uri) <
         sizeof file_uri;
}

static uint64_t find_pid(pid_t pid, int group) {
  for (uint64_t i = 0; i < vt_count(); i++) {
    if (vt_field(i, PF_PID, 0) == (uint64_t)pid &&
        vt_field(i, PF_GROUP, 0) == (uint64_t)group)
      return i;
  }
  return UINT64_MAX;
}
static void tick(void) {
  proc_collect();
  proc_publish();
  proc_acquire();
}
static pid_t spawn(void) {
  pid_t child = fork();
  assert(child >= 0);
  if (!child) {
    alarm(20);
    for (;;)
      pause();
  }
  return child;
}

// The owner of /proc/<pid>/stat can change without a PID or start time change.
static void check_ownership(void) {
  if (getuid() == 0)
    return;
  int pair[2];
  assert(!socketpair(AF_UNIX, SOCK_STREAM, 0, pair));
  pid_t child = fork();
  assert(child >= 0);
  if (!child) {
    close(pair[0]);
    char value;
    while (read(pair[1], &value, 1) == 1) {
      assert(!prctl(PR_SET_DUMPABLE, (unsigned long)value));
      assert(write(pair[1], &value, 1) == 1);
    }
    _exit(0);
  }
  close(pair[1]);
  for (int n = 0; n < 3; n++) {
    char value = n != 1;
    assert(write(pair[0], &value, 1) == 1 && read(pair[0], &value, 1) == 1);
    if (!value) {
      // The pinned row still allows copying. The live owner check must refuse.
      uint64_t stale = find_pid(child, 0);
      assert(vt_field(stale, PF_ACTIONS, 0) & (1u << PA_COPY_CMD));
      assert(!vt_action(stale, 0, PA_COPY_CMD));
    }
    tick();
    uint64_t i = find_pid(child, 0);
    assert(i < vt_count());
    assert(!!(vt_field(i, PF_ACTIONS, 0) & (1u << PA_TERM)) == value);
  }
  close(pair[0]);
  int status;
  assert(waitpid(child, &status, 0) == child && WIFEXITED(status));
}

int main(int argc, char **argv) {
  assert(argc > 0);
  unsetenv("HYPRLAND_INSTANCE_SIGNATURE");
  tick();
  uint64_t self = find_pid(getpid(), 0);
  assert(self < vt_count());
  assert(vt_field(self, PF_CPU, 0) == UINT64_MAX);
  assert(!vt_action(self, 0, PA_FOCUS));
  assert(!vt_action(self, 0, PA_TERM));
  assert(!vt_action(UINT64_MAX, 0, PA_KILL));
  pid_t child = spawn();
  proc_collect();
  proc_publish();
  assert(find_pid(child, 0) == UINT64_MAX);
  proc_acquire();
  uint64_t i = find_pid(child, 0);
  assert(i < vt_count());
  assert(vt_field(i, PF_PARENT, 0) == (uint64_t)getpid());
  assert(vt_field(i, PF_ROOT, 0) == 0);
  assert(vt_field(i, PF_CPU, 0) == UINT64_MAX);
  assert(vt_field(i, PF_START, 0));
  assert(vt_field(i, PF_ACTIONS, 0) & (1u << PA_STOP));
  assert(!clipboard[0] && !file_uri[0]);
  assert(vt_action(i, 0, PA_COPY_PID));
  assert(atoi(clipboard) == child);
  assert(vt_action(i, 0, PA_COPY_CMD));
  assert(strstr(clipboard, argv[0]));
  assert(vt_action(i, 0, PA_OPEN_DIR));
  assert(!strncmp(file_uri, "file:///", 8) &&
         file_uri[strlen(file_uri) - 1] == '/');
  assert(vt_action(i, 0, PA_STOP));
  int status;
  assert(waitpid(child, &status, WUNTRACED) == child && WIFSTOPPED(status));
  usleep(150000);
  tick();
  i = find_pid(child, 0);
  assert(vt_field(i, PF_CPU, 0) != UINT64_MAX);
  assert(vt_field(i, PF_STATE, 0) == 'T');
  assert(vt_action(i, 0, PA_RESUME));
  assert(waitpid(child, &status, WCONTINUED) == child && WIFCONTINUED(status));
  // Deliver a replacement snapshot without acquiring it. The selected row must
  // still act on the original process even after its position could change.
  proc_collect();
  proc_publish();
  proc_collect();
  proc_publish();
  assert(vt_action(i, 0, PA_TERM));
  assert(waitpid(child, &status, 0) == child && WTERMSIG(status) == SIGTERM);
  assert(!vt_action(i, 0, PA_KILL));
  clipboard[0] = 0;
  assert(!vt_action(i, 0, PA_COPY_CMD));
  assert(!clipboard[0]);
  child = spawn();
  tick();
  i = find_pid(child, 0);
  assert(vt_action(i, 0, PA_KILL));
  assert(waitpid(child, &status, 0) == child && WTERMSIG(status) == SIGKILL);
  check_ownership();
  proc_shutdown();
  puts("ok: immutable process snapshots, rates, stale and protected actions, "
       "child signals");
}
