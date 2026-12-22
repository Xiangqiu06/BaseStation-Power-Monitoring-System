#ifndef __ALARM_H__
#define __ALARM_H__

#include "linkqueue.h"

#define ALARM_NONE          0x00u
#define ALARM_TEMP_HIGH     0x01u   /* 温度过高 */
#define ALARM_HUM_HIGH      0x02u   /* 湿度高 */
#define ALARM_VOLT_LOW      0x04u   /* 电压低 */
#define ALARM_VOLT_HIGH     0x08u   /* 电压高 */
#define ALARM_CURR_HIGH     0x10u   /* 电流过大 */
#define ALARM_SMOKE_HIGH    0x20u   /* 烟雾 */
#define ALARM_TEMP_LOW      0x40u   /* 温度过低 */

#define ALARM_LEVEL_NORMAL  0
#define ALARM_LEVEL_WARN    1
#define ALARM_LEVEL_CRIT    2

int alarm_check(struct msgdata *m);

int alarm_text(unsigned int flags, char *buf, int cap);

/* 告警等级 */
const char *alarm_level_name(int level);

#endif
