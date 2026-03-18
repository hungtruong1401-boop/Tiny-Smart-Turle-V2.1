#include "debug_serial.h"
#include "stdint.h"
#include "stdbool.h"




/* ── Cấu trúc 1 entry trong queue ── */
typedef struct {
    char     data[LOG_MSG_MAX_LEN];
    uint16_t len;
} log_entry_t;

/* ── Queue vòng (circular queue) ── */
static log_entry_t   _queue[LOG_QUEUE_SIZE];
static volatile uint8_t  _head    = 0;     /* DMA đang gửi từ đây   */
static volatile uint8_t  _tail    = 0;     /* ghi message mới vào đây */
static volatile uint8_t  _count   = 0;     /* số message trong queue  */
static volatile bool     _tx_busy = false; /* DMA TX đang hoạt động?  */
static volatile bool     _initialized = false;

/* ─────────────────────────────────── */

void debug_log_init(void)
{
    HAL_UART_AbortTransmit(&huart3);
    _head    = 0;
    _tail    = 0;
    _count   = 0;
    _tx_busy = false;
    _initialized = true;
}

/* Bắt đầu gửi message ở đầu queue — chỉ gọi nội bộ */
static void _send_next(void)
{
    if (_tx_busy || _count == 0)
        return;

    _tx_busy = true;
    HAL_UART_Transmit_DMA(&huart3,
                           (uint8_t *)_queue[_head].data,
                           _queue[_head].len);
}

/* Thêm message vào queue — gọi từ macro LOG_xxx */
void debug_log_send(const char *data, uint16_t len)
{
    if (!_initialized)
        return;

    __disable_irq();

    /* Nếu queue đầy: bỏ qua, không block */
    if (_count >= LOG_QUEUE_SIZE)
    {
        __enable_irq();
        return;
    }

    /* Ghi vào vị trí tail */
    memcpy(_queue[_tail].data, data, len);
    _queue[_tail].len = len;
    _tail  = (_tail + 1) % LOG_QUEUE_SIZE;
    _count++;

    __enable_irq();

    /* Kích hoạt gửi nếu DMA đang rảnh — phải ở ngoài critical section
       để DMA complete IRQ có thể fire bình thường */
    _send_next();
}

/* Gọi từ HAL_UART_TxCpltCallback — DMA gửi xong 1 message */
void debug_log_tx_done(void)
{
    _head    = (_head + 1) % LOG_QUEUE_SIZE;
    _count--;
    _tx_busy = false;

    /* Tiếp tục gửi message kế tiếp nếu còn */
    _send_next();
}
