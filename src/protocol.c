#include "protocol.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define ENV_IDX_TEMP    0
#define ENV_IDX_HUM     2
#define ENV_IDX_VOLT    4
#define ENV_IDX_CURR    6
#define ENV_IDX_SMOKE   8

static void put_u16_le(unsigned char *p, unsigned short v)
{
    p[0] = (unsigned char)(v & 0xFF);
    p[1] = (unsigned char)((v >> 8) & 0xFF);
}

static unsigned short get_u16_le(const unsigned char *p)
{
    return (unsigned short)((unsigned short)p[0] | ((unsigned short)p[1] << 8));
}

static long clamp_round(double v, long lo, long hi)
{
    long r;

    if (v >= 0.0)
    {
        r = (long)(v + 0.5);
    }
    else
    {
        r = (long)(v - 0.5);
    }

    if (r < lo)
    {
        r = lo;
    }
    if (r > hi)
    {
        r = hi;
    }

    return r;
}

unsigned char protocol_crc8(const unsigned char *data, int len)
{
    unsigned char crc = 0x00;
    int i;
    int b;

    if (NULL == data || len <= 0)
    {
        return 0x00;
    }

    for (i = 0; i < len; i++)
    {
        crc ^= data[i];
        for (b = 0; b < 8; b++)
        {
            if (0 != (crc & 0x80))
            {
                crc = (unsigned char)((unsigned char)(crc << 1) ^ 0x31);
            }
            else
            {
                crc = (unsigned char)(crc << 1);
            }
        }
    }

    return crc;
}

void protocol_parser_init(struct frame_parser *p)
{
    if (NULL == p)
    {
        return;
    }

    memset(p, 0, sizeof(*p));
}

// 组环境数据帧, 返回帧长, 失败 -1
int protocol_build_env(const struct msgdata *m, unsigned char *buf, int cap)
{
    int           i = 0;
    short         t;
    unsigned short h;
    unsigned short v;
    unsigned short c;
    unsigned short s;

    if (NULL == m || NULL == buf || cap < (ENV_PAYLOAD_LEN + 5))
    {
        return -1;
    }

    /* 四舍五入并限幅 */
    t = (short)clamp_round((double)m->temp * 10.0, -32768, 32767);
    h = (unsigned short)clamp_round((double)m->hum * 10.0, 0, 65535);
    v = (unsigned short)clamp_round((double)m->v * 100.0, 0, 65535);
    c = (unsigned short)clamp_round((double)m->a * 100.0, 0, 65535);
    s = (unsigned short)clamp_round((double)m->smoke, 0, 255);

    buf[i++] = FRAME_HEAD0;
    buf[i++] = FRAME_HEAD1;
    buf[i++] = (unsigned char)ENV_PAYLOAD_LEN;
    buf[i++] = CMD_ENV;

    put_u16_le(&buf[i], (unsigned short)t);
    i += 2;
    put_u16_le(&buf[i], h);
    i += 2;
    put_u16_le(&buf[i], v);
    i += 2;
    put_u16_le(&buf[i], c);
    i += 2;
    buf[i++] = (unsigned char)(s > 255 ? 255 : s);

    /* CRC 范围 */
    buf[i] = protocol_crc8(&buf[2], ENV_PAYLOAD_LEN + 2);
    i++;

    return i;
}

// 组心跳帧
int protocol_build_heart(int dev_id, unsigned char *buf, int cap)
{
    int i = 0;

    if (NULL == buf || cap < 6)
    {
        return -1;
    }

    buf[i++] = FRAME_HEAD0;
    buf[i++] = FRAME_HEAD1;
    buf[i++] = 1;
    buf[i++] = CMD_HEART;
    buf[i++] = (unsigned char)(dev_id & 0xFF);
    buf[i]   = protocol_crc8(&buf[2], 3);
    i++;

    return i;
}

static int protocol_parse_frame(const unsigned char *f, struct msgdata *out)
{
    unsigned char crc;
    unsigned char cmd;
    int           len;
    short         t;
    time_t        now = 0;
    struct tm     tmv;

    len = f[2];
    cmd = f[3];

    crc = protocol_crc8(&f[2], len + 2);
    if (crc != f[len + 4])
    {
        return PROTO_CRC_ERR;
    }

    if (CMD_HEART == cmd)
    {
        return PROTO_HEART;
    }

    if (CMD_ENV != cmd)
    {
        return PROTO_NONE;              /* 别的命令先不处理 */
    }

    if (len != ENV_PAYLOAD_LEN)
    {
        return PROTO_LEN_ERR;
    }

    if (NULL == out)
    {
        return PROTO_NONE;
    }

    t = (short)get_u16_le(&f[4 + ENV_IDX_TEMP]);

    memset(out, 0, sizeof(*out));
    out->temp  = (float)t / 10.0f;
    out->hum   = (float)get_u16_le(&f[4 + ENV_IDX_HUM]) / 10.0f;
    out->v     = (float)get_u16_le(&f[4 + ENV_IDX_VOLT]) / 100.0f;
    out->a     = (float)get_u16_le(&f[4 + ENV_IDX_CURR]) / 100.0f;
    out->smoke = (float)f[4 + ENV_IDX_SMOKE];

    now = time(NULL);
    memset(&tmv, 0, sizeof(tmv));
#if defined(_WIN32)
    {
        struct tm *ptm = localtime(&now);
        if (NULL != ptm)
        {
            tmv = *ptm;
        }
    }
#else
    (void)localtime_r(&now, &tmv);
#endif
    out->tim = tmv;

    return PROTO_ENV;
}

int protocol_feed(struct frame_parser *p, unsigned char byte, struct msgdata *out)
{
    int ret = PROTO_NONE;
    int len = 0;

    if (NULL == p)
    {
        return PROTO_NONE;
    }

    /* 找帧头 */
    if (0 == p->idx)
    {
        if (FRAME_HEAD0 == byte)
        {
            p->buf[0] = byte;
            p->idx    = 1;
        }
        return PROTO_NONE;
    }

    if (1 == p->idx)
    {
        if (FRAME_HEAD1 == byte)
        {
            p->buf[1] = byte;
            p->idx    = 2;
        }
        else if (FRAME_HEAD0 == byte)
        {
            p->buf[0] = byte;           /* 等 0x55 */
        }
        else
        {
            p->idx = 0;
        }
        return PROTO_NONE;
    }

    if (2 == p->idx)
    {
        len = (int)byte;

        if (len <= 0 || len > FRAME_MAX_PAYLOAD)
        {
            p->len_err++;
            p->idx = 0;
            /* 当作新帧头 */
            if (FRAME_HEAD0 == byte)
            {
                p->buf[0] = byte;
                p->idx    = 1;
            }
            return PROTO_LEN_ERR;
        }

        p->buf[2] = byte;
        p->idx    = 3;
        p->need   = len + 5;            /* 头2 + 长度1 + 命令1 + 负载len + CRC1 */
        return PROTO_NONE;
    }

    /* 收负载 */
    if (p->idx >= (int)sizeof(p->buf))
    {
        p->idx  = 0;
        p->need = 0;
        return PROTO_LEN_ERR;
    }

    p->buf[p->idx++] = byte;

    if (p->idx < p->need)
    {
        return PROTO_NONE;
    }

    /* 凑满一帧 */
    ret = protocol_parse_frame(p->buf, out);

    if (PROTO_CRC_ERR == ret)
    {
        p->crc_err++;
    }
    else if (PROTO_ENV == ret)
    {
        p->ok_cnt++;
    }

    p->idx  = 0;
    p->need = 0;

    return ret;
}
