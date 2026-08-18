/* bootsplash — an unbranded loading bar on /dev/fb0 that fills as the system
 * boots.  The base OS draws no logo and no text: the screen belongs to the
 * application, and the splash exists only so the panel is not black and
 * unexplained during the seconds before the application takes it over.
 * app.service stops us via ExecStartPre right before that hand-off: on
 * SIGTERM we fill the bar and exit.
 *
 * Boot progress has no single truth source this early, so we take the max of
 * two monotone estimates and never let it reach 100% on its own — the hand-off
 * to the application is the real finish line:
 *   units: entry count of /run/systemd/units (grows as units activate)
 *   time:  linear ramp over EXPECTED_BOOT_S
 *
 * Target build:  aarch64-linux-gnu-gcc -Os -static -o bootsplash splash.c
 */
#include <dirent.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

/* Calibrated on the G350 2026-07-08: 43 units at the prompt, 7.4s userspace
 * boot (splash starts after local-fs, so it sees most of that window). */
#define EXPECTED_UNITS  43.0
#define EXPECTED_BOOT_S 8.0
#define BG 0x000000   /* black — neutral, and what an unlit panel looks like */
#define FG 0xC8C8C8   /* neutral grey; deliberately not a brand colour */

/* Bar geometry, as fractions of the panel. */
#define BAR_W_NUM 2   /* bar width = xres * BAR_W_NUM / BAR_W_DEN */
#define BAR_W_DEN 3
#define BAR_H_DIV 60  /* bar height = yres / BAR_H_DIV (min 3px) */

static uint8_t *fb;
static int stride, bytespp, xres, yres;
static uint32_t fg_px, bg_px;

static volatile sig_atomic_t term;
static void on_term(int sig) { (void)sig; term = 1; }

static void fill_rect(int x, int y, int w, int h, uint32_t px)
{
    for (int j = y; j < y + h && j < yres; j++) {
        uint8_t *p = fb + (size_t)j * stride + (size_t)x * bytespp;
        for (int i = 0; i < w && x + i < xres; i++, p += bytespp)
            memcpy(p, &px, bytespp); /* little-endian: low bytes first */
    }
}

static uint32_t pack(const struct fb_var_screeninfo *v, uint32_t rgb)
{
    uint32_t r = rgb >> 16 & 255, g = rgb >> 8 & 255, b = rgb & 255;
    return (r >> (8 - v->red.length)   << v->red.offset)
         | (g >> (8 - v->green.length) << v->green.offset)
         | (b >> (8 - v->blue.length)  << v->blue.offset);
}

static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static double units_seen(void)
{
    int n = 0;
    DIR *d = opendir("/run/systemd/units");
    if (!d) return 0;
    while (readdir(d)) n++;
    closedir(d);
    return n;
}

int main(void)
{
    signal(SIGTERM, on_term);
    signal(SIGINT, on_term);

    int fd = open("/dev/fb0", O_RDWR);
    if (fd < 0) return 0; /* no framebuffer, no splash — never fail the boot */
    struct fb_var_screeninfo v;
    struct fb_fix_screeninfo f;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &v) || ioctl(fd, FBIOGET_FSCREENINFO, &f))
        return 0;
    xres = v.xres; yres = v.yres;
    stride = f.line_length; bytespp = v.bits_per_pixel / 8;
    if (bytespp < 2 || bytespp > 4) return 0;
    fb = mmap(NULL, (size_t)stride * yres, PROT_READ | PROT_WRITE,
              MAP_SHARED, fd, 0);
    if (fb == MAP_FAILED) return 0;

    fg_px = pack(&v, FG); bg_px = pack(&v, BG);
    fill_rect(0, 0, xres, yres, bg_px);

    int bar_w = xres * BAR_W_NUM / BAR_W_DEN;
    int bar_h = yres / BAR_H_DIV;
    if (bar_h < 3) bar_h = 3;
    int bar_x = (xres - bar_w) / 2, bar_y = (yres - bar_h) / 2;

    double start = now_s(), p = 0;
    int filled = 0;
    while (!term && filled < bar_w) {
        double pu = units_seen() / EXPECTED_UNITS;
        double pt = (now_s() - start) / EXPECTED_BOOT_S;
        if (pu > 0.98) pu = 0.98; /* only the app hand-off completes the bar */
        if (pt > 0.90) pt = 0.90;
        if (pu > p) p = pu;
        if (pt > p) p = pt;
        int want = (int)(p * bar_w);
        if (want > filled) {
            fill_rect(bar_x + filled, bar_y, want - filled, bar_h, fg_px);
            filled = want;
        }
        usleep(50 * 1000);
    }
    fill_rect(bar_x, bar_y, bar_w, bar_h, fg_px); /* SIGTERM: complete the bar */
    return 0;
}
