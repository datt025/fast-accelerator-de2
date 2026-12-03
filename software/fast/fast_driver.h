#ifndef FAST_DRIVER_H_
#define FAST_DRIVER_H_

#include <stdint.h>
#include <stdbool.h>
#include "system.h"

// ============================================================================
// 1. Hang so & Register Map (Word Offset cho IOWR / IORD 32-bit)
// ============================================================================
#define FAST_IP_SIGNATURE       0xFA572026u
#define FAST_MAX_KEYPOINTS      320u        // Grid 10x8, Top-4 moi o -> toi da 320 KP
#define FAST_WORDS_PER_KP       3u          // 3 x 16-bit = 6 bytes / keypoint

// Word offsets cua cong avs_csr (FAST_ACCELERATOR_0_BASE = 0x809000)
#define FAST_REG_CTRL           0           // [W] Bit 0: Start, Bit 1: IRQ_EN, Bit 2: Clear Sticky
#define FAST_REG_STATUS         1           // [R] Cac co trang thai va loi
#define FAST_REG_DMA_BASE       2           // [R/W] Dia chi byte tren SDRAM luu ket qua
#define FAST_REG_THRESHOLD      3           // [R/W] Nguong FAST-9 (8-bit, mac dinh 20)
#define FAST_REG_OUT_COUNT      4           // [R] So keypoint da loc va xuat ra
#define FAST_REG_WORDS_WRITTEN  5           // [R] Tong so word 16-bit DMA da ghi
#define FAST_REG_SIGNATURE      6           // [R] Ma nhan dien IP: 0xFA572026

// Bitmasks cho thanh ghi CTRL (Offset 0)
#define FAST_CTRL_START_MASK    (1u << 0)
#define FAST_CTRL_IRQ_EN_MASK   (1u << 1)
#define FAST_CTRL_CLR_STICKY    (1u << 2)

// Bitmasks cho thanh ghi STATUS (Offset 1)
#define FAST_STAT_BUSY_MASK     (1u << 0)
#define FAST_STAT_DONE_MASK     (1u << 1)
#define FAST_STAT_ERR_MASK      (1u << 2)
// Bit 3 du phong (luon = 0 trong fast_ip_wrapper.v)
#define FAST_STAT_PKT_OVF_MASK  (1u << 4)
#define FAST_STAT_IMG_LOADED    (1u << 5)
#define FAST_STAT_LOAD_MODE     (1u << 6)

// Ma tra ve cua Driver
typedef enum {
    FAST_OK = 0,
    FAST_ERR_SIGNATURE,     // Sai IP signature (loi ket noi bus/Qsys)
    FAST_ERR_NOT_READY,     // Chua nap anh vao SRAM hoac dang o che do Load Mode
    FAST_ERR_BUSY,          // Khoi FAST dang ban xu ly frame truoc
    FAST_ERR_HARDWARE,      // Co loi line buffer / image reader (err_sticky)
    FAST_ERR_OVERFLOW,      // Tran packer (pkt_ovf_sticky)
    FAST_ERR_TIMEOUT        // Qua thoi gian cho
} fast_status_t;

// ============================================================================
// 2. Cau truc du lieu tho 6-byte tren SDRAM (khop 100% fast_result_packer.v)
// ============================================================================
typedef struct __attribute__((packed)) {
    uint16_t word0_x;       // [9:0] = X (0..639)
    uint16_t word1_y;       // [8:0] = Y (0..479)
    uint16_t word2_score;   // [7:0] = SAD Score (0..255)
} fast_raw_kp_t;

// Cau truc da giai ma gon gang de xu ly tren phan mem
typedef struct {
    uint16_t x;
    uint16_t y;
    uint8_t  score;
} fast_keypoint_t;

// ============================================================================
// 3. Khai bao ham API
// ============================================================================
fast_status_t fast_init(void);
uint32_t      fast_get_status(void);
bool          fast_is_image_ready(void);
void          fast_clear_flags(void);

// Chay FAST theo che do Polling (de debug va do thoi gian)
fast_status_t fast_run_polling(uint32_t dma_sdram_addr, uint8_t fast_threshold, uint32_t *out_kp_count);

// Chay FAST theo che do Ngat (IRQ 0)
fast_status_t fast_register_irq(void (*user_callback)(fast_status_t status, uint32_t kp_count));
fast_status_t fast_start_async(uint32_t dma_sdram_addr, uint8_t fast_threshold);

// Giai ma ket qua tu SDRAM sang mang struct C
uint32_t      fast_fetch_keypoints(uint32_t dma_sdram_addr, fast_keypoint_t *dst_array, uint32_t max_items);

#endif /* FAST_DRIVER_H_ */
