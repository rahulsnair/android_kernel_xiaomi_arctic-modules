/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2020 Unisoc Inc.
 */

#ifndef _SPRD_DSI_PANEL_H_
#define _SPRD_DSI_PANEL_H_

#include <linux/backlight.h>
#include <linux/of.h>
#include <linux/regulator/consumer.h>
#include <linux/workqueue.h>

#include <drm/drm_mipi_dsi.h>
#include <drm/drm_modes.h>
#include <drm/drm_panel.h>

#define VREFRESH_CNT_MAX	20
#define SPRD_OLED_DEFAULT_BRIGHTNESS 25

enum {
	CMD_CODE_INIT = 0,
	CMD_CODE_SLEEP_IN,
	CMD_CODE_SLEEP_OUT,
	CMD_OLED_BRIGHTNESS,
	CMD_OLED_REG_LOCK,
	CMD_OLED_REG_UNLOCK,
	CMD_CODE_DOZE_IN,
	CMD_CODE_DOZE_OUT,
	CMD_CODE_BL_PREFIX,
	CMD_CODE_RESERVED3,
	CMD_CODE_RESERVED4,
	CMD_CODE_RESERVED5,
	CMD_CODE_TP_PROXIMITY,
	CMD_CODE_CABC_UI,
	CMD_CODE_CABC_STILL,
	CMD_CODE_CABC_MOV,
	CMD_CODE_CABC_OFF,
	CMD_CODE_CABC_CTRL_ON,
	CMD_CODE_CABC_CTRL_OFF,
	CMD_CODE_ESD_PAGE_SWITCH,
	CMD_CODE_MAIN_PAGE_SWITCH,
	CMD_CODE_MAX,
};

enum {
	SPRD_DSI_MODE_CMD = 0,
	SPRD_DSI_MODE_VIDEO_BURST,
	SPRD_DSI_MODE_VIDEO_SYNC_PULSE,
	SPRD_DSI_MODE_VIDEO_SYNC_EVENT,
	SPRD_DSI_MODE_CMD_DPI,
};

enum {
	SPRD_PANEL_TYPE_LCD = 0,
	SPRD_PANEL_TYPE_AMOLED,
};

enum {
	ESD_MODE_REG_CHECK,
	ESD_MODE_TE_CHECK,
	ESD_MODE_ERR_FLAG_CHECK,
	ESD_MODE_MIX_CHECK,
};

#ifdef CONFIG_MI_DISP
#define PANEL_CABC_NONE  0
#define PANEL_CABC_OFF   0
#define PANEL_CABC_UI    1
#define PANEL_CABC_STILL 2
#define PANEL_CABC_MOV   3
#else
#define PANEL_CABC_NONE  0
#define PANEL_CABC_OFF   0
#define PANEL_CABC_UI    (1<<0)
#define PANEL_CABC_STILL (1<<1)
#define PANEL_CABC_MOV   (1<<2)
#endif

struct dsi_cmd_desc {
	u8 data_type;
	u8 wait;
	u8 wc_h;
	u8 wc_l;
	u8 payload[];
};

struct gpio_timing {
	u32 level;
	u32 delay;
};

struct reset_sequence {
	u32 items;
	struct gpio_timing *timing;
};

struct panel_info {
	/* common parameters */
	struct device_node *of_node;
	struct drm_display_mode mode;
	struct drm_display_mode *buildin_modes;
	int num_buildin_modes;
	int display_mode_count;
	struct gpio_desc *avdd_gpio;
	struct gpio_desc *avee_gpio;
	struct gpio_desc *reset_gpio;
	struct reset_sequence rst_on_seq;
	struct reset_sequence rst_off_seq;
	const void *cmds[CMD_CODE_MAX];
	int cmds_len[CMD_CODE_MAX];
	const void *vrefresh_cmds[VREFRESH_CNT_MAX];
	int vrefresh_cmds_len[VREFRESH_CNT_MAX];
	bool vrefresh_change_send_cmd;
	int panel_type;
	int lcm_index;
	bool regulator_support;
	u32 width_um;
	u32 height_um;

	/* cmd mode vrr config */
	bool cmd_dpi_mode;
	u32 vrr_mode_count;
	u32 *vrr_mode_vrefresh;
	bool vrefresh_cmd_changed;
	int current_cmd_index;
	int max_vrefresh;

	u32 slice_width;
	u32 slice_height;
	u32 output_bpc;
	u32 dsc_en;
	u32 dual_dsi_en;

	/* esd check parameters*/
	bool esd_check_en;
	u8 esd_check_mode;
	u16 esd_check_period;
	u32 esd_check_reg;
	u32 esd_check_val;

	/* MIPI DSI specific parameters */
	u32 format;
	u32 lanes;
	u32 hs_rate;
	u32 lp_rate;
	u32 mode_flags;
	bool use_dcs;
	/* CABC setting */
	u8 cabc_valid;
	u8 cabc_mode;

	/* pixelpll config parameters */
	bool dpi_clk_pixelpll;

	/* Brightness Remapping info */
	u32 *bkl_normal_matrix;
	u32 *bkl_remap_matrix;
};

struct mi_esd_ctx {
	int err_flag_irq_flags;
	int err_flag_irq;
	int err_flag_gpio;
	bool err_flag_enabled;
	bool panel_init;
	bool esd_err_enabled;
};


struct sprd_panel {
	struct device dev;
	struct drm_panel base;
	struct mipi_dsi_device *slave;
	struct panel_info info;
	char lcd_name[50];
	char wp_info[10];
	struct backlight_device *backlight;
	bool sprd_bl_mipi_type;
	struct regulator *supply;
	struct delayed_work esd_work;
	struct delayed_work esd_irq_enable_work;
	bool esd_work_pending;
	struct mutex lock;
	bool enabled;
	bool is_esd_rst;
	struct mi_esd_ctx esd_ctx;
};

struct sprd_oled {
	struct device oled_dev;
	struct backlight_device *bdev;
	struct sprd_panel *panel;
	struct dsi_cmd_desc *cmds[256];
	int cmd_len;
	int cmds_total;
	int max_level;
};

int sprd_panel_parse_lcddtb(struct device_node *lcd_node,
	struct sprd_panel *panel);
void  sprd_panel_enter_doze(struct drm_panel *p);
void  sprd_panel_exit_doze(struct drm_panel *p);
int sprd_panel_send_vrefresh_cmd(struct sprd_panel *panel, int index);
struct device_node *sprd_get_panel_node_by_name(void);
void lcm_bias_set_avdd_n_avee(int level);

#ifdef CONFIG_MI_DISP
int sprd_panel_send_cmds(struct mipi_dsi_device *dsi,
				const void *data, int size);
#endif

#define to_sprd_panel(panel) \
	container_of(panel, struct sprd_panel, base)

#endif /* _SPRD_DSI_PANEL_H_ */
