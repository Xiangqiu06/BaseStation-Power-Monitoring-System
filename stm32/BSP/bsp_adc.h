#ifndef __BSP_ADC_H__
#define __BSP_ADC_H__

#include <stdint.h>

/* 硬件参数 */
#define ADC_VREF_MV         3300.0f
#define ADC_FULL_SCALE      4095.0f
#define ACS712_SENS_MV_A    66.0f     /* ACS712-30A：66mV/A */
#define ACS712_ZERO_MV      2500.0f   /* 零点 VCC/2 */
#define VOLT_DIV_RATIO      11.0f     /* 分压比 (100k+10k)/10k */

void     bsp_adc_init(void);

void     bsp_adc_calibrate_zero(void);
void     bsp_adc_set_zero_mv(float mv);

/* 读取电流电压 */
float    bsp_adc_read_current_a(uint8_t samples);
float    bsp_adc_read_bus_volt_v(uint8_t samples);

/* 读原始值 */
uint16_t bsp_adc_raw_current(void);
uint16_t bsp_adc_raw_volt(void);

#endif
