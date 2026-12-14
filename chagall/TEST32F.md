# Test32F – Panfrost on the Galaxy Tab S 10.5 LTE

SM-T805, Exynos 5420, Mali-T628 MP6, Debian 13 armhf, Linux 6.12.121
and Mesa 25.0.7. Mesa reports Mali-T620 (Panfrost). The kernel detects
six shader cores and uses the first group of four.

## What changed

Test32B enabled /soc/gpu@11800000 in the Test30E DTB. EGL identified
Panfrost but a clear and a triangle both returned black pixels with
GL error zero. The kernel reported JOB_READ_FAULT on slot 0 for the
clear and slots 1 and 0 for the triangle. Keeping the GPU active
during Test32E repeated the failures.

Test32F retained the Test32B DTB and Test28 kernel configuration.
The [local patch](patches/test32f-mali.patch) adapts
[Young-Jun Hong's December 5 v2 proposal](https://lkml.rescloud.iu.edu/hypermail/linux/kernel/2612.0/14639.html)
for inner-shareable PTEs on non-coherent Mali. The proposal describes
Exynos 5422 hangs under memory pressure. Our Exynos 5420 result covers
the smaller rendering tests below. The patch affects every ARM_MALI_LPAE
mapping with coherent_walk disabled in this kernel. Keep it experimental.
No affinity, voltage or clock table changes were needed.

## Build

Use a fresh dedicated checkout so the experimental patch stays isolated.
Follow [Test23](TEST23.md) and [Test29G4](TEST29G4.md) for prerequisites,
private inputs, recovery and module installation. Export SD_CID, ROOT_UUID,
BUSYBOX, BOOT_BACKUP and a fresh absolute OUT as described there.
From the repository root run

    git apply --check chagall/patches/test32f-mali.patch
    git apply chagall/patches/test32f-mali.patch
    bash chagall/scripts/build-test24.sh test32f
    bash chagall/scripts/build-test25-modules.sh
    bash chagall/scripts/build-test27.sh
    bash chagall/scripts/build-test29g4.sh

The variant generates test32f.dtb and chagall-linux-test32f-BOOT.tar
in OUT. Keep the matching modules and a working recovery image.
The original tablet build used a local Test28 build environment and
the existing Test32B DTB. The repository build path still needs a
full cross-build and hardware verification. Its output hashes may differ.

## Reproduce the rendering tests

Install python3, python3-xlib, libegl1, libegl-mesa0, libgles2,
libgl1-mesa-dri and mesa-utils. Give the test user access to
/dev/dri/renderD128 via the render group and start a fresh login.
Copy both Python files from chagall/tools to the tablet and run in
their directory as that user.

    python3 test32d.py clear
    python3 test32d.py triangle

Both tests use surfaceless EGL with a 256 by 256 pbuffer. Check the
renderer string and the pixel values. Clear produced two blue samples.
Triangle produced a red center and a blue corner. Both passed on
Panfrost with no job faults in the captured log.

## Test32G and Test32H

Run in the local X session with the existing 2560 by 1600 simplefb,
Xorg fbdev, depth 24, 32 bits per pixel and Openbox.

    glxinfo -B
    eglinfo -B
    grep panfrost /proc/interrupts
    python3 test32h.py
    grep panfrost /proc/interrupts
    cat /sys/class/devfreq/11800000.gpu/trans_stat

GLX and X11 EGL selected llvmpipe. glxgears displayed correctly
but the job interrupt count stayed at 3. GBM and surfaceless EGL
selected Panfrost.

Test32H draws three animated 2D gears in a fragment shader on a
512 by 512 EGL pbuffer. glReadPixels copies the frame into CPU memory.
Python Xlib sends eight strips with PutImage to an ordinary X11 window.
The shader swaps red and blue for this little-endian XRGB display.
The application handles presentation itself. No Xorg acceleration
or zero-copy presentation is implied.

The tablet showed the gears. Job interrupts rose from 3 to 79 and
devfreq reached 600 MHz. The run was interrupted before the 15 second
summary, so there is no measured frame rate. The demo caps at 30 FPS.
Use Escape to exit early. The optional --selftest checks two frames
without X11 and allows software rendering.
