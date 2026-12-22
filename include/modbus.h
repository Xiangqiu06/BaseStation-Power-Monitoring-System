#ifndef __MODBUS_H__
#define __MODBUS_H__

#include "linkqueue.h"

#define MODBUS_REG_COUNT    8       /* 一次读 8 个寄存器 */

/* 寄存器地址 */
#define MB_REG_VOLT     0       /* 组电压   0.01 V   */
#define MB_REG_CURR     1       /* 组电流   0.01 A   */
#define MB_REG_TEMP     2       /* 温度     0.1 ℃    */
#define MB_REG_SOC      3       /* SOC      0.1 %    */
#define MB_REG_SOH      4       /* SOH      0.1 %    */
#define MB_REG_SMOKE    5       /* 烟雾     ppm      */
#define MB_REG_ALARM    6       /* 告警位            */
#define MB_REG_NODE     7       /* 节点号            */

int  modbus_init(const char *dev, int baud, int slaves);

/* 轮询下一从机, 成功返回 0 */
int  modbus_poll_next(struct msgdata *out);

/* 指定从机读一次，成功返回 0 */
int  modbus_read_slave(int slave, struct msgdata *out);

unsigned long modbus_ok_count(void);
unsigned long modbus_err_count(void);

void modbus_close(void);

/* 计算 CRC16 */
unsigned short modbus_crc16(const unsigned char *buf, int len);

#endif
