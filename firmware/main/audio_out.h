#pragma once

void audio_out_init(void);
void audio_task(void *arg);

// Ask the audio task to switch instrument sound (safe from any task)
void audio_request_sound(int index);
