/*
 * AxxBeam bootloader
 * ------------------
 * A small, self-contained, write-protected bootloader that lives in flash pages
 * 0-7 (0x08000000) and always runs first. It either verifies and launches the
 * application at 0x08004000, or receives a new application image over the RN4871
 * transparent UART (BLE) and writes it — in a way that can never brick the lamp.
 *
 * Rules that keep an update from bricking the lamp:
 *   1. The bootloader never erases/programs any page below APP_START_PAGE. The
 *      flash helpers refuse it, and pages 0-7 are option-byte write-protected.
 *   2. It is self-contained: its own clock, UART, flash, CRC; references nothing
 *      in the app region. A blank/corrupt app cannot stop it from running.
 *   3. The app is launched only when its metadata marker is present AND a CRC-32
 *      over the whole image matches. Otherwise we stay in OTA-receive mode.
 *   4. The valid-marker is written LAST, only after the received image is read
 *      back from flash and its CRC-32 verified.
 *   5. Invalidate-before-write: the marker page is erased first, so a power loss
 *      at any later point leaves the app marked invalid (never stale-valid).
 *   6. The IWDG (which survives the soft reset from the app) is kicked in every
 *      loop and around every flash operation, so it can never fire mid-erase.
 *   7. A CRC-valid image that keeps resetting before confirming a good boot
 *      (boot-attempt counter >= MAX_BOOT_ATTEMPTS) traps into OTA mode, so even a
 *      valid-but-broken firmware is recoverable over BLE without opening the lamp.
 *   8. A flash ECC error in the app slot or its marker (a write torn by power
 *      loss) is handled as "app invalid" instead of hanging in the NMI.
 *   9. OTA mode is left again when nobody talks to it and the app is valid, or
 *      at once with a button press when it was entered with the button.
 */

#include "stm32g4xx_hal.h"
#include "ota_protocol.h"
#include "bl_layout.h"
#include <string.h>

/* Independent watchdog kick (same key the app uses). Harmless if the IWDG was
 * never started; essential once it has been, because it survives the soft reset
 * from the app into this bootloader. */
#define WATCHDOG_KICK() (IWDG->KR = 0x0000AAAAU)

/* Status LED (BLUE_LED, PA4) — driven as plain GPIO here, not TIM PWM. */
#define STATUS_LED_PORT   GPIOA
#define STATUS_LED_PIN    GPIO_PIN_4

/* Hall button on PA0 (ADC1_IN1). Read via ADC like the application; a magnet
 * held at the switch reads above this 12-bit threshold. Holding the button at
 * power-on for BUTTON_OTA_HOLD_MS forces OTA-receive mode — the guaranteed,
 * no-SWD recovery path for a firmware that is CRC-valid but boot-loops. */
#define BUTTON_ADC_THRESHOLD 2000U

/* Button held at power-on: released before this = open the application's
 * settings menu, still held after it = force OTA-receive mode. */
#define BUTTON_OTA_HOLD_MS   8000U

/* Without a valid frame for this long, OTA mode reboots into the app (only if
 * the app is valid; otherwise there is nothing to boot and we keep waiting). */
#define OTA_IDLE_TIMEOUT_MS  120000U

UART_HandleTypeDef huart1;
ADC_HandleTypeDef hadc1;

/* ------------------------------------------------------------------ *
 * Minimal HAL plumbing
 * ------------------------------------------------------------------ */

/* HAL needs its 1 kHz tick; the CMSIS startup's weak SysTick_Handler is a dead
 * loop, so provide a real one. */
void SysTick_Handler(void) { HAL_IncTick(); }

/* Configure USART1 pins (PB6 TX / PB7 RX, AF7) — the RN4871 link. */
void HAL_UART_MspInit(UART_HandleTypeDef *huart) {
    if (huart->Instance != USART1)
        return;
    RCC_PeriphCLKInitTypeDef pclk = {0};
    pclk.PeriphClockSelection = RCC_PERIPHCLK_USART1;
    pclk.Usart1ClockSelection = RCC_USART1CLKSOURCE_PCLK2;
    HAL_RCCEx_PeriphCLKConfig(&pclk);

    __HAL_RCC_USART1_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_6 | GPIO_PIN_7;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Alternate = GPIO_AF7_USART1;
    HAL_GPIO_Init(GPIOB, &g);
    /* Polling only — no USART1 NVIC interrupt in the bootloader. */
}

static void clock_config(void) {
    /* HSI 16 MHz, no PLL — identical to the application's clock. */
    RCC_OscInitTypeDef osc = {0};
    RCC_ClkInitTypeDef clk = {0};
    HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);
    osc.OscillatorType = RCC_OSCILLATORTYPE_HSI;
    osc.HSIState = RCC_HSI_ON;
    osc.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    osc.PLL.PLLState = RCC_PLL_NONE;
    HAL_RCC_OscConfig(&osc);
    clk.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK |
                    RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
    clk.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider = RCC_HCLK_DIV1;
    clk.APB2CLKDivider = RCC_HCLK_DIV1;
    HAL_RCC_ClockConfig(&clk, FLASH_LATENCY_0);
}

static void gpio_config(void) {
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIO_InitTypeDef g = {0};
    g.Pin = STATUS_LED_PIN;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Pull = GPIO_NOPULL;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(STATUS_LED_PORT, &g);
    HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_RESET);
}

/* Single-channel polled ADC on PA0 (Hall button). */
static void adc_config(void) {
    RCC_PeriphCLKInitTypeDef p = {0};
    p.PeriphClockSelection = RCC_PERIPHCLK_ADC12;
    p.Adc12ClockSelection = RCC_ADC12CLKSOURCE_SYSCLK;
    HAL_RCCEx_PeriphCLKConfig(&p);
    __HAL_RCC_ADC12_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_0;
    g.Mode = GPIO_MODE_ANALOG;
    g.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOA, &g);

    hadc1.Instance = ADC1;
    hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV1;
    hadc1.Init.Resolution = ADC_RESOLUTION_12B;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
    hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    hadc1.Init.LowPowerAutoWait = DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.NbrOfConversion = 1;
    hadc1.Init.DiscontinuousConvMode = DISABLE;
    hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
    hadc1.Init.OversamplingMode = DISABLE;
    if (HAL_ADC_Init(&hadc1) != HAL_OK)
        return;

    ADC_ChannelConfTypeDef s = {0};
    s.Channel = ADC_CHANNEL_1;   /* PA0 = ADC1_IN1 */
    s.Rank = ADC_REGULAR_RANK_1;
    s.SamplingTime = ADC_SAMPLETIME_247CYCLES_5;
    s.SingleDiff = ADC_SINGLE_ENDED;
    s.OffsetNumber = ADC_OFFSET_NONE;
    s.Offset = 0;
    HAL_ADC_ConfigChannel(&hadc1, &s);
    HAL_ADCEx_Calibration_Start(&hadc1, ADC_SINGLE_ENDED);
}

/* True if the Hall button is held (magnet present). Averages a few samples so a
 * single noisy reading can neither force nor suppress recovery mode. */
static uint8_t button_held(void) {
    uint32_t acc = 0;
    const int n = 8;
    int got = 0;
    for (int i = 0; i < n; i++) {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
            acc += HAL_ADC_GetValue(&hadc1);
            got++;
        }
        WATCHDOG_KICK();
    }
    HAL_ADC_Stop(&hadc1);
    if (got == 0)
        return 0;   /* ADC unavailable: do not force OTA on a read failure */
    return (acc / got) > BUTTON_ADC_THRESHOLD;
}

static void uart_config(void) {
    huart1.Instance = USART1;
    huart1.Init.BaudRate = 115200;
    huart1.Init.WordLength = UART_WORDLENGTH_8B;
    huart1.Init.StopBits = UART_STOPBITS_1;
    huart1.Init.Parity = UART_PARITY_NONE;      /* 8N1 — matches the RN4871 */
    huart1.Init.Mode = UART_MODE_TX_RX;
    huart1.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    huart1.Init.OverSampling = UART_OVERSAMPLING_16;
    huart1.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
    huart1.Init.ClockPrescaler = UART_PRESCALER_DIV1;
    huart1.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
    HAL_UART_Init(&huart1);
}

/* ------------------------------------------------------------------ *
 * Backup registers (survive soft/IWDG reset, cleared on power loss)
 * ------------------------------------------------------------------ */

static void backup_access_enable(void) {
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWR_EnableBkUpAccess();
    __HAL_RCC_RTCAPB_CLK_ENABLE();
}
static uint32_t bkp_read(uint32_t idx)  { return (&TAMP->BKP0R)[idx]; }
static void     bkp_write(uint32_t idx, uint32_t v) { (&TAMP->BKP0R)[idx] = v; }

/* A flash double-bit ECC error raises an NMI on read. The realistic cause is the
 * marker page: power lost while it was being erased or programmed. The startup
 * file's default handler is an endless loop, and since the same word is read on
 * every boot that would be a permanent brick. Record that the app slot cannot be
 * read and reset; app_valid() then reports "invalid" without touching it, and
 * OTA mode is entered. The next START erases the damaged pages. */
void NMI_Handler(void) {
    if (FLASH->ECCR & FLASH_ECCR_ECCD) {
        FLASH->ECCR |= FLASH_ECCR_ECCD;   /* write 1 to clear */
        backup_access_enable();
        bkp_write(BKP_APP_UNREADABLE, APP_UNREADABLE_MAGIC);
        __DSB();
    }
    NVIC_SystemReset();
}

/* ------------------------------------------------------------------ *
 * CRC
 * ------------------------------------------------------------------ */

/* Standard zlib/PKZIP CRC-32 (reflected, poly 0xEDB88320) — matches
 * java.util.zip.CRC32 on the phone. */
static uint32_t crc32_calc(const uint8_t *data, uint32_t len) {
    uint32_t crc = 0xFFFFFFFFU;
    for (uint32_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = -(crc & 1U);
            crc = (crc >> 1) ^ (0xEDB88320U & mask);
        }
        if ((i & 0x3FFU) == 0)
            WATCHDOG_KICK();
    }
    return ~crc;
}

/* CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) — frame integrity. */
static uint16_t crc16_ccitt(const uint8_t *data, uint32_t len) {
    uint16_t crc = 0xFFFFU;
    for (uint32_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x8000U) ? (uint16_t)((crc << 1) ^ 0x1021U) : (uint16_t)(crc << 1);
    }
    return crc;
}

/* ------------------------------------------------------------------ *
 * Flash — app image staging (guarded so it can never touch the bootloader)
 * ------------------------------------------------------------------ */

static uint32_t flash_write_addr;      /* next byte address to program */
static uint8_t  flash_dw_buf[8];       /* pending sub-doubleword bytes */
static uint32_t flash_dw_count;

/* Diagnostics for the last flash failure, reported back to the app in the error
 * frame and readable over SWD. */
static volatile uint32_t g_flash_err = 0;   /* FLASH_SR error bits (program) or HAL error (erase) */
static volatile uint32_t g_flash_addr = 0;  /* address / page base of the failure */

/* All FLASH_SR error flags for this part. */
#define FLASH_SR_ERR_MASK (FLASH_SR_OPERR | FLASH_SR_PROGERR | FLASH_SR_WRPERR | \
    FLASH_SR_PGAERR | FLASH_SR_SIZERR | FLASH_SR_PGSERR | FLASH_SR_MISERR | \
    FLASH_SR_FASTERR | FLASH_SR_RDERR | FLASH_SR_OPTVERR)

static uint8_t page_in_app_region(uint32_t page) {
    return (page >= APP_START_PAGE) && (page <= META_PAGE);
}

/* Program one 64-bit doubleword, executed FROM RAM. On this single-bank device a
 * flash instruction-fetch stall must never land between the two 32-bit stores of
 * a doubleword program, or the controller flags a programming-sequence error.
 * Running this routine from RAM guarantees no flash access happens during the
 * sequence — which the settings code (tiny writes, always cache-hot) got away
 * with but a full ~47 KB image write does not. Returns 0 on success, else the
 * FLASH_SR error bits. */
__attribute__((section(".RamFunc"), noinline))
static uint32_t ram_program_dw(uint32_t addr, uint32_t lo, uint32_t hi) {
    while (FLASH->SR & FLASH_SR_BSY) { }
    FLASH->SR = FLASH_SR_ERR_MASK | FLASH_SR_EOP;   /* clear stale flags */
    FLASH->CR |= FLASH_CR_PG;
    *(volatile uint32_t *)(addr)     = lo;
    __ISB();
    *(volatile uint32_t *)(addr + 4) = hi;
    while (FLASH->SR & FLASH_SR_BSY) { }
    uint32_t err = FLASH->SR & FLASH_SR_ERR_MASK;
    FLASH->SR = FLASH_SR_EOP;                        /* clear EOP */
    FLASH->CR &= ~FLASH_CR_PG;
    return err;
}

/* Erase the metadata page FIRST (invalidate the app), then the app pages.
 * Flash is left unlocked on success (the transfer keeps writing) and locked
 * again on any failure so a stray write can never slip through afterwards. */
static uint8_t flash_begin(void) {
    HAL_FLASH_Unlock();
    /* Clear every stale error flag (OPTVERR on virgin parts, or one left by a
     * failed program): the HAL refuses to erase while any of them is set. */
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_SR_ERRORS);
    FLASH_EraseInitTypeDef e = {0};
    uint32_t err = 0;

    /* 1. metadata page (page 59) — app is now invalid */
    if (!page_in_app_region(META_PAGE)) { HAL_FLASH_Lock(); return 0; }
    e.TypeErase = FLASH_TYPEERASE_PAGES;
    e.Page = META_PAGE;
    e.NbPages = 1;
    if (HAL_FLASHEx_Erase(&e, &err) != HAL_OK) {
        g_flash_err = HAL_FLASH_GetError(); g_flash_addr = META_ADDR;
        HAL_FLASH_Lock(); return 0;
    }

    /* 2. application pages (8..58) */
    if (!page_in_app_region(APP_START_PAGE) || !page_in_app_region(META_PAGE - 1)) { HAL_FLASH_Lock(); return 0; }
    e.Page = APP_START_PAGE;
    e.NbPages = META_PAGE - APP_START_PAGE;   /* pages 8..58 */
    WATCHDOG_KICK();
    if (HAL_FLASHEx_Erase(&e, &err) != HAL_OK) {
        g_flash_err = HAL_FLASH_GetError(); g_flash_addr = APP_BASE;
        HAL_FLASH_Lock(); return 0;
    }
    WATCHDOG_KICK();
    bkp_write(BKP_APP_UNREADABLE, 0);   /* everything is freshly erased: readable again */

    flash_write_addr = APP_BASE;
    flash_dw_count = 0;
    return 1;
}

static uint8_t flash_program_dw(uint32_t addr, const uint8_t *b8) {
    /* Guard: only ever program the app image region and its metadata page
     * [APP_BASE, META_ADDR + one page) — i.e. pages 8..59. This still refuses
     * the bootloader (below APP_BASE) and the user-data pages 60..63 (at and
     * above META_ADDR + FLASH_PAGE_BYTES = 0x0801E000). The metadata marker is
     * written AT META_ADDR, so the upper bound must include that page. */
    if (addr < APP_BASE || (addr + 8U) > (META_ADDR + FLASH_PAGE_BYTES))
        return 0;
    uint32_t lo, hi;
    memcpy(&lo, b8, 4);
    memcpy(&hi, b8 + 4, 4);
    uint32_t err = ram_program_dw(addr, lo, hi);
    if (err) {
        g_flash_err = err;
        g_flash_addr = addr;
        return 0;
    }
    return 1;
}

/* Append received bytes, programming complete 64-bit doublewords as they fill. */
static uint8_t flash_write_bytes(const uint8_t *data, uint32_t len) {
    for (uint32_t i = 0; i < len; i++) {
        flash_dw_buf[flash_dw_count++] = data[i];
        if (flash_dw_count == 8) {
            if (!flash_program_dw(flash_write_addr, flash_dw_buf))
                return 0;
            flash_write_addr += 8;
            flash_dw_count = 0;
            WATCHDOG_KICK();
        }
    }
    return 1;
}

/* Program any trailing 1..7 bytes, padded with 0xFF. */
static uint8_t flash_finish(void) {
    if (flash_dw_count > 0) {
        while (flash_dw_count < 8)
            flash_dw_buf[flash_dw_count++] = 0xFF;
        if (!flash_program_dw(flash_write_addr, flash_dw_buf))
            return 0;
        flash_write_addr += 8;
        flash_dw_count = 0;
    }
    return 1;
}

/* Write the valid-marker LAST, after a verified image. */
static uint8_t flash_write_meta(uint32_t length, uint32_t crc) {
    uint8_t b[8];
    uint32_t magic = APP_META_MAGIC, zero = 0;
    memcpy(b, &magic, 4); memcpy(b + 4, &length, 4);
    if (!flash_program_dw(META_ADDR + 0, b)) return 0;   /* magic, length */
    memcpy(b, &crc, 4);   memcpy(b + 4, &zero, 4);
    if (!flash_program_dw(META_ADDR + 8, b)) return 0;   /* crc32, reserved */
    return 1;
}

/* ------------------------------------------------------------------ *
 * App validity + launch
 * ------------------------------------------------------------------ */

static uint8_t app_valid(void) {
    if (bkp_read(BKP_APP_UNREADABLE) == APP_UNREADABLE_MAGIC)
        return 0;   /* reading it would raise the ECC NMI again */
    const AppMeta *m = (const AppMeta *)META_ADDR;
    if (m->magic != APP_META_MAGIC)
        return 0;
    if (m->length == 0 || m->length > APP_MAX_LEN)
        return 0;
    if (crc32_calc((const uint8_t *)APP_BASE, m->length) != m->crc32)
        return 0;
    /* Vector-table sanity: initial SP in RAM, reset vector in the app slot. */
    uint32_t sp = *(volatile uint32_t *)APP_BASE;
    uint32_t pc = *(volatile uint32_t *)(APP_BASE + 4);
    if (sp < 0x20000000U || sp > 0x20008000U)
        return 0;
    if (pc < APP_BASE || pc >= META_ADDR)
        return 0;
    return 1;
}

static void jump_to_app(void) {
    uint32_t sp = *(volatile uint32_t *)APP_BASE;
    uint32_t pc = *(volatile uint32_t *)(APP_BASE + 4);

    HAL_ADC_DeInit(&hadc1);
    HAL_UART_DeInit(&huart1);
    HAL_DeInit();
    HAL_RCC_DeInit();
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL = 0;
    __disable_irq();
    SCB->VTOR = APP_BASE;
    __set_MSP(sp);
    __enable_irq();
    ((void (*)(void))pc)();
    while (1) { }   /* never returns */
}

/* ------------------------------------------------------------------ *
 * Framed protocol over USART1
 * ------------------------------------------------------------------ */

static uint8_t rx_buf[OTA_MAX_PAYLOAD];

static void tx_frame(uint8_t type, const uint8_t *payload, uint16_t plen) {
    uint8_t hdr[4];
    hdr[0] = OTA_SOF;
    hdr[1] = type;
    hdr[2] = (uint8_t)(plen & 0xFF);
    hdr[3] = (uint8_t)(plen >> 8);
    uint8_t crcbuf[3 + OTA_MAX_PAYLOAD];
    crcbuf[0] = type;
    crcbuf[1] = hdr[2];
    crcbuf[2] = hdr[3];
    if (plen)
        memcpy(crcbuf + 3, payload, plen);
    uint16_t crc = crc16_ccitt(crcbuf, 3 + plen);
    uint8_t tail[2] = { (uint8_t)(crc & 0xFF), (uint8_t)(crc >> 8) };

    HAL_UART_Transmit(&huart1, hdr, 4, 200);
    if (plen)
        HAL_UART_Transmit(&huart1, (uint8_t *)payload, plen, 500);
    HAL_UART_Transmit(&huart1, tail, 2, 200);
}

static void reply_ack(const uint8_t *payload, uint16_t plen) { tx_frame(OTA_RSP_ACK, payload, plen); }
static void reply_nack(uint8_t reason)  { tx_frame(OTA_RSP_NACK, &reason, 1); }
static void reply_error(uint8_t reason) { tx_frame(OTA_RSP_ERROR, &reason, 1); }

/* Error reply carrying the last flash diagnostics: [reason, err(4 LE), addr(4 LE)].
 * The app shows err/addr to make a flash failure diagnosable without a debugger. */
static void reply_error_flash(uint8_t reason) {
    uint8_t p[9];
    p[0] = reason;
    p[1] = (uint8_t)(g_flash_err);       p[2] = (uint8_t)(g_flash_err >> 8);
    p[3] = (uint8_t)(g_flash_err >> 16); p[4] = (uint8_t)(g_flash_err >> 24);
    p[5] = (uint8_t)(g_flash_addr);      p[6] = (uint8_t)(g_flash_addr >> 8);
    p[7] = (uint8_t)(g_flash_addr >> 16);p[8] = (uint8_t)(g_flash_addr >> 24);
    tx_frame(OTA_RSP_ERROR, p, 9);
}

static int rx_byte(uint8_t *b, uint32_t timeout_ms) {
    return HAL_UART_Receive(&huart1, b, 1, timeout_ms) == HAL_OK;
}

/*
 * Receive one framed packet. Returns 1 with type, plen and rx_buf filled on a
 * CRC-valid frame; 0 on timeout or malformed input (caller loops → resync).
 * While hunting for SOF, non-SOF bytes are discarded, which filters the
 * RN4871's inline "%...%" status strings.
 */
static int rx_frame(uint8_t *type, uint16_t *plen) {
    uint8_t b;
    /* Hunt for SOF (short timeout so the outer loop keeps blinking/kicking). */
    if (!rx_byte(&b, 100))
        return 0;
    if (b != OTA_SOF)
        return 0;

    uint8_t t, ll, lh;
    if (!rx_byte(&t, 50))  return 0;
    if (!rx_byte(&ll, 50)) return 0;
    if (!rx_byte(&lh, 50)) return 0;
    uint16_t len = (uint16_t)ll | ((uint16_t)lh << 8);
    if (len > OTA_MAX_PAYLOAD)
        return 0;   /* malformed — resync */
    for (uint16_t i = 0; i < len; i++) {
        if (!rx_byte(&rx_buf[i], 50))
            return 0;
    }
    uint8_t cl, ch;
    if (!rx_byte(&cl, 50)) return 0;
    if (!rx_byte(&ch, 50)) return 0;
    uint16_t rx_crc = (uint16_t)cl | ((uint16_t)ch << 8);

    uint8_t crcbuf[3 + OTA_MAX_PAYLOAD];
    crcbuf[0] = t; crcbuf[1] = ll; crcbuf[2] = lh;
    if (len)
        memcpy(crcbuf + 3, rx_buf, len);
    if (crc16_ccitt(crcbuf, 3 + len) != rx_crc) {
        reply_nack(OTA_ERR_BAD_CRC);
        return 0;
    }
    *type = t;
    *plen = len;
    return 1;
}

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* ------------------------------------------------------------------ *
 * OTA receive loop — never returns; left via system reset after a completed
 * update, or after OTA_IDLE_TIMEOUT_MS of silence when the app is valid
 * ------------------------------------------------------------------ */

/* Returns only when `by_button` is set (OTA mode was forced with the button) and
 * the button is released and pressed again before an update has started: someone
 * who held it too long on the way to the settings menu must not be stuck here. */
static void ota_loop(uint8_t by_button) {
    enum { WAIT_START, RECEIVING } state = WAIT_START;
    uint32_t image_len = 0, image_crc = 0, recv_offset = 0;
    uint32_t blink_prev = 0;
    uint32_t last_frame = HAL_GetTick();
    uint32_t button_prev = 0;
    uint8_t  button_released = 0;

    for (;;) {
        WATCHDOG_KICK();
        /* Fast blink = OTA mode. */
        if (HAL_GetTick() - blink_prev >= 150) {
            HAL_GPIO_TogglePin(STATUS_LED_PORT, STATUS_LED_PIN);
            blink_prev = HAL_GetTick();
        }

        uint8_t type;
        uint16_t plen;
        if (!rx_frame(&type, &plen)) {
            /* Way out to the settings menu: first the release, then a new press.
             * Sampling is rate limited so that no UART bytes are lost to it. */
            if (by_button && state == WAIT_START && HAL_GetTick() - button_prev >= 30) {
                button_prev = HAL_GetTick();
                if (button_held() == button_released) {
                    HAL_Delay(10);      /* debounce */
                    if (button_held() == button_released) {
                        if (button_released && app_valid()) {
                            HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_RESET);
                            return;
                        }
                        button_released = 1;
                    }
                }
            }
            /* Nobody is updating us: do not leave the lamp dark until it is
             * unplugged. Once START has erased the app this never triggers. */
            if (HAL_GetTick() - last_frame >= OTA_IDLE_TIMEOUT_MS) {
                /* A read error may have been a one-off (supply dip): try again.
                 * If it was real, the next boot ends up here once more. */
                uint8_t retry = (bkp_read(BKP_APP_UNREADABLE) == APP_UNREADABLE_MAGIC);
                bkp_write(BKP_APP_UNREADABLE, 0);
                if (retry || app_valid())
                    NVIC_SystemReset();
                last_frame = HAL_GetTick();
            }
            continue;
        }
        last_frame = HAL_GetTick();

        switch (type) {
        case OTA_CMD_PING: {
            uint8_t hello[2] = { OTA_PROTO_VERSION, (uint8_t)app_valid() };
            tx_frame(OTA_RSP_HELLO, hello, 2);
            break;
        }
        case OTA_CMD_START:
            if (plen != 8) { reply_nack(OTA_ERR_BAD_LEN); break; }
            image_len = le32(rx_buf);
            image_crc = le32(rx_buf + 4);
            if (image_len == 0 || image_len > APP_MAX_LEN) { reply_nack(OTA_ERR_TOO_BIG); break; }
            if (!flash_begin()) { reply_nack(OTA_ERR_FLASH); break; }
            recv_offset = 0;
            state = RECEIVING;
            reply_ack(NULL, 0);
            break;

        case OTA_CMD_DATA: {
            if (state != RECEIVING) { reply_nack(OTA_ERR_BAD_STATE); break; }
            if (plen < 4)          { reply_nack(OTA_ERR_BAD_LEN);   break; }
            uint32_t offset = le32(rx_buf);
            uint32_t dlen = plen - 4;
            if (offset + dlen > image_len) { reply_nack(OTA_ERR_BAD_LEN); break; }
            if (offset == recv_offset) {
                if (!flash_write_bytes(rx_buf + 4, dlen)) { HAL_FLASH_Lock(); reply_error_flash(OTA_ERR_FLASH); state = WAIT_START; break; }
                recv_offset += dlen;
                uint8_t echo[4] = { rx_buf[0], rx_buf[1], rx_buf[2], rx_buf[3] };
                reply_ack(echo, 4);
            } else if (offset < recv_offset) {
                /* Duplicate (a lost ACK made the app resend) — already stored. */
                uint8_t echo[4] = { rx_buf[0], rx_buf[1], rx_buf[2], rx_buf[3] };
                reply_ack(echo, 4);
            } else {
                reply_nack(OTA_ERR_BAD_OFFSET);
            }
            break;
        }
        case OTA_CMD_END:
            if (state != RECEIVING)       { reply_nack(OTA_ERR_BAD_STATE); break; }
            if (recv_offset != image_len) { HAL_FLASH_Lock(); reply_error(OTA_ERR_BAD_LEN); state = WAIT_START; break; }
            if (!flash_finish())          { HAL_FLASH_Lock(); reply_error_flash(OTA_ERR_FLASH); state = WAIT_START; break; }
            WATCHDOG_KICK();
            if (crc32_calc((const uint8_t *)APP_BASE, image_len) != image_crc) {
                HAL_FLASH_Lock();
                reply_error(OTA_ERR_VERIFY);   /* marker NOT written → app stays invalid */
                state = WAIT_START;
                break;
            }
            if (!flash_write_meta(image_len, image_crc)) { HAL_FLASH_Lock(); reply_error_flash(OTA_ERR_FLASH); state = WAIT_START; break; }
            HAL_FLASH_Lock();
            tx_frame(OTA_RSP_DONE, NULL, 0);
            HAL_Delay(300);               /* let the reply reach the phone */
            NVIC_SystemReset();           /* reboot → bootloader validates → jumps to new app */
            break;

        case OTA_CMD_ABORT:
            HAL_FLASH_Lock();
            state = WAIT_START;
            reply_ack(NULL, 0);
            break;

        default:
            reply_nack(OTA_ERR_BAD_STATE);
            break;
        }
    }
}

/* Really held, not a sensor or supply transient at power-on: a lamp whose plug
 * bounces must start normally and not open the settings menu. */
static uint8_t button_held_steady(void) {
    for (int i = 0; i < 20; i++) {
        if (!button_held())
            return 0;
        HAL_Delay(10);
    }
    return 1;
}

/* Button held at power-on. LED solid while we wait. Returns 1 if it was held for
 * BUTTON_OTA_HOLD_MS (= force OTA mode), 0 if released earlier (= settings menu). */
static uint8_t button_held_for_ota(void) {
    uint32_t start = HAL_GetTick();
    HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_SET);
    while (HAL_GetTick() - start < BUTTON_OTA_HOLD_MS) {
        WATCHDOG_KICK();
        if (!button_held()) {
            HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_RESET);
            return 0;
        }
        HAL_Delay(10);
    }
    return 1;
}

int main(void) {
    HAL_Init();
    clock_config();
    gpio_config();
    adc_config();
    uart_config();
    backup_access_enable();
    WATCHDOG_KICK();

    /* Why did we reset? The flags accumulate until cleared, so clear them here:
     * the next boot must only see its own cause. */
    uint32_t reset_cause = RCC->CSR;
    __HAL_RCC_CLEAR_RESET_FLAGS();
    if (reset_cause & RCC_CSR_BORRSTF) {
        /* Power-on or brown-out. The backup registers survive a short supply dip,
         * so a weak battery or a bouncing connector would otherwise be counted as
         * a boot-looping image. Also retry reading an app flagged unreadable. */
        bkp_write(BKP_BOOT_ATTEMPTS, 0);
        bkp_write(BKP_APP_UNREADABLE, 0);
    }
    bkp_write(BKP_BOOT_REQUEST, BOOT_REQUEST_NONE);

    uint32_t ota_req  = bkp_read(BKP_OTA_REQUEST);
    uint32_t attempts = bkp_read(BKP_BOOT_ATTEMPTS);
    uint8_t  valid    = app_valid();
    uint8_t  ota      = (ota_req == OTA_REQUEST_MAGIC) || !valid || (attempts >= MAX_BOOT_ATTEMPTS);

    /* The button only counts at power-on, not when a software or watchdog reset
     * happens to hit while the rider is pressing it. */
    uint8_t  by_button = 0;
    uint8_t  power_on = !(reset_cause & (RCC_CSR_SFTRSTF | RCC_CSR_IWDGRSTF | RCC_CSR_WWDGRSTF));
    if (!ota && power_on && button_held_steady()) {
        if (button_held_for_ota())
            ota = by_button = 1;
        else
            bkp_write(BKP_BOOT_REQUEST, BOOT_REQUEST_MENU);
    }

    /* Enter OTA-receive mode if the app asked for it, the stored app is invalid,
     * the button is held long enough (guaranteed manual recovery, works after any
     * power cycle), or a CRC-valid image keeps resetting before confirming a good
     * boot (best-effort auto-recovery; the counter survives soft/IWDG resets but
     * not a power cycle, which is why the button path is the real guarantee). */
    if (ota) {
        /* Enter OTA mode. Consume the request and reset the boot counter so that,
         * after a successful flash + reboot, the new app gets a fresh set of
         * attempts instead of immediately re-trapping. */
        bkp_write(BKP_OTA_REQUEST, 0);
        bkp_write(BKP_BOOT_ATTEMPTS, 0);
        ota_loop(by_button);      /* only returns on a button press, see there */
        attempts = 0;
        bkp_write(BKP_BOOT_REQUEST, BOOT_REQUEST_MENU);
    }

    /* Normal boot: count this attempt (the app clears it once it is running),
     * then launch the verified application. */
    bkp_write(BKP_BOOT_ATTEMPTS, attempts + 1);
    jump_to_app();
    while (1) { }
}

void Error_Handler(void) {
    /* Something in HAL init failed. Do not brick: the IWDG (if running) will
     * reset us; on a fresh unit, sit with the LED on so it is visible. */
    __HAL_RCC_GPIOA_CLK_ENABLE();
    HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_SET);
    while (1) { WATCHDOG_KICK(); }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line) { (void)file; (void)line; }
#endif
