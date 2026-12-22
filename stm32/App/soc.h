#ifndef __SOC_H__
#define __SOC_H__

#include <stdint.h>

void  soc_init(float init_soc);
void  soc_integrate(float curr_a, float dt_s);
void  soc_ocv_correct(float pack_volt);

float soc_get(void);
uint16_t soc_get_10(void);

uint16_t soh_get_10(void);

#endif
