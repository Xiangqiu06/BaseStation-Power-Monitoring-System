#ifndef __BSP_DS18B20_H__
#define __BSP_DS18B20_H__

#include <stdint.h>

void  bsp_ds18b20_init(void);

/* 触发转换 */
void  bsp_ds18b20_start_convert(void);

int   bsp_ds18b20_read(float *temp_c);

int   bsp_ds18b20_read_blocking(float *temp_c);

/* 微秒延时 */
void  bsp_delay_us(uint32_t us);

#endif
