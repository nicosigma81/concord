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
  LogMessage(_lvl, __FILE__, __LINE__, _tmpl, __VA_ARGS__)
#define LOG_DBG(_msg) LogMessage(LOG_LEVEL_DEBUG, __FILE__, __LINE__, _msg)
#define LOG_INFO(_msg) LogMessage(LOG_LEVEL_INFO, __FILE__, __LINE__, _msg)
#define LOG_WARN(_msg) LogMessage(LOG_LEVEL_WARNING, __FILE__, __LINE__, _msg)
#define LOG_ERR(_msg) LogMessage(LOG_LEVEL_ERROR, __FILE__, __LINE__, _msg)
#else
#define LOG_MESSAGE(_lvl, _tpml, ...)
#define LOG_DBG(_msg)
#define LOG_INFO(_msg)
#define LOG_WARN(_msg)
#define LOG_ERR(_msg)
#endif

#define LOG_PREFIX_SIZE_MAX 8
typedef enum {
  LOG_LEVEL_DEBUG,
  LOG_LEVEL_INFO,
  LOG_LEVEL_WARNING,
  LOG_LEVEL_ERROR,
} LogLevel_t;

void LogSetLevel(const LogLevel_t lvl);
void LogSetOutput(const FILE *out);

void LogMessage(const LogLevel_t lvl, const char *file, const int lineno,
                const char *msg_template, ...);

#endif
