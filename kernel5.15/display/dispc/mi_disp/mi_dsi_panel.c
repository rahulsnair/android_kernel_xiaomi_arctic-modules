// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2020, The Linux Foundation. All rights reserved.
 * Copyright (C) 2020 XiaoMi, Inc.
 */

#define pr_fmt(fmt)	"mi-dsi-panel:[%s:%d] " fmt, __func__, __LINE__
#include <linux/delay.h>
#include <linux/slab.h>
#include <linux/gpio.h>
#include <linux/of_gpio.h>
#include <linux/rtc.h>
#include <video/mipi_display.h>
#include <linux/fs.h>
#include "../../../../kernel/irq/internals.h"
#include <uapi/drm/mi_disp.h>

/* Add for MTK Platform */
// #include "../mtk_drm_crtc.h"
// #include "../mtk_drm_drv.h"
// #include "../mtk_dsi.h"
// #include "mtk_panel_ext.h"
// #include "mtk_drm_ddp_comp.h"
// #include "mi_panel_ext.h"

#include "sprd_dsi_panel.h"

#include "mi_dsi_display.h"
#include "mi_dsi_panel.h"
#include "mi_disp_feature.h"
#include "mi_disp_print.h"

#ifdef CONFIG_MI_DISP_LHBM
#include "mi_disp_lhbm.h"
#endif
#ifdef CONFIG_MI_DISP_PANEL_COUNT
#include "mi_dsi_panel_count.h"
#endif
#ifdef CONFIG_MI_DISP_DFS_EVENT
#include "mi_disp_event.h"
#endif

/* Add for MTK Platform */
#if 0
//static struct LCM_param_read_write lcm_param_read_write = {0};
struct LCM_mipi_read_write lcm_mipi_read_write = {0};
EXPORT_SYMBOL(lcm_mipi_read_write);
struct LCM_led_i2c_read_write lcm_led_i2c_read_write = {0};
#endif
#ifdef CONFIG_MI_DISP_NOTIFIER
//extern struct frame_stat fm_stat;
struct mi_disp_notifier g_notify_data;
#endif

#define DEFAULT_MAX_BRIGHTNESS_CLONE 8191
#define DEFAULT_MAX_BRIGHTNESS  2047
#define MAX_CMDLINE_PARAM_LEN 64
#define PANEL_GIR_OFF_DELAY 120
#define MIPI_CTL_CMD_OFFSET 7

static char lockdown_info[64] = {0};
static struct dsi_read_info g_dsi_read_info;
/* Add for MTK Platform */
#if 0
extern void mipi_dsi_dcs_write_gce2(struct sprd_dsi *dsi, struct cmdq_pkt *dummy,
					  const void *data, size_t len);
unsigned char temp[MAX_TX_CMD_NUM][255] = {0};
#endif

bool is_backlight_set_skip(struct sprd_dsi *dsi, u32 bl_lvl)
{
	if (dsi->mi_cfg.in_fod_calibration ||
		dsi->mi_cfg.feature_val[DISP_FEATURE_HBM_FOD] == FEATURE_ON) {
		DISP_INFO("panel skip set backlight %d due to fod hbm "
				"or fod calibration\n", bl_lvl);
		return true;
	}
	return false;
}

#ifdef CONFIG_MI_DISP_LHBM
void dsi_panel_gesture_enable(bool enable)
{

	struct sprd_dsi *dsi = mi_get_primary_dsi_display();
	if (!dsi) {
		pr_err("[%s] invalid params\n", __func__);
		return;
	}
	dsi->mi_cfg.tddi_gesture_flag = enable;
	pr_info("[%s]tddi_gesture_flag = %d\n", __func__, dsi->mi_cfg.tddi_gesture_flag);
}
EXPORT_SYMBOL(dsi_panel_gesture_enable);

void mi_display_gesture_callback_register(void (*cb)(void))
{
	struct sprd_dsi *dsi = mi_get_primary_dsi_display();
	if (!dsi) {
		pr_err("%s invalid params\n", __func__);
		return;
	}
	dsi->mi_cfg.mi_display_gesture_cb = cb;
	pr_info("%s func %pF is set.\n", __func__, cb);
	return;
}
EXPORT_SYMBOL(mi_display_gesture_callback_register);
#endif

bool dsi_panel_initialized(struct sprd_dsi *dsi)
{
	bool ret = false;
	struct sprd_panel *panel;

	if (!dsi) {
		pr_err("NULL dsi\n");
		ret = false;
		return ret;
	}

	panel = container_of(dsi->panel, struct sprd_panel, base);

	return panel->enabled;
}

ssize_t dsi_panel_write_mipi_reg(char *buf, size_t count)
{
	int retval = 0;
/* TODO: Need to fill the real functions*/
	return retval;
}

ssize_t  dsi_panel_read_mipi_reg(char *buf)
{
	ssize_t count = 0;
/* TODO: Need to fill the real functions*/
	return count;
}

ssize_t mi_dsi_panel_enable_gir(struct sprd_dsi *dsi, char *buf)
{
/* TODO: If you really need a function here, then add it*/
	return 0;
}

static void panel_gir_off_control(struct sprd_dsi *dsi)
{
	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return;
	}
/* TODO: If you really need a function here, then add it*/
	return;
}

void panel_gir_off_delayed_work(struct work_struct* work)
{
	struct sprd_dsi* dsi = container_of(work, struct sprd_dsi, gir_off_delayed_work.work);
	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return;
	}
	panel_gir_off_control(dsi);
}

ssize_t mi_dsi_panel_disable_gir(struct sprd_dsi *dsi, char *buf)
{
/* TODO: If you really need a function here, then add it*/
	return 0;
}

int mi_dsi_panel_get_gir_status(struct sprd_dsi *dsi)
{
/* TODO: If you really need a function here, then add it*/
	return 0;
}

static int mi_dsi_panel_get_cmd_pkt_count(const char *data, u32 length)
{
	const u32 cmd_set_min_size = MIPI_CTL_CMD_OFFSET;
	u32 count = 0;
	u32 packet_length;
	u32 tmp;

	while (length >= cmd_set_min_size) {
		packet_length = cmd_set_min_size;
		tmp = ((data[5] << 8) | (data[6]));
		packet_length += tmp;
		if (packet_length > length) {
			DISP_ERROR("format error\n");
			return -EINVAL;
		}
		length -= packet_length;
		data += packet_length;
		count++;
	}

	return count;
}

static int mi_dsi_panel_create_cmd_packets(const char *data,
					u32 count,
					struct mi_dsi_cmd_desc *cmd)
{
	int rc = 0;
	int i, j;
	u8 *payload;

	for (i = 0; i < count; i++) {
		u32 size;

		cmd[i].msg.type = data[0];
		cmd[i].last_command = (data[1] == 1);
		cmd[i].msg.channel = data[2];
		cmd[i].msg.flags |= data[3];
		cmd[i].post_wait_ms = data[4];
		cmd[i].msg.tx_len = ((data[5] << 8) | (data[6]));

		size = cmd[i].msg.tx_len * sizeof(u8);

		payload = kzalloc(size, GFP_KERNEL);
		if (!payload) {
			rc = -ENOMEM;
			goto error_free_payloads;
		}

		for (j = 0; j < cmd[i].msg.tx_len; j++)
			payload[j] = data[7 + j];

		cmd[i].msg.tx_buf = payload;
		data += (7 + cmd[i].msg.tx_len);
	}

	return rc;
error_free_payloads:
	for (i = i - 1; i >= 0; i--) {
		cmd--;
		kfree(cmd->msg.tx_buf);
	}

	return rc;
}

ssize_t mi_dsi_panel_write_mipi_reg(struct sprd_dsi *dsi, char *buf)
{
	int ret = 0;
	char *token, *input_copy, *input_dup = NULL;
	const char *delim = " ";
	char *buffer = NULL;
	u32 buf_size = 0;
	u32 tmp_data = 0;
	u32 packet_count = 0;
	u32 is_read = 0;
	int i, j = 0;
	struct mi_dsi_cmd_desc *cmds = NULL;
	const struct mipi_dsi_host_ops *ops = dsi->host.ops;
	struct dsi_context *ctx = &dsi->ctx;
#ifdef CONFIG_MI_DISP_DFS_EVENT
	struct mi_event_info mi_event = {0};
#endif

	if (!ctx->enabled) {
		DISP_ERROR("dsi is not initialized\n");
		return -ENXIO;
	}

	memset(&g_dsi_read_info, 0, sizeof(struct dsi_read_info));

	DISP_INFO("input buffer:{%s}\n", buf);

	input_copy = kstrdup(buf, GFP_KERNEL);
	if (!input_copy) {
		ret = -ENOMEM;
		goto exit;
	}

	input_dup = input_copy;
	/* removes leading and trailing whitespace from input_copy */
	input_copy = strim(input_copy);

	/* Split the RW_BIT from the string and switch to a flag */
	token = strsep(&input_copy, delim);
	if (token) {
		ret = kstrtoint(token, 10, &tmp_data);
		if (ret) {
			DISP_ERROR("input buffer conversion failed\n");
			goto exit_free0;
		}
		is_read = !!tmp_data;
	}

	/* Removes leading whitespace from input_copy */
	if (input_copy)
		input_copy = skip_spaces(input_copy);
	else
		goto exit_free0;

	/* Split the length of receive buf from the string */
	token = strsep(&input_copy, delim);
	if (token) {
		ret = kstrtoint(token, 10, &tmp_data);
		if (ret) {
			DISP_ERROR("input buffer conversion failed\n");
			goto exit_free0;
		}
		if (tmp_data > sizeof(g_dsi_read_info.rx_buf)) {
			DISP_ERROR("read size exceeding the limit %lu\n",
					sizeof(g_dsi_read_info.rx_buf));
			goto exit_free0;
		}
		g_dsi_read_info.rx_len = tmp_data;
	}

	/* Removes leading whitespace from input_copy */
	if (input_copy)
		input_copy = skip_spaces(input_copy);
	else
		goto exit_free0;

	buffer = kzalloc(strlen(input_copy), GFP_KERNEL);
	if (!buffer) {
		ret = -ENOMEM;
		goto exit_free0;
	}

	token = strsep(&input_copy, delim);
	while (token) {
		ret = kstrtoint(token, 16, &tmp_data);
		if (ret) {
			DISP_ERROR("input buffer conversion failed\n");
			goto exit_free1;
		}
		DISP_DEBUG("buffer[%d] = 0x%02x\n", buf_size, tmp_data);
		buffer[buf_size++] = (tmp_data & 0xff);
		/* Removes leading whitespace from input_copy */
		if (input_copy) {
			input_copy = skip_spaces(input_copy);
			token = strsep(&input_copy, delim);
		} else {
			token = NULL;
		}
	}

	if (is_read) {
		// cmds[0].msg.rx_len = g_dsi_read_info.rx_len;
		// cmds[0].msg.rx_buf = g_dsi_read_info.rx_buf;
		mipi_dsi_set_maximum_return_packet_size(dsi->slave, g_dsi_read_info.rx_len);
		ret = mipi_dsi_dcs_read(dsi->slave, buffer[7],
							g_dsi_read_info.rx_buf, g_dsi_read_info.rx_len);
		if (ret == g_dsi_read_info.rx_len) {
			g_dsi_read_info.is_read_sucess = true;
			DISP_DEBUG("read success\n");
			ret = 0;
		} else if (ret < 0) {
			DISP_ERROR("panel failed to read from the reg, ret=%d\n", ret);
		}
		goto exit_free2;
	}

	packet_count = mi_dsi_panel_get_cmd_pkt_count(buffer, buf_size);
	if (!packet_count) {
			DISP_ERROR("get pkt count failed!\n");
			goto exit_free1;
	}

	cmds = kzalloc(sizeof(struct mi_dsi_cmd_desc) * packet_count, GFP_KERNEL);
	if (!cmds) {
		ret = -ENOMEM;
		goto exit_free1;
	}

	ret = mi_dsi_panel_create_cmd_packets(buffer, packet_count, cmds);
	if (ret) {
		DISP_ERROR("panel failed to create cmd packets, ret=%d\n", ret);
		goto exit_free2;
	}

	for (i = 0; i < packet_count; i++) {
		if (dsi->slave->mode_flags & MIPI_DSI_MODE_LPM)
			cmds->msg.flags |= MIPI_DSI_MSG_USE_LPM;

		ret = ops->transfer(&dsi->host, &cmds[i].msg);
		if (ret != 0) {
			DISP_ERROR("panel failed to transfer the cmd, ret=%d\n", ret);
			goto exit_free2;
		}

		if (cmds->post_wait_ms)
			usleep_range(cmds->post_wait_ms * 1000,
					((cmds->post_wait_ms * 1000) + 10));

		pr_info("send lcm tx_len[%d]=%zu\n",
			i, cmds[i].msg.tx_len);
		for (j = 0; j < cmds[i].msg.tx_len; j++) {
			pr_info(
				"send lcm type[%d]=0x%x, tx_buf[%d]--byte:%d,val:%x\n",
				i, cmds[i].msg.type, i, j,
				((char *)(cmds[i].msg.tx_buf))[j]);
		}
	}

exit_free2:
	kfree(cmds);
exit_free1:
	kfree(buffer);
exit_free0:
	kfree(input_dup);
exit:
#ifdef CONFIG_MI_DISP_DFS_EVENT
	if (ret != 0) {
		mi_event.event_type = MI_EVENT_CMD_SEND_FAILED;
		mi_disp_mievent_int(MI_DISP_PRIMARY, &mi_event);
	}
#endif
	return ret;
}

ssize_t  mi_dsi_panel_read_mipi_reg(struct sprd_dsi *dsi, char *buf)
{
	int i = 0;
	ssize_t count = 0;
	struct dsi_context *ctx = &dsi->ctx;

	if (!ctx->enabled) {
		DISP_ERROR("dsi is not initialized\n");
		return -ENXIO;
	}

	DISP_INFO("lcm_mipi_read_write.read_count =%d\n",g_dsi_read_info.rx_len);
	if(buf == NULL) {
		DISP_INFO("buf == NULL\n");
		return 0;
	}

	if (g_dsi_read_info.is_read_sucess) {
		for (i = 0; i < g_dsi_read_info.rx_len; i++) {
			if (i == g_dsi_read_info.rx_len - 1) {
				count += snprintf(buf + count, PAGE_SIZE - count, "0x%02X\n",
					 g_dsi_read_info.rx_buf[i]);
			} else {
				count += snprintf(buf + count, PAGE_SIZE - count, "0x%02X,",
					 g_dsi_read_info.rx_buf[i]);
			}
		}
	}

	return count;
}

ssize_t  mi_dsi_panel_read_mipi_reg_cp(char *exitbuf, char *enterbuf, int read_buf_pos)
{
	ssize_t count = 0;
/* TODO: Need to fill the real functions*/
	return count;
}

/* Add for unused function */
#if 0
void  mi_dsi_panel_rewrite_enterDClut(char *exitDClut, char *enterDClut, int count)
{
	int i = 0, j = 0;
	DISP_DEBUG("mi_dsi_panel_rewrite_enterDClut +\n");
	if(exitDClut == NULL || enterDClut == NULL) {
		DISP_ERROR("buf == NULL\n");
		return;
	}

	DISP_DEBUG("mi_dsi_panel_rewrite_enterDClut count = %d\n", count);
	for (i = 0; i < count/5; i++) {
		for (j = i * 5; j < (i * 5 + 3) ; j++) {
			enterDClut[j] = exitDClut[i * 5 + 3];
		}
	}

	for (i = 0; i < count; i++)
		DISP_DEBUG(" enterDClut[%d] %x", i, enterDClut[i]);

	return;
}

static int mi_get_dc_lut(char* page4buf, char*offsetbuf, char *read_exitDClut, char* exitDClut, char* enterDClut, int read_buf_pos)
{
	ssize_t write_count = 0;
	ssize_t read_count = 0;

	DISP_DEBUG("+\n");
	write_count = dsi_panel_write_mipi_reg(page4buf, strlen(page4buf) + 1);
	if(!write_count) {
		DISP_ERROR("DC LUT switch to page4 failed\n");
		goto end;
	}
	write_count = dsi_panel_write_mipi_reg(offsetbuf, strlen(offsetbuf) + 1);
	if(!write_count) {
		DISP_ERROR("DC LUT switch to offsetbuf failed\n");
		goto end;
	}
	write_count = dsi_panel_write_mipi_reg(read_exitDClut, strlen(read_exitDClut) + 1);
	if(!write_count) {
		DISP_ERROR("DC LUT switch to read_exitDClut failed\n");
		goto end;
	}
	read_count = mi_dsi_panel_read_mipi_reg_cp(exitDClut, enterDClut, read_buf_pos);
	DISP_DEBUG("read_count = %zd\n", read_count);
	if(!read_count) {
		DISP_ERROR("DC LUT read exitDClut failed\n");
		goto end;
	}
end:
	DISP_DEBUG("-\n");
	return read_count;
}

ssize_t mi_dsi_panel_read_and_update_dc_param(struct sprd_dsi *dsi)
{
	char page4buf[24] = {0};
	char offsetbuf[12] = {0};
	char read_exitDClut60[9] = {0};
	char read_exitDClut120[12] = {0};
	char exitDClut60[75] = {0};
	char enterDClut60[75] = {0};
	char exitDClut120[75] = {0};
	char enterDClut120[75] = {0};
	char read_buf[3] = {0};
	int count = 0;
	struct mtk_panel_ext *panel_ext = NULL;
	struct mtk_ddp_comp *comp =  NULL;

	int offset_count = 0;
	int read_length = 75;
	int len = 0;
	int read_buf_pos = 0;
	int read_offset = 0;

	comp = &dsi->ddp_comp;
	panel_ext = mtk_dsi_get_panel_ext(comp);

	DISP_INFO("+\n");

	strcpy(page4buf, "00 05 F0 55 AA 52 08 04");
	strcpy(offsetbuf, "00 01 6F 0A");
	strcpy(read_exitDClut60, "01 0A D2");
	strcpy(read_exitDClut120, "01 0A D4");

	while (read_length > 0) {
		len = read_length > 10 ? 10 : read_length;
		DISP_DEBUG("read_length = %d len = %d read_buf_pos = %d\n", read_length, len, read_buf_pos);
		offset_count = snprintf(offsetbuf + strlen(offsetbuf) - 2, 3, "%02x", read_offset);
		DISP_DEBUG("offsetbuf = %s strlen(offsetbuf) = %zu offset_count = %d\n", offsetbuf, strlen(offsetbuf), offset_count);
		offset_count = snprintf(read_buf, 3, "%02x", len);
		DISP_DEBUG("read_buf = %s strlen(read_buf) = %zu offset_count = %d len = %d\n", read_buf, strlen(read_buf), offset_count, len);
		read_exitDClut60[3] = read_buf[0];
		read_exitDClut60[4] = read_buf[1];
		read_exitDClut120[3] = read_buf[0];
		read_exitDClut120[4] = read_buf[1];
		DISP_DEBUG("read_exitDClut60 = %s strlen(read_exitDClut60) = %zu offset_count = %d len = %d\n", read_exitDClut60, strlen(read_exitDClut60), offset_count, len);
		DISP_DEBUG("read_exitDClut120 = %s strlen(read_exitDClut120) = %zu offset_count = %d len = %d\n", read_exitDClut120, strlen(read_exitDClut120), offset_count, len);
		count = mi_get_dc_lut(page4buf, offsetbuf, read_exitDClut60, exitDClut60, enterDClut60, read_buf_pos);
		if(count < 0){
			DISP_ERROR("mi_get_dc_lut 60hz count = %d\n", count);
			goto end;
		}
		count = mi_get_dc_lut(page4buf, offsetbuf, read_exitDClut120, exitDClut120, enterDClut120, read_buf_pos);
		if(count < 0){
			DISP_ERROR("mi_get_dc_lut 120hz count = %d\n", count);
			goto end;
		}
		read_buf_pos += len;
		read_length -= 10;
		read_offset += 10;
	}
	DISP_DEBUG("mi_dsi_panel_read_and_update_dc_param start read_buf_pos = %d 60hz\n", read_buf_pos);
	mi_dsi_panel_rewrite_enterDClut(exitDClut60, enterDClut60, read_buf_pos);
	DISP_DEBUG("mi_dsi_panel_read_and_update_dc_param start read_buf_pos = %d 120hz\n", read_buf_pos);
	mi_dsi_panel_rewrite_enterDClut(exitDClut120, enterDClut120, read_buf_pos);

	if (!(panel_ext && panel_ext->funcs && panel_ext->funcs->panel_set_dc_lut_params)) {
		pr_info("panel_set_dc_lut_params func not defined");
		goto end;
	} else {
		panel_ext->funcs->panel_set_dc_lut_params(dsi->panel, exitDClut60, enterDClut60, exitDClut120, enterDClut120, read_buf_pos);
	}
end:
	DISP_INFO("-\n");
	return 0;
}
#endif

int mi_dsi_panel_write_dsi_cmd(struct dsi_cmd_rw_ctl *ctl)
{
/* TODO: Need to fill the real functions*/
	int rc = 0;

	return rc;
}

ssize_t  led_i2c_set_backlight(struct sprd_dsi *dsi, unsigned int level)
{
	ssize_t retval = -EINVAL;
/* TODO: Need to fill the real functions*/
	return retval;
}

ssize_t  led_i2c_reg_write(struct sprd_dsi *dsi, char *buf, unsigned long  count)
{
	ssize_t retval = -EINVAL;
/* TODO: Need to fill the real functions*/
	return retval <= 0 ? retval : count;
}

ssize_t  led_i2c_reg_read(struct sprd_dsi *dsi, char *buf)
{
	ssize_t count = 0;
/* TODO: Need to fill the real functions*/
	return count;
}

/* Add for unused function */
#if 0
int mi_disp_panel_ddic_send_cmd(struct LCM_setting_table *table,
	unsigned int count, unsigned int format)
{
	int i = 0, j = 0, k = 0;
	int ret = 0;
	unsigned char cmd;
	bool wait_te_send;
	bool block;
	bool lp_mode;
	bool no_lock = false;
	bool gce_block = false;

	struct mtk_ddic_dsi_msg cmd_msg = {
		.channel = 1,
		.flags = 1,
		.tx_cmd_num = count,
	};

	if (table == NULL) {
		pr_err("invalid ddic cmd \n");
		return ret;
	}

	if (count == 0 || count > MAX_TX_CMD_NUM) {
		pr_err("cmd count invalid, value:%d \n", count);
		return ret;
	}

	wait_te_send = ((format & FORMAT_WAIT_TE_SEND) == 0)? false: true;
	block = ((format & FORMAT_BLOCK) == 0)? false: true;
	lp_mode = ((format & FORMAT_LP_MODE) == 0)? false: true;
	no_lock = ((format & FORMAT_NOLOCK) == 0)? false: true;
	gce_block = ((format & FORMAT_GCE_BLOCK) == 0)? false: true;

	if (count > LP_MODE_CMD_NUM_LIMITITION) {
		lp_mode = false;
		pr_info("cmd count is too much, force high-speed");
	}

	cmd_msg.flags = (lp_mode == true)? MIPI_DSI_MSG_USE_LPM: 1;

	pr_info("%s wait_te:%d, block: %d, lp_mode: %d, conut:%d, no_lock:%d, gce_block:%d\n",
		__func__, wait_te_send, block, lp_mode, count, no_lock, gce_block);
	for (i = 0;i < count; i++) {
		memset(temp[i], 0, sizeof(temp[i]));
		/* LCM_setting_table format: {cmd, count, {para_list[]}} */
		cmd = (u8)table[i].cmd;
		temp[i][0] = cmd;
		for (j = 0; j < table[i].count; j++) {
			temp[i][j+1] = table[i].para_list[j];
		}

		cmd_msg.type[i] = table[i].count > 1 ? 0x39 : 0x15;
		cmd_msg.tx_buf[i] = temp[i];
		cmd_msg.tx_len[i] = table[i].count + 1;

		for (k = 0; k < cmd_msg.tx_len[i]; k++) {
			DISP_DEBUG("%s cmd_msg.tx_buf:0x%02x\n", __func__, temp[i][k]);
		}

		DISP_DEBUG("%s cmd_msg.tx_len:%zu\n", __func__, cmd_msg.tx_len[i]);
	}
	if (wait_te_send)
		ret = mtk_ddic_dsi_wait_te_send_cmd(&cmd_msg, block);
	else
		ret = mtk_ddic_dsi_send_cmd_with_lock(&cmd_msg, block, no_lock, gce_block);

	if (ret != 0) {
		pr_err("%s: failed to send ddic cmd\n", __func__);
	}
	return ret;
}
EXPORT_SYMBOL(mi_disp_panel_ddic_send_cmd);
#endif

int mi_dsi_panel_get_panel_info(struct sprd_dsi *dsi,
			char *buf)
{
	struct sprd_panel *panel;
	struct panel_info *info;
	int ret;

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}

	pr_info("%s +\n", __func__);

	panel = container_of(dsi->panel, struct sprd_panel, base);
	info = &panel->info;
	ret = snprintf(buf, PAGE_SIZE, "panel_name=%s\n", info->of_node->name);
	if (ret <= 0) {
		DISP_ERROR("panel name is null or can't get\n");
	}

	pr_info("%s -\n", __func__);
	return ret;
}

int mi_dsi_panel_get_wp_info(struct sprd_dsi *dsi, char *buf, size_t size)
{
	int count = 0;
	struct sprd_panel *panel;

	pr_info("%s: +\n", __func__);

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		goto err;
	}

/* TODO: Need to fill the real functions*/
	panel = container_of(dsi->panel, struct sprd_panel, base);
	count = snprintf(buf, PAGE_SIZE, "%s\n", panel->wp_info);
err:
#ifdef CONFIG_MI_DISP_DFS_EVENT
	if (!count)
		mi_disp_mievent_str(MI_EVENT_PANEL_WP_READ_FAILED);
#endif
	pr_info("%s: err -\n", __func__);
	return count;
}

/* Add for MTK Platform */
#if 0
int mi_dsi_panel_get_sn_info(struct sprd_dsi *dsi, char *buf, size_t size)
{
	struct mtk_ddp_comp *comp =  NULL;
	struct mtk_panel_ext *panel_ext = NULL;
	struct mtk_drm_crtc *mtk_crtc = NULL;
	int count = 0;
	int i =0;
	pr_info("%s: +\n", __func__);

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		goto err;
	}

	if(dsi->ddp_comp.mtk_crtc)
		mtk_crtc = dsi->ddp_comp.mtk_crtc;

	comp = &dsi->ddp_comp;
	panel_ext = mtk_dsi_get_panel_ext(comp);
	if (panel_ext && panel_ext->funcs && panel_ext->funcs->get_sn_info) {
		if (mtk_drm_lcm_is_connect(mtk_crtc)){
			count = panel_ext->funcs->get_sn_info(dsi->panel, buf, size);
			for(i=0; i<14; i++)
			DISP_ERROR("panel is sn[%d] =%02x \n", i, buf[i]);
			}
		else {
			DISP_ERROR("panel is not connetced\n");
			count = panel_ext->funcs->get_sn_info(NULL, buf, size);
		}
	}

err:
#ifdef CONFIG_MI_DISP_DFS_EVENT
	//if (!count)
		//mi_disp_mievent_str(MI_EVENT_PANEL_WP_READ_FAILED);
#endif
	pr_info("%s: -\n", __func__);
	return count;
}
#endif

int mi_dsi_panel_get_grayscale_info(struct sprd_dsi *dsi, char *buf, size_t size)
{
	int count = 0;

	pr_info("%s: +\n", __func__);

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		goto err;
	}
/* TODO: Need to fill the real functions*/

err:
	pr_info("%s: -\n", __func__);
	return count;
}

int mi_dsi_panel_get_fps(struct sprd_dsi *dsi,
			u32 *fps)
{

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}

	pr_debug("%s +\n", __func__);
/* TODO: Need to fill the real functions*/
	return 0;

}

int mi_dsi_panel_set_doze_brightness(struct sprd_dsi *dsi,
			int doze_brightness)
{
	int ret = 0;
	struct sprd_panel *plat_panel = NULL;

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}

	pr_info("%s +, doze_brightness = %d\n", __func__, doze_brightness);

	plat_panel = container_of(dsi->panel, struct sprd_panel, base);

	if (!plat_panel) {
		pr_err("NULL panel\n");
		return 0;
	}

	mutex_lock(&plat_panel->lock);
/* TODO: Need to fill the real functions*/
	mutex_unlock(&plat_panel->lock);
	return ret;
}EXPORT_SYMBOL(mi_dsi_panel_set_doze_brightness);

int mi_dsi_panel_get_doze_brightness(struct sprd_dsi *dsi,
			u32 *doze_brightness)
{
	struct sprd_panel *plat_panel = NULL;
	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}

	pr_info("%s +\n", __func__);
	plat_panel = container_of(dsi->panel, struct sprd_panel, base);

	if (!plat_panel) {
		pr_err("NULL panel\n");
		return 0;
	}

	mutex_lock(&plat_panel->lock);
	*doze_brightness = dsi->mi_cfg.feature_val[DISP_FEATURE_DOZE_BRIGHTNESS];
	mutex_unlock(&plat_panel->lock);
	return 0;
}

int mi_dsi_panel_set_brightness(struct sprd_dsi *dsi,
			int brightness)
{
	int ret = 0;
	struct sprd_panel *plat_panel = NULL;

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}

	pr_info("%s +, brightness = %d\n", __func__, brightness);
	plat_panel = container_of(dsi->panel, struct sprd_panel, base);

	if (!plat_panel) {
		pr_err("NULL panel\n");
		return 0;
	}

	mutex_lock(&plat_panel->lock);
/* TODO: Need to fill the real functions*/
	mutex_unlock(&plat_panel->lock);
	return ret;
}

int mi_dsi_panel_get_brightness(struct sprd_dsi *dsi,
			u32 *brightness)
{
	struct sprd_panel *plat_panel = NULL;
	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}

	pr_info("%s +\n", __func__);
	plat_panel = container_of(dsi->panel, struct sprd_panel, base);

	if (!plat_panel) {
		pr_err("NULL panel\n");
		return 0;
	}

	mutex_lock(&plat_panel->lock);
	*brightness = dsi->mi_cfg.last_bl_level;
	mutex_unlock(&plat_panel->lock);
	return 0;
}

int mi_dsi_panel_set_disp_param(struct sprd_dsi *dsi, struct disp_feature_ctl *ctl)
{
/* TODO: Need to fill the real functions*/
	int rc = 0;
	int val = 0;
	struct mi_dsi_panel_cfg *mi_cfg = NULL;
	struct sprd_panel *plat_panel = NULL;
	struct disp_feature_ctl *ctl_temp = NULL;
	struct dsi_context *ctx = &dsi->ctx;

	if (!ctx->enabled) {
		DISP_ERROR("dsi is not initialized\n");
		return -ENXIO;
	}

	if (!dsi || !ctl) {
		pr_err("NULL dsi or ctl\n");
		return 0;
	}


	ctl_temp = kmalloc(sizeof(struct disp_feature_ctl), GFP_KERNEL);
	if (!ctl_temp) {
		pr_err("%s %d disp_feature_ctl clt_temp kmalloc failed!", __func__, __LINE__);
		return -EFAULT;
	}
	memcpy(ctl_temp, ctl, sizeof(struct disp_feature_ctl));

	mi_cfg = &dsi->mi_cfg;

	plat_panel = container_of(dsi->panel, struct sprd_panel, base);

	if (!plat_panel) {
		pr_err("NULL panel\n");
		return 0;
	}

	mutex_lock(&plat_panel->lock);

	if (!plat_panel->enabled) {
		DISP_ERROR("Panel not initialized!\n");
		mutex_unlock(&plat_panel->lock);
		return 0;
	}

	switch (ctl_temp->feature_id) {
	case DISP_FEATURE_DIMMING:
		break;
	case DISP_FEATURE_HBM:
		break;
	case DISP_FEATURE_HBM_FOD:
		break;
#ifdef CONFIG_MI_DISP_LHBM
	case DISP_FEATURE_LOCAL_HBM:
		break;
#endif
	case DISP_FEATURE_BRIGHTNESS:
		break;
	case DISP_FEATURE_DOZE_BRIGHTNESS:
		break;
	case DISP_FEATURE_FOD_CALIBRATION_BRIGHTNESS:
		break;
	case DISP_FEATURE_FOD_CALIBRATION_HBM:
		break;
	case DISP_FEATURE_SENSOR_LUX:
		break;
	case DISP_FEATURE_LOW_BRIGHTNESS_FOD:
		break;
	case DISP_FEATURE_DC:
		break;
	case DISP_FEATURE_CRC:
		break;
	case DISP_FEATURE_FLAT_MODE:
	case DISP_FEATURE_GIR:
		break;
	case DISP_FEATURE_FP_STATUS:
		break;
	case DISP_FEATURE_LCD_HBM:
		break;
	case DISP_FEATURE_SPR_RENDER:
		break;
	case DISP_FEATURE_REPAINT_STATUS:
		break;
#if defined(CONFIG_VIDLE_ENABLE)
	case DISP_FEATURE_VIDLE:
		break;
#endif
	case DISP_FEATURE_BACKLIGHT:
		break;
	case DISP_FEATURE_CABC:
		switch (ctl_temp->feature_val) {
		case CABC_OFF:
			DISP_INFO("entry bkl cabc close \n");
			val = CMD_CODE_CABC_OFF;
			break;
		case CABC_UI_ON:
			DISP_INFO("entry bkl cabc1  UI\n");
			val = CMD_CODE_CABC_UI;
			break;
		case CABC_MOVIE_ON:
			DISP_INFO("entry bkl cabc2 MOVIE \n");
			val = CMD_CODE_CABC_MOV;
			break;
		case CABC_STILL_ON:
			DISP_INFO("entry bkl cabc3  STILL\n");
			val = CMD_CODE_CABC_STILL;
			break;
		}
		if(sprd_panel_send_cmds(plat_panel->slave, plat_panel->info.cmds[val], plat_panel->info.cmds_len[val])) {
			pr_err("set cabc mode %02x fail!\n", ctl_temp->feature_val);
			plat_panel->info.cabc_mode = CABC_OFF;
		} else {
			plat_panel->info.cabc_mode = ctl_temp->feature_val;
		}
		mi_cfg->feature_val[DISP_FEATURE_CABC] = ctl_temp->feature_val;
		break;
	default:
		DISP_ERROR("invalid feature argument: %d\n", ctl_temp->feature_id);
		break;
	}

	mutex_unlock(&plat_panel->lock);
	return rc;
}

ssize_t mi_dsi_panel_get_disp_param(struct sprd_dsi *dsi,
			char *buf, size_t size)
{
	struct mi_dsi_panel_cfg *mi_cfg;
	ssize_t count = 0;
	int i = 0;

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EAGAIN;
	}

	mi_cfg = &dsi->mi_cfg;

	count = snprintf(buf, size, "%s: feature value\n", "feature name[feature id]");

	for (i = DISP_FEATURE_DIMMING; i < DISP_FEATURE_MAX; i++) {
		count += snprintf(buf + count, size - count, "%s[%02d]: %d\n",
				     get_disp_feature_id_name(i), i, mi_cfg->feature_val[i]);
	}

	return count;
}

int mi_dsi_panel_set_fp_unlock_state(struct sprd_dsi *dsi,
			u32 fp_unlock_value)
{
	int rc = 0;

	pr_info("fp_unlock_value:%d \n", fp_unlock_value);
	if (!dsi) {
		pr_info("%s invalid params\n", __func__);
		return -EFAULT;
	}
/* TODO: Need to fill the real functions*/
	return rc;
}

int mi_dsi_panel_set_count_info(struct sprd_dsi *dsi, struct disp_count_info *count_info)
{
	int rc = 0;

	if (!dsi || !count_info) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}

	DISP_UTC_INFO("panel count info type: %s, value: %d\n",
		get_disp_count_info_type_name(count_info->count_info_type), count_info->count_info_val);

	switch (count_info->count_info_type) {
	case DISP_COUNT_INFO_POWERSTATUS:
		DISP_INFO("power get:%d\n", count_info->count_info_val);
		dsi->mi_cfg.count_info_val[DISP_COUNT_INFO_POWERSTATUS] = count_info->count_info_val;
		break;
	case DISP_COUNT_INFO_SYSTEM_BUILD_VERSION:
		DISP_INFO("system build version:%s\n", count_info->tx_ptr);
		break;
	case DISP_COUNT_INFO_FRAME_DROP_COUNT:
		DISP_INFO("frame drop count:%d\n", count_info->count_info_val);
		break;
	case DISP_COUNT_INFO_SWITCH_KERNEL_FUNCTION_TIMER:
		DISP_INFO("swith function timer:%d\n", count_info->count_info_val);
		break;
	default:
		break;
	}

	return rc;
}

void mi_disp_cfg_init(struct sprd_dsi *dsi)
{
	struct mi_dsi_panel_cfg *mi_cfg = NULL;

	if (!dsi) {
		pr_err("%s NULL dsi\n", __func__);
		return;
	}
	mutex_init(&dsi->dsi_lock);


	mi_cfg = &dsi->mi_cfg;

#if 0
	mi_cfg->feature_val[DISP_FEATURE_COLORMODE_NOTIFY] = 0;
	mi_cfg->feature_val[DISP_FEATURE_DOLBY_STATUS] = 0;

#ifdef CONFIG_MI_DISP_FOD_SYNC
	mi_cfg->bl_enable = true;
	mi_cfg->bl_wait_frame = false;
	mi_cfg->aod_wait_frame = true;
	init_completion(&dsi->bl_wait_completion);
	init_completion(&dsi->aod_wait_completion);
#endif
	mi_cfg->is_tddi_flag = false;
	mi_cfg->panel_dead_flag = false;
	mi_cfg->tddi_gesture_flag = false;

	ret = mi_dsi_panel_get_ic_type(dsi, &dsi->mi_cfg.is_tddi_flag);
	if (!ret) {
		DISP_INFO("mi_dsi_panel_get_ic_type:%d\n", dsi->mi_cfg.is_tddi_flag);
	} else {
		dsi->mi_cfg.is_tddi_flag = false;
		DISP_INFO("mi_dsi_panel_get_ic_type:%d\n", dsi->mi_cfg.is_tddi_flag);
	}
	mi_cfg->mi_display_gesture_cb = NULL;

	ret = mi_dsi_panel_get_max_brightness_clone(dsi, &dsi->mi_cfg.max_brightness_clone);
	if (!ret) {
		dsi->mi_cfg.thermal_max_brightness_clone = dsi->mi_cfg.max_brightness_clone;
		DISP_INFO("max brightness clone:%d\n", dsi->mi_cfg.max_brightness_clone);
	} else {
		dsi->mi_cfg.max_brightness_clone = DEFAULT_MAX_BRIGHTNESS_CLONE;
		dsi->mi_cfg.thermal_max_brightness_clone = DEFAULT_MAX_BRIGHTNESS_CLONE;
		DISP_INFO("default max brightness clone:%d\n", dsi->mi_cfg.max_brightness_clone);
	}
	dsi->mi_cfg.real_brightness_clone = -1;

	ret = mi_dsi_panel_get_factory_max_brightness(dsi, &dsi->mi_cfg.factory_max_brightness);
	if (!ret) {
		DISP_INFO("factory_max_brightness:%d\n", dsi->mi_cfg.factory_max_brightness);
	} else {
		dsi->mi_cfg.factory_max_brightness = 2047;
		DISP_INFO("default factory_max_brightness:%d\n", dsi->mi_cfg.factory_max_brightness);
	}
#endif

	return;
}

/* Add for MTK Platform */
// int mi_dsi_panel_set_repaint_status(struct mtk_drm_helper *helper_opt, int value)
// {
// 	int ret = 0;
// 	ret = mtk_drm_helper_set_opt_by_name(helper_opt, "MTK_DRM_OPT_IDLEMGR_BY_REPAINT", value);
// 	return ret;
// }

/* Add for unused function */
#if 0
void mi_dsi_panel_set_cur_color_mode(int curColorMode)
{
	sCurColorMode = curColorMode;
}

int mi_dsi_panel_get_cur_color_mode(void)
{
	return sCurColorMode;
}

void mi_dsi_panel_set_cur_dolby_status(int curDolbyStatus)
{
	sDolbyStatus = curDolbyStatus;
}

int mi_dsi_panel_get_cur_dolby_status(void)
{
	return sDolbyStatus;
}
void mi_dsi_panel_mi_cfg_state_update(struct sprd_dsi *dsi, int power_state)
{
	struct mi_dsi_panel_cfg *mi_cfg;

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return;
	}

	mi_cfg = &dsi->mi_cfg;

	DISP_INFO("power state:%d\n", power_state);
	switch (power_state) {
	case MI_DISP_POWER_OFF:
		mi_cfg->feature_val[DISP_FEATURE_DOZE_BRIGHTNESS] = DOZE_TO_NORMAL;
		mi_cfg->feature_val[DISP_FEATURE_HBM] = FEATURE_OFF;
		mi_cfg->feature_val[DISP_FEATURE_DC] = FEATURE_OFF;
		mi_cfg->feature_val[DISP_FEATURE_DIMMING] = FEATURE_OFF;
		break;
	case MI_DISP_POWER_ON:
	case MI_DISP_POWER_LP1:
	case MI_DISP_POWER_LP2:
	default:
		break;
	}

	return;
}
#endif

#ifdef CONFIG_MI_DISP_LHBM
bool is_aod_and_panel_initialized(struct sprd_dsi *dsi)
{
	if (!dsi) {
		pr_err("%s NULL dsi\n", __func__);
		return false;
	}

	if (dsi->output_en && dsi->doze_enabled)
		return true;
	return false;
}
#endif

/* Add for MTK Platform */
#if 0
static char string_to_hex(const char *str)
{
	char val_l = 0;
	char val_h = 0;

	if (str[0] >= '0' && str[0] <= '9')
		val_h = str[0] - '0';
	else if (str[0] <= 'f' && str[0] >= 'a')
		val_h = 10 + str[0] - 'a';
	else if (str[0] <= 'F' && str[0] >= 'A')
		val_h = 10 + str[0] - 'A';

	if (str[1] >= '0' && str[1] <= '9')
		val_l = str[1]-'0';
	else if (str[1] <= 'f' && str[1] >= 'a')
		val_l = 10 + str[1] - 'a';
	else if (str[1] <= 'F' && str[1] >= 'A')
		val_l = 10 + str[1] - 'A';

	return (val_h << 4) | val_l;
}

static int dsi_panel_get_lockdown_from_cmdline(unsigned char *plockdowninfo)
{
	int ret = -1;

	if (sscanf(lockdown_info, "0x%02hhx,0x%02hhx,0x%02hhx,0x%02hhx,0x%02hhx,0x%02hhx,0x%02hhx,0x%02hhx",
		&plockdowninfo[0], &plockdowninfo[1], &plockdowninfo[2], &plockdowninfo[3],
		&plockdowninfo[4], &plockdowninfo[5], &plockdowninfo[6], &plockdowninfo[7]) != 8) {
		pr_err("failed to parse lockdown info from cmdline !\n");
	} else {
		if(plockdowninfo[0] == 0 && plockdowninfo[1] == 0 &&
			plockdowninfo[2] == 0 && plockdowninfo[3] == 0 && plockdowninfo[4] == 0 &&
			plockdowninfo[5] == 0 && plockdowninfo[6] == 0 && plockdowninfo[7] == 0)
		{
			pr_err("No panel is Connected !\n");
			ret = -1;
		}
		pr_info("lockdown info from cmdline = 0x%02hhx,0x%02hhx,0x%02hhx,0x%02hhx,0x%02hhx,"
			"0x%02hhx,0x%02hhx,0x%02hhx",
			plockdowninfo[0], plockdowninfo[1], plockdowninfo[2], plockdowninfo[3],
			plockdowninfo[4], plockdowninfo[5], plockdowninfo[6], plockdowninfo[7]);
		if (plockdowninfo[1] == 0x42 || plockdowninfo[1] == 0x36) {
			ret = 0;
		} else {
			ret = -1;
		}
	}
	return ret;
}

static int string_merge_into_buf(const char *str, int len, char *buf)
{
	int buf_size = 0;
	int i = 0;
	const char *p = str;

	while (i < len) {
		if (((p[0] >= '0' && p[0] <= '9') ||
			(p[0] <= 'f' && p[0] >= 'a') ||
			(p[0] <= 'F' && p[0] >= 'A'))
			&& ((i + 1) < len)) {
			buf[buf_size] = string_to_hex(p);
			pr_debug("0x%02x ", buf[buf_size]);
			buf_size++;
			i += 2;
			p += 2;
		} else {
			i++;
			p++;
		}
	}
	return buf_size;
}

int mi_dsi_panel_get_factory_max_brightness(struct sprd_dsi *dsi,
			u32 *max_brightness_clone)
{
	struct mtk_ddp_comp *comp =  NULL;
	struct mtk_panel_ext *panel_ext = NULL;
	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}
	pr_info("%s +\n", __func__);
	comp = &dsi->ddp_comp;
	panel_ext = mtk_dsi_get_panel_ext(comp);
	if (!(panel_ext && panel_ext->funcs && panel_ext->funcs->get_panel_factory_max_brightness)) {
		pr_info("%s get_panel_max_brightness_clone func not defined", __func__);
		return -1;
	} else {
		return panel_ext->funcs->get_panel_factory_max_brightness(dsi->panel, max_brightness_clone);
	}
}
int mi_dsi_panel_get_ic_type(struct sprd_dsi *dsi,
			u32 *ic_type)
{
	struct mtk_ddp_comp *comp =  NULL;
	struct mtk_panel_ext *panel_ext = NULL;

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}

	pr_info("%s +\n", __func__);
	comp = &dsi->ddp_comp;
	panel_ext = mtk_dsi_get_panel_ext(comp);

	if (!(panel_ext && panel_ext->funcs && panel_ext->funcs->get_ic_type)) {
		pr_info("%s get_ic_type func not defined", __func__);
		return -1;
	} else {
		return panel_ext->funcs->get_ic_type(dsi->panel, ic_type);
	}
}

int mi_dsi_panel_get_max_brightness_clone(struct sprd_dsi *dsi,
			u32 *max_brightness_clone)
{
	struct mtk_ddp_comp *comp =  NULL;
	struct mtk_panel_ext *panel_ext = NULL;

	if (!dsi) {
		DISP_ERROR("invalid params\n");
		return -EINVAL;
	}

	pr_info("%s +\n", __func__);
	comp = &dsi->ddp_comp;
	panel_ext = mtk_dsi_get_panel_ext(comp);

	if (!(panel_ext && panel_ext->funcs && panel_ext->funcs->get_panel_max_brightness_clone)) {
		pr_info("%s get_panel_max_brightness_clone func not defined", __func__);
		return -1;
	} else {
		return panel_ext->funcs->get_panel_max_brightness_clone(dsi->panel, max_brightness_clone);
	}
}
#endif

module_param_string(panel_opt, lockdown_info, MAX_CMDLINE_PARAM_LEN, 0600);
MODULE_PARM_DESC(panel_opt, "mediatek_drm.panel_opt=<panel_opt> while <panel_opt> is 'panel_opt' ");
