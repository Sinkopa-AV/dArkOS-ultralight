/* solis-splash — the SOLIS wordmark assembles pixel-block by pixel-block on
 * /dev/fb0 while the system boots.  solis.service is ordered After= and
 * Conflicts= this unit, so systemd SIGTERMs us right before the tracker takes
 * the framebuffer: on SIGTERM we draw the complete logo and exit.
 *
 * Boot progress has no single truth source this early, so we take the max of
 * two monotone estimates and never let it reach 100% on its own — the handoff
 * to solis is the real finish line:
 *   units: entry count of /run/systemd/units (grows as units activate)
 *   time:  linear ramp over EXPECTED_BOOT_S
 *
 * Target build:  aarch64-linux-gnu-gcc -Os -static -o solis-splash splash.c
 * Host check:    cc -DHOST_TEST -o splash-test splash.c && ./splash-test out.ppm
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ponytail: calibrate on device with `ls /run/systemd/units | wc -l` at the
 * prompt; time ramp papers over a wrong guess. */
#define EXPECTED_UNITS  55.0
#define EXPECTED_BOOT_S 12.0
#define BG 0x0B0700   /* SOLIS theme background */
#define FG 0xFFB000   /* SOLIS amber */

/* 5x7 font, only the letters in "SOLIS"; logos/gen_solis_logo.py must match. */
static const char *FONT[4][7] = {
    {" ####", "#    ", "#    ", " ### ", "    #", "    #", "#### "}, /* S */
    {" ### ", "#   #", "#   #", "#   #", "#   #", "#   #", " ### "}, /* O */
    {"#    ", "#    ", "#    ", "#    ", "#    ", "#    ", "#####"}, /* L */
    {"#####", "  #  ", "  #  ", "  #  ", "  #  ", "  #  ", "#####"}, /* I */
};
static const int WORD[] = {0, 1, 2, 3, 0}; /* S O L I S */
#define NLETTERS 5
#define COLS (NLETTERS * 5 + NLETTERS - 1) /* 5px glyphs + 1px spacing = 29 */
#define ROWS 7

/* One cell = one font pixel = a scale x scale block on screen. */
static struct { uint8_t col, row; } cells[COLS * ROWS];
static int ncells;

/* Fixed seed: the same assembly order every boot, and testable. */
static unsigned lcg = 0x50115;
static unsigned rnd(void) { return lcg = lcg * 1664525u + 1013904223u; }

static void build_cells(void)
{
    for (int i = 0; i < NLETTERS; i++)
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < 5; c++)
                if (FONT[WORD[i]][r][c] == '#') {
                    cells[ncells].col = i * 6 + c;
                    cells[ncells].row = r;
                    ncells++;
                }
    for (int i = ncells - 1; i > 0; i--) { /* Fisher-Yates */
        int j = rnd() % (i + 1);
        uint8_t tc = cells[i].col, tr = cells[i].row;
        cells[i].col = cells[j].col; cells[i].row = cells[j].row;
        cells[j].col = tc; cells[j].row = tr;
    }
}

/* Minimal fb state; filled from the real fb or the host test. */
static uint8_t *fb;
static int stride, bytespp, xres, yres, scale, x0_, y0_;
static uint32_t fg_px, bg_px;

static void fill_rect(int x, int y, int w, int h, uint32_t px)
{
    for (int j = y; j < y + h && j < yres; j++) {
        uint8_t *p = fb + (size_t)j * stride + (size_t)x * bytespp;
        for (int i = 0; i < w && x + i < xres; i++, p += bytespp)
            memcpy(p, &px, bytespp); /* little-endian: low bytes first */
    }
}

static void draw_cell(int i)
{
    fill_rect(x0_ + cells[i].col * scale, y0_ + cells[i].row * scale,
              scale, scale, fg_px);
}

static void layout(void)
{
    scale = (xres * 2 / 3) / COLS;
    if (scale < 1) scale = 1;
    x0_ = (xres - scale * COLS) / 2;
    y0_ = (yres - scale * ROWS) / 2;
}

#ifdef HOST_TEST
/* Renders the fully assembled logo to a PPM using the same layout/draw path
 * as the device, and asserts the shuffle is a permutation. */
#include <assert.h>
int main(int argc, char **argv)
{
    build_cells();
    assert(ncells > 50 && ncells <= COLS * ROWS);
    int seen[COLS * ROWS] = {0};
    for (int i = 0; i < ncells; i++)
        assert(!seen[cells[i].row * COLS + cells[i].col]++);

    xres = 640; yres = 480; bytespp = 3; stride = xres * bytespp;
    fb = calloc((size_t)stride * yres, 1);
    fg_px = FG >> 16 | (FG & 0xFF00) | (FG & 0xFF) << 16; /* RGB in memory */
    bg_px = BG >> 16 | (BG & 0xFF00) | (BG & 0xFF) << 16;
    layout();
    fill_rect(0, 0, xres, yres, bg_px);
    for (int i = 0; i < ncells; i++) draw_cell(i);

    FILE *f = fopen(argc > 1 ? argv[1] : "splash-test.ppm", "wb");
    fprintf(f, "P6 %d %d 255\n", xres, yres);
    fwrite(fb, 1, (size_t)stride * yres, f);
    fclose(f);
    printf("ok: %d cells, scale %d\n", ncells, scale);
    return 0;
}
#else

#include <dirent.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t term;
static void on_term(int sig) { (void)sig; term = 1; }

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
    build_cells();
    layout();
    fill_rect(0, 0, xres, yres, bg_px);

    double start = now_s(), p = 0;
    int drawn = 0;
    while (!term && drawn < ncells) {
        double pu = units_seen() / EXPECTED_UNITS;
        double pt = (now_s() - start) / EXPECTED_BOOT_S;
        if (pu > 0.98) pu = 0.98; /* only the solis handoff completes it */
        if (pt > 0.90) pt = 0.90;
        if (pu > p) p = pu;
        if (pt > p) p = pt;
        for (int want = (int)(p * ncells); drawn < want; drawn++)
            draw_cell(drawn);
        usleep(50 * 1000);
    }
    while (drawn < ncells) draw_cell(drawn++); /* SIGTERM: finish the logo */
    return 0;
}
#endif
