#ifndef __APP_CFG_H__
#define __APP_CFG_H__

#include <stdint.h>

#define ROLE_NODE       1
#define ROLE_GATEWAY    2

#ifndef APP_ROLE
#define APP_ROLE        ROLE_NODE
#endif

#ifndef NODE_ID
#define NODE_ID         1
#endif

#define SAMPLE_PERIOD_MS        200     /* 电流电压采样周期 */
#define TEMP_PERIOD_MS          2000    /* 温度采样周期 */
#define REPORT_PERIOD_MS        1000    /* 上报周期 */
#define MODBUS_POLL_MS          1       /* Modbus 轮询间隔 */

#define BAT_CELL_SERIES         16      /* 16 串电池 */
#define BAT_CAPACITY_AH         50.0f   /* 额定容量 Ah */

#define TH_VOLT_LOW             46.0f
#define TH_VOLT_HIGH            50.5f
#define TH_CURR_HIGH            5.0f
#define TH_TEMP_HIGH            60.0f
#define TH_TEMP_LOW             (-10.0f)

/* 告警去抖次数 */
#define ALARM_DEBOUNCE_CNT      3

#define AL_BIT_TEMP_HIGH        0x01u
#define AL_BIT_HUM_HIGH         0x02u
#define AL_BIT_VOLT_LOW         0x04u
#define AL_BIT_VOLT_HIGH        0x08u
#define AL_BIT_CURR_HIGH        0x10u
#define AL_BIT_SMOKE_HIGH       0x20u
#define AL_BIT_TEMP_LOW         0x40u

#define LORA_FRAME_LEN          15      /* 帧长 */

/* 采样数据 */
typedef struct
{
    uint8_t  node_id;
    uint16_t volt_100;      /* 电压 x100 */
    int16_t  curr_100;      /* 电流 *100，正=充电 负=放电 */
    int16_t  temp_10;       /* 温度 *10 */
    uint16_t soc_10;        /* SOC  *10 */
    uint16_t soh_10;        /* SOH  *10 */
    uint16_t alarm;         /* 告警位 */
} bat_sample_t;

#endif
