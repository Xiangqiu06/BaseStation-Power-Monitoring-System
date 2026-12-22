#ifndef __LOGGER_H__
#define __LOGGER_H__

/* 日志级别，数字越小越严重 */
enum
{
    LOG_LVL_ERROR = 0,
    LOG_LVL_WARN  = 1,
    LOG_LVL_INFO  = 2,
    LOG_LVL_DEBUG = 3
};

/* NULL 或空串输出到 stdout */
int  logger_init(const char *path, int level);
void logger_close(void);
void logger_set_level(int level);

/* 单文件上限字节, 0 不限 */
void logger_set_max_size(long bytes);

void logger_write(int level, const char *file, int line, const char *fmt, ...);

#define LOG_ERROR(...)  logger_write(LOG_LVL_ERROR, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_WARN(...)   logger_write(LOG_LVL_WARN,  __FILE__, __LINE__, __VA_ARGS__)
#define LOG_INFO(...)   logger_write(LOG_LVL_INFO,  __FILE__, __LINE__, __VA_ARGS__)
#define LOG_DEBUG(...)  logger_write(LOG_LVL_DEBUG, __FILE__, __LINE__, __VA_ARGS__)

#endif
