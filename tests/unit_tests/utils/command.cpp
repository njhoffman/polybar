#include "utils/command.hpp"

#include <fcntl.h>
#include <unistd.h>

#include <chrono>

#include "common/test.hpp"

using namespace polybar;

static logger null_logger(loglevel::NONE);

TEST(Command, status) {
  // Test for command<output_policy::IGNORED>::exec(bool);
  {
    command<output_policy::IGNORED> cmd(null_logger, "echo polybar > /dev/null");
    int status = cmd.exec();

    EXPECT_EQ(status, EXIT_SUCCESS);
  }

  // Test for command<output_policy::REDIRECTED>::exec(bool);
  {
    command<output_policy::REDIRECTED> cmd(null_logger, "echo polybar");
    int status = cmd.exec();

    EXPECT_EQ(status, EXIT_SUCCESS);
  }
}

TEST(Command, status_async) {
  {
    command<output_policy::IGNORED> cmd(null_logger, "echo polybar > /dev/null");
    EXPECT_EQ(cmd.exec(false), EXIT_SUCCESS);

    cmd.wait();

    EXPECT_FALSE(cmd.is_running());
    EXPECT_EQ(cmd.get_exit_status(), EXIT_SUCCESS);
  }
}

TEST(Command, output) {
  command<output_policy::REDIRECTED> cmd(null_logger, "echo polybar");
  string str;
  cmd.exec(false);
  cmd.tail([&str](string&& string) { str = string; });
  cmd.wait();

  EXPECT_EQ(str, "polybar");
}

TEST(Command, pipesAreCloseOnExec) {
  command<output_policy::REDIRECTED> cmd(null_logger, "echo polybar");
  for (int fd : {cmd.get_stdin(PIPE_READ), cmd.get_stdin(PIPE_WRITE), cmd.get_stdout(PIPE_READ),
           cmd.get_stdout(PIPE_WRITE)}) {
    EXPECT_TRUE(fcntl(fd, F_GETFD) & FD_CLOEXEC) << "fd " << fd;
  }
}

/**
 * A command started while another's pipes are open must not inherit them: a
 * long-running one would hold the write end, and reading the other command's
 * output would not see EOF until it exits (#3017: an ipc hook read froze the
 * bar).
 */
TEST(Command, otherChildrenDoNotHoldTheOutputOpen) {
  command<output_policy::REDIRECTED> hook(null_logger, "echo polybar");
  command<output_policy::IGNORED> background(null_logger, "sleep 3");
  background.exec(false);

  auto start = std::chrono::steady_clock::now();
  hook.exec(false);
  string out;
  hook.tail([&out](string&& line) { out += line; });
  hook.wait();
  auto elapsed = std::chrono::steady_clock::now() - start;

  EXPECT_EQ("polybar", out);
  EXPECT_LT(elapsed, std::chrono::seconds(1));
  background.terminate();
}
