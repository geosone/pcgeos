/*
 * test_vga8_win.c -- test_video.c on the VESA 256-color driver
 * (vga8.geo) drawing through the VESA window instead of the linear
 * frame buffer, as on a VBE 1.2 BIOS: dos32 only, ctest
 * driver.video.vga8.window.
 */
#define TEST_VGA8
#define TEST_VGA8_WIN
#include "test_video.c"
