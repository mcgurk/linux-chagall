#!/bin/bash
set -euo pipefail
export PATH=/usr/sbin:/usr/bin:/sbin:/bin
[[ $EUID == 0 && $(uname -m) == x86_64 ]]
grep -qx enabled /proc/sys/fs/binfmt_misc/qemu-arm || { echo "Check qemu-arm binfmt"; exit 1; }
dir=${OUTPUT_DIR:?Set OUTPUT_DIR to an absolute output directory}
[[ "$dir" == /* && ! -e "$dir/debian16.img" ]]
mkdir -p "$dir"
cd "$dir"
work=$(mktemp -d "$dir/trixie16.XXXXXX")
echo "Build directory $work"
root=$work/root
mmdebstrap --mode=root --variant=minbase --architectures=armhf \
 --include=systemd-sysv,udev,iproute2,ca-certificates,e2fsprogs,procps,less,htop,kmod \
 trixie "$root" https://deb.debian.org/debian
test "$(chroot "$root" /usr/bin/dpkg --print-architecture)" = armhf
test -x "$root/usr/sbin/resize2fs"
test -x "$root/sbin/init"
echo chagalllte > "$root/etc/hostname"
printf '127.0.0.1 localhost\n127.0.1.1 chagalllte\n::1 localhost ip6-localhost\n' > "$root/etc/hosts"
echo '/dev/mmcblk2p1 / ext4 defaults,noatime 0 1' > "$root/etc/fstab"
: > "$root/etc/machine-id"
rm -f "$root"/var/lib/apt/lists/*_Packages* "$root"/var/cache/apt/archives/*.deb
du -sh "$root"
img=$work/debian16.img
truncate -s 768M "$img"
mkfs.ext4 -F -b 4096 -m 1 -L CHAGALLROOT -E lazy_itable_init=0,lazy_journal_init=0 -d "$root" "$img"
e2fsck -fn "$img"
cp --sparse=always "$img" debian16.img.tmp
mv debian16.img.tmp debian16.img
sha256sum debian16.img > SHA256SUMS
cat SHA256SUMS
