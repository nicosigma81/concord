#define _XOPEN_SOURCE 600
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include "logging.h"
#include "util.h"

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
