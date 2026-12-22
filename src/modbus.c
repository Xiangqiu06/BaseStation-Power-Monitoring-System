#include "modbus.h"
#include "serial_port.h"
#include "config.h"
#include "logger.h"

#include <stdint.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

#define MB_TIMEOUT_MS       1000    /* 应答超时 ms */
#define MB_REPLY_LEN        (5 + 2 * MODBUS_REG_COUNT)

static int            g_fd        = -1;
static int            g_slave_cnt = 0;
static int            g_cur_slave = 1;
static unsigned long  g_ok_cnt    = 0;
static unsigned long  g_err_cnt   = 0;

unsigned long modbus_ok_count(void)
{
    return g_ok_cnt;
}

unsigned long modbus_err_count(void)
{
    return g_err_cnt;
}

unsigned short modbus_crc16(const unsigned char *buf, int len)
{
    unsigned short crc = 0xFFFF;
    int            i;
    int            b;

    if (NULL == buf || len <= 0)
    {
        return 0;
    }

    for (i = 0; i < len; i++)
    {
        crc ^= (unsigned short)buf[i];
        for (b = 0; b < 8; b++)
        {
            if (0 != (crc & 0x0001))
            {
                crc = (unsigned short)((crc >> 1) ^ 0xA001);
            }
            else
            {
                crc = (unsigned short)(crc >> 1);
            }
        }
    }

    return crc;
}

int modbus_init(const char *dev, int baud, int slaves)
{
    if (NULL == dev || '\0' == dev[0])
    {
        LOG_ERROR("[modbus] 没配串口设备");
        return -1;
    }

    if (strncmp(dev, "modbus:", 7) == 0)
    {
        dev += 7;
    }

    if (slaves < 1)
    {
        slaves = 1;
    }
    if (slaves > 247)
    {
        slaves = 247;
    }

    g_fd = serial_port_open(dev, baud);
    if (g_fd < 0)
    {
        return -1;
    }

    g_slave_cnt = slaves;
    g_cur_slave = 1;
    g_ok_cnt    = 0;
    g_err_cnt   = 0;

    LOG_INFO("[modbus] 主机就绪 %s %d 8N1，从机 1~%d，每轮读 %d 个寄存器",
             dev, baud, slaves, MODBUS_REG_COUNT);

    return 0;
}

void modbus_close(void)
{
    if (g_fd >= 0)
    {
        serial_port_close(g_fd);
        g_fd = -1;
    }

    LOG_INFO("[modbus] 已关闭，成功 %lu 次，失败 %lu 次", g_ok_cnt, g_err_cnt);
}

static int mb_recv(unsigned char *buf, int want, int timeout_ms)
{
    struct timeval t0;
    int            got = 0;

    gettimeofday(&t0, NULL);

    while (got < want)
    {
        struct timeval cur;
        int            elapsed;
        int            remain;
        int            n;

        gettimeofday(&cur, NULL);
        elapsed = (int)((cur.tv_sec - t0.tv_sec) * 1000 +
                        (cur.tv_usec - t0.tv_usec) / 1000);
        remain = timeout_ms - elapsed;

        if (remain <= 0)
        {
            break;
        }
        if (remain > 100)
        {
            remain = 100;               /* 分片等待 */
        }

        n = serial_port_read(g_fd, buf + got, want - got, remain);
        if (n < 0)
        {
            return -1;
        }
        if (n > 0)
        {
            got += n;
        }
    }

    return got;
}

static int request_registers(uint8_t slave)
{
    uint8_t request[8] = {slave, 0x03, 0, 0, 0, MODBUS_REG_COUNT};
    uint16_t crc = modbus_crc16(request, 6);
    request[6] = (uint8_t)crc;
    request[7] = (uint8_t)(crc >> 8);

    serial_port_flush(g_fd);
    return serial_port_write(g_fd, request, sizeof(request));
}

static int read_registers(uint8_t slave, uint16_t *reg)
{
    uint8_t reply[MB_REPLY_LEN];
    int len = mb_recv(reply, sizeof(reply), MB_TIMEOUT_MS);

    if (len != MB_REPLY_LEN)
    {
        LOG_WARN("[modbus] 从机 %u 应答长度异常: %d", slave, len);
        if (len >= 5 && (reply[1] & 0x80))
        {
            LOG_WARN("[modbus] 从机 %u 返回异常码 0x%02X", slave, reply[2]);
        }
        return -1;
    }
    if (reply[0] != slave || reply[1] != 0x03 || reply[2] != MODBUS_REG_COUNT * 2)
    {
        LOG_WARN("[modbus] 从机 %u 应答头错误", slave);
        return -1;
    }

    uint16_t crc = modbus_crc16(reply, len - 2);
    if (reply[len - 2] != (uint8_t)crc || reply[len - 1] != (uint8_t)(crc >> 8))
    {
        LOG_WARN("[modbus] 从机 %u CRC 校验失败", slave);
        return -1;
    }

    for (int i = 0; i < MODBUS_REG_COUNT; i++)
    {
        const uint8_t *data = reply + 3 + 2 * i;
        reg[i] = (uint16_t)((data[0] << 8) | data[1]);
    }
    return 0;
}

static void decode_sample(const uint16_t *reg, int slave, struct msgdata *out)
{
    time_t now = time(NULL);
    int node = reg[MB_REG_NODE];

    memset(out, 0, sizeof(*out));
    out->id     = g_cfg.dev_id;
    out->bat_id = (node >= 1 && node <= 247) ? node : slave;
    out->v      = reg[MB_REG_VOLT] / 100.0f;
    out->a      = (int16_t)reg[MB_REG_CURR] / 100.0f;
    out->temp   = (int16_t)reg[MB_REG_TEMP] / 10.0f;
    out->soc    = reg[MB_REG_SOC] / 10.0f;
    out->soh    = reg[MB_REG_SOH] / 10.0f;
    out->smoke  = reg[MB_REG_SMOKE];
    out->alarm  = reg[MB_REG_ALARM];
    localtime_r(&now, &out->tim);
}

int modbus_read_slave(int slave, struct msgdata *out)
{
    uint16_t reg[MODBUS_REG_COUNT];

    if (g_fd < 0 || out == NULL || slave < 1 || slave > 247)
    {
        return -1;
    }
    if (request_registers(slave) != 0)
    {
        g_err_cnt++;
        LOG_WARN("[modbus] 写串口失败（从机 %d）", slave);
        return -1;
    }
    if (read_registers(slave, reg) != 0)
    {
        g_err_cnt++;
        return -1;
    }

    decode_sample(reg, slave, out);
    g_ok_cnt++;
    return 0;
}

int modbus_poll_next(struct msgdata *out)
{
    int slave = g_cur_slave;
    g_cur_slave = slave == g_slave_cnt ? 1 : slave + 1;
    return modbus_read_slave(slave, out);
}
