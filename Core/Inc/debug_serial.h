#ifndef debug_serial_H
#define debug_serial_H

#include "stm32f1xx_hal.h"
#include <stdio.h>
#include <string.h>
#include <stdbool.h>

/* ── Trỏ tới UART nối với HC-05 ── */
extern UART_HandleTypeDef huart3;

/*
 * Giới hạn kích thước 1 message.
 * HC-05 buffer ~256 bytes, giữ mỗi message <= 80 ký tự
 * để tránh nghẽn khi nhiều message liên tiếp.
 */
#define LOG_MSG_MAX_LEN   80

/*
 * Queue chứa tối đa 8 message chờ gửi.
 * Nếu queue đầy (robot log quá nhanh so với tốc độ BT),
 * message mới bị bỏ — tránh crash.
 */
#define LOG_QUEUE_SIZE    8

/* ── Chỉ lấy tên file ngắn, bỏ đường dẫn ── */
#define __FILENAME__ \
    (strrchr(__FILE__, '/') ? strrchr(__FILE__, '/') + 1 : \
    (strrchr(__FILE__, '\\') ? strrchr(__FILE__, '\\') + 1 : __FILE__))

/* ── API ── */
void debug_log_init(void);
void debug_log_send(const char *data, uint16_t len);
void debug_log_tx_done(void);   /* gọi từ HAL_UART_TxCpltCallback */

/*
 * Format gọn cho BT:
 *   <tick_ms>|<LEVEL>|<message>\n
 *
 * Ví dụ:
 *   1250|DBG|speed_l=0.45,speed_r=0.44
 *   1250|DAT|ls=1024,rs=980,fs=200
 *   1300|STA|SEARCHING
 *   1400|ERR|Motor stall detected
 */
#define _LOG(level, fmt, ...)                                        \
    do {                                                             \
        char _buf[LOG_MSG_MAX_LEN];                                  \
        int _len = snprintf(_buf, sizeof(_buf),                      \
            "%lu|" level "|" fmt "\n",                               \
            HAL_GetTick(),                                           \
            ##__VA_ARGS__);                                          \
        if (_len > 0 && _len < LOG_MSG_MAX_LEN)                      \
            debug_log_send(_buf, (uint16_t)_len);                    \
    } while (0)

/* ── Các macro log ── */
#define LOG_DEBUG(fmt, ...)    _LOG("DBG", fmt, ##__VA_ARGS__)
#define LOG_INFO(fmt, ...)     _LOG("INF", fmt, ##__VA_ARGS__)
#define LOG_WARNING(fmt, ...)  _LOG("WRN", fmt, ##__VA_ARGS__)
#define LOG_ERROR(fmt, ...)    _LOG("ERR", fmt, ##__VA_ARGS__)
#define LOG_STATE(fmt, ...)    _LOG("STA", fmt, ##__VA_ARGS__)
#define LOG_DATA(fmt, ...)     _LOG("DAT", fmt, ##__VA_ARGS__)


#endif
