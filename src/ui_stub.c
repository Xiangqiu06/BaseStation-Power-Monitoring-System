#ifdef UI_DISABLED

#include "mailbox.h"

#include <stddef.h>

void *ui_app_thread(void *arg)
{
    struct msgdata m;
    char           sendname[32] = {0};

    (void)arg;

    while (g_running)
    {
        (void)recv_mail_msg_timeout(&m, sendname, 200);
    }

    return NULL;
}

#endif /* UI_DISABLED */
