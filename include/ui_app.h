#ifndef __UI_APP_H__
#define __UI_APP_H__

#include <stdint.h>

uint32_t custom_tick_get(void);

/* 界面线程入口 */
void *ui_app_thread(void *arg);

/* 界面是否可用 */
int   ui_app_ready(void);

#endif
