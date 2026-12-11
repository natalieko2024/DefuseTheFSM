// mic.c
// Natalie Ko
// nko@g.hmc.edu
// 2 Dec 2026
// PDM microphone (SAI1 + DMA2 + PDM2PCM library) feeds a Goertzel algorithm
// Based on Rai's LLM SAI/PDM test code (removed DAC output)

#include "stm32l432xx.h"
#include "pdm2pcm_glo.h"
#include "goertzel.h"
#include "mic.h"

#define PCM_SAMPLES  16U          // PCM samples per interrupt (DMA ping-pong buffer (1.024 ms))
#define PDM_BYTES    128U         // 16 samples × 64 bits / 8 = 128 bytes of PDM

static uint8_t  pdm_buf[PDM_BYTES * 2U] __attribute__((aligned(8)));   // raw PDM data from microphone, written by DMA.
                                                                         // Must be aligned: the PDM library reads it with multi-word loads
static int16_t  pcm[PCM_SAMPLES] __attribute__((aligned(8)));   // 16 samples produced by PDM filter

// PDM2PCM library state and configuration
static PDM_Filter_Handler_t pdm_h;
static PDM_Filter_Config_t  pdm_cfg;

// Goertzel window table and state
static float       gz_win[MIC_GZ_N];
static goertzel_t  gz;

// Results for main()
static volatile int block_ready = 0;
static float        level_out[GZ_MAX_TONES];
static float        energy_out;

// use PDM library to turns the 1-bit stream into 16-bit samples
// after 512-sample block finishes in Goertzel, copy results into _out variables, block_ready tells main() there are new values
// copy values so DMA interrupt can work on the next Goertzel block while main() reads finished block
static void process_half(uint8_t *in) {
    PDM_Filter(in, pcm, &pdm_h);                          // 128 PDM bytes -> 16 PCM samples
    if (gz_process(&gz, pcm, PCM_SAMPLES)) {              // a 512-sample block finished
        for (int t = 0; t < gz.n_tones; t++) level_out[t] = gz.level[t];
        energy_out  = gz.block_energy;
        block_ready = 1;
    }
}

// DMA interrupt: called when either half of the PDM buffer is full (ping-pong buffer for read/write)
// write to IFCR clears interrupt flag to prevent calling until next half is full
void DMA2_Channel1_IRQHandler(void) {
    if (DMA2->ISR & DMA_ISR_HTIF1) {                      // first half full (HTIF1)
        DMA2->IFCR = DMA_IFCR_CHTIF1;
        process_half(&pdm_buf[0]);
    }
    if (DMA2->ISR & DMA_ISR_TCIF1) {                      // second half full (TCIF1)
        DMA2->IFCR = DMA_IFCR_CTCIF1;
        process_half(&pdm_buf[PDM_BYTES]);
    }
}

int mic_read(float *levels, float *energy) {
    if (!block_ready) return 0;     // nothing new then just return
    NVIC_DisableIRQ(DMA2_Channel1_IRQn);    // don't let ISR update mid-copy, pause the DMA interrupt while we copy the results
                                            // need this otherwise interrupt can finish block halfway through copying, then main gets some values from block 1 and block 2
                                            // pause for only a few microseconds to prevent audio loss
    for (int t = 0; t < gz.n_tones; t++) levels[t] = level_out[t];      // copy values
    *energy     = energy_out;
    block_ready = 0;
    NVIC_EnableIRQ(DMA2_Channel1_IRQn); // resume interrupt, fill the next Goertzel block while main processes the previous one
    return 1;
}

void mic_init(const float *freqs, int n_tones) {
    // initialize Goertzel algorithm (see gortzel.c)
    gz_init(&gz, freqs, n_tones, MIC_FS, MIC_GZ_N, gz_win);

    // SAI1 clock: PLLSAI1_P = 4 MHz (MSI) * 28 / 7 = 16 MHz (independent of 80 MHz system clock)
    RCC->PLLCFGR    |= RCC_PLLCFGR_PLLSRC_MSI;
    RCC->PLLSAI1CFGR = (28U << RCC_PLLSAI1CFGR_PLLSAI1N_Pos) | RCC_PLLSAI1CFGR_PLLSAI1PEN;  // 4 MHz * 28 / 7 = 16 MHz
    RCC->CR         |= RCC_CR_PLLSAI1ON;        // start PLLSAI1
    while (!(RCC->CR & RCC_CR_PLLSAI1RDY)) {}   // wait until it's stable

    // peripheral clocks to use CRC, DMA2, SAI1
    RCC->AHB1ENR |= RCC_AHB1ENR_CRCEN | RCC_AHB1ENR_DMA2EN;
    RCC->AHB2ENR |= RCC_AHB2ENR_GPIOAEN;
    RCC->APB2ENR |= RCC_APB2ENR_SAI1EN;

    // PDM2PCM library
    CRC->CR = CRC_CR_RESET;     // reset and enable CRC
    pdm_h.bit_order        = PDM_FILTER_BIT_ORDER_MSB;  // bit packing 
    pdm_h.endianness       = PDM_FILTER_ENDIANNESS_LE;
    pdm_h.high_pass_tap    = 2122358088U;   // high pass filter strength (remove DC offset)
    pdm_h.in_ptr_channels  = 1;     // we have a mono mic
    pdm_h.out_ptr_channels = 1;
    PDM_Filter_Init(&pdm_h);

    pdm_cfg.decimation_factor     = PDM_FILTER_DEC_FACTOR_64;   // 64 bit per sample, 1 MHz PDM / 64 = 15.625 kHz PCM
    pdm_cfg.output_samples_number = PCM_SAMPLES;
    pdm_cfg.mic_gain              = 0;  // 0 digital gain (I tried higher but signal kept clipping D:)
    PDM_Filter_setConfig(&pdm_h, &pdm_cfg);

    // SAI1 block A pins: PA8 = SCK_A, PA10 = SD_A (AF13)
    GPIOA->MODER  = (GPIOA->MODER & ~(GPIO_MODER_MODE8_Msk | GPIO_MODER_MODE10_Msk)) |
                    (2U << GPIO_MODER_MODE8_Pos) | (2U << GPIO_MODER_MODE10_Pos);
    GPIOA->AFR[1] = (GPIOA->AFR[1] & ~(GPIO_AFRH_AFSEL8_Msk | GPIO_AFRH_AFSEL10_Msk)) |
                    (13U << GPIO_AFRH_AFSEL8_Pos) | (13U << GPIO_AFRH_AFSEL10_Pos);

    // connect DMA2 channel 1 to SAI1A requests
    DMA2_CSELR->CSELR    = (DMA2_CSELR->CSELR & ~DMA_CSELR_C1S_Msk) | (1U << DMA_CSELR_C1S_Pos);
    DMA2_Channel1->CPAR  = (uint32_t)&SAI1_Block_A->DR;
    DMA2_Channel1->CMAR  = (uint32_t)pdm_buf;
    DMA2_Channel1->CNDTR = PDM_BYTES * 2U;
    DMA2_Channel1->CCR   = DMA_CCR_CIRC | DMA_CCR_MINC | DMA_CCR_HTIE | DMA_CCR_TCIE | DMA_CCR_EN;
    NVIC_EnableIRQ(DMA2_Channel1_IRQn);

    // SAI set up last so DMA is ready to receive
    // master RX, 8-bit data, 16-bit frame (2 x 8-bit words per frame), 1 MHz SCK, sample clock edge matches mic L/R pin setting
    SAI1_Block_A->FRCR  = (15U << SAI_xFRCR_FRL_Pos);
    SAI1_Block_A->SLOTR = (1U << SAI_xSLOTR_NBSLOT_Pos) | (0x0003U << SAI_xSLOTR_SLOTEN_Pos);
    SAI1_Block_A->CR1   = (1U << SAI_xCR1_MODE_Pos) | (2U << SAI_xCR1_DS_Pos) |
                          SAI_xCR1_CKSTR | SAI_xCR1_DMAEN | SAI_xCR1_SAIEN;
}