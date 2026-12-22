#ifndef __SERIAL_PORT_H__
#define __SERIAL_PORT_H__

/* 打开串口 8N1 */
int  serial_port_open(const char *dev, int baud);

/* 关闭 */
void serial_port_close(int fd);

int  serial_port_read(int fd, unsigned char *buf, int cap, int timeout_ms);

/* 写数据 */
int  serial_port_write(int fd, const unsigned char *buf, int len);

/* 清空缓冲 */
void serial_port_flush(int fd);

#endif
