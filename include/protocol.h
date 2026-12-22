#ifndef __PROTOCOL_H__
#define __PROTOCOL_H__

#include "linkqueue.h"

#define FRAME_HEAD0         0xAA
#define FRAME_HEAD1         0x55

#define CMD_ENV             0x01    /* 环境/电源数据 */
#define CMD_HEART           0x02    /* 心跳 */
#define CMD_ACK             0x03    /* 下位机应答 */

#define ENV_PAYLOAD_LEN     9       /* 负载长度 */
#define FRAME_MAX_PAYLOAD   32
#define FRAME_MAX_LEN       (FRAME_MAX_PAYLOAD + 5)

/* 解析结果 */
enum proto_result
{
    PROTO_NONE    =  0,     /* 数据不够 */
    PROTO_ENV     =  1,     /* 收到环境数据 */
    PROTO_HEART   =  2,     /* 收到心跳 */
    PROTO_CRC_ERR = -1,     /* 校验错 */
    PROTO_LEN_ERR = -2      /* 长度错 */
};

/* 帧解析器 */
struct frame_parser
{
    unsigned char buf[FRAME_MAX_LEN];
    int           idx;          /* 已经收进 buf 的字节数 */
    int           need;         /* 一帧总长, 0 未知 */
    unsigned long ok_cnt;       /* 累计正确帧 */
    unsigned long crc_err;      /* 累计校验错 */
    unsigned long len_err;      /* 累计长度错 */
};

void protocol_parser_init(struct frame_parser *p);

/* 解析一个字节 */
int  protocol_feed(struct frame_parser *p, unsigned char byte, struct msgdata *out);

int  protocol_build_env(const struct msgdata *m, unsigned char *buf, int cap);

/* 按协议组一帧心跳 */
int  protocol_build_heart(int dev_id, unsigned char *buf, int cap);

unsigned char protocol_crc8(const unsigned char *data, int len);

#endif
