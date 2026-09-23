#define _XOPEN_SOURCE 600
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "application.h"
#include "base.h"
#include "logging.h"

/* ----- CLI ----- */
void print_args(const int argc, const char *argv[]) {
  string_t args[argc];
  for (int i = 0; i < argc; i++) {
    string_from_cstr(&args[i], argv[i]);
  }

  for (int i = 0; i < argc; i++) {
    printf("%s, ", args[i].bytes);
    string_free(&args[i]);
  }
  printf("\n");
}

/* Utilities for obtaining a connection to the pty master device, and forking
 * a child process to run a shell controlled by the slave device.
 *
 * Was helped out a lot in writing these utilities by Kerrisk's "The Linux
 * Programming Interface" Ch. 64.
 */

int master_pty_open(char *sl_name, size_t sn_size) {

  int mfd = posix_openpt(O_RDWR | O_NOCTTY);
  if (mfd == -1) {
    int prev_errno = errno;
    close(mfd);
    errno = prev_errno;
    return -1;
  }

  if (grantpt(mfd) == -1) {
    int prev_errno = errno;
    close(mfd);
    errno = prev_errno;
    return -1;
  }

  if (unlockpt(mfd) == -1) {
    int prev_errno = errno;
    close(mfd);
    errno = prev_errno;
    return -1;
  }

  char *sln_p = ptsname(mfd);
  if (sln_p == NULL) {
    int prev_errno = errno;
    close(mfd);
    errno = prev_errno;
    return -1;
  }

  size_t sln_len = strlen(sln_p);
  if (sn_size <= sln_len + 1) {
    close(mfd);
    errno = EOVERFLOW;
    return -1;
  }
  memcpy(sl_name, sln_p, sln_len);
  sl_name[sln_len] = '\0';

  return mfd;
}

int set_term_attrs(const int sfd, const struct termios *sl_termios,
                   const struct winsize *sl_winsize) {
  if (sl_termios != NULL) {
    if (tcsetattr(sfd, TCSANOW, sl_termios) == -1) {
      LOG_ERR("pty_fork: Cannot set slave terminal attributes.");
      return -1;
    }
  }

  if (sl_winsize != NULL) {
    if (ioctl(sfd, TIOCSWINSZ, sl_winsize) == -1) {
      LOG_ERR("pty_fork: Cannot set slave winsize.");
      return -1;
    }
  }

  return 0;
}

pid_t pty_fork(int *ms_fd, char *sl_name, size_t sn_size,
               const struct termios *sl_termios,
               const struct winsize *sl_winsize) {

  size_t slname_max = 128;
  char slname[slname_max];
  int mfd = master_pty_open(slname, slname_max);
  if (mfd == -1) {
    return -1;
  }

  if (sl_name != NULL) {
    if (sn_size <= slname_max + 1) {
      close(mfd);
      errno = EOVERFLOW;
      return -1;
    }

    size_t sl_len = strlen(slname);
    memcpy(sl_name, slname, sl_len);
    sl_name[sl_len] = '\0';
  }

  pid_t child_id = fork();

  // Error
  if (child_id == -1) {
    int prev_errno = errno;
    close(mfd);
    errno = prev_errno;
    return -1;
  }

  // Parent
  if (child_id != 0) {
    *ms_fd = mfd;
    return child_id;
  }

  // Child
  if (setsid() == -1) {
    LOG_ERR("pty_fork: Cannot start new session.");
    exit(EXIT_FAILURE);
  }
  close(mfd);

  // Make slave the controlling terminal of this process
  int sfd = open(slname, O_RDWR);
  if (sfd == -1) {
    LOG_ERR("pty_fork: Cannot open slave terminal device.");
    exit(EXIT_FAILURE);
  }

  // Set terminal and window size attributes
  if (set_term_attrs(sfd, sl_termios, sl_winsize) == -1) {
    exit(EXIT_FAILURE);
  }

  // Dupe stdio file descriptors
  if (dup2(sfd, STDIN_FILENO) != STDIN_FILENO) {
    LOG_ERR("pty_fork: Cannot dupe stdin.");
    exit(EXIT_FAILURE);
  }
  if (dup2(sfd, STDOUT_FILENO) != STDOUT_FILENO) {
    LOG_ERR("pty_fork: Cannot dupe stout.");
    exit(EXIT_FAILURE);
  }
  if (dup2(sfd, STDERR_FILENO) != STDERR_FILENO) {
    LOG_ERR("pty_fork: Cannot dupe sterr.");
    exit(EXIT_FAILURE);
  }

  if (sfd > STDERR_FILENO) {
    close(sfd);
  }

  return child_id;
}

void spawn_subproc(struct application *app) {

  // Get access to the pty device, fork a child that spawns a shell, and
  // return as the parent.

  struct termios termios_init;
  if (tcgetattr(STDIN_FILENO, &termios_init) == -1) {
    LOG_ERR("Cannot read original terminal settings.");
    abort();
  }

  struct winsize sl_winsize = {
      .ws_row = app->ibuf.nrows,    //
      .ws_col = app->ibuf.ncols,    //
      .ws_xpixel = app->win_width,  //
      .ws_ypixel = app->win_height, //
  };

  app->sln_len = MAX_SL_NAME_LEN;
  app->child_pid = pty_fork(&app->mfd, app->sl_name, app->sln_len,
                            &termios_init, &sl_winsize);
  if (app->child_pid == -1) {
    LOG_ERR("Cannot spawn shell.");
    abort();
  }

  // Spawn a subprocess
  if (app->child_pid == 0) {
    execlp(app->prog, app->prog, (char *)NULL);
    abort();
  }

  // NOTE: Only parent returns from this function
  LOG_INFO("Subprocess spawned successfully.");
}

static int conf_font_no = 0;
static inline void config_add_font(struct config *conf, int size, char *path) {
  conf->font_sizes[conf_font_no] = size;
  conf->font_paths[conf_font_no] = path;
  conf->font_sizes[conf_font_no + 1] = 0;
  conf->font_paths[conf_font_no + 1] = NULL;
  conf_font_no++;
}

int main(const int argc, const char *argv[]) {

  // Handle CLI arguments
  print_args(argc, argv);

  struct config conf = {
      .horizontal_resolution = 1920,
      .vertical_resolution = 1080,
      .cursor_blink_duration = 750,
      .program_path = "/bin/sh",
  };
  config_add_font(&conf, 20, "/usr/share/fonts/TTF/JetBrainsMono-Regular.ttf");
  config_add_font(&conf, 20, "/usr/share/fonts/TTF/Roboto-Regular.ttf");

  struct application app;
  application_init(&app, &conf);

  // Gain access to the pty pair
  spawn_subproc(&app);

  // Set non-blocking IO on master device
  int flags = fcntl(app.mfd, F_GETFL);
  fcntl(app.mfd, F_SETFL, flags | O_NONBLOCK);

  // Run main loop
  application_run_main(&app);

  application_free(&app);

  exit(EXIT_SUCCESS);
}
