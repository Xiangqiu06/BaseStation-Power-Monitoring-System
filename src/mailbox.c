#include "mailbox.h"
#include "logger.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>

static Node_t *pmail;
static _Thread_local Node_t *inbox;
volatile sig_atomic_t g_running = 1;

#define MAIL_WAIT_MS  200       /* 等待超时 ms */

Node_t *create_mailbox_system(void)
{
    pmail = CreateEmptyLinkList();
    if (NULL == pmail)
    {
        LOG_ERROR("CreateEmptyLinkList error");
        return NULL;
    }

    return pmail;
}

static void *run_worker(void *arg)
{
    inbox = arg;
    return inbox->Data.pfun(NULL);
}

int register_thread_mail_task(Node_t *pmail_root, char *name, void *(*pfun)(void *))
{
    Node_t *node = NULL;
    int     ret;

    if (NULL == pmail_root || NULL == name || NULL == pfun)
    {
        return -1;
    }

    node = calloc(1, sizeof(*node));
    if (NULL == node)
    {
        LOG_ERROR("malloc failed");
        return -1;
    }

    snprintf(node->Data.name, sizeof(node->Data.name), "%s", name);
    node->Data.pfun = pfun;

    node->Data.pque = CreateLinkQueue();
    if (NULL == node->Data.pque)
    {
        LOG_ERROR("CreateLinkQueue error");
        free(node);
        return -1;
    }

    pthread_mutex_init(&node->Data.mutex, NULL);
    sem_init(&node->Data.sem, 0, 0);

    node->pNext   = pmail_root->pNext;
    pmail_root->pNext = node;

    ret = pthread_create(&node->Data.tid, NULL, run_worker, node);
    if (0 != ret)
    {
        LOG_ERROR("pthread_create(%s) failed: %s", name, strerror(ret));

        pmail_root->pNext = node->pNext;

        DestroyLinkQueue(&node->Data.pque);
        pthread_mutex_destroy(&node->Data.mutex);
        sem_destroy(&node->Data.sem);
        free(node);

        return -1;
    }

    LOG_INFO("[mailbox] 线程 %-10s 已注册 tid=%lu", name, (unsigned long)node->Data.tid);

    return 0;
}

void destroy_mailbox(Node_t *pmail_root)
{
    Node_t *node = NULL;

    if (NULL == pmail_root)
    {
        return;
    }

    for (node = pmail_root->pNext; NULL != node; node = node->pNext)
    {
        sem_post(&node->Data.sem);
    }

    for (node = pmail_root->pNext; NULL != node; node = node->pNext)
    {
        pthread_join(node->Data.tid, NULL);
    }

    for (node = pmail_root->pNext; NULL != node; node = node->pNext)
    {
        int left = GetQueueCount(node->Data.pque);

        if (left > 0)
        {
            LOG_WARN("[mailbox] %s 退出时还剩 %d 条未处理",
                     node->Data.name, left);
        }

        DestroyLinkQueue(&node->Data.pque);
        pthread_mutex_destroy(&node->Data.mutex);
        sem_destroy(&node->Data.sem);
    }

    DestroyLinkList(&pmail_root);
    pmail = NULL;

    LOG_INFO("[mailbox] 邮箱系统已销毁");
}

static Node_t *find_mailbox(const char *name)
{
    for (Node_t *node = pmail->pNext; node != NULL; node = node->pNext)
    {
        if (strcmp(node->Data.name, name) == 0)
        {
            return node;
        }
    }
    return NULL;
}

int send_mail_msg(char *send_name, struct msgdata data, char *recv_name)
{
    if (pmail == NULL || recv_name == NULL)
    {
        return -1;
    }

    Node_t *receiver = find_mailbox(recv_name);
    if (receiver == NULL)
    {
        LOG_WARN("找不到邮箱 %s", recv_name);
        return -1;
    }

    QDataType msg = {0};
    snprintf(msg.send_name, sizeof(msg.send_name), "%s", send_name ? send_name : "unknown");
    snprintf(msg.recv_name, sizeof(msg.recv_name), "%s", recv_name);
    msg.data = data;

    pthread_mutex_lock(&receiver->Data.mutex);
    int result = EnterLinkQueue(receiver->Data.pque, msg);
    pthread_mutex_unlock(&receiver->Data.mutex);

    if (result == QUEUE_ADDED)
    {
        return sem_post(&receiver->Data.sem);
    }
    return result == QUEUE_REPLACED ? 0 : -1;
}

static int wait_for_message(sem_t *sem, int timeout_ms)
{
    if (timeout_ms <= 0)
    {
        return sem_trywait(sem);
    }

    struct timespec deadline;
    if (clock_gettime(CLOCK_REALTIME, &deadline) != 0)
    {
        return -1;
    }

    deadline.tv_sec += timeout_ms / 1000;
    deadline.tv_nsec += (timeout_ms % 1000) * 1000000L;
    if (deadline.tv_nsec >= 1000000000L)
    {
        deadline.tv_sec++;
        deadline.tv_nsec -= 1000000000L;
    }

    int result;
    do
    {
        result = sem_timedwait(sem, &deadline);
    } while (result != 0 && errno == EINTR);
    return result;
}

int recv_mail_msg_timeout(struct msgdata *out, char *send_name, int timeout_ms)
{
    if (pmail == NULL || out == NULL)
    {
        return -1;
    }
    if (!g_running)
    {
        return -2;
    }

    Node_t *receiver = inbox;
    if (receiver == NULL || wait_for_message(&receiver->Data.sem, timeout_ms) != 0)
    {
        return -1;
    }

    QDataType msg;
    pthread_mutex_lock(&receiver->Data.mutex);
    int result = PopLinkQueue(receiver->Data.pque, &msg);
    pthread_mutex_unlock(&receiver->Data.mutex);
    if (result != 0)
    {
        return -1;
    }

    *out = msg.data;
    if (send_name != NULL)
    {
        snprintf(send_name, sizeof(msg.send_name), "%s", msg.send_name);
    }
    return 0;
}

int recv_mail_msg(struct msgdata *out, char *send_name)
{
    return recv_mail_msg_timeout(out, send_name, MAIL_WAIT_MS);
}
