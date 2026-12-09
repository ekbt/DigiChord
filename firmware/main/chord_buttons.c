// 36 chord buttons wired as a 12 x 3 matrix.
// Columns are driven low one at a time (open-drain), rows are read.
// The last chord pressed stays selected after you let go, like on an Omnichord.

#include "chord_buttons.h"
#include "config.h"
#include "audio_out.h"
#include "synth.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "chords";

static const int     COL_PINS[MATRIX_COLS]  = MATRIX_COL_PINS;
static const int     ROW_PINS[MATRIX_ROWS]  = MATRIX_ROW_PINS;
static const uint8_t COL_ROOTS[MATRIX_COLS] = MATRIX_COL_ROOTS;

// root in bits 0-7, type in bits 8-15. One 32-bit write = safe across tasks.
// Starts as C major.
static volatile uint32_t s_current = 0;

chord_t chord_buttons_current(void)
{
    uint32_t v = s_current;
    chord_t c = {.root = (uint8_t)(v & 0xFF), .type = (chord_type_t)((v >> 8) & 0xFF)};
    return c;
}

static void set_current(chord_t c)
{
    s_current = (uint32_t)c.root | ((uint32_t)c.type << 8);
    char name[12];
    ESP_LOGI(TAG, "chord: %s", chord_name(c, name, sizeof(name)));
}

void chord_buttons_init(void)
{
    // Columns: open-drain. Level 1 = let go (floating), level 0 = pull low.
    uint64_t col_mask = 0;
    for (int c = 0; c < MATRIX_COLS; c++) col_mask |= 1ULL << COL_PINS[c];
    gpio_config_t col_cfg = {
        .pin_bit_mask = col_mask,
        .mode = GPIO_MODE_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&col_cfg));
    for (int c = 0; c < MATRIX_COLS; c++) gpio_set_level(COL_PINS[c], 1);

    // Rows: inputs. GPIO 34-39 have no internal pull-up (external 10k needed).
    for (int r = 0; r < MATRIX_ROWS; r++) {
        gpio_config_t row_cfg = {
            .pin_bit_mask = 1ULL << ROW_PINS[r],
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = (ROW_PINS[r] < 34) ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_ERROR_CHECK(gpio_config(&row_cfg));
    }

    // Sound button (BOOT button on the DevKit): pressed = low
    gpio_config_t snd_cfg = {
        .pin_bit_mask = 1ULL << PIN_SOUND_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&snd_cfg));
}

// Returns a bit per row that is pressed in column `c`
static uint8_t scan_column(int c)
{
    gpio_set_level(COL_PINS[c], 0);
    esp_rom_delay_us(5);   // let the line settle
    uint8_t mask = 0;
    for (int r = 0; r < MATRIX_ROWS; r++) {
        if (gpio_get_level(ROW_PINS[r]) == 0) mask |= (uint8_t)(1u << r);
    }
    gpio_set_level(COL_PINS[c], 1);
    return mask;
}

void chord_buttons_task(void *arg)
{
    (void)arg;
    uint8_t stable[MATRIX_COLS]   = {0};   // debounced state
    uint8_t last_raw[MATRIX_COLS] = {0};
    uint8_t same_count[MATRIX_COLS] = {0};

    TickType_t delay_ticks = pdMS_TO_TICKS(BUTTON_SCAN_MS);
    if (delay_ticks == 0) delay_ticks = 1;

    int sound = DEFAULT_SOUND;
    int snd_last = 1, snd_count = 0, snd_stable = 1;

    while (1) {
        // Sound button: debounced, one step per press
        int lvl = gpio_get_level(PIN_SOUND_BUTTON);
        if (lvl != snd_last) { snd_last = lvl; snd_count = 0; }
        else if (snd_count < DEBOUNCE_SCANS && ++snd_count == DEBOUNCE_SCANS && lvl != snd_stable) {
            snd_stable = lvl;
            if (lvl == 0) {
                sound = (sound + 1) % synth_sound_count();
                audio_request_sound(sound);
            }
        }

        for (int c = 0; c < MATRIX_COLS; c++) {
            uint8_t raw = scan_column(c);

            if (raw != last_raw[c]) {
                last_raw[c] = raw;
                same_count[c] = 0;
                continue;
            }
            if (same_count[c] >= DEBOUNCE_SCANS) continue;
            if (++same_count[c] < DEBOUNCE_SCANS || raw == stable[c]) continue;

            // Debounced change in this column
            uint8_t newly_pressed = raw & (uint8_t)~stable[c];
            stable[c] = raw;

            // Only react to presses, not releases. Letting go of a combo
            // one finger at a time must not change the chord on the way out.
            if (newly_pressed) {
                chord_t chord = {.root = COL_ROOTS[c], .type = chord_type_from_rows(raw)};
                set_current(chord);
            }
        }
        vTaskDelay(delay_ticks);
    }
}
