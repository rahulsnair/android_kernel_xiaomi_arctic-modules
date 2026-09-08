/****************************************************************************************
 *
 * @File Name   : lct_tp_info.c
 * @Author      : wanghan
 * @E-mail      : <wanghan@longcheer.com>
 * @Create Time : 2018-08-17 17:34:43
 * @Description : Display touchpad information.
 *
 ****************************************************************************************/

#include "lct_tp_core.h"

#define DEFAULT_UNKNOWN_STR    "Unknown touchpad"

#define TP_INFO_NAME "tp_info"
#define TP_LOCKDOWN_INFO_NAME "tp_lockdown_info"

#ifdef LCT_TP_INFO

void update_lct_tp_info(char *tp_info_buf)
{
    if (!is_tp_data_valid())
        return;

    if (NULL != tp_info_buf)
    {
        memset(g_tp->tp_info_buf, 0, sizeof(g_tp->tp_info_buf));
        strcpy(g_tp->tp_info_buf, tp_info_buf);
    }

    return;
}
EXPORT_SYMBOL(update_lct_tp_info);

static ssize_t lct_proc_tp_info_read(struct file *file, char __user *buf, size_t size, loff_t *ppos)
{
    int cnt = 0;
    char page[64];

    // TP_LOG_INFO("size = %lu, pos = %lld\n", size, *ppos);
    if (*ppos)
        return 0;

    cnt = sprintf(page, "%s", (strlen(g_tp->tp_info_buf) ? g_tp->tp_info_buf : DEFAULT_UNKNOWN_STR));

    cnt = simple_read_from_buffer(buf, size, ppos, page, cnt);
    if (*ppos != cnt)
        *ppos = cnt;
    TP_LOG_INFO("page=%s", page);

    return cnt;
}

static const struct proc_ops lct_proc_tp_info_fops = {
    .proc_read = lct_proc_tp_info_read,
};

int init_lct_tp_info(char *tp_info_buf)
{
    TP_LOG_INFO("Initializing /proc/%s\n", TP_INFO_NAME);

    if (!is_tp_data_valid())
        return -ENODEV;

    g_tp->proc_entry_info = proc_create_data(TP_INFO_NAME, 0444, NULL, &lct_proc_tp_info_fops, NULL);
    if (IS_ERR_OR_NULL(g_tp->proc_entry_info))
    {
        TP_LOG_ERR("add /proc/%s error\n", TP_INFO_NAME);
        goto err_tp_info;
    }

    if (NULL != tp_info_buf)
        strcpy(g_tp->tp_info_buf, tp_info_buf);

    TP_LOG_INFO("%s initialized\n", TP_INFO_NAME);
    return 0;

err_tp_info:
    return -1;
}
EXPORT_SYMBOL(init_lct_tp_info);


void uninit_lct_tp_info(void)
{
    TP_LOG_INFO("uninit /proc/%s ...\n", TP_INFO_NAME);

    if (!is_tp_data_valid())
        return;

    if (g_tp->proc_entry_info)
    {
        remove_proc_entry(TP_INFO_NAME, NULL);
        g_tp->proc_entry_info = NULL;
        TP_LOG_INFO("remove /proc/%s\n", TP_INFO_NAME);
    }

    TP_LOG_INFO("done\n");
}
EXPORT_SYMBOL(uninit_lct_tp_info);

#endif   /* LCT_TP_INFO */

#ifdef LCT_TP_LOCKDOWN

void update_lct_tp_lockdown_info(char *tp_lockdown_info_buf)
{
    if (!is_tp_data_valid())
        return;

    if (NULL != tp_lockdown_info_buf)
    {
        memset(g_tp->tp_lockdown_info_buf, 0, sizeof(g_tp->tp_lockdown_info_buf));
        strcpy(g_tp->tp_lockdown_info_buf, tp_lockdown_info_buf);
    }
    return;
}
EXPORT_SYMBOL(update_lct_tp_lockdown_info);

static ssize_t lct_proc_tp_lockdown_info_read(struct file *file, char __user *buf, size_t size, loff_t *ppos)
{
    int cnt = 0;
    char page[64];

    if (*ppos)
        return 0;

    cnt = sprintf(page, "%s", (strlen(g_tp->tp_lockdown_info_buf) ? g_tp->tp_lockdown_info_buf : DEFAULT_UNKNOWN_STR));

    cnt = simple_read_from_buffer(buf, size, ppos, page, cnt);
    if (*ppos != cnt)
        *ppos = cnt;
    TP_LOG_INFO("page=%s", page);

    return cnt;
}

static const struct proc_ops lct_proc_tp_lockdown_info_fops = {
    .proc_read = lct_proc_tp_lockdown_info_read,
};

int init_lct_tp_lockdown_info(void)
{
    TP_LOG_INFO("init /proc/%s ...\n", TP_LOCKDOWN_INFO_NAME);

    if (!is_tp_data_valid())
        return -ENODEV;

    g_tp->proc_entry_lockdown_info = proc_create_data(TP_LOCKDOWN_INFO_NAME, 0444, NULL, &lct_proc_tp_lockdown_info_fops, NULL);
    if (IS_ERR_OR_NULL(g_tp->proc_entry_lockdown_info))
    {
        TP_LOG_ERR("add /proc/%s error\n", TP_LOCKDOWN_INFO_NAME);
        goto err_tp_lockdown;
    }

    TP_LOG_INFO("done\n");

    return 0;

err_tp_lockdown:
    return -1;
}
EXPORT_SYMBOL(init_lct_tp_lockdown_info);

void uninit_lct_tp_lockdown_info(void)
{
    TP_LOG_INFO("uninit /proc/%s ...\n", TP_LOCKDOWN_INFO_NAME);

    if (!is_tp_data_valid())
        return;

    if (g_tp->proc_entry_lockdown_info)
    {
        remove_proc_entry(TP_LOCKDOWN_INFO_NAME, NULL);
        g_tp->proc_entry_lockdown_info = NULL;
        TP_LOG_INFO("remove /proc/%s\n", TP_LOCKDOWN_INFO_NAME);
    }

    TP_LOG_INFO("done\n");
}
EXPORT_SYMBOL(uninit_lct_tp_lockdown_info);

#endif    /* LCT_TP_LOCKDOWN */
