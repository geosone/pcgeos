/*
 * test_vga16_win.c -- test_video.c on the VESA 64K-color driver
 * (vga16.geo) drawing through the VESA window instead of the linear
 * frame buffer, as on a VBE 1.2 BIOS: dos32 only, ctest
 * driver.video.vga16.window.
 */
#define TEST_VGA16
#define TEST_VGA16_WIN
#include "test_video.c"
