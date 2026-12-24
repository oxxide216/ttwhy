#include <pty.h>
#include <pwd.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <ctype.h>

#include "platform.h"
#include "config.h"

static Color colors[] = {
  { COLOR_BLACK, 1.0 },
  { COLOR_RED, 1.0 },
  { COLOR_GREEN, 1.0 },
  { COLOR_YELLOW, 1.0 },
  { COLOR_BLUE, 1.0 },
  { COLOR_MAGENTA, 1.0 },
  { COLOR_CYAN, 1.0 },
  { COLOR_WHITE, 1.0 },
};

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

  if (shell->buffer[shell->buffer_cursor] == '\e') {
    if (shell->buffer_cursor + 1 < shell->buffer_len &&
        shell->buffer[shell->buffer_cursor + 1] == '[') {
      if (shell->buffer_cursor + 2 < shell->buffer_len &&
          shell->buffer[shell->buffer_cursor + 2] == 'J') {
        shell->buffer_cursor += 3;
        return (ShellEvent) { ShellEventKindEraseDisplayFromCursor, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '0' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'J') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindEraseDisplayFromCursor, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '1' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'J') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindEraseDisplayToCursor, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '2' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'J') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindEraseDisplay, {} };
      } else if (shell->buffer_cursor + 2 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == 'K') {
                 shell->buffer_cursor += 3;
        return (ShellEvent) { ShellEventKindEraseLineFromCursor, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '0' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'K') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindEraseLineFromCursor, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '1' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'K') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindEraseLineToCursor, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '2' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'K') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindEraseLine, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '0' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'm') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindReset, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '1' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'm') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindBold, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '3' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'm') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindItalic, {} };
      } else if (shell->buffer_cursor + 3 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '7' &&
                 shell->buffer[shell->buffer_cursor + 3] == 'm') {
        shell->buffer_cursor += 4;
        return (ShellEvent) { ShellEventKindInverse, {} };
      } else if (shell->buffer_cursor + 4 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '2' &&
                 shell->buffer[shell->buffer_cursor + 3] == '2' &&
                 shell->buffer[shell->buffer_cursor + 4] == 'm') {
        shell->buffer_cursor += 5;
        return (ShellEvent) { ShellEventKindResetBold, {} };
      } else if (shell->buffer_cursor + 4 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '2' &&
                 shell->buffer[shell->buffer_cursor + 3] == '3' &&
                 shell->buffer[shell->buffer_cursor + 4] == 'm') {
        shell->buffer_cursor += 5;
        return (ShellEvent) { ShellEventKindResetItalic, {} };
      } else if (shell->buffer_cursor + 4 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '2' &&
                 shell->buffer[shell->buffer_cursor + 3] == '4' &&
                 shell->buffer[shell->buffer_cursor + 4] == 'm') {
        shell->buffer_cursor += 5;
        return (ShellEvent) { ShellEventKindResetUnderline, {} };
      } else if (shell->buffer_cursor + 4 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '2' &&
                 shell->buffer[shell->buffer_cursor + 3] == '7' &&
                 shell->buffer[shell->buffer_cursor + 4] == 'm') {
        shell->buffer_cursor += 5;
        return (ShellEvent) { ShellEventKindInverse, {} };
      } else if (shell->buffer_cursor + 4 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '3' &&
                 isdigit(shell->buffer[shell->buffer_cursor + 3]) &&
                 shell->buffer[shell->buffer_cursor + 4] == 'm') {
        shell->buffer_cursor += 5;
        if (shell->buffer[shell->buffer_cursor + 3] == '9') {
          return (ShellEvent) { ShellEventKindResetFG, {} };
        } else {
          return (ShellEvent) {
            ShellEventKindFG,
            { .bg = colors[shell->buffer[shell->buffer_cursor + 3] - '0'] },
          };
        }
      } else if (shell->buffer_cursor + 4 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '4' &&
                 isdigit(shell->buffer[shell->buffer_cursor + 3]) &&
                 shell->buffer[shell->buffer_cursor + 4] == 'm') {
        shell->buffer_cursor += 5;
        if (shell->buffer[shell->buffer_cursor + 3] == '9') {
          return (ShellEvent) { ShellEventKindResetBG, {} };
        } else {
          return (ShellEvent) {
            ShellEventKindBG,
            { .bg = colors[shell->buffer[shell->buffer_cursor + 3] - '0'] },
          };
        }
      } else if (shell->buffer_cursor + 7 < shell->buffer_len &&
                 shell->buffer[shell->buffer_cursor + 2] == '?' &&
                 shell->buffer[shell->buffer_cursor + 3] == '2' &&
                 shell->buffer[shell->buffer_cursor + 4] == '0' &&
                 shell->buffer[shell->buffer_cursor + 5] == '0' &&
                 shell->buffer[shell->buffer_cursor + 6] == '4' &&
                 (shell->buffer[shell->buffer_cursor + 7] == 'h' ||
                  shell->buffer[shell->buffer_cursor + 7] == 'l')) {
        shell->buffer_cursor += 7;
      }
    }

    ++shell->buffer_cursor;
  }

  ShellEvent event = {
    ShellEventKindText,
    {
      .text = {
        shell->buffer + shell->buffer_cursor,
        0,
      },
    },
  };

  while (shell->buffer_cursor < shell->buffer_len &&
         shell->buffer[shell->buffer_cursor] != '\e') {
    ++shell->buffer_cursor;
    ++event.as.text.len;
  }

  return event;
}

void shell_delete(Shell *shell) {
  close(shell->master_fd);
  kill(shell->child_fd, SIGTERM);
}
