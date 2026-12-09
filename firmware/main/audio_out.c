// Audio: turns strum-plate touches into notes of the current chord and streams
// the synth output to the PCM5102A over I2S (standard Philips I2S format).

#include "audio_out.h"
#include "chord_buttons.h"
#include "chords.h"
#include "config.h"
#include "strumplate.h"
#include "synth.h"
#include "driver/i2s_std.h"
#include "esp_log.h"

static i2s_chan_handle_t s_tx = NULL;
static volatile int s_requested_sound = -1;

void audio_request_sound(int index)
{
    s_requested_sound = index;
}

void audio_out_init(void)
{
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 4;
    chan_cfg.dma_frame_num = AUDIO_BLOCK_FRAMES;
    chan_cfg.auto_clear = true;
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &s_tx, NULL));

    i2s_std_config_t std_cfg = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = PIN_I2S_BCLK,
            .ws   = PIN_I2S_WS,
            .dout = PIN_I2S_DOUT,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(s_tx, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(s_tx));
}

void audio_task(void *arg)
{
    (void)arg;
    static int16_t buf[AUDIO_BLOCK_FRAMES * 2];

    while (1) {
        // Sound changes are applied here, between blocks, so the synth
        // is never rebuilt halfway through rendering
        int req = s_requested_sound;
        if (req >= 0) {
            s_requested_sound = -1;
            synth_set_sound(req);
            ESP_LOGI("audio", "sound: %s", synth_sound_name(req));
        }

        // Every new pad touch = one note of whatever chord is selected now
        int pad;
        while (xQueueReceive(strum_queue, &pad, 0) == pdTRUE) {
            int note = chord_pad_note(chord_buttons_current(), pad);
            if (note >= 0) synth_note_on(note);
        }

        synth_render(buf, AUDIO_BLOCK_FRAMES);

        // Blocks until the DMA has room, which also paces this loop
        size_t written = 0;
        i2s_channel_write(s_tx, buf, sizeof(buf), &written, portMAX_DELAY);
    }
}
