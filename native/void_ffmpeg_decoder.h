#ifndef VOID_FFMPEG_DECODER_H
#define VOID_FFMPEG_DECODER_H

#include <stddef.h>
#include "miniaudio.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ve_ffmpeg_source ve_ffmpeg_source;

ve_ffmpeg_source* ve_ffmpeg_open(const char* utf8_path, char* error, size_t error_capacity);
ma_data_source* ve_ffmpeg_data_source(ve_ffmpeg_source* source);
void ve_ffmpeg_close(ve_ffmpeg_source* source);

#ifdef __cplusplus
}
#endif

#endif
