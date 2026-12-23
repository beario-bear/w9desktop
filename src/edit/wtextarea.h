/* Native Windows/9000 adapter for the platform-independent TextArea.
 * The caller owns the Starbase descriptor, window, font, and event loop.
 * Activate an 8x16 Font Manager font before calling wta_draw. */
#ifndef WEDIT_WTEXTAREA_H
#define WEDIT_WTEXTAREA_H
#include "textarea.h"
#define WTA_CW 8
#define WTA_CH 16
extern void wta_draw();
/* Map a native keyboard packet into a TextArea navigation/edit command
 * (cmd nonzero) or an ASCII/control byte (byte >= 0). Returns 0 on ignore.
 * shift reports the native modifier independently. */
extern int wta_decode();
#endif
