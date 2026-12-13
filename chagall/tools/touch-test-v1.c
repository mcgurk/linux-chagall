#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <linux/input.h>

static const char *abs_name(unsigned code)
{
    switch (code) {
        case ABS_X: return "X";
        case ABS_Y: return "Y";
        case ABS_PRESSURE: return "PRESSURE";
        case ABS_MT_SLOT: return "MT_SLOT";
        case ABS_MT_POSITION_X: return "MT_POSITION_X";
        case ABS_MT_POSITION_Y: return "MT_POSITION_Y";
        case ABS_MT_TRACKING_ID: return "MT_TRACKING_ID";
        case ABS_MT_TOUCH_MAJOR: return "MT_TOUCH_MAJOR";
        case ABS_MT_TOUCH_MINOR: return "MT_TOUCH_MINOR";
        case ABS_MT_WIDTH_MAJOR: return "MT_WIDTH_MAJOR";
        case ABS_MT_WIDTH_MINOR: return "MT_WIDTH_MINOR";
        case ABS_MT_ORIENTATION: return "MT_ORIENTATION";
        case ABS_MT_PRESSURE: return "MT_PRESSURE";
        default: return "OTHER";
    }
}

int main(int argc, char **argv)
{
    const char *device =
        argc > 1 ? argv[1] : "/dev/input/event2";

    setbuf(stdout, NULL);

    int fd = open(device, O_RDONLY);

    if (fd < 0) {
        perror("open");
        return 1;
    }

    char name[256] = {0};
    struct input_id id = {0};

    ioctl(fd, EVIOCGNAME(sizeof(name)), name);
    ioctl(fd, EVIOCGID, &id);

    printf("Chagall touch test v1\n");
    printf("Device: %s\n", device);
    printf("Name: %s\n", name);
    printf("Bus: %04x\n", id.bustype);
    printf("Vendor: %04x\n", id.vendor);
    printf("Product: %04x\n", id.product);

    printf("\nSupported absolute axes:\n");

    for (unsigned code = 0; code <= ABS_MAX; code++) {
        struct input_absinfo a = {0};

        if (ioctl(fd, EVIOCGABS(code), &a) == 0) {
            printf(
                "  %-20s code=%02x "
                "min=%d max=%d fuzz=%d flat=%d\n",
                abs_name(code), code,
                a.minimum, a.maximum,
                a.fuzz, a.flat
            );
        }
    }

    printf("\nWaiting for touch events...\n");

    struct input_event ev;
    int slot = 0;

    while (1) {
        ssize_t n = read(fd, &ev, sizeof(ev));

        if (n < 0) {
            if (errno == EINTR)
                continue;

            perror("read");
            break;
        }

        if (n != sizeof(ev))
            break;

        switch (ev.type) {
            case EV_ABS:
                if (ev.code == ABS_MT_SLOT)
                    slot = ev.value;

                printf("Slot %d: %-20s %d\n",
                       slot, abs_name(ev.code),
                       ev.value);
                break;

            case EV_KEY:
                printf("KEY code=%u value=%d\n",
                       ev.code, ev.value);
                break;

            case EV_SYN:
                if (ev.code == SYN_REPORT)
                    printf("--- SYN_REPORT ---\n");
                else
                    printf("SYN code=%u\n", ev.code);
                break;
        }
    }

    close(fd);
    return 0;
}
