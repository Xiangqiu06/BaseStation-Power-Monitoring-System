#include "app_tasks.h"
#include "bsp_adc.h"
#include "bsp_ds18b20.h"
#include "bsp_uart.h"
#include "soc.h"

#include <math.h>
#include <stdio.h>

QueueHandle_t g_q_sample = NULL;
TaskHandle_t  g_task_soc = NULL;

static void update_temperature(TickType_t now)
{
    static TickType_t started;
    static int converting;
    float temp_c;

    if (!converting && (started == 0 || now - started >= pdMS_TO_TICKS(TEMP_PERIOD_MS)))
    {
        bsp_ds18b20_start_convert();
        started = now;
        converting = 1;
    }
    else if (converting && now - started >= pdMS_TO_TICKS(750))
    {
        if (bsp_ds18b20_read(&temp_c) == 0)
        {
            app_set_temp_10((int16_t)(temp_c * 10.0f));
        }
        converting = 0;
    }
}

void vBatSampleTask(void *pv)
{
    (void)pv;

    /* 标定时需要确保电池没有充放电。 */
    bsp_adc_calibrate_zero();

    TickType_t last_wake = xTaskGetTickCount();

    for (;;)
    {
        update_temperature(xTaskGetTickCount());

        bat_sample_t sample = {
            .node_id  = NODE_ID,
            .volt_100 = (uint16_t)(bsp_adc_read_bus_volt_v(16) * 100.0f + 0.5f),
            .curr_100 = (int16_t)(bsp_adc_read_current_a(16) * 100.0f),
            .temp_10  = app_temp_10(),
            .soc_10   = app_soc_10(),
            .soh_10   = soh_get_10(),
            .alarm    = app_alarm_bits()
        };

        (void)xQueueSend(g_q_sample, &sample, 0);
        if (g_task_soc != NULL)
        {
            xTaskNotifyGive(g_task_soc);
        }
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
    }
}

void vSocTask(void *pv)
{
    TickType_t last = xTaskGetTickCount();
    (void)pv;

    for (;;)
    {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));

        TickType_t now = xTaskGetTickCount();
        float seconds = (float)(now - last) / configTICK_RATE_HZ;
        last = now;

        if (seconds <= 0.0f || seconds > 5.0f)
        {
            continue;
        }

        float current = bsp_adc_read_current_a(4);
        soc_integrate(current, seconds);
        if (fabsf(current) < 0.2f)
        {
            soc_ocv_correct(bsp_adc_read_bus_volt_v(8));
        }
    }
}

static uint16_t check_limits(const bat_sample_t *sample)
{
    float voltage = sample->volt_100 / 100.0f;
    float current = sample->curr_100 / 100.0f;
    float temp = sample->temp_10 / 10.0f;
    uint16_t flags = 0;

    if (voltage < TH_VOLT_LOW)        flags |= AL_BIT_VOLT_LOW;
    if (voltage > TH_VOLT_HIGH)       flags |= AL_BIT_VOLT_HIGH;
    if (fabsf(current) > TH_CURR_HIGH) flags |= AL_BIT_CURR_HIGH;
    if (temp > TH_TEMP_HIGH)          flags |= AL_BIT_TEMP_HIGH;
    if (temp < TH_TEMP_LOW)           flags |= AL_BIT_TEMP_LOW;
    return flags;
}

static uint16_t debounce_alarms(uint16_t active, uint16_t measured)
{
    static const uint16_t bits[] = {
        AL_BIT_VOLT_LOW, AL_BIT_VOLT_HIGH, AL_BIT_CURR_HIGH,
        AL_BIT_TEMP_HIGH, AL_BIT_TEMP_LOW
    };
    static uint8_t count[sizeof(bits) / sizeof(bits[0])];

    for (size_t i = 0; i < sizeof(bits) / sizeof(bits[0]); i++)
    {
        uint16_t bit = bits[i];
        if ((active & bit) == (measured & bit))
        {
            count[i] = 0;
        }
        else if (++count[i] >= ALARM_DEBOUNCE_CNT)
        {
            active ^= bit;
            count[i] = 0;
        }
    }
    return active;
}

void vAlarmTask(void *pv)
{
    bat_sample_t sample;
    uint16_t active = 0;
    char line[96];
    (void)pv;

    for (;;)
    {
        if (xQueueReceive(g_q_sample, &sample, portMAX_DELAY) != pdPASS)
        {
            continue;
        }

        uint16_t next = debounce_alarms(active, check_limits(&sample));
        if (next == active)
        {
            continue;
        }

        active = next;
        app_set_alarm_bits(active);
        snprintf(line, sizeof(line),
                 "[ALARM] node=%u bits=0x%02X V=%.2f I=%.2f T=%.1f\r\n",
                 (unsigned)sample.node_id, (unsigned)active,
                 sample.volt_100 / 100.0, sample.curr_100 / 100.0, sample.temp_10 / 10.0);
        bsp_uart_puts(UART_DEBUG, line);
    }
}
