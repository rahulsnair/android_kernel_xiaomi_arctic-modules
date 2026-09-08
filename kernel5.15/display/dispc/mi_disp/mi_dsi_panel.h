// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2020, The Linux Foundation. All rights reserved.
 * Copyright (C) 2020 XiaoMi, Inc.
 */

#ifndef _DSI_PANEL_MI_H_
#define _DSI_PANEL_MI_H_

#include <linux/of_device.h>
#include <linux/types.h>
#include <linux/bitops.h>
#include <linux/errno.h>
#include <linux/backlight.h>
#include <linux/workqueue.h>

#include <drm/drm_atomic_helper.h>
#include <drm/drm_crtc_helper.h>
#include <drm/drm_mipi_dsi.h>
#include <drm/drm_panel.h>
#include <drm/drm_crtc_helper.h>
#include <linux/clk.h>
#include <linux/sched.h>
#include <linux/delay.h>
#include <linux/sched/clock.h>
#include <linux/component.h>
#include <linux/irq.h>
#include <linux/of.h>
#include <linux/of_platform.h>
#include <linux/of_graph.h>
#include <linux/phy/phy.h>
#include <linux/platform_device.h>
#include <video/mipi_display.h>
#include <video/videomode.h>
#include "sprd_dsi_panel.h"
/* Add for MTK Platform */
// #include <linux/soc/mediatek/mtk-cmdq-ext.h>
// #include "mtk_drm_helper.h"
// #include "mtk_mipi_tx.h"
// #include "mtk_dump.h"
// #include "mtk_log.h"
// #include "mtk_drm_lowpower.h"

#if defined(CONFIG_MACH_MT6873)
#include <linux/ratelimit.h>
#endif

#include "mi_disp/mi_disp_feature.h"
#include <uapi/drm/mi_disp.h>
#ifdef CONFIG_MI_DISP_NOTIFIER
#include "mi_disp_notifier.h"
#endif

#ifdef CONFIG_MI_DISP_FOD_SYNC
#include "mi_drm_crtc.h"
#endif

#define DSI_READ_WRITE_PANEL_DEBUG 1

#define DEFAULT_FOD_OFF_DIMMING_DELAY     170
#define DEFAULT_FOD_OFF_ENTER_AOD_DELAY   300

#define mipi_dsi_host_to_dsi(h)		\
	container_of(h, struct sprd_dsi, host);

struct sprd_dsi;
static int sCurColorMode = 0;
static int sDolbyStatus = 0;

enum bkl_dimming_state {
	STATE_NONE,
	STATE_DIM_BLOCK,
	STATE_DIM_RESTORE,
	STATE_ALL
};

enum cabc_type {
	CABC_OFF = 0,
	CABC_UI_ON,
	CABC_MOVIE_ON,
	CABC_STILL_ON,
};

enum dsi_gamma_cmd_set_type {
	DSI_CMD_SET_MI_GAMMA_SWITCH_60HZ = 0,
	DSI_CMD_SET_MI_GAMMA_SWITCH_90HZ,
	DSI_CMD_SET_MI_GAMMA_SWITCH_MAX
};

struct mi_dsi_cmd_desc {
	struct mipi_dsi_msg msg;
	bool last_command;
	u32  post_wait_ms;
};

/* Add for MTK Platform */
/* Copy from mtk_dsi.c */
// struct t_condition_wq {
// 	wait_queue_head_t wq;
// 	atomic_t condition;
// };

// /* Copy from mtk_dsi.c */
// struct mtk_dsi_mgr {
// 	struct sprd_dsi *master;
// 	struct sprd_dsi *slave;
// };

/* Enter/Exit DC_LUT info */
struct dc_cfg {
	bool read_done;
	bool update_done;
	u32 update_d2_index;
	u8 enter_dc_lut[75];
	u8 exit_dc_lut[75];
};

struct greenish_gamma_cfg {
	u32 index_1st_param;
	u32 index_2nd_param;
	u32 index_3rd_param;
	u32 index_4th_param;
	u32 index_5th_param;
	u32 index_6th_param;

	u32 greenish_gamma_update_offset;
	u32 greenish_gamma_update_param_count;

	bool gamma_update_done;
};

typedef struct brightness_alpha {
	uint32_t brightness;
	uint32_t alpha;
} brightness_alpha;

#define to_sprd_dsi(x)  container_of(x, struct sprd_dsi, connector)

bool dsi_panel_initialized(struct sprd_dsi *dsi);
/* Add for MTK Platform */
// struct mtk_panel_ext *mtk_dsi_get_panel_ext(struct mtk_ddp_comp *comp);
void display_utc_time_marker(char *annotation);
ssize_t dsi_panel_write_mipi_reg(char *buf, size_t count);
ssize_t  dsi_panel_read_mipi_reg(char *buf);
void panel_gir_off_delayed_work(struct work_struct* work);

ssize_t  led_i2c_set_backlight(struct sprd_dsi *dsi, unsigned int level);
ssize_t led_i2c_reg_write(struct sprd_dsi *dsi, char *buf, size_t count);
ssize_t led_i2c_reg_read(struct sprd_dsi *dsi, char *buf);

ssize_t dsi_display_get_panel_info(struct drm_connector *connector, char *buf);
ssize_t dsi_display_get_dynamic_fps(struct drm_connector *connector, char *buf);
ssize_t dsi_display_set_doze_brightness(struct drm_connector *connector,
			int doze_brightness);

int mi_dsi_panel_get_fps(struct sprd_dsi *dsi,
			u32 *fps);

int mi_dsi_panel_get_panel_info(struct sprd_dsi *dsi, char *buf);

int mi_panel_wpinfo_read(char *buf, size_t size);

int mi_dsi_panel_set_disp_param(struct sprd_dsi *dsi, struct disp_feature_ctl *ctl);

ssize_t mi_dsi_panel_get_disp_param(struct sprd_dsi *dsi,
			char *buf, size_t size);

int mi_dsi_panel_set_doze_brightness(struct sprd_dsi *dsi,
			int doze_brightness);
int mi_dsi_panel_get_doze_brightness(struct sprd_dsi *dsi,
			u32 *doze_brightness);
int mi_dsi_panel_set_brightness(struct sprd_dsi *dsi,
			int brightness);
int mi_dsi_panel_get_brightness(struct sprd_dsi *dsi,
			u32 *brightness);

ssize_t mi_dsi_panel_write_mipi_reg(struct sprd_dsi *dsi, char *buf);

int mi_dsi_panel_set_fp_unlock_state(struct sprd_dsi *dsi,
			u32 fp_unlock_value);

ssize_t mi_dsi_panel_enable_gir(struct sprd_dsi *dsi, char *buf);

ssize_t mi_dsi_panel_disable_gir(struct sprd_dsi *dsi, char *buf);

int mi_dsi_panel_get_gir_status(struct sprd_dsi *dsi);

ssize_t  mi_dsi_panel_read_mipi_reg(struct sprd_dsi *dsi, char *buf);

ssize_t  mi_dsi_panel_read_mipi_reg_cp(char *exitbuf, char *enterbuf,  int read_buf_pos);

int mi_dsi_panel_write_dsi_cmd(struct dsi_cmd_rw_ctl *ctl);

bool is_backlight_set_skip(struct sprd_dsi *dsi, u32 bl_lvl);

void mi_dsi_panel_mi_cfg_state_update(struct sprd_dsi *dsi, int power_state);

void mi_disp_cfg_init(struct sprd_dsi *dsi);
/* Add for MTK Platform */
#if 0
int mi_dsi_panel_get_ic_type(struct sprd_dsi *dsi, u32 *ic_type);
int mi_dsi_panel_get_max_brightness_clone(struct sprd_dsi *dsi,
			u32 *max_brightness_clone);

#endif

void mi_dsi_panel_rewrite_enterDClut(char *exitDClut, char *enterDClut, int count);

ssize_t mi_dsi_panel_read_and_update_dc_param(struct sprd_dsi *dsi);

int mi_dsi_panel_get_wp_info(struct sprd_dsi *dsi, char *buf, size_t size);

int mi_dsi_panel_get_sn_info(struct sprd_dsi *dsi, char *buf, size_t size);


int mi_dsi_panel_get_grayscale_info(struct sprd_dsi *dsi, char *buf, size_t size);

bool is_aod_and_panel_initialized(struct sprd_dsi *dsi);

int mi_dsi_panel_set_count_info(struct sprd_dsi *dsi, struct disp_count_info *count_info);

void mi_dsi_panel_set_cur_color_mode(int curColorMode);

int mi_dsi_panel_get_cur_color_mode(void);

void mi_dsi_panel_set_cur_dolby_status(int curDolbyStatus);

int mi_dsi_panel_get_cur_dolby_status(void);
/* Add for MTK Platform */
// int mi_dsi_panel_set_repaint_status(struct mtk_drm_helper *helper_opt, int value);
#endif /* _DSI_PANEL_MI_H_ */
