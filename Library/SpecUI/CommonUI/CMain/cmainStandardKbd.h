/*
 * cmainStandardKbd.h -- after cmainStandardKbd.def: the standard floating keyboard
 */
#ifndef __CMAIN_STANDARD_KBD_H
#define __CMAIN_STANDARD_KBD_H

#define STD_KEY_WIDTH	(20) /* size of keys */
#define STD_KEY_HEIGHT	(19) /* size of keys */
#define STD_ROW_1_T	(5) /* numbers */
#define STD_ROW_1_B	(STD_ROW_1_T + STD_KEY_HEIGHT)
#define STD_ROW_2_T	(STD_ROW_1_T + STD_KEY_HEIGHT) /* qwerty */
#define STD_ROW_2_B	(STD_ROW_2_T + STD_KEY_HEIGHT)
#define STD_ROW_3_T	(STD_ROW_2_T + STD_KEY_HEIGHT) /* asdfgh */
#define STD_ROW_3_B	(STD_ROW_3_T + STD_KEY_HEIGHT)
#define STD_ROW_4_T	(STD_ROW_3_T + STD_KEY_HEIGHT) /* zxcvbn */
#define STD_ROW_4_B	(STD_ROW_4_T + STD_KEY_HEIGHT)
#define STD_ROW_5_T	(STD_ROW_4_T + STD_KEY_HEIGHT) /* <space> */
#define STD_ROW_5_B	(STD_ROW_5_T + STD_KEY_HEIGHT)
#define STD_LEFT_MARGIN	(1)
#define STD_ROW_1_L	(7 + STD_LEFT_MARGIN)
#define STD_ROW_1_R	(STD_ROW_1_L + STD_KEY_WIDTH)
#define STD_ROW_2_L	(STD_ROW_1_L + 8)
#define STD_ROW_2_R	(STD_ROW_2_L + STD_KEY_WIDTH)
#define STD_ROW_3_L	(STD_ROW_2_L + 8)
#define STD_ROW_3_R	(STD_ROW_3_L + STD_KEY_WIDTH)
#define STD_ROW_4_L	(STD_ROW_3_L + 8)
#define STD_ROW_4_R	(STD_ROW_4_L + STD_KEY_WIDTH)
#define STD_ROW_5_L	(STD_ROW_4_L + 9)
#define STD_ROW_5_R	(STD_ROW_5_L + STD_KEY_WIDTH)
#define STD_MAIN_RIGHT	(15 * STD_KEY_WIDTH + STD_ROW_1_L)
#define STANDARD_GUESSTIMATE_OF_FLOATING_KBD_WIDTH	(334)

#ifdef CMAIN_KBD_LAYOUTS
/* the keys by scan code (from 1): top, left, bottom, right, exists */
static const KeyPic StdKeyboardLayout[KBD_LAYOUT_LENGTH] = {
    { 0, 0, 0, 0, FALSE }, /* 01 (escape) no ESC key */
    { STD_ROW_1_T, STD_KEY_WIDTH*1 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*1 + STD_ROW_1_R, TRUE }, /* 02 */
    { STD_ROW_1_T, STD_KEY_WIDTH*2 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*2 + STD_ROW_1_R, TRUE }, /* 03 */
    { STD_ROW_1_T, STD_KEY_WIDTH*3 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*3 + STD_ROW_1_R, TRUE }, /* 04 */
    { STD_ROW_1_T, STD_KEY_WIDTH*4 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*4 + STD_ROW_1_R, TRUE }, /* 05 */
    { STD_ROW_1_T, STD_KEY_WIDTH*5 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*5 + STD_ROW_1_R, TRUE }, /* 06, */
    { STD_ROW_1_T, STD_KEY_WIDTH*6 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*6 + STD_ROW_1_R, TRUE }, /* 07, */
    { STD_ROW_1_T, STD_KEY_WIDTH*7 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*7 + STD_ROW_1_R, TRUE }, /* 08 */
    { STD_ROW_1_T, STD_KEY_WIDTH*8 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*8 + STD_ROW_1_R, TRUE }, /* 09 */
    { STD_ROW_1_T, STD_KEY_WIDTH*9 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*9 + STD_ROW_1_R, TRUE }, /* 0a */
    { STD_ROW_1_T, STD_KEY_WIDTH*10 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*10 + STD_ROW_1_R, TRUE }, /* 0b */
    { STD_ROW_1_T, STD_KEY_WIDTH*11 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*11 + STD_ROW_1_R, TRUE }, /* 0c */
    { STD_ROW_1_T, STD_KEY_WIDTH*12 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*12 + STD_ROW_1_R, TRUE }, /* 0d */
    { STD_ROW_1_T, STD_KEY_WIDTH*14 + STD_ROW_1_L, STD_ROW_1_B, STD_MAIN_RIGHT, TRUE }, /* 0e (backspace) */
    { STD_ROW_2_T, STD_LEFT_MARGIN, STD_ROW_2_B, STD_KEY_WIDTH*1 + STD_ROW_2_L, TRUE }, /* 0f	(TAB) */
    { STD_ROW_2_T, STD_KEY_WIDTH*1 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*1 + STD_ROW_2_R, TRUE }, /* 10 */
    { STD_ROW_2_T, STD_KEY_WIDTH*2 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*2 + STD_ROW_2_R, TRUE }, /* 11 */
    { STD_ROW_2_T, STD_KEY_WIDTH*3 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*3 + STD_ROW_2_R, TRUE }, /* 12 */
    { STD_ROW_2_T, STD_KEY_WIDTH*4 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*4 + STD_ROW_2_R, TRUE }, /* 13 */
    { STD_ROW_2_T, STD_KEY_WIDTH*5 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*5 + STD_ROW_2_R, TRUE }, /* 14 */
    { STD_ROW_2_T, STD_KEY_WIDTH*6 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*6 + STD_ROW_2_R, TRUE }, /* 15 */
    { STD_ROW_2_T, STD_KEY_WIDTH*7 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*7 + STD_ROW_2_R, TRUE }, /* 16 */
    { STD_ROW_2_T, STD_KEY_WIDTH*8 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*8 + STD_ROW_2_R, TRUE }, /* 17 */
    { STD_ROW_2_T, STD_KEY_WIDTH*9 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*9 + STD_ROW_2_R, TRUE }, /* 18 */
    { STD_ROW_2_T, STD_KEY_WIDTH*10 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*10 + STD_ROW_2_R, TRUE }, /* 19 */
    { STD_ROW_2_T, STD_KEY_WIDTH*11 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*11 + STD_ROW_2_R, TRUE }, /* 1a */
    { STD_ROW_2_T, STD_KEY_WIDTH*12 + STD_ROW_2_L, STD_ROW_2_B, STD_KEY_WIDTH*12 + STD_ROW_2_R, TRUE }, /* 1b */
    { STD_ROW_3_T, STD_KEY_WIDTH*12 + STD_ROW_3_L, STD_ROW_3_B, STD_MAIN_RIGHT, TRUE }, /* 1c (ENTER) */
    { STD_ROW_5_T, STD_LEFT_MARGIN, STD_ROW_5_B, STD_KEY_WIDTH*4 + STD_ROW_1_L, TRUE }, /* STD_ROW_5_B, STD_KEY_WIDTH*4 + STD_ROW_1_L, 1d (CTRL) */
    { STD_ROW_3_T, STD_KEY_WIDTH*1 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*1 + STD_ROW_3_R, TRUE }, /* 1e */
    { STD_ROW_3_T, STD_KEY_WIDTH*2 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*2 + STD_ROW_3_R, TRUE }, /* 1f */
    { STD_ROW_3_T, STD_KEY_WIDTH*3 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*3 + STD_ROW_3_R, TRUE }, /* 20 */
    { STD_ROW_3_T, STD_KEY_WIDTH*4 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*4 + STD_ROW_3_R, TRUE }, /* 21 */
    { STD_ROW_3_T, STD_KEY_WIDTH*5 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*5 + STD_ROW_3_R, TRUE }, /* 22 */
    { STD_ROW_3_T, STD_KEY_WIDTH*6 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*6 + STD_ROW_3_R, TRUE }, /* 23 */
    { STD_ROW_3_T, STD_KEY_WIDTH*7 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*7 + STD_ROW_3_R, TRUE }, /* 24 */
    { STD_ROW_3_T, STD_KEY_WIDTH*8 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*8 + STD_ROW_3_R, TRUE }, /* 25 */
    { STD_ROW_3_T, STD_KEY_WIDTH*9 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*9 + STD_ROW_3_R, TRUE }, /* 26 */
    { STD_ROW_3_T, STD_KEY_WIDTH*10 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*10 + STD_ROW_3_R, TRUE }, /* 27 */
    { STD_ROW_3_T, STD_KEY_WIDTH*11 + STD_ROW_3_L, STD_ROW_3_B, STD_KEY_WIDTH*11 + STD_ROW_3_R, TRUE }, /* 28 */
    { STD_ROW_1_T, STD_LEFT_MARGIN, STD_ROW_1_B, STD_KEY_WIDTH*1 + STD_ROW_1_L, TRUE }, /* 29 (`~) */
    { STD_ROW_4_T, STD_LEFT_MARGIN, STD_ROW_4_B, STD_ROW_4_R, TRUE }, /* 2a (left shift) */
    { STD_ROW_1_T, STD_KEY_WIDTH*13 + STD_ROW_1_L, STD_ROW_1_B, STD_KEY_WIDTH*13 + STD_ROW_1_R, TRUE }, /* 2b (\|) */
    { STD_ROW_4_T, STD_KEY_WIDTH*1 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*1 + STD_ROW_4_R, TRUE }, /* 2c */
    { STD_ROW_4_T, STD_KEY_WIDTH*2 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*2 + STD_ROW_4_R, TRUE }, /* 2d */
    { STD_ROW_4_T, STD_KEY_WIDTH*3 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*3 + STD_ROW_4_R, TRUE }, /* 2e */
    { STD_ROW_4_T, STD_KEY_WIDTH*4 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*4 + STD_ROW_4_R, TRUE }, /* 2f */
    { STD_ROW_4_T, STD_KEY_WIDTH*5 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*5 + STD_ROW_4_R, TRUE }, /* 30 */
    { STD_ROW_4_T, STD_KEY_WIDTH*6 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*6 + STD_ROW_4_R, TRUE }, /* 31 */
    { STD_ROW_4_T, STD_KEY_WIDTH*7 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*7 + STD_ROW_4_R, TRUE }, /* 32 */
    { STD_ROW_4_T, STD_KEY_WIDTH*8 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*8 + STD_ROW_4_R, TRUE }, /* 33 */
    { STD_ROW_4_T, STD_KEY_WIDTH*9 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*9 + STD_ROW_4_R, TRUE }, /* 34 */
    { STD_ROW_4_T, STD_KEY_WIDTH*10 + STD_ROW_4_L, STD_ROW_4_B, STD_KEY_WIDTH*10 + STD_ROW_4_R, TRUE }, /* 35 */
    { STD_ROW_4_T, STD_KEY_WIDTH*11 + STD_ROW_4_L, STD_ROW_4_B, STD_MAIN_RIGHT, TRUE }, /* 36 (right shift) */
    { 0, 0, 0, 0, FALSE }, /* 37 (print scrn) no print scrn */
    { 0, 0, 0, 0, FALSE }, /* 38 (no LALT) */
    { STD_ROW_5_T, STD_KEY_WIDTH*4 + STD_ROW_1_L, STD_ROW_5_B, STD_KEY_WIDTH*9 + STD_ROW_5_R, TRUE }, /* 39 (space) */
    { STD_ROW_3_T, STD_LEFT_MARGIN, STD_ROW_3_B, STD_ROW_3_L + STD_KEY_WIDTH, TRUE }, /* 3a (caps lock) */
    { 0, 0, 0, 0, FALSE }, /* 3b */
    { 0, 0, 0, 0, FALSE }, /* 3c */
    { 0, 0, 0, 0, FALSE }, /* 3d */
    { 0, 0, 0, 0, FALSE }, /* 3e */
    { 0, 0, 0, 0, FALSE }, /* 3f */
    { 0, 0, 0, 0, FALSE }, /* 40 */
    { 0, 0, 0, 0, FALSE }, /* 41 */
    { 0, 0, 0, 0, FALSE }, /* 42 */
    { 0, 0, 0, 0, FALSE }, /* 43 */
    { 0, 0, 0, 0, FALSE }, /* 44 */
    { 0, 0, 0, 0, FALSE }, /* 45 */
    { 0, 0, 0, 0, FALSE }, /* 46 */
    { 0, 0, 0, 0, FALSE }, /* 47 */
    { 0, 0, 0, 0, FALSE }, /* 48 */
    { 0, 0, 0, 0, FALSE }, /* 49 */
    { 0, 0, 0, 0, FALSE }, /* 4a */
    { 0, 0, 0, 0, FALSE }, /* 4b */
    { 0, 0, 0, 0, FALSE }, /* 4c */
    { 0, 0, 0, 0, FALSE }, /* 4d */
    { 0, 0, 0, 0, FALSE }, /* 4e */
    { 0, 0, 0, 0, FALSE }, /* 4f */
    { 0, 0, 0, 0, FALSE }, /* 50 */
    { 0, 0, 0, 0, FALSE }, /* 51 */
    { 0, 0, 0, 0, FALSE }, /* 52 */
    { STD_ROW_2_T, STD_KEY_WIDTH*13 + STD_ROW_2_L, STD_ROW_2_B, STD_MAIN_RIGHT, TRUE }, /* 53	(Delete) */
    { 0, 0, 0, 0, FALSE }, /* 54 */
    { 0, 0, 0, 0, FALSE }, /* 55 */
    { 0, 0, 0, 0, FALSE }, /* 56 */
    { 0, 0, 0, 0, FALSE }, /* 57 */
    { 0, 0, 0, 0, FALSE }, /* 58 */
    { 0, 0, 0, 0, FALSE }, /* 59 */
    { 0, 0, 0, 0, FALSE }, /* 5A */
    { 0, 0, 0, 0, FALSE }, /* 5B */
    { 0, 0, 0, 0, FALSE }, /* 5C */
    { 0, 0, 0, 0, FALSE }, /* 5D */
    { 0, 0, 0, 0, FALSE }, /* 5E */
    { 0, 0, 0, 0, FALSE }, /* 5F */
    { 0, 0, 0, 0, FALSE }, /* 60 */
    { 0, 0, 0, 0, FALSE }, /* 61 */
    { 0, 0, 0, 0, FALSE }, /* 62 */
    { 0, 0, 0, 0, FALSE }, /* 63 */
    { 0, 0, 0, 0, FALSE }, /* 64 */
    { 0, 0, 0, 0, FALSE }, /* 65 */
    { 0, 0, 0, 0, FALSE }, /* 66 */
    { 0, 0, 0, 0, FALSE }, /* 67 */
    { 0, 0, 0, 0, FALSE }, /* 68 */
    { 0, 0, 0, 0, FALSE }, /* 69 */
    { 0, 0, 0, 0, FALSE }, /* 6A */
    { 0, 0, 0, 0, FALSE }, /* 6B */
    { 0, 0, 0, 0, FALSE }, /* 6C */
    { 0, 0, 0, 0, FALSE }, /* 6D */
    { 0, 0, 0, 0, FALSE }, /* 6E */
    { 0, 0, 0, 0, FALSE }, /* 6F */
    { 0, 0, 0, 0, FALSE }, /* 70 */
    { 0, 0, 0, 0, FALSE }, /* 71 */
    { 0, 0, 0, 0, FALSE }, /* 72 */
    { 0, 0, 0, 0, FALSE }, /* 73 */
    { 0, 0, 0, 0, FALSE }, /* 74 */
    { 0, 0, 0, 0, FALSE }, /* 75 */
    { STD_ROW_5_T, STD_KEY_WIDTH*9 + STD_ROW_5_R, STD_ROW_5_B, STD_MAIN_RIGHT, TRUE }, /* 76 (RALT) */
};
#endif

#endif
