// Reads the files that the gallery can show: AVI (MJPEG pictures with PCM or
// IMA ADPCM sound), WAV, MP3, JPEG and MPO.
#pragma once
#include "jpegdec.h"
#include "stamp.h"

typedef enum { M_VIDEO, M_PICTURE, M_AUDIO } MediaKind;
typedef struct Media Media;

bool   media_kind(const char *name, MediaKind *k);         // by file extension
Media *media_open(const char *path, MediaKind k, const char **why);
void   media_close(Media *m);

int    media_seconds(const Media *m);
bool   media_date(const Media *m, Stamp *s);
double media_fps(const Media *m);                          // 0 = no moving picture
int    media_frames(const Media *m);

// Draws a picture as large as fits in the middle of the canvas and paints the
// rest with `back`. *at becomes the number of the picture really shown.
bool   media_draw(Media *m, int frame, Canvas c, uint16_t back, int *at);
// The right eye of a 3D photo, after media_draw() has drawn the left. False if it is not 3D.
bool   media_draw_right(Media *m, Canvas c, uint16_t back);
// For a console held like a book: turned 1 = top screen on the left, 2 = on the right, 0 = normally.
// fine: decodes at full size, for pictures that do not move.
bool   media_draw_turned(Media *m, int frame, Canvas c, uint16_t back, int turned, bool fine);
bool   media_tall(const Media *m);                         // of the picture drawn last
// The same, but filling the canvas and cutting off what is too much.
bool   media_thumb(Media *m, Canvas c, uint16_t back);

int    media_rate(const Media *m);                         // 0 = no sound
int    media_channels(const Media *m);
void   media_seek_sound(Media *m, double seconds);
int    media_sound(Media *m, int16_t *out, int max);       // samples per channel, 0 = end

// Date and length without opening the whole file.
bool   media_peek(const char *path, Stamp *s);
