/* solis-hpswitch — auto-switch the RK817 output between headphones and the
 * speaker. Finds the codec's headphone-jack input device, applies the jack's
 * current state at startup, then blocks on SW_HEADPHONE_INSERT events and
 * flips the ALSA 'Playback Path' accordingly.
 *
 * Build: zig cc -target aarch64-linux-musl -Os -static -o solis-hpswitch hpswitch.c
 */
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void set_path(int hp)
{
    /* G350 wiring (measured by ear, 2026-07-11): SPK and HP both drive the
     * jack line only; SPK_HP is the ONLY path that turns the internal
     * speaker on. So speaker mode = SPK_HP, headphones mode = HP — plain
     * SPK is dead silence on this board, never use it. */
    char cmd[96];
    snprintf(cmd, sizeof cmd, "amixer -q -c 0 set 'Playback Path' '%s'",
             hp ? "HP" : "SPK_HP");
    if (system(cmd) != 0)
        fprintf(stderr, "hpswitch: amixer failed\n");
    else
        printf("hpswitch: %s\n", hp ? "headphones" : "speaker");
    fflush(stdout);
}

/* The event node with "Headphones" in its name (the rk817-codec jack). */
static int open_jack(void)
{
    DIR *d = opendir("/dev/input");
    if (!d)
        return -1;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strncmp(e->d_name, "event", 5) != 0)
            continue;
        char path[64], name[128] = {0};
        snprintf(path, sizeof path, "/dev/input/%s", e->d_name);
        int fd = open(path, O_RDONLY);
        if (fd < 0)
            continue;
        if (ioctl(fd, EVIOCGNAME(sizeof name - 1), name) >= 0
            && strstr(name, "Headphones")) {
            closedir(d);
            printf("hpswitch: watching %s (%s)\n", path, name);
            return fd;
        }
        close(fd);
    }
    closedir(d);
    return -1;
}

int main(void)
{
    int fd = open_jack();
    if (fd < 0) {
        fprintf(stderr, "hpswitch: no headphone jack device\n");
        return 1;
    }
    unsigned long sw = 0;
    if (ioctl(fd, EVIOCGSW(sizeof sw), &sw) >= 0)
        set_path((sw >> SW_HEADPHONE_INSERT) & 1);

    struct input_event ev;
    while (read(fd, &ev, sizeof ev) == sizeof ev)
        if (ev.type == EV_SW && ev.code == SW_HEADPHONE_INSERT)
            set_path(ev.value != 0);
    return 0;
}
