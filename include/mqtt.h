#ifndef __MQTT_H__
#define __MQTT_H__

#include "linkqueue.h"

#define MQTT_PKT_MAX    512     /* 报文最大长度 */

int  mqtt_init(void);                       /* 0 成功 -1 失败 */
int  mqtt_connected(void);

/* 发一条数据 */
int  mqtt_publish(const struct msgdata *m);

/* 发原始文本到指定主题 */
int  mqtt_publish_raw(const char *topic, const char *payload, int qos);

/* 周期调用, 收下行发心跳 */
void mqtt_poll(void);

void mqtt_close(void);

unsigned long mqtt_pub_count(void);
unsigned long mqtt_fail_count(void);
int           mqtt_reconnect_count(void);

#endif
