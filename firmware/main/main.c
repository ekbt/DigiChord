// DigiChord - ESP32 + MPR121 strum plate + 12x3 chord matrix + PCM5102A
// DigiChord firmware by EK_Electronics (ekbt)
// Based on Omnichord-ESP32 by sydneyyangg: https://github.com/sydneyyangg/Omnichord-ESP32
// Rewritten for different hardware: MPR121 strum plate, 12x3 chord matrix, PCM5102A DAC

#include "audio_out.h"
#include "chord_buttons.h"
#include "config.h"
#include "strumplate.h"
#include "synth.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    synth_init(SAMPLE_RATE);
    chord_buttons_init();
    strumplate_init();
    audio_out_init();

    // Audio gets its own core and the highest priority so it never stutters
    xTaskCreatePinnedToCore(audio_task, "audio", 4096, NULL, 20, NULL, 1);
    xTaskCreatePinnedToCore(strumplate_task, "strum", 4096, NULL, 6, NULL, 0);
    xTaskCreatePinnedToCore(chord_buttons_task, "chords", 4096, NULL, 5, NULL, 0);
}
