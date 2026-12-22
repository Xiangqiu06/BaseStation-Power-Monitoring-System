#include "data_source.h"
#include "protocol.h"
#include "serial_port.h"
#include "modbus.h"
#include "config.h"
#include "logger.h"
#include "mailbox.h"          /* g_running */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include <unistd.h>

#define SIM_CYCLE_TICKS     300      /* 一个工况周期 300 拍 */
#define SIM_OUTAGE_START    240      /* 240 拍开始断电 */
#define SIM_OUTAGE_END      300

#define SRC_MODE_SIM        0
#define SRC_MODE_FRAME      1
#define SRC_MODE_MODBUS     2

static unsigned char       g_rx_buf[128];
static int                 g_rx_pos;
static int                 g_rx_len;
static int                 g_inited  = 0;
static int                 g_mode    = SRC_MODE_SIM;
static int                 g_fd      = -1;
static unsigned int        g_tick    = 0;
static struct frame_parser g_parser;
static unsigned long       g_err_cnt = 0;

int data_source_is_sim(void)
{
    return (SRC_MODE_SIM == g_mode) ? 1 : 0;
}

unsigned long data_source_err_count(void)
{
    if (SRC_MODE_MODBUS == g_mode)
    {
        return modbus_err_count();
    }

    return g_err_cnt;
}

static void sim_generate(struct msgdata *m)
{
    unsigned int t      = g_tick % SIM_CYCLE_TICKS;
    int          outage = (t >= SIM_OUTAGE_START && t < SIM_OUTAGE_END) ? 1 : 0;
    double       phase;

    g_tick++;
    phase = (double)t;

    if (outage)
    {
        double ratio = (double)(t - SIM_OUTAGE_START) /
                       (double)(SIM_OUTAGE_END - SIM_OUTAGE_START);

        m->v   = (float)(48.45 - 1.25 * ratio);
        m->a   = (float)(2.05 + 2.15 * ratio);
        m->soc = (float)(92.0 - 6.0 * ratio);
    }
    else
    {
        m->v   = (float)(48.50 + 0.18 * sin(phase / 11.0));
        m->a   = (float)(2.00 + 0.25 * sin(phase / 7.0));
        m->soc = (float)(92.0 + 4.0 * (phase / (double)SIM_OUTAGE_START));
    }

    m->temp  = (float)(24.0 + 6.0 * sin(phase / 43.0) + (m->a - 2.0) * 4.0);
    m->hum   = (float)(46.0 + 14.0 * sin(phase / 71.0));
    m->smoke = (float)(30 + 20.0 * sin(phase / 5.0));
    m->soh   = 97.5f;

    if (0 == (g_tick % 97))
    {
        m->smoke = 420.0f;              /* 偶尔模拟烟雾 */
    }

    m->id     = g_cfg.dev_id;
    m->bat_id = 1;
    m->alarm  = 0;
    m->level  = 0;
}

static void wait_sample(int ms)
{
    int left = ms;

    while (left > 0 && g_running)
    {
        int step = (left > 100) ? 100 : left;

        usleep((useconds_t)step * 1000u);
        left -= step;
    }
}

static int frame_read(struct msgdata *out)
{
    while (g_running)
    {
        if (g_rx_pos >= g_rx_len)
        {
            g_rx_pos = 0;
            g_rx_len = serial_port_read(g_fd, g_rx_buf, sizeof(g_rx_buf), 200);
            if (g_rx_len < 0)
            {
                LOG_ERROR("读串口失败");
                return -1;
            }
            if (g_rx_len == 0)
            {
                continue;
            }
        }

        int result = protocol_feed(&g_parser, g_rx_buf[g_rx_pos++], out);
        if (result == PROTO_ENV)
        {
            out->id = g_cfg.dev_id;
            return 0;
        }
        if (result < 0 && ++g_err_cnt % 50 == 0)
        {
            LOG_WARN("串口收帧异常累计 %lu 次（CRC错 %lu / 长度错 %lu）",
                     g_err_cnt, g_parser.crc_err, g_parser.len_err);
        }
    }
    return -1;
}

static int sim_read(struct msgdata *out)
{
    unsigned char frame[FRAME_MAX_LEN];
    struct msgdata raw = {0};

    wait_sample(g_cfg.sample_period_ms);
    if (!g_running)
    {
        return -1;
    }

    sim_generate(&raw);
    int len = protocol_build_env(&raw, frame, sizeof(frame));
    protocol_parser_init(&g_parser);
    for (int i = 0; i < len; i++)
    {
        if (protocol_feed(&g_parser, frame[i], out) == PROTO_ENV)
        {
            /* AA55 帧没有设备号、组号和电池状态。 */
            out->id = raw.id;
            out->bat_id = raw.bat_id;
            out->soc = raw.soc;
            out->soh = raw.soh;
            return 0;
        }
    }
    LOG_WARN("模拟源出帧失败");
    return -1;
}

int data_source_init(const char *dev, int baud)
{
    g_rx_pos = 0;
    g_rx_len = 0;
    g_tick    = 0;
    g_err_cnt = 0;
    protocol_parser_init(&g_parser);

    if (NULL == dev || '\0' == dev[0] || 0 == strcmp(dev, CONFIG_SIM_TAG))
    {
        g_mode   = SRC_MODE_SIM;
        g_inited = 1;
        LOG_INFO("[data_source] 内置模拟源，每 %d ms 一拍，%d 拍走完一个完整工况",
                 g_cfg.sample_period_ms, (int)SIM_CYCLE_TICKS);
        return 0;
    }

    if (0 == strncmp(dev, "modbus:", 7))
    {
        if (0 != modbus_init(dev, baud, g_cfg.slave_count))
        {
            return -1;
        }

        g_mode   = SRC_MODE_MODBUS;
        g_inited = 1;
        LOG_INFO("[data_source] Modbus RTU 主机模式，轮询 %d 个电池组节点",
                 g_cfg.slave_count);
        return 0;
    }

    g_fd = serial_port_open(dev, baud);
    if (g_fd < 0)
    {
        return -1;
    }

    g_mode   = SRC_MODE_FRAME;
    g_inited = 1;
    LOG_INFO("[data_source] 串口 %s 已打开，%d 8N1，AA55 帧模式", dev, baud);

    return 0;
}

int data_source_read(struct msgdata *out)
{
    if (!g_inited || out == NULL)
    {
        return -1;
    }

    switch (g_mode)
    {
        case SRC_MODE_SIM:
            return sim_read(out);
        case SRC_MODE_FRAME:
            return frame_read(out);
        case SRC_MODE_MODBUS:
        {
            int result = modbus_poll_next(out);
            int slaves = g_cfg.slave_count > 0 ? g_cfg.slave_count : 1;
            wait_sample(g_cfg.sample_period_ms / slaves);
            return result;
        }
        default:
            return -1;
    }
}

void data_source_close(void)
{
    if (SRC_MODE_MODBUS == g_mode)
    {
        modbus_close();
    }
    else if (g_fd >= 0)
    {
        serial_port_close(g_fd);
    }

    g_fd     = -1;
    g_inited = 0;

    LOG_INFO("[data_source] 已关闭，累计收帧错误 %lu 次", data_source_err_count());
}
