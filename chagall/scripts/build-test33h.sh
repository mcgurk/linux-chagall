#!/bin/bash
set -euo pipefail
umask 077
trap 'echo "Test33H failed at line $LINENO" >&2' ERR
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
work=$(mktemp -d "$base/build-test33h.XXXXXXXX")
echo "$work"
echo 'ccflags-y += -I$(srctree)/sound/soc' > "$work/Makefile"
echo 'obj-m := chagall_audio.o' >> "$work/Makefile"
cat > "$work/chagall_audio.c" <<'C'
// SPDX-License-Identifier: GPL-2.0-only
#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <sound/soc.h>

#include <linux/clk.h>
#include <sound/pcm_params.h>
#include "codecs/wm5102.h"
#include "samsung/i2s.h"

#define REF 24000000U
#define SYS 24576000U
static struct clk *outclk;
static bool running;

static int prepare_clock(struct snd_soc_pcm_runtime *rtd)
{
	struct device_node *np;
	struct of_phandle_args spec = { .args_count = 1, .args = { 0 } };
	struct clk *ref;
	int ret;

	np = of_find_node_by_path("/soc/system-controller@10040000");
	if (!np)
		return -ENODEV;
	spec.np = np;
	ref = of_clk_get_by_name(np, "clkout16");
	if (IS_ERR(ref)) {
		of_node_put(np);
		return PTR_ERR(ref);
	}
	outclk = of_clk_get_from_provider(&spec);
	of_node_put(np);
	if (IS_ERR(outclk)) {
		ret = PTR_ERR(outclk);
		outclk = NULL;
		goto done;
	}
	ret = -EINVAL;
	if (clk_get_rate(ref) != REF)
		goto fail;
	ret = clk_set_parent(outclk, ref);
	if (ret)
		goto fail;
	if (clk_get_rate(outclk) != REF) {
		ret = -ERANGE;
		goto fail;
	}
	ret = snd_soc_dai_set_sysclk(snd_soc_rtd_to_codec(rtd, 0),
				     ARIZONA_CLK_SYSCLK, 0, 0);
	if (!ret)
		goto done;
fail:
	clk_put(outclk);
	outclk = NULL;
done:
	clk_put(ref);
	pr_info("TEST33H clkout setup ret=%d\n", ret);
	return ret;
}

static void stop_fll(struct snd_soc_pcm_runtime *rtd)
{
	struct snd_soc_component *c = snd_soc_rtd_to_codec(rtd, 0)->component;
	if (!running)
		return;
	snd_soc_component_set_pll(c, WM5102_FLL1, 0, 0, 0);
	snd_soc_component_set_sysclk(c, ARIZONA_CLK_SYSCLK, ARIZONA_CLK_SRC_FLL1, 0, 0);
	clk_disable_unprepare(outclk);
	running = false;
	pr_info("TEST33H clock released\n");
}

static void release_clock(struct snd_soc_pcm_runtime *rtd)
{
	stop_fll(rtd);
	clk_put(outclk);
	outclk = NULL;
}

static int params33(struct snd_pcm_substream *ss, struct snd_pcm_hw_params *p)
{
	struct snd_soc_pcm_runtime *rtd = snd_soc_substream_to_rtd(ss);
	struct snd_soc_component *c = snd_soc_rtd_to_codec(rtd, 0)->component;
	int ret;

	if (params_rate(p) != 48000 || params_channels(p) != 2 ||
	    params_format(p) != SNDRV_PCM_FORMAT_S16_LE)
		return -EINVAL;
	if (running)
		return 0;
	ret = snd_soc_dai_set_sysclk(snd_soc_rtd_to_cpu(rtd, 0),
			SAMSUNG_I2S_OPCLK, 0, SAMSUNG_I2S_OPCLK_PCLK);
	if (ret < 0)
		return ret;
	ret = clk_prepare_enable(outclk);
	if (ret)
		return ret;
	running = true;
	ret = snd_soc_component_set_pll(c, WM5102_FLL1_REFCLK,
					ARIZONA_FLL_SRC_MCLK1, REF, SYS);
	if (ret >= 0)
		ret = snd_soc_component_set_pll(c, WM5102_FLL1,
						ARIZONA_FLL_SRC_MCLK1, REF, SYS);
	if (ret >= 0)
		ret = snd_soc_component_set_sysclk(c, ARIZONA_CLK_SYSCLK,
						ARIZONA_CLK_SRC_FLL1, SYS, SND_SOC_CLOCK_IN);
	pr_info("TEST33H clkout=%lu SYSCLK request=%u ret=%d\n", clk_get_rate(outclk), SYS, ret);
	if (ret < 0)
		stop_fll(rtd);
	return ret < 0 ? ret : 0;
}
static void close33(struct snd_pcm_substream *ss)
{
	stop_fll(snd_soc_substream_to_rtd(ss));
}
static const struct snd_soc_ops test_ops = { .hw_params = params33, .shutdown = close33 };
/* Neither physical endpoint is connected until explicitly selected. */
static const struct snd_kcontrol_new output_controls[] = {
    SOC_DAPM_PIN_SWITCH("Speakers"),
    SOC_DAPM_PIN_SWITCH("Headphones"),
};

static int outputs_off(struct snd_soc_card *card)
{
    int ret = snd_soc_dapm_disable_pin(&card->dapm, "Speakers");

    if (ret < 0)
        return ret;
    return snd_soc_dapm_disable_pin(&card->dapm, "Headphones");
}

static const struct snd_soc_dapm_widget sinks[] = {
	SND_SOC_DAPM_HP("Headphones", NULL),
	SND_SOC_DAPM_SPK("Speakers", NULL),
};
static const struct snd_soc_dapm_route paths[] = {
    { "Headphones", NULL, "HPOUT1L" },
    { "Headphones", NULL, "HPOUT1R" },
	{ "Speakers", NULL, "SPKOUTLN" },
	{ "Speakers", NULL, "SPKOUTLP" },
	{ "Speakers", NULL, "SPKOUTRN" },
	{ "Speakers", NULL, "SPKOUTRP" },
};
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
	.playback_only = 1, .ignore_pmdown_time = 1,
	.init = prepare_clock, .exit = release_clock, .ops = &test_ops,
};
static struct snd_soc_card card = {
	.name = "Chagall33H",
	.owner = THIS_MODULE,
	.dai_link = &link0,
	.num_links = 1,
	.fully_routed = 1,
    .late_probe = outputs_off,
    .controls = output_controls,
    .num_controls = ARRAY_SIZE(output_controls),
	.dapm_widgets = sinks, .num_dapm_widgets = ARRAY_SIZE(sinks),
	.dapm_routes = paths, .num_dapm_routes = ARRAY_SIZE(paths),
};
static int test_probe(struct platform_device *pdev)
{
	int ret;

	card.dev = &pdev->dev;
	ret = snd_soc_register_card(&card);
	if (ret) {
		dev_err(card.dev, "TEST33H registration failed %d\n", ret);
		return ret;
	}
	if (!snd_soc_card_is_instantiated(&card)) {
		snd_soc_unregister_card(&card);
		return -ENODEV;
	}
	dev_info(card.dev, "TEST33H registered, manual outputs, pins initially off\n");
	return 0;
}
static void test_remove(struct platform_device *pdev)
{
	snd_soc_unregister_card(&card);
	pr_info("TEST33H removed\n");
}
static struct platform_driver drv = {
	.driver = { .name = "chagall-test33h", .suppress_bind_attrs = true },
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
MODULE_DESCRIPTION("SM-T805 Test33H WM5102 speakers and headphones");
C
if [[ ! -s "$out/Module.symvers" ]]; then
    make O="$out" -j"${JOBS:-6}" modules
fi
check_build
for sym in of_clk_get_from_provider clk_set_parent snd_soc_component_set_pll snd_soc_component_set_sysclk snd_soc_register_card snd_soc_unregister_card __platform_create_bundle; do
    awk -v sym="$sym" '$2==sym && $3=="vmlinux" {print; ok=1} END{exit !ok}' "$out/Module.symvers"
done
make O="$out" M="$work" -j4 modules
ko=$work/chagall_audio.ko
arm-linux-gnueabihf-readelf -p .modinfo "$ko" | grep -F 'vermagic=6.12.121-chagalllte-v28+ '
target=$work/chagall_audio-test33h.ko
install -m 0644 "$ko" "$target"
sha256sum "$target"
