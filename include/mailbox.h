
#ifndef __MAILBOX_H__
#define __MAILBOX_H__

#include "linklist.h"
#include <signal.h>
extern Node_t *create_mailbox_system();
extern int register_thread_mail_task(Node_t *pmail_root, char *name, void * (*pfun)(void *));
extern void destroy_mailbox(Node_t *pmail_root);
extern int recv_mail_msg(struct msgdata *mydata, char *send_name);

extern int recv_mail_msg_timeout(struct msgdata *mydata, char *send_name, int timeout_ms);

extern int send_mail_msg(char *send_name, struct msgdata data, char *recv_name);

extern volatile sig_atomic_t g_running;
#endif