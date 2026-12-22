#ifndef __BSP_UART_H__
#define __BSP_UART_H__

#include <stdint.h>

#define UART_DEBUG  0
#define UART_LORA   1

void     bsp_uart_init(void);

/* 发送数据 */
void     bsp_uart_write(int port, const uint8_t *data, uint16_t len);

/* 发字符串 */
void     bsp_uart_puts(int port, const char *s);

/* 取一个字节, 0 成功 */
int      bsp_uart_getc(int port, uint8_t *ch);

/* 缓冲字节数 */
uint16_t bsp_uart_available(int port);

/* 清空接收缓冲 */
void     bsp_uart_flush(int port);

void     bsp_uart_rs485_tx(int port, int enable);

#endif
