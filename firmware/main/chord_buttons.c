// 36 chord buttons wired as a 12 x 3 matrix.
// Columns are driven low one at a time (open-drain), rows are read.
// The last chord pressed stays selected after you let go, like on an Omnichord.

#include "chord_buttons.h"
#include <stdio.h>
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

#if DEBUG_LOG
    {
        static const char *K[12] = {"C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
        char line[160]; int n = 0;
        for (int c = 0; c < MATRIX_COLS && n < (int)sizeof(line) - 16; c++)
            n += snprintf(line + n, sizeof(line) - n, " %s=GPIO%d", K[COL_ROOTS[c]], COL_PINS[c]);
        ESP_LOGI(TAG, "debug on. %d chord columns:%s", MATRIX_COLS, line);
        ESP_LOGI(TAG, "rows: MAJ=GPIO%d MIN=GPIO%d 7TH=GPIO%d", ROW_PINS[0], ROW_PINS[1], ROW_PINS[2]);
    }
#endif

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

#if BUTTON_PROBE == 1
// Wiring probe: shows which two pins each button really connects.
// Every column pin is pulled low in turn; every other column and row pin is read.
// Changes from the idle state are printed. Chords are not played in this mode.
static void button_probe(void)
{
    enum { NP = MATRIX_COLS + MATRIX_ROWS };
    int pins[NP];
    for (int c = 0; c < MATRIX_COLS; c++) pins[c] = COL_PINS[c];
    for (int r = 0; r < MATRIX_ROWS; r++) pins[MATRIX_COLS + r] = ROW_PINS[r];

    // Columns: open-drain with internal pull-up so they can be read too
    for (int c = 0; c < MATRIX_COLS; c++) {
        gpio_set_direction(COL_PINS[c], GPIO_MODE_INPUT_OUTPUT_OD);
        gpio_set_pull_mode(COL_PINS[c], GPIO_PULLUP_ONLY);
        gpio_set_level(COL_PINS[c], 1);
    }
    vTaskDelay(pdMS_TO_TICKS(20));

    ESP_LOGW(TAG, "=== BUTTON WIRING PROBE ===");
    for (int i = 0; i < NP; i++) {
        if (gpio_get_level(pins[i]) == 0)
            ESP_LOGW(TAG, "GPIO%d reads LOW with nothing pressed: %s", pins[i],
                     i >= MATRIX_COLS ? "missing 10k pull-up to 3V3, or shorted to GND"
                                      : "shorted to GND");
    }
    ESP_LOGW(TAG, "Press ONE button at a time and read what it connects.");

    // link[a] = bitmask of pins that read low while column a is driven low
    uint32_t idle[MATRIX_COLS] = {0}, last[MATRIX_COLS] = {0};
    for (int pass = 0; ; pass++) {
        for (int a = 0; a < MATRIX_COLS; a++) {
            gpio_set_level(pins[a], 0);
            esp_rom_delay_us(20);
            uint32_t m = 0;
            for (int b = 0; b < NP; b++)
                if (b != a && gpio_get_level(pins[b]) == 0) m |= 1u << b;
            gpio_set_level(pins[a], 1);
            esp_rom_delay_us(20);

            if (pass == 0) {
                idle[a] = last[a] = m;
                for (int b = 0; b < NP; b++)
                    if (m & (1u << b))
                        ESP_LOGW(TAG, "GPIO%d and GPIO%d are joined with nothing pressed (short, or a button stuck)",
                                 pins[a], pins[b]);
                continue;
            }
            if (m == last[a]) continue;
            uint32_t on = m & ~last[a] & ~idle[a];
            for (int b = 0; b < NP; b++) {
                if (!(on & (1u << b))) continue;
                if (b >= MATRIX_COLS)
                    ESP_LOGI(TAG, "OK: column GPIO%d <-> row GPIO%d", pins[a], pins[b]);
                else
                    ESP_LOGW(TAG, "WRONG: column GPIO%d <-> column GPIO%d (this button joins two columns, it needs a row)",
                             pins[a], pins[b]);
            }
            last[a] = m;
        }
        vTaskDelay(pdMS_TO_TICKS(30));
    }
}
#endif

#if BUTTON_PROBE == 2
// Simple row monitor: all columns held LOW, rows watched directly.
static void button_monitor(void)
{
    static const char *RN[3] = {"top row (MAJ)", "middle row (MIN)", "bottom row (7TH)"};
    for (int c = 0; c < MATRIX_COLS; c++) {
        gpio_set_direction(COL_PINS[c], GPIO_MODE_INPUT_OUTPUT_OD);
        gpio_set_level(COL_PINS[c], 0);
    }
    ESP_LOGW(TAG, "=== ROW MONITOR: all columns held LOW ===");
    ESP_LOGW(TAG, "Each row pin should read 1. Pressing any button should make its row read 0.");
    int last[MATRIX_ROWS];
    for (int r = 0; r < MATRIX_ROWS; r++) last[r] = -1;
    int tick = 0;
    while (1) {
        for (int r = 0; r < MATRIX_ROWS; r++) {
            int v = gpio_get_level(ROW_PINS[r]);
            if (v != last[r] && last[r] != -1) {
                if (v == 0) {
                    // find the column: release all, pull one at a time
                    int found = -1;
                    for (int c = 0; c < MATRIX_COLS; c++) gpio_set_level(COL_PINS[c], 1);
                    for (int c = 0; c < MATRIX_COLS && found < 0; c++) {
                        gpio_set_level(COL_PINS[c], 0);
                        esp_rom_delay_us(30);
                        if (gpio_get_level(ROW_PINS[r]) == 0) found = c;
                        gpio_set_level(COL_PINS[c], 1);
                    }
                    for (int c = 0; c < MATRIX_COLS; c++) gpio_set_level(COL_PINS[c], 0);
                    if (found >= 0)
                        ESP_LOGI(TAG, "PRESS: GPIO%d %s went LOW, button on column GPIO%d",
                                 ROW_PINS[r], RN[r], COL_PINS[found]);
                    else
                        ESP_LOGW(TAG, "GPIO%d %s went LOW but no column matches (row touching GND?)",
                                 ROW_PINS[r], RN[r]);
                } else {
                    ESP_LOGI(TAG, "release: GPIO%d back HIGH", ROW_PINS[r]);
                }
            }
            last[r] = v;
        }
        if (++tick >= 50) {   // once a second
            tick = 0;
            ESP_LOGI(TAG, "levels: GPIO%d=%d GPIO%d=%d GPIO%d=%d  (1 = idle OK, 0 = pressed or no pull-up)",
                     ROW_PINS[0], gpio_get_level(ROW_PINS[0]), ROW_PINS[1], gpio_get_level(ROW_PINS[1]),
                     ROW_PINS[2], gpio_get_level(ROW_PINS[2]));
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
#endif

void chord_buttons_task(void *arg)
{
    (void)arg;
#if BUTTON_PROBE == 2
    button_monitor();
#elif BUTTON_PROBE
    button_probe();
#endif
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
#if DEBUG_LOG
            static const char *ROW_NAMES[3] = {"MAJ", "MIN", "7TH"};
            static const char *KEY_NAMES[12] = {"C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
            uint8_t released = stable[c] & (uint8_t)~raw;
            for (int r = 0; r < MATRIX_ROWS; r++) {
                if ((newly_pressed | released) & (1u << r)) {
                    ESP_LOGI(TAG, "button %s: %s %s  (column GPIO%d, row GPIO%d)",
                             (newly_pressed & (1u << r)) ? "PRESSED " : "released",
                             KEY_NAMES[COL_ROOTS[c]], ROW_NAMES[r], COL_PINS[c], ROW_PINS[r]);
                }
            }
#endif
            stable[c] = raw;

            // Only react to presses, not releases. Letting go of a combo
            // one finger at a time must not change the chord on the way out.
            if (newly_pressed) {
                chord_t chord = {.root = COL_ROOTS[c], .type = chord_type_from_rows(raw)};
                set_current(chord);
#if BUTTON_PLAYS_CHORD
                audio_request_chord_strum();
#endif
            }
        }
        vTaskDelay(delay_ticks);
    }
}
