#ifndef __BSP_SX1278_H__
#define __BSP_SX1278_H__

#include <stdint.h>

#define LORA_SF         9       /* 扩频因子 SF9 */
#define LORA_BW         125     /* 带宽 kHz */
#define LORA_PREAMBLE   8

void sx1278_init(void);
void sx1278_set_freq(uint32_t hz);

/* 发送, 0 成功 */
int  sx1278_send(const uint8_t *data, uint8_t len);

/* 接收, 返回字节数 */
int  sx1278_recv(uint8_t *data, uint8_t cap, int timeout_ms);

/* RSSI */
int  sx1278_last_rssi(void);

/* 读版本号, 0x12 正常 */
uint8_t sx1278_version(void);

/* 休眠 */
void sx1278_sleep(void);

#endif
