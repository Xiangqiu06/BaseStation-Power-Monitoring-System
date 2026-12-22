#include "app_tasks.h"
#include "bsp_sx1278.h"
#include "bsp_adc.h"
#include "bsp_uart.h"
#include "bsp_modbus_slave.h"
#include "soc.h"

#include <stdio.h>

enum {
    FRAME_NODE = 0, FRAME_SEQ = 1,
    FRAME_VOLT = 2, FRAME_CURR = 4, FRAME_TEMP = 6,
    FRAME_SOC = 8, FRAME_SOH = 10, FRAME_ALARM = 12,
    FRAME_CRC = LORA_FRAME_LEN - 1
};

static uint8_t crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0x00;

    for (uint8_t i = 0; i < len; i++)
    {
        crc ^= data[i];

        for (uint8_t b = 0; b < 8; b++)
        {
            if (0 != (crc & 0x80))
            {
                crc = (uint8_t)((uint8_t)(crc << 1) ^ 0x31);
            }
            else
            {
                crc = (uint8_t)(crc << 1);
            }
        }
    }

    return crc;
}

#if (APP_ROLE == ROLE_NODE)

static void put_u16_le(uint8_t *dst, uint16_t value)
{
    dst[0] = (uint8_t)value;
    dst[1] = (uint8_t)(value >> 8);
}

static void build_report(uint8_t *frame, uint8_t sequence)
{
    float voltage = bsp_adc_read_bus_volt_v(8);
    float current = bsp_adc_read_current_a(8);

    frame[FRAME_NODE] = NODE_ID;
    frame[FRAME_SEQ] = sequence;
    put_u16_le(frame + FRAME_VOLT, (uint16_t)(voltage * 100.0f + 0.5f));
    put_u16_le(frame + FRAME_CURR, (uint16_t)(int16_t)(current * 100.0f));
    put_u16_le(frame + FRAME_TEMP, (uint16_t)app_temp_10());
    put_u16_le(frame + FRAME_SOC, soc_get_10());
    put_u16_le(frame + FRAME_SOH, soh_get_10());
    put_u16_le(frame + FRAME_ALARM, app_alarm_bits());
    frame[FRAME_CRC] = crc8(frame, FRAME_CRC);
}

void vLoraReportTask(void *pv)
{
    TickType_t last = xTaskGetTickCount();
    uint8_t frame[LORA_FRAME_LEN];
    uint8_t sequence = 0;
    char line[80];
    (void)pv;

    sx1278_init();
    snprintf(line, sizeof(line), "[LORA] node %u init, version=0x%02X\r\n",
             (unsigned)NODE_ID, (unsigned)sx1278_version());
    bsp_uart_puts(UART_DEBUG, line);

    for (;;)
    {
        build_report(frame, sequence++);
        if (sx1278_send(frame, sizeof(frame)) != 0)
        {
            bsp_uart_puts(UART_DEBUG, "[LORA] send timeout\r\n");
        }
        vTaskDelayUntil(&last, pdMS_TO_TICKS(REPORT_PERIOD_MS));
    }
}

#else

#define MAX_NODES 8

enum {
    REG_VOLT, REG_CURR, REG_TEMP, REG_SOC, REG_SOH,
    REG_SMOKE, REG_ALARM, REG_NODE, REG_COUNT
};

static uint16_t g_reg_map[MAX_NODES + 1][REG_COUNT];
static uint32_t g_rx_ok;
static uint32_t g_rx_err;

static uint16_t get_u16_le(const uint8_t *src)
{
    return (uint16_t)(src[0] | (src[1] << 8));
}

static int valid_node(uint8_t node)
{
    return node >= 1 && node <= MAX_NODES;
}

static uint16_t gw_reg_read(uint8_t node, uint16_t reg)
{
    if (!valid_node(node) || reg >= REG_COUNT)
    {
        return 0;
    }
    return g_reg_map[node][reg];
}

static void gw_reg_write(uint8_t node, uint16_t reg, uint16_t value)
{
    if (valid_node(node) && reg == REG_ALARM && value == 0)
    {
        g_reg_map[node][REG_ALARM] = 0;
    }
}

static void receive_report(const uint8_t *frame, int len)
{
    if (len != LORA_FRAME_LEN || !valid_node(frame[FRAME_NODE]) ||
        crc8(frame, FRAME_CRC) != frame[FRAME_CRC])
    {
        g_rx_err++;
        return;
    }

    uint8_t node = frame[FRAME_NODE];
    uint16_t *reg = g_reg_map[node];
    reg[REG_VOLT]  = get_u16_le(frame + FRAME_VOLT);
    reg[REG_CURR]  = get_u16_le(frame + FRAME_CURR);
    reg[REG_TEMP]  = get_u16_le(frame + FRAME_TEMP);
    reg[REG_SOC]   = get_u16_le(frame + FRAME_SOC);
    reg[REG_SOH]   = get_u16_le(frame + FRAME_SOH);
    reg[REG_SMOKE] = 0;
    reg[REG_ALARM] = get_u16_le(frame + FRAME_ALARM);
    reg[REG_NODE]  = node;

    if (++g_rx_ok % 30 == 0)
    {
        char line[112];
        snprintf(line, sizeof(line),
                 "[GW] rx %lu err=%lu rssi=%d node%u V=%.2f I=%.2f soc=%.1f\r\n",
                 (unsigned long)g_rx_ok, (unsigned long)g_rx_err,
                 sx1278_last_rssi(), (unsigned)node, reg[REG_VOLT] / 100.0,
                 (int16_t)reg[REG_CURR] / 100.0, reg[REG_SOC] / 10.0);
        bsp_uart_puts(UART_DEBUG, line);
    }
}

void vGatewayTask(void *pv)
{
    uint8_t frame[32];
    (void)pv;

    sx1278_init();
    modbus_slave_init(gw_reg_read, gw_reg_write);
    bsp_uart_puts(UART_DEBUG, "[GW] ready: LoRa + Modbus RTU slave\r\n");

    for (;;)
    {
        int len = sx1278_recv(frame, sizeof(frame), 50);
        if (len > 0)
        {
            receive_report(frame, len);
        }
        modbus_slave_poll();
        vTaskDelay(pdMS_TO_TICKS(MODBUS_POLL_MS));
    }
}

#endif
