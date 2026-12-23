/* Toolkit-independent ASCII editable text area, K&R C. All offsets are bytes.
 * The gap is private to the implementation; use ta_get/ta_read for data. */
#ifndef WEDIT_TEXTAREA_H
#define WEDIT_TEXTAREA_H
#define TA_COLS 256
#define WTA_LEFT 1
#define WTA_RIGHT 2
#define WTA_UP 3
#define WTA_DOWN 4
#define WTA_HOME 5
#define WTA_END 6
#define WTA_PGUP 7
#define WTA_PGDN 8
#define WTA_FIRST 9
#define WTA_LAST 10
#define WTA_BACKSPACE 11
#define WTA_DELETE 12
typedef struct {
    char *data;
    int capacity, lo, hi, caret, anchor, top, left, rows, cols, goal;
    int lines, dirty;
} TextArea;
/* Drawing callback is called for runs of cells, including selected spaces.
 * Cursor callback receives zero-based visible row/column. */
extern int ta_init(), ta_len(), ta_get(), ta_replace(), ta_insert(), ta_delete();
extern int ta_read(), ta_line(), ta_col(), ta_pos(), ta_select_start(), ta_select_end();
extern int ta_test();
extern void ta_free(), ta_clear(), ta_view(), ta_reveal(), ta_scroll(), ta_move();
extern void ta_place(), ta_all(), ta_render();
#endif
