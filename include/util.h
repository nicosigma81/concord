#ifndef UTIL_H
#define UTIL_H

#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <termios.h>

void *malloc_chk(size_t n);

int master_pty_open(char *sl_name, size_t sn_size);
int set_term_attrs(const int sfd, const struct termios *sl_termios,
                   const struct winsize *sl_winsize);
pid_t pty_fork(int *ms_fd, char *sl_name, size_t sn_size,
               const struct termios *sl_termios,
               const struct winsize *sl_winsize);

#endif
