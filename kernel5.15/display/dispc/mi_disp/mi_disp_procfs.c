// SPDX-License-Identifier: GPL-2.0-only
/*
 * Copyright (c) 2020, The Linux Foundation. All rights reserved.
 * Copyright (C) 2020 XiaoMi, Inc.
 */

#define pr_fmt(fmt)	"mi-disp-procfs:[%s:%d] " fmt, __func__, __LINE__
#include <linux/slab.h>
#include <linux/proc_fs.h>
#include <linux/seq_file.h>
#include <linux/uaccess.h>
#include <linux/kthread.h>
#include <linux/kobject.h>
#include <linux/version.h>

#include "mi_disp_print.h"
#include "mi_disp_core.h"
#include "mi_disp_feature.h"
#include "mi_dsi_panel.h"
#include "mi_dsi_display.h"
/* Add for MTK Platform */
// #include "mtk_dsi.h"

#define DSI_RW_PRIM_PROC_NAME "dsi_rw_prim"
#define DSI_RW_SEC_PROC_NAME  "dsi_rw_sec"
const char *mipi_rw_str[MI_DISP_MAX] = {
	[MI_DISP_PRIMARY] = "mipi_rw_prim",
	[MI_DISP_SECONDARY] = "mipi_rw_sec",
};

struct disp_procfs_t {
	struct proc_dir_entry *mipi_rw_proc[MI_DISP_MAX];
};

static struct disp_procfs_t disp_procfs;

static ssize_t mi_disp_procfs_mipi_rw_write(struct file *filp,
				const char __user *buf,
				size_t count, loff_t *ppos)
{
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 16, 0))
	struct disp_display *dd_ptr = pde_data(file_inode(filp));
#else
	struct disp_display *dd_ptr = PDE_DATA(file_inode(filp));
#endif
	char *input = NULL;
	int ret = 0;

	if (dd_ptr->intf_type != MI_INTF_DSI) {
		pr_err("unsupported display(%s intf)\n",
			get_disp_intf_type_name(dd_ptr->intf_type));
		return -EINVAL;
	}

	input = kmalloc(count, GFP_KERNEL);
	if (!input) {
		return -ENOMEM;
	}
	if (copy_from_user(input, buf, count)) {
		pr_err("copy from user failed\n");
		ret = -EFAULT;
		goto exit;
	}
	input[count-1] = '\0';
	DISP_DEBUG("copy_from_user input: %s\n", input);
	ret = mi_dsi_display_write_mipi_reg(dd_ptr->display, input);

exit:
	kfree(input);
	return ret ? ret : count;
}

static int mi_disp_procfs_mipi_rw_show(struct seq_file *m, void *v)
{
	struct disp_display *dd_ptr = (struct disp_display *)m->private;
	char rbuf[256] = {0};
	int ret = 0;

	if (dd_ptr->intf_type != MI_INTF_DSI) {
		pr_err("unsupported display(%s intf)\n",
			get_disp_intf_type_name(dd_ptr->intf_type));
		return -EINVAL;
	}

	ret = mi_dsi_display_read_mipi_reg(dd_ptr->display, rbuf);
	if (ret > 0) {
		seq_printf(m, "return value: ");
		seq_printf(m, "%s", rbuf);
		seq_printf(m,"\n");
		ret = 0;
	} else {
		seq_printf(m,"read failed!\n");
		ret = -EAGAIN;
	}

	return ret;
}

static int mi_disp_procfs_mipi_rw_open(struct inode *inode, struct file *file)
{
#if (LINUX_VERSION_CODE >= KERNEL_VERSION(5, 16, 0))
	return single_open(file, mi_disp_procfs_mipi_rw_show, pde_data(inode));
#else
	return single_open(file, mi_disp_procfs_mipi_rw_show, PDE_DATA(inode));
#endif
}


const struct proc_ops mipi_rw_proc_fops = {
	//.owner   = THIS_MODULE,
	.proc_open    = mi_disp_procfs_mipi_rw_open,
	.proc_write   = mi_disp_procfs_mipi_rw_write,
	//.proc_read    = seq_read,
	//.proc_lseek  = seq_lseek,
	//.proc_release = single_release,
};

static int mi_disp_procfs_mipi_rw_init(void *d_display, int disp_id)
{
	struct disp_display *dd_ptr = (struct disp_display *)d_display;
	struct disp_core *disp_core = mi_get_disp_core();
	int ret = 0;

	if (!dd_ptr || !disp_core) {
		pr_err("invalid disp_display or disp_core ptr\n");
		return -EINVAL;
	}
	pr_err("mi_disp Start real procfs mipi rw init, %s display(%s intf)\n", get_disp_id_name(disp_id), get_disp_intf_type_name(dd_ptr->intf_type)); //test log
	if (dd_ptr->intf_type != MI_INTF_DSI) {
		pr_err("unsupported %s display(%s intf)\n", get_disp_id_name(disp_id),
			get_disp_intf_type_name(dd_ptr->intf_type));
		return -EINVAL;
	}

	if (is_support_disp_id(disp_id)) {
		pr_err("procfs support the disp id\n");//test log
		disp_procfs.mipi_rw_proc[disp_id] = proc_create_data(mipi_rw_str[disp_id],
			S_IRUGO | S_IWUSR, disp_core->procfs_dir,
			&mipi_rw_proc_fops, d_display);
		if (!disp_procfs.mipi_rw_proc[disp_id]) {
			pr_err("create procfs entry failed for %s\n", mipi_rw_str[disp_id]);
			ret = -ENODEV;
		} else {
			DISP_INFO("create procfs %s success!\n", mipi_rw_str[disp_id]);
			ret = 0;
		}
	} else {
		pr_err("unknown display id\n");
		ret = -EINVAL;
	}

	return ret;
}

static int mi_disp_procfs_mipi_rw_deinit(void *d_display, int disp_id)
{
	struct disp_display *dd_ptr = (struct disp_display *)d_display;
	int ret = 0;

	if (!dd_ptr) {
		pr_err("invalid disp_display ptr\n");
		return -EINVAL;
	}

	if (dd_ptr->intf_type != MI_INTF_DSI) {
		pr_err("unsupported %s display(%s intf)\n", get_disp_id_name(disp_id),
			get_disp_intf_type_name(dd_ptr->intf_type));
		return -EINVAL;
	}

	if (is_support_disp_id(disp_id)) {
		if (disp_procfs.mipi_rw_proc[disp_id]) {
			proc_remove(disp_procfs.mipi_rw_proc[disp_id]);
			disp_procfs.mipi_rw_proc[disp_id] = NULL;
		}
		ret = 0;
	} else {
		pr_err("unknown display id\n");
		ret = -EINVAL;
	}

	return ret;
}


int mi_disp_procfs_init(void *d_display, int disp_id)
{
	int ret = 0;
	pr_err("mi_disp Start real procfs init\n"); //test log
	ret = mi_disp_procfs_mipi_rw_init(d_display, disp_id);

	return ret;
}

int mi_disp_procfs_deinit(void *d_display, int disp_id)
{
	int ret = 0;

	ret = mi_disp_procfs_mipi_rw_deinit(d_display, disp_id);

	return ret;
}
