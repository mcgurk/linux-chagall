#!/bin/bash
set -euo pipefail
umask 077
trap 'echo "Test33C failed at line $LINENO" >&2' ERR
base=/opt/chagall
tree=${TEST33B_TREE:?Set TEST33B_TREE to the absolute Test33B work directory}
src=$tree/src
out=$tree/out
img=$base/images/linux-test33b
export ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf-
unset LOCALVERSION KBUILD_MODPOST_WARN
cd "$src"
check_build() {
    cmp "$img/kernel.config" "$out/.config"
    cmp "$img/zImage" "$out/arch/arm/boot/zImage"
    grep -Fxq '6.12.121-chagalllte-v28+' "$out/include/config/kernel.release"
}
check_build
work=$(mktemp -d "$base/build-test33c.XXXXXXXX")
echo "$work"
echo 'obj-m := chagall_audio.o' > "$work/Makefile"
cat > "$work/chagall_audio.c" <<'C'
// SPDX-License-Identifier: GPL-2.0-only
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <sound/soc.h>

/* Enumeration only. No PCM startup, FLL programming or speaker routes. */
static int block_pcm(struct snd_pcm_substream *substream)
{
	return -EACCES;
}
static const struct snd_soc_ops test_ops = { .startup = block_pcm };
static struct snd_soc_dai_link_component cpu[] = {
	{ .name = "3830000.i2s", .dai_name = "samsung-i2s" },
};
static struct snd_soc_dai_link_component platform[] = {
	{ .name = "3830000.i2s" },
};
static struct snd_soc_dai_link_component codec[] = {
	{ .name = "wm5102-codec", .dai_name = "wm5102-aif1" },
};
static struct snd_soc_dai_link link0 = {
	.name = "Chagall I2S0",
	.stream_name = "WM5102 AIF1",
	.cpus = cpu, .num_cpus = ARRAY_SIZE(cpu),
	.platforms = platform, .num_platforms = ARRAY_SIZE(platform),
	.codecs = codec, .num_codecs = ARRAY_SIZE(codec),
	.dai_fmt = SND_SOC_DAIFMT_I2S | SND_SOC_DAIFMT_NB_NF |
		   SND_SOC_DAIFMT_CBP_CFP,
	.playback_only = 1,
	.ops = &test_ops,
};
static struct snd_soc_card card = {
	.name = "Chagall33C",
	.owner = THIS_MODULE,
	.dai_link = &link0,
	.num_links = 1,
	.fully_routed = 1,
};
static int test_probe(struct platform_device *pdev)
{
	int ret;

	card.dev = &pdev->dev;
	ret = snd_soc_register_card(&card);
	if (ret) {
		dev_err(card.dev, "TEST33C registration failed %d\n", ret);
		return ret;
	}
	if (!snd_soc_card_is_instantiated(&card)) {
		snd_soc_unregister_card(&card);
		return -ENODEV;
	}
	dev_info(card.dev, "TEST33C registered, PCM blocked\n");
	return 0;
}
static void test_remove(struct platform_device *pdev)
{
	snd_soc_unregister_card(&card);
	pr_info("TEST33C removed\n");
}
static struct platform_driver drv = {
	.driver = { .name = "chagall-test33c", .suppress_bind_attrs = true },
	.remove = test_remove,
};
static struct platform_device *test_dev;
static int __init test_start(void)
{
	if (!of_machine_is_compatible("samsung,chagall-lte"))
		return -ENODEV;
	test_dev = platform_create_bundle(&drv, test_probe, NULL, 0, NULL, 0);
	return PTR_ERR_OR_ZERO(test_dev);
}
static void __exit test_stop(void)
{
	platform_device_unregister(test_dev);
	platform_driver_unregister(&drv);
}
module_init(test_start);
module_exit(test_stop);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("SM-T805 Test33C WM5102 registration only");
C
if [[ ! -s "$out/Module.symvers" ]]; then
    make O="$out" -j"${JOBS:-6}" modules
fi
check_build
for sym in snd_soc_register_card snd_soc_unregister_card __platform_create_bundle; do
    awk -v sym="$sym" '$2==sym && $3=="vmlinux" {print; ok=1} END{exit !ok}' "$out/Module.symvers"
done
make O="$out" M="$work" -j4 modules
ko=$work/chagall_audio.ko
arm-linux-gnueabihf-readelf -p .modinfo "$ko" | grep -F 'vermagic=6.12.121-chagalllte-v28+ '
target=$work/chagall_audio-test33c.ko
install -m 0644 "$ko" "$target"
sha256sum "$target"
