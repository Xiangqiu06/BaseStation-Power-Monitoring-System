#ifndef __CONFIG_H__
#define __CONFIG_H__

#define CONFIG_PATH_DEFAULT  "./config/sensor.conf"

/* 串口名, 空或 sim 用模拟源 */
#define CONFIG_SIM_TAG       "sim"

struct app_config
{
    /* 串口 */
    char   serial_dev[64];      /* /dev/ttymxc2 */
    int    serial_baud;         /* 115200 */

    /* 采集 */
    int    sample_period_ms;    /* 采样周期 ms */
    int    dev_id;              /* 设备号 */

    /* 告警阈值 */
    double temp_max;            /* 温度上限 ℃ */
    double hum_max;             /* 湿度上限 % */
    double volt_min;            /* 电压下限 V */
    double volt_max;            /* 电压上限 V */
    double curr_max;            /* 电流上限 A */
    double smoke_max;           /* 烟雾上限 ppm */

    /* 存储 */
    char   db_path[128];
    int    retain_days;         /* 保留天数, 0 不清理 */

    /* 上报 */
    int    upload_enable;       /* 0 关 1 开 */
    char   upload_host[64];
    int    upload_port;

    int    mqtt_enable;
    char   mqtt_host[64];
    int    mqtt_port;

    int    camera_enable;
    char   camera_dev[64];      /* 摄像头设备 */
    int    camera_width;
    int    camera_height;
    char   snapshot_dir[128];   /* 抓拍保存目录 */

    int    ui_enable;

    int    slave_count;         /* Modbus 从机数量 */

    /* 日志 */
    char   log_path[128];       /* 空则只打屏幕 */
    int    log_level;           /* 0=ERROR 1=WARN 2=INFO 3=DEBUG */

    char   cfg_path[128];
};

extern struct app_config g_cfg;

/* 填默认值 */
void config_set_default(void);

int  config_load(const char *path);

int  config_set(const char *key, const char *val);

int  config_save(void);

/* 打印生效配置 */
void config_dump(void);

#endif
