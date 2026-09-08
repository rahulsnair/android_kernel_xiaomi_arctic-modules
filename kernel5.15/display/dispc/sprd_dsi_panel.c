// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2020 Unisoc Inc.
 */

#include <linux/backlight.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/irq.h>
#include <linux/irqdesc.h>
#include <video/of_display_timing.h>
#include <video/mipi_display.h>
#include <video/videomode.h>

#include <drm/drm_atomic_helper.h>

#include "sprd_crtc.h"
#include "sprd_dpu.h"
#include "sprd_drm.h"
#include "sprd_dsi_panel.h"
#include "dsi/sprd_dsi_api.h"
#include "sysfs/sysfs_display.h"
#include "umb9230s/umb9230s.h"

#ifdef CONFIG_UNISOC_MM_SHRINK_ANON
#include <linux/shrink_anon.h>
#endif

extern bool lcm_shutdown_symbol;

BLOCKING_NOTIFIER_HEAD(panel_power_notifier_list);

int panel_power_notifier_call_chain(void *data)
{
	return blocking_notifier_call_chain(&panel_power_notifier_list, 0, data);
}
EXPORT_SYMBOL(panel_power_notifier_list);

bool prox_lcd_reset_keep_high = false;
void set_prox_lcd_reset_gpio_keep_high(bool en)
{
          prox_lcd_reset_keep_high = en;
}
EXPORT_SYMBOL(set_prox_lcd_reset_gpio_keep_high);

bool lcd_reset_keep_high = false;
void set_lcd_reset_gpio_keep_high(bool en)
{
        lcd_reset_keep_high = en;
}
EXPORT_SYMBOL(set_lcd_reset_gpio_keep_high);

#define SPRD_MIPI_DSI_FMT_DSC 0xff

#define host_to_dsi(host) \
	container_of(host, struct sprd_dsi, host)

static int sprd_oled_set_brightness(struct backlight_device *bdev);

extern unsigned char lockdown_info[20];
extern unsigned char white_point[10];
static bool lc_ctrl_cabc = true;
static bool lc_bl_delay = false;

static int sprd_get_lockdown_info(void)
{
	struct device_node *cmdline_node;
	const char *cmd_line, *tp_lockdown_info_p;
	int rc = 0;

	cmdline_node = of_find_node_by_path("/chosen");
	if(!cmdline_node) {
		DRM_ERROR("get_lockdown_info, no chosen node\n");
		return -EINVAL;
	}
	rc = of_property_read_string(cmdline_node, "bootargs", &cmd_line);
	if (!rc) {
		tp_lockdown_info_p = strstr(cmd_line, "tp_lockdown_info=");
		if (tp_lockdown_info_p != NULL) {
			sscanf(tp_lockdown_info_p, "tp_lockdown_info=%s", lockdown_info);
			DRM_INFO("lcd tp_lockdown_info: %s\n", lockdown_info);
		} else
			DRM_ERROR("read tp_lockdown_info fail!\n");
	} else
		DRM_ERROR("can't not parse bootargs property\n");

	return rc;

}

static int sprd_get_white_point(void)
{
	struct device_node *cmdline_node;
	const char *cmd_line, *white_point_p;
	int rc = 0;

	cmdline_node = of_find_node_by_path("/chosen");
	if(!cmdline_node) {
		DRM_ERROR("white_point, no chosen node\n");
		return -EINVAL;
	}
	rc = of_property_read_string(cmdline_node, "bootargs", &cmd_line);
	if (!rc) {
		white_point_p = strstr(cmd_line, "white_point=");
		if (white_point_p != NULL) {
			sscanf(white_point_p, "white_point=%s", white_point);
			DRM_INFO("lcd white_point: %s\n", white_point);
		} else
			DRM_ERROR("read white_point fail!\n");
	} else
		DRM_ERROR("can't not parse bootargs property\n");

	return rc;

}

struct device_node *sprd_get_panel_node_by_name(void)
{
	struct device_node *lcd_node, *cmdline_node;
	const char *cmd_line, *lcd_name_p;
	char lcd_path[60];
	char lcd_name[50];
	int rc;

	cmdline_node = of_find_node_by_path("/chosen");
	rc = of_property_read_string(cmdline_node, "bootargs", &cmd_line);
	if (!rc) {
		lcd_name_p = strstr(cmd_line, "lcd_name=");
		if (lcd_name_p) {
			sscanf(lcd_name_p, "lcd_name=%s", lcd_name);
			DRM_INFO("lcd name: %s\n", lcd_name);
		}
	} else {
		DRM_ERROR("can't not parse bootargs property\n");
		return NULL;
	}

	snprintf(lcd_path, sizeof(lcd_path), "/lcds/%s", lcd_name);
	lcd_node = of_find_node_by_path(lcd_path);
	if (!lcd_node) {
		DRM_ERROR("could not find %s node\n", lcd_name);
		return NULL;
	}

	return lcd_node;
}

#ifdef CONFIG_MI_DISP
int sprd_panel_send_cmds(struct mipi_dsi_device *dsi,
				const void *data, int size)
#else
static int sprd_panel_send_cmds(struct mipi_dsi_device *dsi,
				const void *data, int size)
#endif
{
	struct sprd_panel *panel;
	const struct dsi_cmd_desc *cmds = data;
	u16 len;
	int ret = 0;

	if ((cmds == NULL) || (dsi == NULL))
		return -EINVAL;

	panel = mipi_dsi_get_drvdata(dsi);

	while (size > 0) {
		len = (cmds->wc_h << 8) | cmds->wc_l;

		if (panel->info.use_dcs)
			ret = mipi_dsi_dcs_write_buffer(dsi, cmds->payload, len);
		else
			ret = mipi_dsi_generic_write(dsi, cmds->payload, len);

		if (cmds->wait)
			msleep(cmds->wait);
		cmds = (const struct dsi_cmd_desc *)(cmds->payload + len);
		size -= (len + 4);
	}

	return 0;
}

int sprd_panel_send_vrefresh_cmd(struct sprd_panel *panel, int index)
{
	DRM_INFO("%s(), index is :%d\n", __func__, index);

	sprd_panel_send_cmds(panel->slave,
			     panel->info.vrefresh_cmds[index],
			     panel->info.vrefresh_cmds_len[index]);

	return 0;
}

static int sprd_panel_unprepare(struct drm_panel *p)
{
	struct sprd_panel *panel = to_sprd_panel(p);
	struct gpio_timing *timing;
	int items, i;

	DRM_INFO("%s()\n", __func__);

	if ((prox_lcd_reset_keep_high || lcd_reset_keep_high) && !panel->is_esd_rst && !lcm_shutdown_symbol) {
		DRM_INFO("LCM:tp_proximity turn off the screen or enter tp_gesture");
		return 0;
	}

	if (panel->info.panel_type == SPRD_PANEL_TYPE_AMOLED) {
		if (panel->info.reset_gpio) {
			items = panel->info.rst_off_seq.items;
			timing = panel->info.rst_off_seq.timing;
			for (i = 0; i < items; i++) {
				gpiod_direction_output(panel->info.reset_gpio,
							timing[i].level);
				mdelay(timing[i].delay);
			}
		}
	} else {
		if (panel->info.reset_gpio) {
			if(!lcm_shutdown_symbol){
				items = panel->info.rst_off_seq.items;
				timing = panel->info.rst_off_seq.timing;
				for (i = 0; i < items; i++) {
					gpiod_direction_output(panel->info.reset_gpio,
								timing[i].level);
					mdelay(timing[i].delay);
				}
			} else {
				gpiod_direction_output(panel->info.reset_gpio, 0);
				mdelay(5);
			}
		}

		if (panel->info.avee_gpio) {
			gpiod_direction_output(panel->info.avee_gpio, 0);
			mdelay(5);
		}

		if (panel->info.avdd_gpio) {
			gpiod_direction_output(panel->info.avdd_gpio, 0);
			mdelay(5);
		}

		if (panel->info.regulator_support)
			regulator_disable(panel->supply);
	}

	return 0;
}

void  sprd_panel_enter_doze(struct drm_panel *p)
{
	struct sprd_panel *panel = to_sprd_panel(p);
	struct mipi_dsi_host *host = panel->slave->host;
	struct sprd_dsi *dsi = host_to_dsi(host);

	DRM_INFO("%s() enter\n", __func__);

	mutex_lock(&panel->lock);

	if (panel->esd_work_pending) {
		cancel_delayed_work_sync(&panel->esd_work);
		panel->esd_work_pending = false;
	}

	if (dsi->umb9230s)
		mutex_lock(&dsi->umb9230s->lock);

	sprd_panel_send_cmds(panel->slave,
	       panel->info.cmds[CMD_CODE_DOZE_IN],
	       panel->info.cmds_len[CMD_CODE_DOZE_IN]);

	if (dsi->umb9230s)
		mutex_unlock(&dsi->umb9230s->lock);

	mutex_unlock(&panel->lock);
}

void  sprd_panel_exit_doze(struct drm_panel *p)
{
	struct sprd_panel *panel = to_sprd_panel(p);
	struct mipi_dsi_host *host = panel->slave->host;
	struct sprd_dsi *dsi = host_to_dsi(host);

	DRM_INFO("%s() enter\n", __func__);

	mutex_lock(&panel->lock);

	if (dsi->umb9230s)
		mutex_lock(&dsi->umb9230s->lock);

	sprd_panel_send_cmds(panel->slave,
		panel->info.cmds[CMD_CODE_DOZE_OUT],
		panel->info.cmds_len[CMD_CODE_DOZE_OUT]);

	if (dsi->umb9230s)
		mutex_unlock(&dsi->umb9230s->lock);

	if (panel->info.esd_check_en) {
		schedule_delayed_work(&panel->esd_work,
				      msecs_to_jiffies(1000));
		panel->esd_work_pending = true;
	}

	mutex_unlock(&panel->lock);
}

static int dsi_display_esd_irq_switch(struct sprd_panel *panel, bool enable)
{
	struct mi_esd_ctx *mi_esd_ctx = &(panel->esd_ctx);
	int gpio_val;
	DRM_INFO("%s()\n", __func__);
	if (!panel) {
		DRM_INFO("Panel not ready!\n");
		return -EINVAL;
	}
	if (gpio_is_valid(mi_esd_ctx->err_flag_gpio)) {
		if (mi_esd_ctx->err_flag_irq) {
			if (enable) {
				if (!mi_esd_ctx->esd_err_enabled) {
					gpio_val = gpio_get_value(mi_esd_ctx->err_flag_gpio);
					DRM_INFO("[ESD] GPIO value before enabling IRQ: %d\n", gpio_val);
					irq_set_irq_type(mi_esd_ctx->err_flag_irq, IRQ_TYPE_LEVEL_LOW);
					enable_irq_wake(mi_esd_ctx->err_flag_irq);
					enable_irq(mi_esd_ctx->err_flag_irq);
					mi_esd_ctx->esd_err_enabled = true;
					DRM_INFO("[ESD] esd irq is enable\n");
				}
			} else {
				if (mi_esd_ctx->esd_err_enabled) {
					gpio_val = gpio_get_value(mi_esd_ctx->err_flag_gpio);
					DRM_INFO("[ESD] GPIO value before disabling IRQ: %d\n", gpio_val);
					disable_irq_wake(mi_esd_ctx->err_flag_irq);
					disable_irq_nosync(mi_esd_ctx->err_flag_irq);
					mi_esd_ctx->esd_err_enabled = false;
					mi_esd_ctx->err_flag_enabled = false;
					DRM_INFO("[ESD] esd irq is disable\n");
				}
			}
		}
	} else {
		DRM_INFO("[ESD] esd irq gpio invalid\n");
	}
	return 0;
}
static void esd_irq_enable_work_func(struct work_struct *work)
{
	struct sprd_panel *panel = container_of(work, struct sprd_panel, esd_irq_enable_work.work);
	DRM_INFO("[ESD] delayed enable irq\n");
	dsi_display_esd_irq_switch(panel, true);
}

static int sprd_panel_prepare(struct drm_panel *p)
{
	struct sprd_panel *panel = to_sprd_panel(p);
	struct gpio_timing *timing;
	int items, i, ret;

	DRM_INFO("%s()\n", __func__);

	if (panel->info.panel_type == SPRD_PANEL_TYPE_AMOLED) {
		if (panel->info.reset_gpio) {
			items = panel->info.rst_on_seq.items;
			timing = panel->info.rst_on_seq.timing;
			for (i = 0; i < items; i++) {
				gpiod_direction_output(panel->info.reset_gpio,
							timing[i].level);
				mdelay(timing[i].delay);
			}
		}
	} else {
		if (panel->info.regulator_support) {
			ret = regulator_enable(panel->supply);
			if (ret < 0)
				DRM_ERROR("enable lcd regulator failed\n");
		}

		if (panel->info.avdd_gpio) {
			gpiod_direction_output(panel->info.avdd_gpio, 1);
			lcm_bias_set_avdd_n_avee(60);
			mdelay(5);
		}

		if (panel->info.avee_gpio) {
			gpiod_direction_output(panel->info.avee_gpio, 1);
			if (panel->info.lcm_index == 4)
				mdelay(15);
			else
				mdelay(5);
		}

		if (panel->info.reset_gpio) {
			items = panel->info.rst_on_seq.items;
			timing = panel->info.rst_on_seq.timing;
			for (i = 0; i < items; i++) {
				gpiod_direction_output(panel->info.reset_gpio,
							timing[i].level);
				mdelay(timing[i].delay);
			}
		}
	}

	return 0;
}

static int sprd_panel_disable(struct drm_panel *p)
{
	int tp_power = 1;
	struct sprd_panel *panel = to_sprd_panel(p);
	struct mipi_dsi_host *host = panel->slave->host;
	struct sprd_dsi *dsi = host_to_dsi(host);
#ifdef CONFIG_UNISOC_MM_SHRINK_ANON
	int ret = 1;
	unisoc_shrink_anon_notifier_call_chain(&ret);
#endif

	DRM_INFO("%s()\n", __func__);

	if (panel->info.esd_check_en) {
		cancel_delayed_work_sync(&panel->esd_irq_enable_work);
		DRM_INFO("%s(panel->info.esd_check_en = 1)\n", __func__);
		dsi_display_esd_irq_switch(panel, false);
	}

	panel_power_notifier_call_chain(&tp_power);

	/*
	 * FIXME:
	 * The cancel work should be executed before DPU stop,
	 * otherwise the esd check will be failed if the DPU
	 * stopped in video mode and the DSI has not change to
	 * CMD mode yet. Since there is no VBLANK timing for
	 * LP cmd transmission.
	 */
	if (panel->esd_work_pending) {
		cancel_delayed_work_sync(&panel->esd_work);
		panel->esd_work_pending = false;
	}

	mutex_lock(&panel->lock);
	panel->esd_ctx.panel_init = false;

	if (panel->backlight && !panel->sprd_bl_mipi_type) {
		panel->backlight->props.power = FB_BLANK_POWERDOWN;
		panel->backlight->props.state |= BL_CORE_FBBLANK;
		backlight_update_status(panel->backlight);
	}

	if (dsi->umb9230s)
		mutex_lock(&dsi->umb9230s->lock);

	if (prox_lcd_reset_keep_high && !panel->is_esd_rst && !lcm_shutdown_symbol) {
		int ret = 0;
		ret = sprd_panel_send_cmds(panel->slave,
			panel->info.cmds[CMD_CODE_TP_PROXIMITY],
			panel->info.cmds_len[CMD_CODE_TP_PROXIMITY]);
		DRM_INFO("LCM:tp_proximity:ret = %d\n", ret);
	} else {
		sprd_panel_send_cmds(panel->slave,
			panel->info.cmds[CMD_CODE_SLEEP_IN],
			panel->info.cmds_len[CMD_CODE_SLEEP_IN]);
	}

	if (dsi->umb9230s)
		mutex_unlock(&dsi->umb9230s->lock);

	panel->enabled = false;
	mutex_unlock(&panel->lock);

	return 0;
}

static int sprd_panel_enable(struct drm_panel *p)
{
	int tp_power = 0;
	struct sprd_panel *panel = to_sprd_panel(p);
	struct mipi_dsi_host *host = panel->slave->host;
	struct sprd_dsi *dsi = host_to_dsi(host);
	struct sprd_dpu *dpu = dsi->dpu;
#ifdef CONFIG_UNISOC_MM_SHRINK_ANON
	int ret = 0;
	unisoc_shrink_anon_notifier_call_chain(&ret);
#endif

	DRM_INFO("%s()\n", __func__);

	mutex_lock(&panel->lock);

	if (dsi->umb9230s)
		mutex_lock(&dsi->umb9230s->lock);

	sprd_panel_send_cmds(panel->slave,
			     panel->info.cmds[CMD_CODE_INIT],
			     panel->info.cmds_len[CMD_CODE_INIT]);

	if (dsi->umb9230s)
		mutex_unlock(&dsi->umb9230s->lock);

	if (panel->backlight && !panel->sprd_bl_mipi_type) {
		panel->backlight->props.power = FB_BLANK_UNBLANK;
		panel->backlight->props.state &= ~BL_CORE_FBBLANK;
		backlight_update_status(panel->backlight);
	}

	if (panel->info.esd_check_en) {
		DRM_INFO("%s(panel->info.esd_check_en = 1)\n", __func__);
		schedule_delayed_work(&panel->esd_work,
				      msecs_to_jiffies(panel->info.esd_check_period));
		panel->esd_work_pending = true;
		schedule_delayed_work(&panel->esd_irq_enable_work, msecs_to_jiffies(1000));
	}

	panel->enabled = true;
	panel->esd_ctx.panel_init = true;
	lc_bl_delay = true;
	if (dpu->ctx.cmd_dpi_mode || panel->info.vrefresh_change_send_cmd)
		panel->info.vrefresh_cmd_changed = true;

	mutex_unlock(&panel->lock);

	panel_power_notifier_call_chain(&tp_power);

	return 0;
}

static struct drm_display_mode * sprd_panel_create_sr_mode(struct drm_device *drm,
							struct drm_display_mode *original_mode,
							u32 sr_width, u32 sr_height)
{
	struct drm_display_mode *new_mode;
	struct videomode vm = {};

	new_mode = drm_mode_create(drm);
	if (!new_mode) {
		DRM_ERROR("drm mode create failed\n");
		return NULL;
	}

	drm_display_mode_to_videomode(original_mode, &vm);
	vm.hactive = sr_width;
	vm.vactive = sr_height;
	drm_display_mode_from_videomode(&vm, new_mode);
	new_mode->clock = new_mode->htotal * new_mode->vtotal *
				drm_mode_vrefresh(original_mode) / 1000;

	DRM_INFO("%s() mode: "DRM_MODE_FMT"\n", __func__, DRM_MODE_ARG(new_mode));

	return new_mode;
}

static int sprd_panel_get_modes(struct drm_panel *p, struct drm_connector *connector)
{
	struct drm_display_mode *mode;
	struct sprd_panel *panel = to_sprd_panel(p);
	struct sprd_dsi *dsi = container_of(connector, struct sprd_dsi, connector);
	struct device_node *np = panel->slave->dev.of_node;
	u32 surface_width = 0, surface_height = 0;
	u32 sr_width = 0, sr_height = 0;
	int i, mode_count = 0;

	DRM_INFO("%s()\n", __func__);
	mode = drm_mode_duplicate(connector->dev, &panel->info.mode);
	if (!mode) {
		DRM_ERROR("failed to alloc mode %s\n", panel->info.mode.name);
		return 0;
	}
	mode->type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED;
	/*
	 * FIXME:
	 * Using dual mipi, refresh rate calculation is different from single mipi display.
	 * Dpi clock configed in dt file for dual mipi display's timing is used for half part.
	 * In other words, our Dpi clock is half and just for one of the display pipeline.
	 * However, the display mode our driver report to framework is full part(twice of the half),
	 * and the refresh rate will also be half, this does not meet our needs.
	 * So we should add the left and right halves dpi clock,
	 * at the same time our driver report the the left and right halves full resolution.
	 */
	if (dsi->dual_dsi_en) {
		DRM_INFO("use dual mipi, pixel clock is half for each pipeline");
		mode->clock *= 2;
	}

	drm_mode_probed_add(connector, mode);
	mode_count++;

	for (i = 0; i < panel->info.num_buildin_modes - 1; i++) {
		mode = drm_mode_duplicate(connector->dev,
			&(panel->info.buildin_modes[i]));
		if (!mode) {
			DRM_ERROR("failed to alloc mode %s\n",
				panel->info.buildin_modes[i].name);
			return 0;
		}

		mode->type = DRM_MODE_TYPE_DRIVER;
		drm_mode_probed_add(connector, mode);
		mode_count++;
	}

	/* parse and create sr mode config */
	of_property_read_u32(panel->info.of_node, "sprd,sr-width", &sr_width);
	of_property_read_u32(panel->info.of_node, "sprd,sr-height", &sr_height);
	if (sr_width && sr_height) {
		DRM_INFO("find sr config: width:%d, height:%d\n", sr_width, sr_height);
		for (i = 0; i < panel->info.num_buildin_modes; i++) {
			mode = sprd_panel_create_sr_mode(connector->dev,
						&panel->info.buildin_modes[i], sr_width, sr_height);
			if (!mode) {
				DRM_ERROR("create sr display mode failed\n");
				break;
			}
			mode->type = DRM_MODE_TYPE_DRIVER;
			mode->width_mm = panel->info.mode.width_mm;
			mode->height_mm = panel->info.mode.height_mm;
			drm_mode_probed_add(connector, mode);
			mode_count++;
		}
	}

	of_property_read_u32(np, "sprd,surface-width", &surface_width);
	of_property_read_u32(np, "sprd,surface-height", &surface_height);
	if (surface_width && surface_height) {
		struct videomode vm = {};

		vm.hactive = surface_width;
		vm.vactive = surface_height;
		vm.pixelclock = surface_width * surface_height * 60;
		mode = drm_mode_create(connector->dev);
		mode->width_mm = panel->info.mode.width_mm;
		mode->height_mm = panel->info.mode.height_mm;
		mode->type = DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_USERDEF;
		drm_display_mode_from_videomode(&vm, mode);
		if (dsi->dual_dsi_en) {
			DRM_INFO("use dual mipi, pixel clock is half for each pipeline");
			mode->clock *= 2;
		}
		drm_mode_probed_add(connector, mode);
		mode_count++;
		dsi->ctx.surface_mode = true;
	}

	connector->display_info.width_mm = panel->info.mode.width_mm;
	connector->display_info.height_mm = panel->info.mode.height_mm;

	panel->info.display_mode_count = mode_count;

	return mode_count;
}

static const struct drm_panel_funcs sprd_panel_funcs = {
	.get_modes = sprd_panel_get_modes,
	.enable = sprd_panel_enable,
	.disable = sprd_panel_disable,
	.prepare = sprd_panel_prepare,
	.unprepare = sprd_panel_unprepare,
};

/* Single ESD register check item */
struct esd_register_check {
    u8 reg;               /* register address (for logging) */
    size_t rdlen;         /* expected read length */
};

/* ESD configuration for each panel */
struct esd_panel_config {
    const char *panel_name;           /* Used to match panel ->name */
    struct esd_register_check esd_checks[5]; /* Supports up to 5 register checks */
};

static struct esd_panel_config esd_configs[] = {
    {
        .panel_name = "dsi_panel_somaliaa_36_02_0a_hdp_vdo",
        .esd_checks = {
            { .reg = 0x0A, .rdlen = 1 },
            { .reg = 0xAB, .rdlen = 2 },
            { }
        }
    },
    {
        .panel_name = "dsi_panel_somaliaa_42_02_0b_hdp_vdo",
        .esd_checks = {
            { .reg = 0x0A, .rdlen = 1 },
            { .reg = 0xAB, .rdlen = 2 },
            { }
        }
    },
    {
        .panel_name = "dsi_panel_somaliaa_43_10_0c_hdp_vdo",
        .esd_checks = {
            { .reg = 0x0A, .rdlen = 1 },
            { .reg = 0x0E, .rdlen = 2 },
            { }
        }
    },
    {
        .panel_name = "dsi_panel_somaliaa_46_0f_0d_hdp_vdo",
        .esd_checks = {
            { .reg = 0x0A, .rdlen = 1 },
            { .reg = 0xD3, .rdlen = 2 },
            { }
        }
    }
};

#define ESD_CONFIG_COUNT ARRAY_SIZE(esd_configs)
static int sprd_panel_read_dsi_reg(struct sprd_panel *panel, size_t rdlen, u8 reg)
{
	u8 rdbuf[4];
	int rc = 0, i;
	memset(rdbuf, 0, sizeof(rdbuf));
	rc = mipi_dsi_dcs_read(panel->slave, reg, &rdbuf, rdlen);
	if (rc < 0) {
		DRM_INFO("[ESD] ESD read failed at reg 0x%02x\n", reg);
		return rc;
	}
	DRM_INFO("[ESD] Reg 0x%02x =", reg);
	for (i = 0; i < rdlen; i++)
		pr_cont(" 0x%02x", rdbuf[i]);
	pr_cont("\n");

	return 0;
}

static int sprd_panel_read_esd_reg(struct sprd_panel *panel)
{
	const struct esd_panel_config *config = NULL;
	int rc = 0, i;
	if (!panel->info.lcm_index) {
		DRM_INFO("[ESD] Invalid display/panel\n");
		return -EINVAL;
	}
	config = &esd_configs[panel->info.lcm_index-1];
	if (!config) {
		DRM_INFO("[ESD] No ESD config found for panel: %s\n", panel->lcd_name);
		return -ERANGE;
	}
	if ((panel->info.lcm_index == 3) || (panel->info.lcm_index == 4)) {
		sprd_panel_send_cmds(panel->slave,
			panel->info.cmds[CMD_CODE_ESD_PAGE_SWITCH],
			panel->info.cmds_len[CMD_CODE_ESD_PAGE_SWITCH]);
	}

	mutex_lock(&panel->lock);
	for (i = 0; config->esd_checks[i].reg; i++) {
		const struct esd_register_check *check = &config->esd_checks[i];
		rc = sprd_panel_read_dsi_reg(panel, check->rdlen, check->reg);
		if (rc < 0) {
			DRM_INFO("[ESD] ESD check failed at reg 0x%02x\n", check->reg);
		}
	}
	mutex_unlock(&panel->lock);
	if ((panel->info.lcm_index == 3) || (panel->info.lcm_index == 4)) {
		sprd_panel_send_cmds(panel->slave,
			panel->info.cmds[CMD_CODE_MAIN_PAGE_SWITCH],
			panel->info.cmds_len[CMD_CODE_MAIN_PAGE_SWITCH]);
	}

	return rc;
}

static int sprd_panel_esd_check(struct sprd_panel *panel)
{
	struct mipi_dsi_host *host = panel->slave->host;
	struct sprd_dsi *dsi = host_to_dsi(host);
	struct drm_connector *connector = &dsi->connector;
	struct panel_info *info = &panel->info;
	struct sprd_dpu *dpu;
	bool crtc_active_state;
	u8 read_val = 0;

	crtc_active_state = sprd_check_crtc_active_state(connector->dev, 0);
	if (!crtc_active_state) {
		DRM_INFO("skip esd during panel suspend\n");
		return 0;
	}

	if (!dsi->ctx.enabled) {
		DRM_WARN("dsi is not initialized，skip esd check\n");
		return 0;
	}

	mutex_lock(&panel->lock);
	if (!panel->enabled) {
		DRM_INFO("panel is not enabled, skip esd check");
		mutex_unlock(&panel->lock);
		return 0;
	}

	dpu = dsi->dpu;
	mutex_lock(&dpu->ctx.vrr_lock);

	if (info->cmd_dpi_mode)
		dpu_wait_te_flush(&dpu->ctx);

	if (dsi->umb9230s)
		mutex_lock(&dsi->umb9230s->lock);

	/* FIXME: we should enable HS cmd tx here */
	mipi_dsi_set_maximum_return_packet_size(panel->slave, 1);
	if (panel->info.cmds[CMD_CODE_BL_PREFIX] &&
		panel->info.cmds_len[CMD_CODE_BL_PREFIX]) {
		sprd_panel_send_cmds(panel->slave,
				panel->info.cmds[CMD_CODE_BL_PREFIX],
				panel->info.cmds_len[CMD_CODE_BL_PREFIX]);
	}
	mipi_dsi_dcs_read(panel->slave, info->esd_check_reg,
			  &read_val, 1);

	if (dsi->umb9230s)
		mutex_unlock(&dsi->umb9230s->lock);

	mutex_unlock(&dpu->ctx.vrr_lock);

	/*
	 * TODO:
	 * Should we support multi-registers check in the future?
	 */
	if (read_val != info->esd_check_val) {
		DRM_ERROR("esd check failed, read value = 0x%02x\n",
			  read_val);
		mutex_unlock(&panel->lock);
		return -EINVAL;
	}

	mutex_unlock(&panel->lock);

	return 0;
}

static int sprd_panel_te_check(struct sprd_panel *panel)
{
	struct mipi_dsi_host *host = panel->slave->host;
	struct sprd_dsi *dsi = host_to_dsi(host);
	struct drm_connector *connector = &dsi->connector;
	struct sprd_dpu *dpu;
	int ret;
	bool crtc_active_state;
	bool irq_occur = false;

	crtc_active_state = sprd_check_crtc_active_state(connector->dev, 0);
	if (!crtc_active_state) {
		DRM_INFO("skip esd during panel suspend\n");
		return 0;
	}

	if (!dsi->ctx.enabled) {
		DRM_WARN("dsi is not initialized，skip esd check\n");
		return 0;
	}

	mutex_lock(&panel->lock);
	if (!panel->enabled) {
		DRM_INFO("panel is not enabled, skip esd check");
		mutex_unlock(&panel->lock);
		return 0;
	}

	dpu = dsi->dpu;

	/* DPU TE irq maybe enabled in kernel */
	if (!dpu->ctx.enabled) {
		mutex_unlock(&panel->lock);
		return 0;
	}

	dpu->ctx.te_check_en = true;

	/* wait for TE interrupt */
	ret = wait_event_interruptible_timeout(dpu->ctx.te_wq,
		dpu->ctx.evt_te, msecs_to_jiffies(500));
	if (!ret) {
		/* double check TE interrupt through dpu_int_raw register */
		if (dpu->core && dpu->core->check_raw_int) {
			down(&dpu->ctx.lock);
			if (dpu->ctx.enabled)
				irq_occur = dpu->core->check_raw_int(&dpu->ctx,
					BIT_DPU_INT_TE);
			up(&dpu->ctx.lock);
			if (!irq_occur) {
				DRM_ERROR("TE esd timeout.\n");
				ret = -ETIMEDOUT;
			} else
				DRM_WARN("TE occur, but isr schedule delay\n");
		} else {
			DRM_ERROR("TE esd timeout.\n");
			ret = -ETIMEDOUT;
		}
	}

	dpu->ctx.te_check_en = false;
	dpu->ctx.evt_te = false;

	mutex_unlock(&panel->lock);

	return ret < 0 ? ret : 0;
}

static irqreturn_t _esd_check_err_flag_irq_handler(int irq, void *data)
{
	struct mi_esd_ctx *mi_esd_ctx = (struct mi_esd_ctx *)data;
	DRM_INFO("%s()\n", __func__);

	if (!mi_esd_ctx->panel_init) {
		DRM_INFO("%s[ESD] panel not initialized, ignore irq\n", __func__);
		return IRQ_HANDLED;
	}

	if (((mi_esd_ctx->err_flag_irq_flags & IRQF_TRIGGER_FALLING
		|| mi_esd_ctx->err_flag_irq_flags & IRQF_TRIGGER_LOW)
		&& gpio_get_value(mi_esd_ctx->err_flag_gpio))
		|| ((mi_esd_ctx->err_flag_irq_flags & IRQF_TRIGGER_RISING
		|| mi_esd_ctx->err_flag_irq_flags & IRQF_TRIGGER_HIGH)
		&& !gpio_get_value(mi_esd_ctx->err_flag_gpio))) {
		mi_esd_ctx->err_flag_enabled = false;
		DRM_INFO("%s[ESD] irq triggered but signal not matched, ignore\n", __func__);
		return IRQ_HANDLED;
	}

	mi_esd_ctx->err_flag_enabled = true;

	DRM_INFO("%s[ESD] err_flag_enabled = %d\n", __func__, mi_esd_ctx->err_flag_enabled);

	disable_irq_nosync(mi_esd_ctx->err_flag_irq);
	mi_esd_ctx->esd_err_enabled = false;
	DRM_INFO("[ESD] err is comming, esd irq is disable\n");

	return IRQ_HANDLED;
}


static int sprd_esd_err_flag_irq_request(struct sprd_panel *panel)
{
	struct mi_esd_ctx *mi_esd_ctx = &(panel->esd_ctx);
	int ret = 0;
	DRM_INFO("%s()\n", __func__);
	if (!mi_esd_ctx->err_flag_gpio) {
		DRM_INFO("%s err_flag_gpio is not defined\n", __func__);
		return 0;
	}

	if (gpio_is_valid(mi_esd_ctx->err_flag_gpio)) {
		mi_esd_ctx->err_flag_irq = gpio_to_irq(mi_esd_ctx->err_flag_gpio);
		if (gpio_request(mi_esd_ctx->err_flag_gpio, "esd_err_irq_gpio")) {
			DRM_INFO("%s Failed to request esd irq gpio %d\n", __func__, mi_esd_ctx->err_flag_gpio);
			return 0;
		} else
			gpio_direction_input(mi_esd_ctx->err_flag_gpio);
	} else {
		DRM_INFO("%s err_flag_gpio is invalid\n", __func__);
		return 0;
	}


	if (mi_esd_ctx->err_flag_gpio > 0) {
		irq_set_irq_type(mi_esd_ctx->err_flag_irq, IRQ_TYPE_LEVEL_LOW);
		ret = request_threaded_irq(mi_esd_ctx->err_flag_irq, NULL, _esd_check_err_flag_irq_handler,
					mi_esd_ctx->err_flag_irq_flags, "esd_err_irq", mi_esd_ctx);
		if (ret != 0) {
			DRM_INFO("%s esd irq request failed, ret = %d\n", __func__, ret);
		} else {
			enable_irq_wake(mi_esd_ctx->err_flag_irq);
			mi_esd_ctx->esd_err_enabled = true;
			DRM_INFO("%s Request esd irq succeed!\n", __func__);
		}
	}

	DRM_INFO("%s esd irq request success, err_flag_irq_flags =0x%02x, err_flag_gpio = %d,esd_err_enabled = %d,gpio = %d\n", __func__,
							mi_esd_ctx->err_flag_irq_flags,
							mi_esd_ctx->err_flag_gpio,
							mi_esd_ctx->esd_err_enabled,
							gpio_get_value(mi_esd_ctx->err_flag_gpio));

	return 0;
}

int sprd_disp_esd_irq_ctrl(struct sprd_panel *panel)
{
	struct mipi_dsi_host *host = panel->slave->host;
	struct sprd_dsi *dsi = host_to_dsi(host);
	struct drm_connector *connector = &dsi->connector;
	bool crtc_active_state;
	struct mi_esd_ctx *mi_esd_ctx = &(panel->esd_ctx);

	crtc_active_state = sprd_check_crtc_active_state(connector->dev, 0);
	if (!crtc_active_state) {
		DRM_INFO("%s skip esd during panel suspend\n", __func__);
		return 0;
	}

	if (!dsi->ctx.enabled) {
		DRM_INFO("%s dsi is not initialized, skip esd check\n", __func__);
		return 0;
	}

	mutex_lock(&panel->lock);
	if (!panel->enabled) {
		DRM_INFO("%s panel is not enabled, skip esd check\n", __func__);
		mutex_unlock(&panel->lock);
		return 0;
	}

	if (mi_esd_ctx->err_flag_enabled && mi_esd_ctx->panel_init) {
		DRM_INFO("%s[ESD] err is comming, err_flag_enabled=%d, mi_esd_ctx->panel_init=%d\n", __func__, mi_esd_ctx->err_flag_enabled, mi_esd_ctx->panel_init);
		mi_esd_ctx->err_flag_enabled = false;
		mutex_unlock(&panel->lock);
		return 1;
	} else {
		mutex_unlock(&panel->lock);
		return 0;
	}

}

static int sprd_panel_mix_check(struct sprd_panel *panel)
{
	int ret;

	ret = sprd_panel_esd_check(panel);
	if (ret) {
		DRM_ERROR("mix check use read reg with error\n");
		return ret;
	}

	ret = sprd_panel_te_check(panel);
	if (ret) {
		DRM_ERROR("mix check use te signal with error\n");
		return ret;
	}

	return 0;
}

static void sprd_recovery_oled_backlight(struct sprd_panel *panel)
{
	if (!panel->sprd_bl_mipi_type) {
		DRM_DEBUG("not support mipi command backlight, skip recovery backlight\n");
		return;
	}

	if (panel->backlight) {
		DRM_INFO("====== recovery oled backlight ========\n");
		if (panel->backlight->props.brightness) {
			sprd_oled_set_brightness(panel->backlight);
		} else {
			panel->backlight->props.brightness = SPRD_OLED_DEFAULT_BRIGHTNESS;
			sprd_oled_set_brightness(panel->backlight);
		}
	}
}

static void sprd_panel_esd_work_func(struct work_struct *work)
{
	struct sprd_panel *panel = container_of(work, struct sprd_panel,
						esd_work.work);
	struct panel_info *info = &panel->info;
	struct mipi_dsi_host *host = panel->slave->host;
	struct sprd_dsi *dsi = host_to_dsi(host);
	struct drm_connector *connector = &dsi->connector;
	int ret;

	if ((!dsi->ctx.enabled) || (!panel->enabled)) {
		DRM_INFO("dsi is suspended, skip esd work\n");
		return;
	}

	if (info->esd_check_mode == ESD_MODE_REG_CHECK)
		ret = sprd_panel_esd_check(panel);
	else if (info->esd_check_mode == ESD_MODE_TE_CHECK)
		ret = sprd_panel_te_check(panel);
	else if (info->esd_check_mode == ESD_MODE_ERR_FLAG_CHECK)
		ret = sprd_disp_esd_irq_ctrl(panel);
	else if (info->esd_check_mode == ESD_MODE_MIX_CHECK)
		ret = sprd_panel_mix_check(panel);
	else {
		DRM_ERROR("unknown esd check mode:%d\n", info->esd_check_mode);
		return;
	}

	if(!sprd_check_crtc_active_state(connector->dev, 0)) {
		DRM_INFO("crtc is inactive, skip esd work\n");
		schedule_delayed_work(&panel->esd_work,
			msecs_to_jiffies(info->esd_check_period));
		return;
	} else if (dsi->dpu->crtc->mode_change_pending) {
		DRM_INFO("vrr is going, skip esd work\n");
		schedule_delayed_work(&panel->esd_work,
			msecs_to_jiffies(info->esd_check_period));
		return;
	}

	if (ret) {
		const struct drm_encoder_helper_funcs *encoder_funcs;
		const struct drm_connector_helper_funcs *conn_funcs;
		struct drm_encoder *encoder;

		conn_funcs = connector->helper_private;
		encoder = conn_funcs->best_encoder(connector);
		encoder_funcs = encoder->helper_private;
		panel->esd_work_pending = false;

		if (!sprd_check_crtc_active_state(connector->dev, 0)) {
			DRM_INFO("skip esd recovery during panel suspend\n");
			return;
		}

		if (sprd_panel_read_esd_reg(panel)) {
			DRM_INFO("ESD triggered, reg information read failed\n");
		}

		DRM_INFO("====== esd recovery start ========\n");
		panel->is_esd_rst = true;
		encoder_funcs->disable(encoder);
		encoder_funcs->enable(encoder);
		sprd_recovery_oled_backlight(panel);
		panel->is_esd_rst = false;
		if (!panel->esd_work_pending && panel->enabled)
			schedule_delayed_work(&panel->esd_work,
					msecs_to_jiffies(info->esd_check_period));
		DRM_INFO("======= esd recovery end =========\n");
	} else
		schedule_delayed_work(&panel->esd_work,
			msecs_to_jiffies(info->esd_check_period));
}

static int sprd_panel_gpio_request(struct device *dev,
			struct sprd_panel *panel)
{
	panel->info.avdd_gpio = devm_gpiod_get_optional(dev,
					"avdd", GPIOD_ASIS);
	if (IS_ERR_OR_NULL(panel->info.avdd_gpio))
		DRM_WARN("can't get panel avdd gpio: %ld\n",
				 PTR_ERR(panel->info.avdd_gpio));

	panel->info.avee_gpio = devm_gpiod_get_optional(dev,
					"avee", GPIOD_ASIS);
	if (IS_ERR_OR_NULL(panel->info.avee_gpio))
		DRM_WARN("can't get panel avee gpio: %ld\n",
				 PTR_ERR(panel->info.avee_gpio));

	panel->info.reset_gpio = devm_gpiod_get_optional(dev,
					"reset", GPIOD_ASIS);
	if (IS_ERR_OR_NULL(panel->info.reset_gpio))
		DRM_WARN("can't get panel reset gpio: %ld\n",
				 PTR_ERR(panel->info.reset_gpio));

	return 0;
}

static int of_parse_reset_seq(struct device_node *np,
				struct panel_info *info)
{
	struct property *prop;
	int bytes, rc;
	u32 *p;

	prop = of_find_property(np, "sprd,reset-on-sequence", &bytes);
	if (!prop) {
		DRM_ERROR("sprd,reset-on-sequence property not found\n");
		return -EINVAL;
	}

	p = kzalloc(bytes, GFP_KERNEL);
	if (!p)
		return -ENOMEM;
	rc = of_property_read_u32_array(np, "sprd,reset-on-sequence", p, bytes / 4);
	if (rc) {
		DRM_ERROR("parse sprd,reset-on-sequence failed\n");
		kfree(p);
		return rc;
	}

	info->rst_on_seq.items = bytes / 8;
	info->rst_on_seq.timing = (struct gpio_timing *)p;

	prop = of_find_property(np, "sprd,reset-off-sequence", &bytes);
	if (!prop) {
		DRM_ERROR("sprd,reset-off-sequence property not found\n");
		return -EINVAL;
	}

	p = kzalloc(bytes, GFP_KERNEL);
	if (!p)
		return -ENOMEM;
	rc = of_property_read_u32_array(np, "sprd,reset-off-sequence", p, bytes / 4);
	if (rc) {
		DRM_ERROR("parse sprd,reset-off-sequence failed\n");
		kfree(p);
		return rc;
	}

	info->rst_off_seq.items = bytes / 8;
	info->rst_off_seq.timing = (struct gpio_timing *)p;

	return 0;
}

static int of_parse_buildin_modes(struct panel_info *info,
	struct device_node *lcd_node)
{
	int i, rc, num_timings;
	struct device_node *timings_np;

	timings_np = of_get_child_by_name(lcd_node, "display-timings");
	if (!timings_np) {
		DRM_ERROR("%s: can not find display-timings node\n",
			lcd_node->name);
		return -ENODEV;
	}

	num_timings = of_get_child_count(timings_np);
	if (num_timings == 0) {
		/* should never happen, as entry was already found above */
		DRM_ERROR("%s: no timings specified\n", lcd_node->name);
		goto done;
	}

	info->buildin_modes = kzalloc(sizeof(struct drm_display_mode) *
				num_timings, GFP_KERNEL);
	if (!info->buildin_modes) {
		DRM_ERROR("alloc modes memory failed\n");
		return -ENOMEM;
	}

	for (i = 0; i < num_timings; i++) {
		rc = of_get_drm_display_mode(lcd_node,
			&info->buildin_modes[i], NULL, i);
		if (rc) {
			DRM_ERROR("get display timing failed\n");
			goto entryfail;
		}

		info->buildin_modes[i].width_mm = info->mode.width_mm;
		info->buildin_modes[i].height_mm = info->mode.height_mm;
		//info->buildin_modes[i].vrefresh = info->mode.vrefresh;
	}
	info->num_buildin_modes = num_timings;
	DRM_INFO("info->num_buildin_modes = %d\n", num_timings);
	goto done;

entryfail:
	kfree(info->buildin_modes);
done:
	of_node_put(timings_np);

	return 0;
}

static int of_parse_oled_cmds(struct sprd_oled *oled,
		const void *data, int size)
{
	const struct dsi_cmd_desc *cmds = data;
	struct dsi_cmd_desc *p;
	u16 len;
	int i, total;

	if (cmds == NULL)
		return -EINVAL;

	/*
	 * TODO:
	 * Currently, we only support the same length cmds
	 * for oled brightness level. So we take the first
	 * cmd payload length as all.
	 */
	len = (cmds->wc_h << 8) | cmds->wc_l;
	total =  size / (len + 4);
	if (total > (sizeof(oled->cmds) / sizeof(oled->cmds[0]))) {
		DRM_ERROR("oled backlight cmds length over range\n");
		total = sizeof(oled->cmds) / sizeof(oled->cmds[0]);
	}

	p = (struct dsi_cmd_desc *)kzalloc(size, GFP_KERNEL);
	if (!p)
		return -ENOMEM;

	memcpy(p, cmds, size);
	for (i = 0; i < total; i++) {
		oled->cmds[i] = p;
		p = (struct dsi_cmd_desc *)(p->payload + len);
	}

	oled->cmds_total = total;
	oled->cmd_len = len + 4;

	return 0;
}

static u32 remap_brightness(struct panel_info *info, u32 brightness)
{
	const u32 *normal_matrix, *remap_matrix;

	if (!info || !info->bkl_normal_matrix || !info->bkl_remap_matrix) {
		return brightness;
	}

	normal_matrix = info->bkl_normal_matrix;
	remap_matrix = info->bkl_remap_matrix;

	if (brightness <= 0) {
		return 0;
	} else if (brightness <= normal_matrix[0]) {
		return remap_matrix[0];
	} else if (brightness <= normal_matrix[1]) {
		if (normal_matrix[1] == normal_matrix[0]) {
			DRM_WARN("Invalid normal matrix range\n");
			return remap_matrix[0];
		}
		return (brightness - normal_matrix[0]) *
				(remap_matrix[1] - remap_matrix[0]) /
				(normal_matrix[1] - normal_matrix[0]) + remap_matrix[0];
	} else if (brightness <= normal_matrix[2]) {
		if (normal_matrix[2] == normal_matrix[1]) {
			DRM_WARN("Invalid normal matrix range\n");
			return remap_matrix[1];
		}
		return (brightness - normal_matrix[1]) *
				(remap_matrix[2] - remap_matrix[1]) /
				(normal_matrix[2] - normal_matrix[1]) + remap_matrix[1];
	} else {
		DRM_WARN("Brightness %u out of remapping range\n", brightness);
		return brightness;
	}
}

static int sprd_oled_set_brightness(struct backlight_device *bdev)
{
	int brightness;
	struct sprd_oled *oled = bl_get_data(bdev);
	struct sprd_panel *panel = oled->panel;
	struct mipi_dsi_host *host = panel->slave->host;
	struct sprd_dsi *dsi = host_to_dsi(host);

	mutex_lock(&panel->lock);
	if (!panel->enabled) {
		mutex_unlock(&panel->lock);
		DRM_WARN("oled panel has been powered off\n");
		return -ENXIO;
	}

	brightness = bdev->props.brightness;
	brightness = remap_brightness(&panel->info, brightness);

	DRM_INFO("%s brightness: %d\n", __func__, brightness);

	if (dsi->umb9230s)
		mutex_lock(&dsi->umb9230s->lock);

	sprd_panel_send_cmds(panel->slave,
			     panel->info.cmds[CMD_OLED_REG_LOCK],
			     panel->info.cmds_len[CMD_OLED_REG_LOCK]);

	if (panel->info.cmds[CMD_CODE_BL_PREFIX] &&
		panel->info.cmds_len[CMD_CODE_BL_PREFIX]) {
		sprd_panel_send_cmds(panel->slave,
				panel->info.cmds[CMD_CODE_BL_PREFIX],
				panel->info.cmds_len[CMD_CODE_BL_PREFIX]);
	}

	if(lc_bl_delay == true && (panel->info.lcm_index == 1 || panel->info.lcm_index == 2)){
		mdelay(20);
		lc_bl_delay = false;
	}

	if (brightness == 0) {
		if (panel->info.cmds[CMD_CODE_CABC_CTRL_OFF] &&
			panel->info.cmds_len[CMD_CODE_CABC_CTRL_OFF]) {
			sprd_panel_send_cmds(panel->slave,
					panel->info.cmds[CMD_CODE_CABC_CTRL_OFF],
					panel->info.cmds_len[CMD_CODE_CABC_CTRL_OFF]);
		}
		lc_ctrl_cabc = true;
	}

	if (oled->cmds_total == 1) {
		if (oled->cmds[0]->wc_l == 3) {
			oled->cmds[0]->payload[1] = brightness >> 8;
			oled->cmds[0]->payload[2] = brightness & 0xFF;
		} else
			oled->cmds[0]->payload[1] = brightness;

		sprd_panel_send_cmds(panel->slave,
			     oled->cmds[0],
			     oled->cmd_len);
	} else {
		if (brightness >= oled->cmds_total)
			brightness = oled->cmds_total - 1;

		sprd_panel_send_cmds(panel->slave,
			     oled->cmds[brightness],
			     oled->cmd_len);
	}

	if (brightness != 0 && lc_ctrl_cabc == true) {
		if (panel->info.cmds[CMD_CODE_CABC_CTRL_ON] &&
			panel->info.cmds_len[CMD_CODE_CABC_CTRL_ON]) {
			sprd_panel_send_cmds(panel->slave,
					panel->info.cmds[CMD_CODE_CABC_CTRL_ON],
					panel->info.cmds_len[CMD_CODE_CABC_CTRL_ON]);
			lc_ctrl_cabc = false;
		}
	}

	sprd_panel_send_cmds(panel->slave,
			     panel->info.cmds[CMD_OLED_REG_UNLOCK],
			     panel->info.cmds_len[CMD_OLED_REG_UNLOCK]);

	if (brightness == 0 && panel->info.lcm_index == 4)
		mdelay(20);

	if (dsi->umb9230s)
		mutex_unlock(&dsi->umb9230s->lock);

	mutex_unlock(&panel->lock);

	return 0;
}

static const struct backlight_ops sprd_oled_backlight_ops = {
	.update_status = sprd_oled_set_brightness,
};

static int sprd_oled_backlight_device_create(struct sprd_oled *oled,
                               struct device_node *oled_node)
{
	int ret;

	oled->oled_dev.class = display_class;
	oled->oled_dev.of_node = oled_node;
	oled->oled_dev.parent = &oled->bdev->dev;
	dev_set_name(&oled->oled_dev, "backlight");
	dev_set_drvdata(&oled->oled_dev, oled->bdev);
	ret = device_register(&oled->oled_dev);
	if (ret) {
		DRM_ERROR("oled backlight device register failed\n");
		return ret;
	}

	return 0;
}

static int sprd_oled_backlight_init(struct sprd_panel *panel,
					struct device_node *oled_node)
{
	struct sprd_oled *oled;
	struct panel_info *info = &panel->info;
	const void *p;
	int bytes, rc, ret;
	u32 temp;

	oled = devm_kzalloc(&panel->dev,
			sizeof(struct sprd_oled), GFP_KERNEL);
	if (!oled)
		return -ENOMEM;

	oled->bdev = devm_backlight_device_register(&panel->dev,
			"sprd_backlight", &panel->dev, oled,
			&sprd_oled_backlight_ops, NULL);
	if (IS_ERR(oled->bdev)) {
		DRM_ERROR("failed to register oled backlight ops\n");
		return PTR_ERR(oled->bdev);
	}

	ret = sprd_oled_backlight_device_create(oled, oled_node);
	if (ret)
		return ret;

	ret = sprd_backlight_sysfs_init(&oled->oled_dev);
	if (ret)
		return ret;

	p = of_get_property(oled_node, "brightness-levels", &bytes);
	if (p) {
		info->cmds[CMD_OLED_BRIGHTNESS] = p;
		info->cmds_len[CMD_OLED_BRIGHTNESS] = bytes;
	} else
		DRM_ERROR("can't find brightness-levels property\n");

	p = of_get_property(oled_node, "sprd,reg-lock", &bytes);
	if (p) {
		info->cmds[CMD_OLED_REG_LOCK] = p;
		info->cmds_len[CMD_OLED_REG_LOCK] = bytes;
	} else
		DRM_INFO("can't find sprd,reg-lock property\n");

	p = of_get_property(oled_node, "sprd,reg-unlock", &bytes);
	if (p) {
		info->cmds[CMD_OLED_REG_UNLOCK] = p;
		info->cmds_len[CMD_OLED_REG_UNLOCK] = bytes;
	} else
		DRM_INFO("can't find sprd,reg-unlock property\n");

	rc = of_property_read_u32(oled_node, "default-brightness-level", &temp);
	if (!rc)
		oled->bdev->props.brightness = temp;
	else
		oled->bdev->props.brightness = 25;

	rc = of_property_read_u32(oled_node, "sprd,max-level", &temp);
	if (!rc)
		oled->max_level = temp;
	else
		oled->max_level = 255;

	oled->bdev->props.max_brightness = oled->max_level;
	oled->panel = panel;
	panel->backlight = oled->bdev;
	panel->sprd_bl_mipi_type = true;
	of_parse_oled_cmds(oled,
			panel->info.cmds[CMD_OLED_BRIGHTNESS],
			panel->info.cmds_len[CMD_OLED_BRIGHTNESS]);

	DRM_INFO("%s() ok\n", __func__);

	return 0;
}

u8 sprdp_parse_cabc_cmd(struct device_node *lcd_node, struct sprd_panel *panel)
{
    struct panel_info *info = &panel->info;
    int bytes;
    const void *p;

    info->cabc_valid = PANEL_CABC_NONE;
    info->cabc_mode = PANEL_CABC_NONE;

    p = of_get_property(lcd_node, "sprd,cabc-ui-mode", &bytes);
    if (p) {
        info->cmds[CMD_CODE_CABC_UI] = p;
        info->cmds_len[CMD_CODE_CABC_UI] = bytes;
        info->cabc_valid |= PANEL_CABC_UI;
    } else
        DRM_ERROR("can't find sprd,cabc-ui-mode property\n");

    p = of_get_property(lcd_node, "sprd,cabc-still-mode", &bytes);
    if (p) {
        info->cmds[CMD_CODE_CABC_STILL] = p;
        info->cmds_len[CMD_CODE_CABC_STILL] = bytes;
        info->cabc_valid |= PANEL_CABC_STILL;
    } else
        DRM_ERROR("can't find sprd,cabc-still-mode property\n");

    p = of_get_property(lcd_node, "sprd,cabc-mov-mode", &bytes);
    if (p) {
        info->cmds[CMD_CODE_CABC_MOV] = p;
        info->cmds_len[CMD_CODE_CABC_MOV] = bytes;
        info->cabc_valid |= PANEL_CABC_MOV;
    } else
        DRM_ERROR("can't find sprd,cabc-mov-mode property\n");

    p = of_get_property(lcd_node, "sprd,cabc-off-mode", &bytes);
    if (p) {
        info->cmds[CMD_CODE_CABC_OFF] = p;
        info->cmds_len[CMD_CODE_CABC_OFF] = bytes;
        info->cabc_valid |= PANEL_CABC_OFF;
    } else
        DRM_ERROR("can't find sprd,cabc-off-mode property\n");

    return info->cabc_valid;
}

int sprd_panel_parse_lcddtb(struct device_node *lcd_node,
	struct sprd_panel *panel)
{
	struct panel_info *info = &panel->info;
	int bytes, rc;
	const void *p;
	const char *str;
	u32 val;

	if (!lcd_node) {
		DRM_ERROR("lcd node from dtb is null\n");
		return -ENODEV;
	}
	info->of_node = lcd_node;

	rc = of_property_read_u32(lcd_node, "sprd,dsi-work-mode", &val);
	if (!rc) {
		if (val == SPRD_DSI_MODE_CMD)
			info->mode_flags = 0;
		else if (val == SPRD_DSI_MODE_CMD_DPI) {
			info->mode_flags = 0;
			info->cmd_dpi_mode = true;
		} else if (val == SPRD_DSI_MODE_VIDEO_BURST)
			info->mode_flags = MIPI_DSI_MODE_VIDEO |
					   MIPI_DSI_MODE_VIDEO_BURST;
		else if (val == SPRD_DSI_MODE_VIDEO_SYNC_PULSE)
			info->mode_flags = MIPI_DSI_MODE_VIDEO |
					   MIPI_DSI_MODE_VIDEO_SYNC_PULSE;
		else if (val == SPRD_DSI_MODE_VIDEO_SYNC_EVENT)
			info->mode_flags = MIPI_DSI_MODE_VIDEO;
	} else {
		DRM_ERROR("dsi work mode is not found! use video mode\n");
		info->mode_flags = MIPI_DSI_MODE_VIDEO |
				   MIPI_DSI_MODE_VIDEO_BURST;
	}

	rc = of_property_read_u32(lcd_node, "sprd,panel-type", &val);
	if (!rc) {
		info->panel_type = val;
	} else {
		info->panel_type = SPRD_PANEL_TYPE_LCD;
	}

	if (of_property_read_bool(lcd_node, "sprd,dsi-non-continuous-clock"))
		info->mode_flags |= MIPI_DSI_CLOCK_NON_CONTINUOUS;

	if (of_property_read_bool(lcd_node, "sprd,dpi-clk-pixelpll")) {
		info->dpi_clk_pixelpll = true;
		pr_info("read sprd,dpi-clk-pixelpll success, dpi_clk_pixelpll = true\n");
	} else {
		info->dpi_clk_pixelpll = false;
		pr_info("read sprd,dpi-clk-pixelpll failed, dpi_clk_pixelpll = false\n");
	}

	rc = of_property_read_u32(lcd_node, "sprd,dsi-lane-number", &val);
	if (!rc)
		info->lanes = val;
	else
		info->lanes = 4;

	rc = of_property_read_u32(lcd_node, "sprd,slice-width", &val);
	if (!rc)
		info->slice_width = val;
	else
		DRM_DEBUG("slice-width is not found!\n");

	rc = of_property_read_u32(lcd_node, "sprd,slice-height", &val);
	if (!rc)
		info->slice_height = val;
	else
		DRM_DEBUG("slice-height is not found!\n");

	rc = of_property_read_u32(lcd_node, "sprd,output-bpc", &val);
	if (!rc)
		info->output_bpc = val;
	else
		DRM_DEBUG("output-bpc is not found!\n");

	rc = of_property_read_u32(lcd_node, "sprd,dsc-enable", &val);
	if (!rc)
		info->dsc_en = val;
	else
		DRM_DEBUG("dsc-enable is not found!\n");

	rc = of_property_read_u32(lcd_node, "sprd,dual-dsi-enable", &val);
	if (!rc)
		info->dual_dsi_en = val;
	else
		DRM_DEBUG("dual-dsi-enable is not found!\n");

	rc = of_property_read_string(lcd_node, "sprd,dsi-color-format", &str);
	if (rc)
		info->format = MIPI_DSI_FMT_RGB888;
	else if (!strcmp(str, "rgb888"))
		info->format = MIPI_DSI_FMT_RGB888;
	else if (!strcmp(str, "rgb666"))
		info->format = MIPI_DSI_FMT_RGB666;
	else if (!strcmp(str, "rgb666_packed"))
		info->format = MIPI_DSI_FMT_RGB666_PACKED;
	else if (!strcmp(str, "rgb565"))
		info->format = MIPI_DSI_FMT_RGB565;
	else if (!strcmp(str, "dsc"))
		info->format = SPRD_MIPI_DSI_FMT_DSC;
	else
		DRM_ERROR("dsi-color-format (%s) is not supported\n", str);

	rc = of_property_read_u32(lcd_node, "sprd,phy-bit-clock", &val);
	if (!rc)
		info->hs_rate = val;
	else
		info->hs_rate = 500000;

	rc = of_property_read_u32(lcd_node, "sprd,phy-escape-clock", &val);
	if (!rc)
		info->lp_rate = val > 20000 ? 20000 : val;
	else
		info->lp_rate = 20000;

	rc = of_property_read_u32(lcd_node, "sprd,lcm-index", &val);
	if (!rc)
		info->lcm_index = val;

	rc = of_property_read_u32(lcd_node, "sprd,width-um", &val);
	if (!rc)
		info->width_um = val;

	rc = of_property_read_u32(lcd_node, "sprd,height-um", &val);
	if (!rc)
		info->height_um = val;

	rc = of_property_read_u32(lcd_node, "sprd,width-mm", &val);
	if (!rc)
		info->mode.width_mm = val;
	else
		info->mode.width_mm = 68;

	rc = of_property_read_u32(lcd_node, "sprd,height-mm", &val);
	if (!rc)
		info->mode.height_mm = val;
	else
		info->mode.height_mm = 121;

	rc = of_property_read_u32(lcd_node, "sprd,esd-check-enable", &val);
	if (!rc)
		info->esd_check_en = val;

	rc = of_property_read_u32(lcd_node, "sprd,esd-check-mode", &val);
	if (!rc)
		info->esd_check_mode = val;
	else
		info->esd_check_mode = 1;

	rc = of_property_read_u32(lcd_node, "sprd,esd-check-period", &val);
	if (!rc)
		info->esd_check_period = val;
	else
		info->esd_check_period = 1000;

	rc = of_property_read_u32(lcd_node, "sprd,esd-check-register", &val);
	if (!rc)
		info->esd_check_reg = val;
	else
		info->esd_check_reg = 0x0A;

	rc = of_property_read_u32(lcd_node, "sprd,esd-check-value", &val);
	if (!rc)
		info->esd_check_val = val;
	else
		info->esd_check_val = 0x9C;

	if (of_property_read_bool(lcd_node, "sprd,use-dcs-write"))
		info->use_dcs = true;
	else
		info->use_dcs = false;

	rc = of_parse_reset_seq(lcd_node, info);
	if (rc)
		DRM_ERROR("parse lcd reset sequence failed\n");

	p = of_get_property(lcd_node, "sprd,initial-command", &bytes);
	if (p) {
		info->cmds[CMD_CODE_INIT] = p;
		info->cmds_len[CMD_CODE_INIT] = bytes;
	} else
		DRM_ERROR("can't find sprd,init-command property\n");

	p = of_get_property(lcd_node, "sprd,sleep-in-command", &bytes);
	if (p) {
		info->cmds[CMD_CODE_SLEEP_IN] = p;
		info->cmds_len[CMD_CODE_SLEEP_IN] = bytes;
	} else
		DRM_ERROR("can't find sprd,sleep-in-command property\n");

	p = of_get_property(lcd_node, "sprd,sleep-out-command", &bytes);
	if (p) {
		info->cmds[CMD_CODE_SLEEP_OUT] = p;
		info->cmds_len[CMD_CODE_SLEEP_OUT] = bytes;
	} else
		DRM_ERROR("can't find sprd,sleep-out-command property\n");

	p = of_get_property(lcd_node, "sprd,tp-proximity-command", &bytes);
	if (p) {
		info->cmds[CMD_CODE_TP_PROXIMITY] = p;
		info->cmds_len[CMD_CODE_TP_PROXIMITY] = bytes;
	} else
		DRM_ERROR("can't find sprd,tp-proximity-command property\n");

	p = of_get_property(lcd_node, "sprd,doze-in-command", &bytes);
	if (p) {
		info->cmds[CMD_CODE_DOZE_IN] = p;
		info->cmds_len[CMD_CODE_DOZE_IN] = bytes;
	} else
		DRM_INFO("can't find sprd,doze-in-command property\n");

	p = of_get_property(lcd_node, "sprd,doze-out-command", &bytes);
	if (p) {
		info->cmds[CMD_CODE_DOZE_OUT] = p;
		info->cmds_len[CMD_CODE_DOZE_OUT] = bytes;
	} else
		DRM_INFO("can't find sprd,doze-out-command property\n");

	p = of_get_property(lcd_node, "sprd,esd-cmd-page", &bytes);
	if (p) {
		info->cmds[CMD_CODE_ESD_PAGE_SWITCH] = p;
		info->cmds_len[CMD_CODE_ESD_PAGE_SWITCH] = bytes;
	} else
		DRM_INFO("can't find sprd, esd-cmd-page property\n");

	p = of_get_property(lcd_node, "sprd,main-cmd-page", &bytes);
	if (p) {
		info->cmds[CMD_CODE_MAIN_PAGE_SWITCH] = p;
		info->cmds_len[CMD_CODE_MAIN_PAGE_SWITCH] = bytes;
	} else
		DRM_INFO("can't find sprd,main-cmd-page property\n");

	sprdp_parse_cabc_cmd(lcd_node, panel);
	DRM_INFO("cabc setting: 0x%02x, 0x%02x\n", info->cabc_valid, info->cabc_mode);

	rc = of_get_drm_display_mode(lcd_node, &info->mode, 0,
				     OF_USE_NATIVE_MODE);
	if (rc) {
		DRM_ERROR("get display timing failed\n");
		return rc;
	}

	if (of_property_read_bool(lcd_node, "sprd,vrefresh-change-send-cmd")) {
		DRM_WARN("DPU is not initialized before entering kernel\n");
		info->vrefresh_change_send_cmd = true;
	}

	//info->mode.vrefresh = drm_mode_vrefresh(&info->mode);
	of_parse_buildin_modes(info, lcd_node);

	return 0;
}

int sprd_panel_vrr_config(struct device_node *lcd_node,
	struct sprd_panel *panel)
{
	struct panel_info *info = &panel->info;
	int bytes, rc, i, max_vrefresh;
	const void *p;
	char vrefresh_rate_node[60];
	u32 val;

	if ((!info->cmd_dpi_mode) && (!info->vrefresh_change_send_cmd))
		return 0;

	DRM_INFO("cmd mode panel vrr enabled");

	rc = of_property_read_u32(lcd_node, "sprd,supported-vrefresh-count", &val);
	if (rc) {
		DRM_ERROR("get supported vrefresh count failed\n");
		return rc;
	}
	info->vrr_mode_count = val;
	info->vrr_mode_vrefresh = kzalloc(sizeof(uint32_t) * info->vrr_mode_count, GFP_KERNEL);
	if (!info->vrr_mode_vrefresh) {
		DRM_ERROR("alloc vrr mode vfresh array space failed\n");
		return -ENOMEM;
	}

	rc = of_property_read_u32_array(lcd_node, "sprd,supported-vrefresh-rate",
					info->vrr_mode_vrefresh, info->vrr_mode_count);
	if (rc) {
		DRM_ERROR("get supported vrefresh rate config failed\n");
		kfree (info->vrr_mode_vrefresh);
		return rc;
	}

	max_vrefresh = info->vrr_mode_vrefresh[0];
	for (i = 0; i < info->vrr_mode_count; i++) {
		if (max_vrefresh < info->vrr_mode_vrefresh[i])
			max_vrefresh = info->vrr_mode_vrefresh[i];
	}
	info->max_vrefresh = max_vrefresh;
	DRM_INFO("current platform support max vrefresh rate is :%d\n", max_vrefresh);

	for (i = 0; i < info->vrr_mode_count; i++) {
		memset(vrefresh_rate_node, 0, sizeof(char) * 60);
		snprintf(vrefresh_rate_node, sizeof(vrefresh_rate_node), "sprd,vrefresh-cmd-%d", info->vrr_mode_vrefresh[i]);
		p = of_get_property(lcd_node, vrefresh_rate_node, &bytes);
		if (p) {
			info->vrefresh_cmds[i] = p;
			info->vrefresh_cmds_len[i] = bytes;
		} else {
			DRM_ERROR("can't find %s property\n", vrefresh_rate_node);
			return -ENODEV;
		}
	}

	p = of_get_property(lcd_node, "sprd,bl-prefix", &bytes);
	if (p) {
		info->cmds[CMD_CODE_BL_PREFIX] = p;
		info->cmds_len[CMD_CODE_BL_PREFIX] = bytes;
	} else {
		DRM_INFO("no need send prefix cmd\n");
	}

	return 0;
}

int parse_brightness_matrix(struct device_node *lcd_node,
							const char *prop_name,
							u32 **matrix_ptr)
{
	int rc, count;
	u32 *matrix = NULL;

	if (!lcd_node || !prop_name || !matrix_ptr) {
		DRM_ERROR("Invalid parameters\n");
		return -EINVAL;
	}

	count = of_property_count_elems_of_size(lcd_node, prop_name, sizeof(u32));
	if (count <= 0) {
		DRM_DEBUG("Property %s not found or empty\n", prop_name);
		*matrix_ptr = NULL;
		return -ENODATA;
	}

	matrix = kcalloc(count, sizeof(u32), GFP_KERNEL);
	if (!matrix) {
		DRM_ERROR("Failed to allocate memory for %s\n", prop_name);
		return -ENOMEM;
	}

	rc = of_property_read_u32_array(lcd_node, prop_name, matrix, count);
	if (rc) {
		DRM_ERROR("Failed to parse %s: %d\n", prop_name, rc);
		kfree(matrix);
		return rc;
	}

	*matrix_ptr = matrix;
	DRM_DEBUG("Successfully parsed %s with %d elements\n", prop_name, count);
	return 0;
}

int sprd_panel_customize_config(struct device_node *lcd_node,
	struct sprd_panel *panel)
{
	struct panel_info *info = &panel->info;
	int rc, bytes;
	const void *p;

	if (!lcd_node) {
		DRM_ERROR("lcd node from dtb is null\n");
		return -ENODEV;
	}

//cabc bl ctrl
	p = of_get_property(lcd_node, "sprd,cabc-bl-ctrl-on", &bytes);
	if (p) {
		info->cmds[CMD_CODE_CABC_CTRL_ON] = p;
		info->cmds_len[CMD_CODE_CABC_CTRL_ON] = bytes;
	} else
		DRM_INFO("can't find sprd,cabc-bl-ctrl-on property\n");

	p = of_get_property(lcd_node, "sprd,cabc-bl-ctrl-off", &bytes);
	if (p) {
		info->cmds[CMD_CODE_CABC_CTRL_OFF] = p;
		info->cmds_len[CMD_CODE_CABC_CTRL_OFF] = bytes;
	} else
		DRM_INFO("can't find sprd,cabc-bl-ctrl-off property\n");

//Brightness Remapping info
	rc = parse_brightness_matrix(lcd_node, "mi,bkl-normal-matrix",
								&info->bkl_normal_matrix);
	if (rc && rc != -ENODATA) {
		DRM_ERROR("Fail to read the mi,bkl-normal-matrix info");
	}

	rc = parse_brightness_matrix(lcd_node, "mi,bkl-remap-matrix",
								&info->bkl_remap_matrix);
	if (rc && rc != -ENODATA) {
		DRM_ERROR("Fail to read the mi,bkl-remap-matrix info");
	}

	return 0;
}

static int sprd_panel_parse_dt(struct device_node *np, struct sprd_panel *panel)
{
	struct device_node *lcd_node;
	int rc;

	lcd_node = sprd_get_panel_node_by_name();
	if (!lcd_node)
		return -ENODEV;

	rc = sprd_panel_parse_lcddtb(lcd_node, panel);
	if (rc)
		return rc;

	rc = sprd_panel_vrr_config(lcd_node, panel);
	if (rc)
		return rc;

	rc = sprd_panel_customize_config(lcd_node, panel);
	if (rc)
		return rc;

	return 0;
}

static int sprd_panel_device_create(struct device *parent,
				    struct sprd_panel *panel)
{
	panel->dev.class = display_class;
	panel->dev.parent = parent;
	panel->dev.of_node = panel->info.of_node;
	dev_set_name(&panel->dev, "panel0");
	dev_set_drvdata(&panel->dev, panel);

	return device_register(&panel->dev);
}

static int sprd_panel_probe(struct mipi_dsi_device *slave)
{
	struct sprd_panel *panel;
	struct device_node *bl_node, *oled_bl_node, *lcd_node;
	struct mi_esd_ctx *mi_esd_ctx;
	int ret;

	DRM_INFO("%s()\n", __func__);
	panel = devm_kzalloc(&slave->dev, sizeof(*panel), GFP_KERNEL);
	if (!panel)
		return -ENOMEM;

	lcd_node = sprd_get_panel_node_by_name();
	if (!lcd_node)
		return -ENODEV;

	if (sprd_get_lockdown_info() != 0) {
		pr_err("get_lockdown_info field\n");
	}

	if (sprd_get_white_point() != 0) {
		pr_err("get white_point field\n");
	}

	oled_bl_node = of_get_child_by_name(lcd_node, "oled-backlight");
	if (!oled_bl_node) {
		bl_node = of_parse_phandle(slave->dev.of_node,
					"sprd,backlight", 0);
		if (bl_node) {
			panel->backlight = of_find_backlight_by_node(bl_node);
			of_node_put(bl_node);

			if (panel->backlight) {
				panel->backlight->props.state &= ~BL_CORE_FBBLANK;
				panel->backlight->props.power = FB_BLANK_UNBLANK;
				backlight_update_status(panel->backlight);
			} else {
				DRM_WARN("backlight is not ready, panel probe deferred\n");
				return -EPROBE_DEFER;
			}
		} else
			DRM_WARN("backlight node not found\n");
	}

	if (of_property_read_bool(slave->dev.of_node, "power")) {
		panel->supply = devm_regulator_get(&slave->dev, "power");
		if (IS_ERR(panel->supply)) {/*  */
			if (PTR_ERR(panel->supply) == -EPROBE_DEFER)
				DRM_ERROR("regulator driver not initialized, probe deffer\n");
			else
				DRM_ERROR("can't get regulator: %ld\n", PTR_ERR(panel->supply));
			return PTR_ERR(panel->supply);
		}

		panel->info.regulator_support = true;
	} else {
		DRM_INFO("current panel do not support regulator power\n");
		panel->info.regulator_support = false;
	}
	
	ret = sprd_panel_parse_dt(slave->dev.of_node, panel);
	if (ret) {
		DRM_ERROR("parse panel info failed\n");
		return ret;
	}

	if (panel->info.esd_check_en) {
		DRM_INFO("%s(panel->info.esd_check_en = 1)\n", __func__);
		mi_esd_ctx = &(panel->esd_ctx);
		if(!mi_esd_ctx) {
			DRM_INFO("%s(mi_esd_ctx is NULL)\n", __func__);
			return 0;
		}
		mi_esd_ctx->err_flag_gpio = of_get_named_gpio(slave->dev.of_node, "err-flag-gpio", 0);
		mi_esd_ctx->err_flag_irq_flags = IRQF_TRIGGER_LOW | IRQF_ONESHOT;
		sprd_esd_err_flag_irq_request(panel);
	}

	INIT_DELAYED_WORK(&panel->esd_work, sprd_panel_esd_work_func);
	INIT_DELAYED_WORK(&panel->esd_irq_enable_work, esd_irq_enable_work_func);

	ret = sprd_panel_gpio_request(&slave->dev, panel);
	if (ret) {
		DRM_WARN("gpio is not ready, panel probe deferred\n");
		return -EPROBE_DEFER;
	}

	ret = sprd_panel_device_create(&slave->dev, panel);
	if (ret)
		return ret;

	if (oled_bl_node) {
		ret = sprd_oled_backlight_init(panel, oled_bl_node);
		if (ret)
			return ret;
	}

	panel->base.dev = &panel->dev;
	panel->base.funcs = &sprd_panel_funcs;
	drm_panel_init(&panel->base, &panel->dev, &sprd_panel_funcs, DRM_MODE_CONNECTOR_DSI);

	drm_panel_add(&panel->base);
	if (ret) {
		DRM_ERROR("drm_panel_add() failed\n");
		return ret;
	}

	slave->lanes = panel->info.lanes;
	slave->format = panel->info.format;
	slave->hs_rate = panel->info.hs_rate;
	slave->lp_rate = panel->info.lp_rate;
	slave->mode_flags = panel->info.mode_flags;

	ret = mipi_dsi_attach(slave);
	if (ret) {
		DRM_ERROR("failed to attach dsi panel to host\n");
		drm_panel_remove(&panel->base);
		return ret;
	}
	panel->slave = slave;
	ret = sprd_panel_sysfs_init(&panel->dev);
	if (ret)
		return ret;
	mipi_dsi_set_drvdata(slave, panel);
	/*
	 * FIXME:
	 * The esd check work should not be scheduled in probe
	 * function. It should be scheduled in the enable()
	 * callback function. But the dsi encoder will not call
	 * drm_panel_enable() the first time in encoder_enable().
	 */
	if (panel->info.esd_check_en) {
		DRM_INFO("%s(panel->esd_work)\n", __func__);
		schedule_delayed_work(&panel->esd_work,
				      msecs_to_jiffies(panel->info.esd_check_period));
		panel->esd_work_pending = true;
	}
	panel->enabled = true;
	panel->esd_ctx.panel_init = true;

	mutex_init(&panel->lock);

	return 0;
}

static int sprd_panel_remove(struct mipi_dsi_device *slave)
{
	struct sprd_panel *panel = mipi_dsi_get_drvdata(slave);
	int ret;

	DRM_INFO("%s()\n", __func__);

	sprd_panel_disable(&panel->base);
	sprd_panel_unprepare(&panel->base);

	ret = mipi_dsi_detach(slave);
	if (ret < 0)
		DRM_ERROR("failed to detach from DSI host: %d\n", ret);

	//drm_panel_detach(&panel->base);
	drm_panel_remove(&panel->base);

	return 0;
}

static const struct of_device_id panel_of_match[] = {
	{ .compatible = "sprd,generic-mipi-panel", },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, panel_of_match);

struct mipi_dsi_driver sprd_panel_driver = {
	.driver = {
		.name = "sprd-mipi-panel-drv",
		.of_match_table = panel_of_match,
	},
	.probe = sprd_panel_probe,
	.remove = sprd_panel_remove,
};

MODULE_AUTHOR("Leon He <leon.he@unisoc.com>");
MODULE_AUTHOR("Kevin Tang <kevin.tang@unisoc.com>");
MODULE_DESCRIPTION("UNISOC MIPI DSI Panel Driver");
MODULE_LICENSE("GPL v2");
