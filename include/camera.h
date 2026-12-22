#ifndef __CAMERA_H__
#define __CAMERA_H__

int  camera_init(void);                     /* 0 成功, -1 失败 */

int  camera_snapshot(const char *reason, char *out_path, int cap);

int  camera_is_ready(void);
unsigned long camera_count(void);
void camera_close(void);

/* 最近抓拍路径 */
const char *camera_last_path(void);

#endif
