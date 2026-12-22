#ifndef __APP_TASKS_H__
#define __APP_TASKS_H__

#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include "app_cfg.h"


extern QueueHandle_t g_q_sample;        /* bat_sample_t */
extern TaskHandle_t  g_task_soc;

/* 采集任务 */
void vBatSampleTask(void *pv);

/* SOC 任务 */
void vSocTask(void *pv);

/* 告警任务 */
void vAlarmTask(void *pv);

/* 节点 LoRa 上报 */
void vLoraReportTask(void *pv);

/* 网关接收 + Modbus 应答 */
void vGatewayTask(void *pv);

uint16_t app_alarm_bits(void);
void     app_set_alarm_bits(uint16_t bits);
int16_t  app_temp_10(void);
void     app_set_temp_10(int16_t t);
uint16_t app_soc_10(void);

/* 打印任务统计 */
void app_print_stats(void);

#endif
