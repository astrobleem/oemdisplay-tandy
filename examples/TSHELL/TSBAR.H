#ifndef TSBAR_H
#define TSBAR_H

/* All positions are client pixels in the currently selected System font. */
typedef struct {
    int height, inset, buttonWidth, buttonHeight;
    int clockWidth, clockPad, textHeight;
} TSBAR;
void FAR TSBarMeasure(HWND owner, int width, TSBAR *bar);
#endif
