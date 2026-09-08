/****************************************************************************************
 *
 * @File Name   : lct_tp_selftest.c
 * @Author      : wugang
 * @E-mail      : <wugang@longcheer.com>
 * @Create Time : 2025-03-05 17:34:43
 * @Description : Touchpad self-test module
 *
 ****************************************************************************************/

#include "lct_tp_core.h"

#ifdef LCT_TP_SELFTEST

#define TP_SELF_TEST_RETRY_COUNT        1
#define TP_SELF_TEST_PROC_FILE          "tp_selftest"

enum tp_test_result {
    TP_RESULT_UNKNOWN = 0,
    TP_RESULT_FAIL    = 1,
    TP_RESULT_PASS    = 2
};

enum tp_test_cmd {
    TP_CMD_LONGCHEER_MMI,
    TP_CMD_XIAOMI_I2C,
    TP_CMD_XIAOMI_OPEN,
    TP_CMD_XIAOMI_SHORT,
    TP_CMD_INVALID
};

struct tp_selftest_data {
    struct proc_dir_entry *proc_entry;
    tp_selftest_callback_t callback;
    enum tp_test_result result;
    enum tp_test_cmd current_cmd;
    bool is_testing;
};

static struct tp_selftest_data tp_test;

static enum tp_test_cmd parse_test_cmd(const char *cmd)
{
    if (strncmp(cmd, "mmi", 3) == 0)
        return TP_CMD_LONGCHEER_MMI;
    if (strncmp(cmd, "i2c", 3) == 0)
        return TP_CMD_XIAOMI_I2C;
    if (strncmp(cmd, "open", 4) == 0)
        return TP_CMD_XIAOMI_OPEN;
    if (strncmp(cmd, "short", 5) == 0)
        return TP_CMD_XIAOMI_SHORT;
    return TP_CMD_INVALID;
}

static int run_selftest(enum tp_test_cmd cmd)
{
    int retry;
    int result = TP_RESULT_UNKNOWN;

    if (!tp_test.callback) {
        TP_LOG_ERR("No test callback registered\n");
        return -ENODEV;
    }

    for (retry = 0; retry < TP_SELF_TEST_RETRY_COUNT; retry++) {
        int ret = tp_test.callback(cmd);

        switch (ret) {
        case TP_RESULT_PASS:
            result = TP_RESULT_PASS;
            goto exit;
        case TP_RESULT_FAIL:
            result = TP_RESULT_FAIL;
            break;
        default:
            result = TP_RESULT_UNKNOWN;
            break;
        }
    }

exit:
    TP_LOG_ERR("result = %d\n", result);
    return result;
}

static ssize_t tp_selftest_read(struct file *file, char __user *buf,
                               size_t size, loff_t *ppos)
{
    char response[16];
    ssize_t len;

    if (*ppos > 0)
        return 0;

    switch (tp_test.result) {
    case TP_RESULT_PASS:
        len = scnprintf(response, sizeof(response), "2\n");
        break;
    case TP_RESULT_FAIL:
        len = scnprintf(response, sizeof(response), "1\n");
        break;
    default:
        len = scnprintf(response, sizeof(response), "0\n");
        break;
    }

    if (copy_to_user(buf, response, len)) {
        return -EFAULT;
    }

    *ppos += len;
    return len;
}

static ssize_t tp_selftest_write(struct file *file, const char __user *buf,
                                size_t size, loff_t *ppos)
{
    char cmd_buf[16] = {0};
    enum tp_test_cmd cmd;

    if (copy_from_user(cmd_buf, buf, size))
        return -EFAULT;

    cmd = parse_test_cmd(cmd_buf);
    if (cmd == TP_CMD_INVALID) {
        TP_LOG_ERR("Invalid test command: %s\n", cmd_buf);
        return -EINVAL;
    }

    if (tp_test.is_testing) {
        return -EBUSY;
    }

    tp_test.is_testing = true;
    tp_test.current_cmd = cmd;
    tp_test.result = run_selftest(cmd);
    tp_test.is_testing = false;

    return size;
}

static const struct proc_ops tp_selftest_fops = {
    .proc_read  = tp_selftest_read,
    .proc_write = tp_selftest_write,
};

int init_lct_tp_selftest(tp_selftest_callback_t callback)
{
    int ret = 0;

    tp_test.callback = callback;
    tp_test.result = TP_RESULT_UNKNOWN;
    tp_test.is_testing = false;

    tp_test.proc_entry = proc_create(TP_SELF_TEST_PROC_FILE, 0666, NULL, &tp_selftest_fops);
    if (!tp_test.proc_entry) {
        TP_LOG_ERR("Failed to create /proc/%s\n", TP_SELF_TEST_PROC_FILE);
        ret = -ENOMEM;
        goto err_exit;
    }

    TP_LOG_INFO("Self-test module initialized\n");
    return 0;

err_exit:
    return ret;
}
EXPORT_SYMBOL(init_lct_tp_selftest);

void uninit_lct_tp_selftest(void)
{

    if (tp_test.proc_entry) {
        remove_proc_entry(TP_SELF_TEST_PROC_FILE, NULL);
        tp_test.proc_entry = NULL;
    }

    tp_test.callback = NULL;

    TP_LOG_INFO("Self-test module uninitialized\n");
}
EXPORT_SYMBOL(uninit_lct_tp_selftest);

#endif  /* LCT_TP_SELFTEST */
