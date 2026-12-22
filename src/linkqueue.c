#include "linkqueue.h"

#include <stdatomic.h>
#include <stdlib.h>

static atomic_int g_drop_count;

QNode_t *CreateLinkQueue(void)
{
    return calloc(1, sizeof(QNode_t));
}

int IsEmptyLinkQueue(QNode_t *queue)
{
    return queue->pNext == NULL;
}

int EnterLinkQueue(QNode_t *queue, QDataType data)
{
    QNode_t *tail = queue;
    int count = 0;

    while (tail->pNext != NULL)
    {
        tail = tail->pNext;
        count++;
    }

    QNode_t *node;
    if (count >= QUEUE_MAX)
    {
        /* 队满时把最旧的节点移到队尾，消息数不变。 */
        node = queue->pNext;
        queue->pNext = node->pNext;
        if (node == tail)
        {
            tail = queue;
        }
        g_drop_count++;
    }
    else
    {
        node = malloc(sizeof(*node));
        if (node == NULL)
        {
            return QUEUE_ERROR;
        }
    }

    node->Data = data;
    node->pNext = NULL;
    tail->pNext = node;
    return count >= QUEUE_MAX ? QUEUE_REPLACED : QUEUE_ADDED;
}

int PopLinkQueue(QNode_t *queue, QDataType *out)
{
    QNode_t *first = queue->pNext;
    if (first == NULL)
    {
        return -1;
    }

    queue->pNext = first->pNext;
    if (out != NULL)
    {
        *out = first->Data;
    }
    free(first);
    return 0;
}

int DestroyLinkQueue(QNode_t **queue)
{
    while (*queue != NULL)
    {
        QNode_t *next = (*queue)->pNext;
        free(*queue);
        *queue = next;
    }
    return 0;
}

int GetQueueCount(QNode_t *queue)
{
    int count = 0;
    for (QNode_t *node = queue->pNext; node != NULL; node = node->pNext)
    {
        count++;
    }
    return count;
}

int GetDropCount(void)
{
    return g_drop_count;
}
