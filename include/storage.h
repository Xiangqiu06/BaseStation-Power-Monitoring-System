#ifndef __STORAGE_H__
#define __STORAGE_H__

#include "linkqueue.h"

#define DB_PATH_DEFAULT "sensor.db"

int  storage_init(const char *path);

/* 写一条记录 */
int  storage_insert(const struct msgdata *m);

int  storage_insert_alarm(const struct msgdata *m, const char *text);

/* 当前记录数 */
int  storage_count(void);

int  storage_query_recent(struct msgdata *out, int max);

int  storage_export_csv(const char *csv_path, const char *from_ts, const char *to_ts);

int  storage_cleanup(int retain_days);

void storage_close(void);

#endif
