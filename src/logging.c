#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "logging.h"

// TODO: Package into logger struct?
static LogLevel_t _glogLevel = LOG_INFO;
static FILE *_glogOut = NULL;

void log_set_level(const LogLevel_t lvl) { _glogLevel = lvl; }
void log_set_output(const FILE *out) { _glogOut = stderr; }

static inline void log_logerror(const char *msg) {
  fprintf(stderr, "**[LOG ERROR]: %s\n", msg);
}

// TODO: Make log timestamp format configurable
static inline int get_timestamp(char *buf, size_t bufsize) {
  const time_t now = time(NULL);
  struct tm *tp = gmtime(&now);
  int len = strftime(buf, bufsize, "%F %T", tp);
  if (len == 0 && buf[0] != '\0') {
    return 0;
  }
  return 1;
}

static inline void get_prefix(LogLevel_t lvl, char buf[LOG_PREFIX_SIZE_MAX]) {

  char *prefix_str;
  switch (lvl) {
  case LOG_DEBUG:
    prefix_str = "DEBUG";
    break;
  case LOG_INFO:
    prefix_str = "INFO";
    break;
  case LOG_WARNING:
    prefix_str = "WARNING";
    break;
  case LOG_ERROR:
    prefix_str = "ERROR";
    break;
  }
  memcpy(buf, prefix_str, strlen(prefix_str) + 1);
}

void log_msg(const LogLevel_t lvl, const char *file, const int lineno,
             const char *msg_template, ...) {

  if (_glogOut == NULL) {
    log_logerror("No output stream set. Cannot log anything.");
    return;
  }

  const size_t timestamp_size = 200;
  char timestamp[timestamp_size];
  if (!get_timestamp(timestamp, timestamp_size)) {
    log_logerror("Cannot get timestamp.");
    return;
  }

  char prefix[LOG_PREFIX_SIZE_MAX];
  get_prefix(lvl, prefix);

  va_list ap;
  va_start(ap, msg_template);
  char *msg;
  if (vasprintf(&msg, msg_template, ap) < 0) {
    log_logerror("Cannot format log message.");
    return;
  }
  va_end(ap);

  int last_path_sep = 0;
  for (int i = 0; i < strlen(file); i++) {
    if (file[i] == '/') {
      last_path_sep = i;
    }
  }
  const char *filename = &file[last_path_sep + 1];

  if (lvl >= _glogLevel) {
    fprintf(_glogOut, "%s [%s - %s:%d]: %s", timestamp, prefix, filename,
            lineno, msg);
    fprintf(_glogOut, "\n");
  }
}
