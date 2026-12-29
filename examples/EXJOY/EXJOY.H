/* Resource and command ids shared by EXJOY.C and EXJOY.RC. Plain #define lines only.
 * Knob and lamp pictures come in three sizes, one per screen width (160, 320, 640).
 * The lamps have a lit and an unlit picture for each size. */
#define ID_PAUSE      101
#define ID_CALIBRATE  102
#define ID_RESET      103
#define IDM_ABOUT     0x10      /* system menu: Windows keeps the last four bits for itself */

#define BM_KNOB160    201
#define BM_KNOB320    202
#define BM_KNOB640    203
#define BM_LAMP160N   211
#define BM_LAMP160F   212
#define BM_LAMP320N   213
#define BM_LAMP320F   214
#define BM_LAMP640N   215
#define BM_LAMP640F   216
