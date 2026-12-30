#ifndef VALLY_AUDIO_H
#define VALLY_AUDIO_H
#include "boot_info.h"
enum { AUDIO_UNAVAILABLE, AUDIO_IDLE, AUDIO_PLAYING, AUDIO_RECORDING, AUDIO_READY, AUDIO_ERROR };
int audio_init(void);
int audio_state(void);
void audio_poll(void);
const char *audio_backend(void);
vally_u32 audio_level(void);
vally_u32 audio_recorded_peak(void);
int audio_test_tone(void);
int audio_record(void);
int audio_play(const char *directory,const char *name);
int audio_play_recording(void);
int audio_saved_preview(void);
void audio_stop(void);
int audio_save(const char *directory,const char *name);
#endif
