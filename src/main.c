#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>

#include "linklist.h"
#include "mailbox.h"
#include "data_source.h"
#include "storage.h"
#include "alarm.h"
#include "uploader.h"
#include "mqtt.h"
#include "camera.h"
#include "ui_app.h"
#include "config.h"
#include "logger.h"

#define APP_VERSION     "1.2"
#define STATUS_EVERY    60          /* 每采集多少条打一次状态 */
#define CLEANUP_PERIOD  3600        /* 清理间隔 s */
#define CAM_COOLDOWN_S  30          /* 抓拍冷却 s */

static const char *g_cfg_path = CONFIG_PATH_DEFAULT;
static int         g_run_sec  = 0;  /* 运行秒数 */

static int g_source_failed;
static int g_storage_failed;

static void sig_handler(int sig)
{
    (void)sig;
    g_running = 0;        /* 通知线程退出 */
}

static void *get_data_th(void *arg)
{
    struct msgdata sample;
    unsigned long  cnt = 0;

    (void)arg;

    if (0 != data_source_init(g_cfg.serial_dev, g_cfg.serial_baud))
    {
        g_source_failed = 1;
        LOG_ERROR("数据源初始化失败，采集线程退出");
        g_running = 0;
        return NULL;
    }

    while (g_running)
    {
        memset(&sample, 0, sizeof(sample));

        if (0 != data_source_read(&sample))
        {
            continue;
        }

        if (0 != send_mail_msg("get_data", sample, "alarm_data"))
        {
            LOG_WARN("采样数据投递失败");
        }

        cnt++;

        if (0 == (cnt % STATUS_EVERY))
        {
            LOG_INFO("[status] 已采集 %lu 条，累计丢弃 %d 条，累计收帧错误 %lu 次",
                     cnt, GetDropCount(), data_source_err_count());
        }
    }

    data_source_close();
    LOG_INFO("[get_data] 采集线程退出，共采集 %lu 条", cnt);

    return NULL;
}

static void *alarm_data_th(void *arg)
{
    struct msgdata sample;

    (void)arg;

    while (g_running)
    {
        if (0 != recv_mail_msg(&sample, NULL))
        {
            continue;
        }

        (void)alarm_check(&sample);

        send_mail_msg("alarm_data", sample, "show_data");
        send_mail_msg("alarm_data", sample, "save_data");
        send_mail_msg("alarm_data", sample, "send_data");
        send_mail_msg("alarm_data", sample, "ui_data");

        if (ALARM_LEVEL_CRIT == sample.level)
        {
            send_mail_msg("alarm_data", sample, "camera_data");
        }
    }

    LOG_INFO("[alarm_data] 告警线程退出");

    return NULL;
}

static void *show_data_th(void *arg)
{
    char sendname[32];
    struct msgdata sample;
    char           text[128]    = {0};

    (void)arg;

    while (g_running)
    {
        if (0 != recv_mail_msg(&sample, sendname))
        {
            continue;
        }

        (void)alarm_text(sample.alarm, text, (int)sizeof(text));

        LOG_INFO("%s->show : 组%d T=%.2f H=%.2f V=%.2f A=%.2f S=%.0f SOC=%.1f [%s]",
                 sendname, sample.bat_id, sample.temp, sample.hum,
                 sample.v, sample.a, sample.smoke, sample.soc, text);
    }

    LOG_INFO("[show_data] 打印线程退出");

    return NULL;
}

static void *save_data_th(void *arg)
{
    struct msgdata sample;
    char           text[128]    = {0};
    unsigned long  saved        = 0;
    unsigned long  alarms       = 0;
    time_t         last_cleanup = 0;

    (void)arg;

    if (0 != storage_init(g_cfg.db_path))
    {
        g_storage_failed = 1;
        LOG_ERROR("[save_data] 数据库初始化失败，存储线程退出");
        g_running = 0;
        return NULL;
    }

    last_cleanup = time(NULL);

    while (g_running)
    {
        if (0 != recv_mail_msg(&sample, NULL))
        {
            continue;
        }

        if (0 != storage_insert(&sample))
        {
            continue;      /* 单条失败继续 */
        }
        saved++;

        /* 有告警才写告警表 */
        if (0 != sample.alarm)
        {
            (void)alarm_text(sample.alarm, text, (int)sizeof(text));

            if (0 == storage_insert_alarm(&sample, text))
            {
                alarms++;
            }
        }

        if (time(NULL) - last_cleanup >= CLEANUP_PERIOD)
        {
            last_cleanup = time(NULL);

            if (g_cfg.retain_days > 0)
            {
                (void)storage_cleanup(g_cfg.retain_days);
            }

            LOG_INFO("[save_data] 已入库 %lu 条，其中告警 %lu 条，库内共 %d 条",
                     saved, alarms, storage_count());
        }
    }

    storage_close();
    LOG_INFO("[save_data] 存储线程退出，共入库 %lu 条，告警 %lu 条", saved, alarms);

    return NULL;
}

static void *send_data_th(void *arg)
{
    struct msgdata sample;
    (void)arg;

    uploader_init();
    mqtt_init();

    while (g_running)
    {
        int received = recv_mail_msg(&sample, NULL) == 0;
        if (g_cfg.mqtt_enable)
        {
            if (received)
            {
                mqtt_publish(&sample);
            }
            mqtt_poll();
        }
        if (received && g_cfg.upload_enable)
        {
            uploader_send(&sample);
        }
    }

    uploader_flush_offline();
    uploader_close();
    mqtt_close();
    return NULL;
}

static void *camera_th(void *arg)
{
    struct msgdata sample;
    time_t         last_snap    = 0;
    unsigned long  shots        = 0;

    (void)arg;

    if (0 != camera_init())
    {
        while (g_running)
        {
            (void)recv_mail_msg(&sample, NULL);
        }
        return NULL;
    }

    while (g_running)
    {
        char reason[48];
        char path[192];

        if (0 != recv_mail_msg(&sample, NULL))
        {
            continue;
        }

        if (time(NULL) - last_snap < CAM_COOLDOWN_S)
        {
            LOG_DEBUG("[camera] 距上次抓拍不足 %d 秒，跳过", CAM_COOLDOWN_S);
            continue;
        }

        snprintf(reason, sizeof(reason), "L%d_%03X", sample.level, sample.alarm);

        if (0 == camera_snapshot(reason, path, (int)sizeof(path)))
        {
            last_snap = time(NULL);
            shots++;
        }
    }

    camera_close();
    LOG_INFO("[camera] 摄像头线程退出，共抓拍 %lu 张", shots);

    return NULL;
}

static void usage(const char *prog)
{
    printf("后备电源检测系统 %s\n", APP_VERSION);
    printf("用法: %s [-c 配置文件] [-t 运行秒数] [-h]\n", prog);
    printf("  -c  指定配置文件，默认 %s\n", CONFIG_PATH_DEFAULT);
    printf("  -t  跑够 N 秒自动退出（不用按 Ctrl+C 也能测），默认一直跑\n");
    printf("  -h  显示这段帮助\n");
}

static int parse_args(int argc, char **argv)
{
    int i;

    for (i = 1; i < argc; i++)
    {
        if (0 == strcmp(argv[i], "-h") || 0 == strcmp(argv[i], "--help"))
        {
            usage(argv[0]);
            return 1;
        }
        else if (0 == strcmp(argv[i], "-c") && i + 1 < argc)
        {
            g_cfg_path = argv[++i];
        }
        else if (0 == strcmp(argv[i], "-t") && i + 1 < argc)
        {
            g_run_sec = atoi(argv[++i]);
        }
        else
        {
            printf("未知参数: %s\n\n", argv[i]);
            usage(argv[0]);
            return 1;
        }
    }

    return 0;
}

static int start_workers(Node_t *mailbox)
{
    static const struct {
        char *name;
        void *(*run)(void *);
    } workers[] = {
        {"show_data",   show_data_th},
        {"save_data",   save_data_th},
        {"send_data",   send_data_th},
        {"ui_data",     ui_app_thread},
        {"camera_data", camera_th},
        {"alarm_data",  alarm_data_th},
        {"get_data",    get_data_th}
    };

    /* 消费线程先注册，采集线程最后启动。 */
    for (size_t i = 0; i < sizeof(workers) / sizeof(workers[0]); i++)
    {
        if (register_thread_mail_task(mailbox, workers[i].name, workers[i].run) != 0)
        {
            return -1;
        }
    }
    return 0;
}

int main(int argc, char **argv)
{
    Node_t *pmail = NULL;
    time_t  t0    = 0;

    if (0 != parse_args(argc, argv))
    {
        return 0;
    }

    (void)config_load(g_cfg_path);

    /* 日志打不开则只输屏幕 */
    (void)logger_init(g_cfg.log_path, g_cfg.log_level);

    LOG_INFO(" 后备电源检测系统 v%s  启动", APP_VERSION);
    LOG_INFO(" 构建于 %s %s", __DATE__, __TIME__);

    config_dump();

    signal(SIGINT,  sig_handler);     /* Ctrl+C */
    signal(SIGTERM, sig_handler);     /* kill */
    signal(SIGPIPE, SIG_IGN);         /* 忽略 SIGPIPE */

    pmail = create_mailbox_system();
    if (NULL == pmail)
    {
        LOG_ERROR("邮箱系统创建失败");
        logger_close();
        return -1;
    }

    if (start_workers(pmail) != 0)
    {
        LOG_ERROR("线程注册失败，进程退出");
        g_running = 0;
        destroy_mailbox(pmail);
        logger_close();
        return -1;
    }

    LOG_INFO("7 个线程已启动：get_data -> alarm_data -> show / save / send / ui / camera");

    t0 = time(NULL);

    while (g_running)
    {
        sleep(1);

        if (g_run_sec > 0 && (time(NULL) - t0) >= g_run_sec)
        {
            LOG_INFO("已运行 %d 秒，按 -t 参数主动退出", g_run_sec);
            g_running = 0;
        }
    }

    LOG_INFO("收到退出标志，开始回收资源...");

    destroy_mailbox(pmail);

    LOG_INFO("运行时长 %ld 秒，全部线程已安全退出", (long)(time(NULL) - t0));

    logger_close();

    return (g_source_failed || g_storage_failed) ? EXIT_FAILURE : EXIT_SUCCESS;
}
