#ifndef __MODBUS_SLAVE_H__
#define __MODBUS_SLAVE_H__

#include <stdint.h>

/* 寄存器回调 */
typedef uint16_t (*mb_read_fn)(uint8_t slave, uint16_t reg);
typedef void     (*mb_write_fn)(uint8_t slave, uint16_t reg, uint16_t val);

void modbus_slave_init(mb_read_fn rd, mb_write_fn wr);

/* 轮询处理 */
void modbus_slave_poll(void);

/* 统计 */
uint32_t modbus_slave_ok_count(void);
uint32_t modbus_slave_err_count(void);

#endif
