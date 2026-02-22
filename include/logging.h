#ifndef LOGGING_H
#define LOGGING_H

#include <stdio.h>

/* Nice macros to know about
 * __FILE__
 * __LINE__
 * __PRETTY_FUNCTION__
 */

#ifdef LOGGING_ENABLE
#define LOG_MESSAGE(_lvl, _tmpl, ...)                                          \
  log_msg(_lvl, __FILE__, __LINE__, _tmpl, __VA_ARGS__)
#define LOG_DBG(_msg) log_msg(LOG_DEBUG, __FILE__, __LINE__, _msg)
#define LOG_INFO(_msg) log_msg(LOG_INFO, __FILE__, __LINE__, _msg)
#define LOG_WARN(_msg) log_msg(LOG_WARNING, __FILE__, __LINE__, _msg)
#define LOG_ERR(_msg) log_msg(LOG_ERROR, __FILE__, __LINE__, _msg)
#else
#define LOG_MESSAGE(_lvl, _tpml, ...)
#define LOG_DBG(_msg)
#define LOG_INFO(_msg)
#define LOG_WARN(_msg)
#define LOG_ERR(_msg)
#endif

#define LOG_PREFIX_SIZE_MAX 8
typedef enum { LOG_DEBUG, LOG_INFO, LOG_WARNING, LOG_ERROR } LogLevel_t;

void log_set_level(const LogLevel_t lvl);
void log_set_output(const FILE *out);

void log_msg(const LogLevel_t lvl, const char *file, const int lineno,
             const char *msg_template, ...);

#endif
