#include "utils/process.hpp"

#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <thread>

#include "common/test.hpp"

using namespace polybar;
using namespace process_util;

TEST(SpawnAsync, is_async) {
  pid_t pid = spawn_async([] { exec_sh("sleep 0.1"); });
  int status = 0;

  // still running: the non-blocking wait returns 0 and leaves status alone
  // (it was read uninitialized here, and gcc 15 left a 0 in it, which reads as
  // "exited")
  EXPECT_EQ(0, process_util::wait_for_completion_nohang(pid, &status));

  EXPECT_EQ(pid, waitpid(pid, &status, 0));
}

TEST(SpawnAsync, exit_code) {
  pid_t pid = spawn_async([] { exec_sh("exit 42"); });
  int status = 0;
  pid_t res = waitpid(pid, &status, 0);

  EXPECT_EQ(res, pid);

  EXPECT_EQ(WEXITSTATUS(status), 42);
}

TEST(SpawnAsync, env) {
  pid_t pid = spawn_async([] { exec_sh("exit $EXIT", {{"EXIT", "45"}}); });
  int status = 0;
  pid_t res = waitpid(pid, &status, 0);

  EXPECT_EQ(res, pid);

  EXPECT_EQ(WEXITSTATUS(status), 45);
}
