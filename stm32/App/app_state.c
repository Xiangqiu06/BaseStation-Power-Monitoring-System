#include "app_tasks.h"
#include "soc.h"

static volatile uint16_t g_alarm_bits = 0;
static volatile int16_t  g_temp_10    = 250;    /* 初始 25.0C */

uint16_t app_alarm_bits(void)
{
    return g_alarm_bits;
}

void app_set_alarm_bits(uint16_t bits)
{
    g_alarm_bits = bits;
}

int16_t app_temp_10(void)
{
    return g_temp_10;
}

void app_set_temp_10(int16_t t)
{
    g_temp_10 = t;
}

uint16_t app_soc_10(void)
{
    return soc_get_10();
}
