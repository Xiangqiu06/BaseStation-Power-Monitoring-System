#ifndef __LINKQUEUE_H__
#define __LINKQUEUE_H__

#include <time.h>

#define QUEUE_MAX 64

struct msgdata
{
    int id;
    int bat_id;
    float temp;
    float hum;
    float v;
    float a;            /* 正值充电，负值放电，单位 A */
    float smoke;
    float soc;
    float soh;
    unsigned int alarm;
    int level;
    struct tm tim;
};

typedef struct msg
{
    char send_name[32];
    struct msgdata data;
    char recv_name[32];
} QDataType;

typedef struct qnode
{
    QDataType Data;
    struct qnode *pNext;
} QNode_t;

enum {
    QUEUE_ERROR = -1,
    QUEUE_ADDED = 0,
    QUEUE_REPLACED = 1
};

QNode_t *CreateLinkQueue(void);
int IsEmptyLinkQueue(QNode_t *queue);
int EnterLinkQueue(QNode_t *queue, QDataType data);
int PopLinkQueue(QNode_t *queue, QDataType *out);
int DestroyLinkQueue(QNode_t **queue);
int GetQueueCount(QNode_t *queue);
int GetDropCount(void);

#endif
