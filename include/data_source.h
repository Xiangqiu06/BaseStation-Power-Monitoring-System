#ifndef __DATA_SOURCE_H__
#define __DATA_SOURCE_H__

#include "linkqueue.h"

/* 默认采集周期 */
#define DATA_SOURCE_PERIOD_MS  1000

extern int  data_source_init(const char *dev, int baud);

extern int  data_source_read(struct msgdata *out);

/* 关闭数据源 */
extern void data_source_close(void);

/* 1 模拟源 0 串口 */
extern int  data_source_is_sim(void);

/* 收帧错误计数 */
extern unsigned long data_source_err_count(void);

#endif
