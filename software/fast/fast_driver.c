#include "fast_driver.h"
#include <io.h>
#include "sys/alt_irq.h"

static void (*g_user_irq_cb)(fast_status_t status, uint32_t kp_count) = 0;

// Ham phuc vu ngat (ISR) khi FAST_ACCELERATOR_0 kich hoat IRQ 0
static void fast_isr_handler(void *context) {
    uint32_t st;
    uint32_t kp_cnt;
    fast_status_t result = FAST_OK;

    (void)context;

    st = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_STATUS);
    kp_cnt = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_OUT_COUNT);

    // Xoa co sticky va tat irq_en de ha tin hieu ngat irq xuong muc 0
    IOWR(FAST_ACCELERATOR_0_BASE, FAST_REG_CTRL, FAST_CTRL_CLR_STICKY);

    if (st & FAST_STAT_ERR_MASK) {
        result = FAST_ERR_HARDWARE;
    } else if (st & FAST_STAT_PKT_OVF_MASK) {
        result = FAST_ERR_OVERFLOW;
    }

    if (g_user_irq_cb) {
        g_user_irq_cb(result, kp_cnt);
    }
}

fast_status_t fast_init(void) {
    uint32_t sig = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_SIGNATURE);
    if (sig != FAST_IP_SIGNATURE) {
        return FAST_ERR_SIGNATURE;
    }
    // Tat ngat va xoa toan bo co trang thai cu
    IOWR(FAST_ACCELERATOR_0_BASE, FAST_REG_CTRL, FAST_CTRL_CLR_STICKY);
    return FAST_OK;
}

uint32_t fast_get_status(void) {
    return IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_STATUS);
}

bool fast_is_image_ready(void) {
    uint32_t st = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_STATUS);
    return ((st & FAST_STAT_IMG_LOADED) != 0) && ((st & FAST_STAT_LOAD_MODE) == 0);
}

void fast_clear_flags(void) {
    IOWR(FAST_ACCELERATOR_0_BASE, FAST_REG_CTRL, FAST_CTRL_CLR_STICKY);
}

fast_status_t fast_run_polling(uint32_t dma_sdram_addr, uint8_t fast_threshold, uint32_t *out_kp_count) {
    uint32_t st = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_STATUS);
    uint32_t timeout = 50000000u; // ~1 giay o 50MHz

    if (st & FAST_STAT_BUSY_MASK) {
        return FAST_ERR_BUSY;
    }
    if (!fast_is_image_ready()) {
        return FAST_ERR_NOT_READY;
    }

    // 1. Cau hinh dia chi DMA tren SDRAM va nguong FAST
    IOWR(FAST_ACCELERATOR_0_BASE, FAST_REG_DMA_BASE, dma_sdram_addr);
    IOWR(FAST_ACCELERATOR_0_BASE, FAST_REG_THRESHOLD, (uint32_t)fast_threshold);

    // 2. Phat xung Start (bit 0 = 1, irq_en = 0)
    IOWR(FAST_ACCELERATOR_0_BASE, FAST_REG_CTRL, FAST_CTRL_START_MASK);

    // 3. Cho co done_sticky hoac err_sticky
    while (timeout--) {
        st = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_STATUS);
        if (st & (FAST_STAT_DONE_MASK | FAST_STAT_ERR_MASK)) {
            break;
        }
    }

    if (timeout == 0) {
        return FAST_ERR_TIMEOUT;
    }

    if (out_kp_count) {
        *out_kp_count = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_OUT_COUNT);
    }

    if (st & FAST_STAT_ERR_MASK) {
        return FAST_ERR_HARDWARE;
    }
    if (st & FAST_STAT_PKT_OVF_MASK) {
        return FAST_ERR_OVERFLOW;
    }

    return FAST_OK;
}

fast_status_t fast_register_irq(void (*user_callback)(fast_status_t status, uint32_t kp_count)) {
    int rc;
    g_user_irq_cb = user_callback;
    rc = alt_ic_isr_register(
        FAST_ACCELERATOR_0_IRQ_INTERRUPT_CONTROLLER_ID,
        FAST_ACCELERATOR_0_IRQ,
        fast_isr_handler,
        0,
        0
    );
    return (rc == 0) ? FAST_OK : FAST_ERR_HARDWARE;
}

fast_status_t fast_start_async(uint32_t dma_sdram_addr, uint8_t fast_threshold) {
    uint32_t st = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_STATUS);
    if (st & FAST_STAT_BUSY_MASK) {
        return FAST_ERR_BUSY;
    }
    if (!fast_is_image_ready()) {
        return FAST_ERR_NOT_READY;
    }

    IOWR(FAST_ACCELERATOR_0_BASE, FAST_REG_DMA_BASE, dma_sdram_addr);
    IOWR(FAST_ACCELERATOR_0_BASE, FAST_REG_THRESHOLD, (uint32_t)fast_threshold);

    // Kich hoat Start (bit 0) dong thoi bat IRQ_EN (bit 1)
    IOWR(FAST_ACCELERATOR_0_BASE, FAST_REG_CTRL, FAST_CTRL_START_MASK | FAST_CTRL_IRQ_EN_MASK);
    return FAST_OK;
}

uint32_t fast_fetch_keypoints(uint32_t dma_sdram_addr, fast_keypoint_t *dst_array, uint32_t max_items) {
    uint32_t hw_kp_count   = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_OUT_COUNT);
    uint32_t words_written = IORD(FAST_ACCELERATOR_0_BASE, FAST_REG_WORDS_WRITTEN);
    uint32_t dma_kp_count  = words_written / FAST_WORDS_PER_KP;
    uint32_t valid_count   = (hw_kp_count < dma_kp_count) ? hw_kp_count : dma_kp_count;
    const volatile fast_raw_kp_t *raw_buf = (const volatile fast_raw_kp_t *)dma_sdram_addr;
    uint32_t i;

    if (valid_count > max_items) {
        valid_count = max_items;
    }

    for (i = 0; i < valid_count; i++) {
        dst_array[i].x     = raw_buf[i].word0_x & 0x03FFu;
        dst_array[i].y     = raw_buf[i].word1_y & 0x01FFu;
        dst_array[i].score = (uint8_t)(raw_buf[i].word2_score & 0x00FFu);
    }

    return valid_count;
}
