/*
 * test_vga24_win.c -- test_video.c on the VESA TrueColor driver
 * (vga24.geo) drawing through the VESA window instead of the linear
 * frame buffer, as on a VBE 1.2 BIOS, where pixels of three bytes cross
 * the window's end: dos32 only, ctest driver.video.vga24.window.
 */
#define TEST_VGA24
#define TEST_VGA16_WIN
#include "test_video.c"
