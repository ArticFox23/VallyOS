#ifndef VALLY_AUDIO_H
#define VALLY_AUDIO_H
#include "boot_info.h"
enum { AUDIO_UNAVAILABLE, AUDIO_IDLE, AUDIO_PLAYING, AUDIO_RECORDING, AUDIO_READY, AUDIO_ERROR };
int audio_init(void);
int audio_state(void);
void audio_poll(void);
int audio_record(void);
int audio_play(const char *directory,const char *name);
void audio_stop(void);
int audio_save(const char *directory,const char *name);
#endif
