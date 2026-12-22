#include "alarm.h"
#include "config.h"
#include "logger.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define MAX_SLAVE_ID 247

static void append_flag(char *buf, int cap, const char *item)
{
    size_t n = strlen(buf);

    if (n >= (size_t)cap - 1)
    {
        return;
    }

    if (0 != n)
    {
        snprintf(buf + n, (size_t)cap - n, "|");
        n = strlen(buf);
    }

    snprintf(buf + n, (size_t)cap - n, "%s", item);
}

int alarm_text(unsigned int flags, char *buf, int cap)
{
    if (NULL == buf || cap <= 0)
    {
        return -1;
    }

    buf[0] = '\0';

    if (ALARM_NONE == flags)
    {
        snprintf(buf, (size_t)cap, "正常");
        return 0;
    }

    if (0 != (flags & ALARM_TEMP_HIGH))  { append_flag(buf, cap, "温度过高"); }
    if (0 != (flags & ALARM_TEMP_LOW))   { append_flag(buf, cap, "温度过低"); }
    if (0 != (flags & ALARM_HUM_HIGH))   { append_flag(buf, cap, "湿度过高"); }
    if (0 != (flags & ALARM_VOLT_LOW))   { append_flag(buf, cap, "电压偏低"); }
    if (0 != (flags & ALARM_VOLT_HIGH))  { append_flag(buf, cap, "电压偏高"); }
    if (0 != (flags & ALARM_CURR_HIGH))  { append_flag(buf, cap, "电流过大"); }
    if (0 != (flags & ALARM_SMOKE_HIGH)) { append_flag(buf, cap, "烟雾报警"); }

    return 0;
}

const char *alarm_level_name(int level)
{
    switch (level)
    {
        case ALARM_LEVEL_NORMAL: return "正常";
        case ALARM_LEVEL_WARN:   return "警告";
        case ALARM_LEVEL_CRIT:   return "严重";
        default:                 return "未知";
    }
}

static unsigned int check_limits(const struct msgdata *sample)
{
    unsigned int flags = ALARM_NONE;
    if (sample->temp > (float)g_cfg.temp_max)     flags |= ALARM_TEMP_HIGH;
    if (sample->hum > (float)g_cfg.hum_max)       flags |= ALARM_HUM_HIGH;
    if (sample->v < (float)g_cfg.volt_min)        flags |= ALARM_VOLT_LOW;
    if (sample->v > (float)g_cfg.volt_max)        flags |= ALARM_VOLT_HIGH;
    if (fabsf(sample->a) > (float)g_cfg.curr_max) flags |= ALARM_CURR_HIGH;
    if (sample->smoke > (float)g_cfg.smoke_max)   flags |= ALARM_SMOKE_HIGH;
    return flags;
}

static int alarm_level(unsigned int flags)
{
    if (flags & (ALARM_VOLT_LOW | ALARM_VOLT_HIGH | ALARM_SMOKE_HIGH))
    {
        return ALARM_LEVEL_CRIT;
    }
    return flags == ALARM_NONE ? ALARM_LEVEL_NORMAL : ALARM_LEVEL_WARN;
}

static void log_alarm_change(const struct msgdata *sample)
{
    static unsigned int previous[MAX_SLAVE_ID + 1];
    int id = sample->bat_id;
    char text[128];

    if (id < 0 || id > MAX_SLAVE_ID || previous[id] == sample->alarm)
    {
        return;
    }

    if (sample->alarm == ALARM_NONE)
    {
        LOG_INFO("[告警解除] 组%d 恢复正常（上一次是 %s）",
                 id, alarm_level_name(alarm_level(previous[id])));
    }
    else
    {
        alarm_text(sample->alarm, text, sizeof(text));
        int severity = sample->level == ALARM_LEVEL_CRIT ? LOG_LVL_ERROR : LOG_LVL_WARN;
        logger_write(severity, __FILE__, __LINE__,
                     "[%s] 组%d %s T=%.1f H=%.1f V=%.2f I=%.2f S=%.0f",
                     alarm_level_name(sample->level), id, text, sample->temp,
                     sample->hum, sample->v, sample->a, sample->smoke);
    }
    previous[id] = sample->alarm;
}

int alarm_check(struct msgdata *sample)
{
    if (sample == NULL)
    {
        return ALARM_NONE;
    }

    sample->alarm |= check_limits(sample);
    sample->level = alarm_level(sample->alarm);
    log_alarm_change(sample);
    return (int)sample->alarm;
}
