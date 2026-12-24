#include <pty.h>
#include <pwd.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>

#include "platform.h"

Shell shell_make(u32 width, u32 height) {
  Shell shell = {0};

  i32 slave_fd;
  struct winsize ws = { .ws_row = height, .ws_col = width };
  openpty(&shell.master_fd, &slave_fd, NULL, NULL, &ws);

  shell.child_fd = fork();
  if (shell.child_fd == 0) {
    setsid();

    close(shell.master_fd);

    dup2(slave_fd, 0);
    dup2(slave_fd, 1);
    dup2(slave_fd, 2);

    struct passwd *pwd = getpwuid(getuid());

    char *const argv[] = { pwd->pw_shell, NULL };
    if (execvp(argv[0], argv) < 0)
      exit(1);
  } else {
    close(slave_fd);
    fcntl(shell.master_fd, F_SETFL, O_NONBLOCK);
  }

  return shell;
}

void shell_resize(Shell *shell, u32 width, u32 height) {
  struct winsize ws = { .ws_row = height, .ws_col = width };
  ioctl(shell->master_fd, TIOCSWINSZ, &ws);
}

ShellConfig shell_get_config(Shell *shell) {
  struct termios tios = {0};
  tcgetattr(shell->master_fd, &tios);
  return (ShellConfig) {
    .canonical_mode = tios.c_lflag & ICANON,
    .echo = tios.c_lflag & ECHO,
  };
}

void shell_write(Shell *shell, char *input, u32 len) {
  write(shell->master_fd, input, len);
}

ShellEvent shell_get_event(Shell *shell) {
  if (shell->buffer_cursor == shell->buffer_len) {
    i32 ret = read(shell->master_fd, shell->buffer, ARRAY_LEN(shell->buffer));
    if (ret < 0) {
      if (errno == EINPROGRESS || errno == EWOULDBLOCK)
        return (ShellEvent) { ShellEventKindNone, {} };
      else
        exit(1);
    } else if (ret == 0) {
      exit(0);
    }

    shell->buffer_cursor = 0;
    shell->buffer_len = ret;
  }

  ShellEvent event = {
    ShellEventKindText,
    {
      .text = {
        shell->buffer + shell->buffer_cursor,
        shell->buffer_len - shell->buffer_cursor,
      },
    },
  };
  shell->buffer_cursor = shell->buffer_len;
  return event;
}

void shell_delete(Shell *shell) {
  close(shell->master_fd);
  kill(shell->child_fd, SIGTERM);
}
