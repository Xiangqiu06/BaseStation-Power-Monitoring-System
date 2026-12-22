#ifndef __UPLOADER_H__
#define __UPLOADER_H__

#include "linkqueue.h"

#define UPLOAD_OFFLINE_MAX      256

/* 连接超时 s */
#define UPLOAD_CONNECT_TO_S     3

int  uploader_init(void);

/* 是否已连接 */
int  uploader_connected(void);

int  uploader_send(const struct msgdata *m);

/* 补发离线数据, 返回条数 */
int  uploader_flush_offline(void);

int           uploader_offline_count(void);
unsigned long uploader_sent_count(void);
unsigned long uploader_fail_count(void);

/* 断开连接 */
void uploader_close(void);

#endif
