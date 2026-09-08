/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2020 Unisoc Inc.
 */

#include <linux/clk.h>
#include <linux/types.h>
#include <linux/regmap.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/err.h>
#include <linux/io.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <linux/init.h>
#include <linux/list.h>
#include <linux/of.h>
#include <linux/of_gpio.h>
#include <linux/of_device.h>
#include <linux/platform_device.h>
#include <linux/reset.h>
#include <asm/io.h>

/*****************************************************************************
 * Define
 *****************************************************************************/
#define LCM_I2C_ADDR 0x3E
#define LCM_I2C_BUSNUM  5
#define LCM_I2C_ID_NAME "SM5109"
#define QRD_LCD_VPOS_ADDRESS 0x00
#define QRD_LCD_VNEG_ADDRESS 0x01
#define QRD_LCD_OCP_ADDRESS 0x02
#define QRD_LCD_DIS_ADDRESS 0x03
#define OCP2131B_DEVICE_ID        0x04
#define AS9701_DEVICE_ID        0x02
#define APPS_BIT_TRUE                1
#define APPS_BIT_FALSE                0

enum IcType {
    OCP2131B = 0,
    AS9701,
    LPS62701,
};


// static struct mutex sm5109_mutex;
// static enum IcType device_id;

/*****************************************************************************
 * GLobal Variable
 *****************************************************************************/

static struct i2c_client *_lcm_i2c_client;
static int _lcm_i2c_probe(struct i2c_client *client,
        const struct i2c_device_id *id);
static int _lcm_i2c_remove(struct i2c_client *client);
void lcm_bias_set_avdd_n_avee(int level);
int bias_set_pin_state(bool enable);

/*****************************************************************************
 * Data Structure
 *****************************************************************************/
struct _lcm_i2c_dev {
        struct i2c_client *client;
};


static const struct i2c_device_id _lcm_i2c_id[] = {
        {LCM_I2C_ID_NAME, 0},
        {}
};


static const struct of_device_id of_pm5109_match[] = {
        { .compatible = "SM5109", },
        {},
};

static struct i2c_driver _lcm_i2c_driver = {
        .id_table = _lcm_i2c_id,
        .probe = _lcm_i2c_probe,
        .remove = _lcm_i2c_remove,
        /* .detect               = _lcm_i2c_detect, */
        .driver = {
                   .owner = THIS_MODULE,
                   .name = LCM_I2C_ID_NAME,
                   .of_match_table = of_pm5109_match,
        },

};

// static int sm5109_read_reg(struct i2c_client *client,
//         unsigned int reg, uint8_t *value)
// {
//         uint8_t buf[1];
//         int ret = 0;

//         if (!client) {
//                 pr_info ("%s: client is NULL\n", __func__);
//                 return -EINVAL;
//         }

//         if (!value)
//                 return -EINVAL;
//         buf[0] = reg;
//         ret = i2c_master_send(client, buf, 1);
//         if (ret > 0) {
//                 msleep_interruptible(1);
//                 ret = i2c_master_recv(client, buf, 1);
//                 if (ret > 0)
//                         *value = buf[0];
//         }
//         return ret;
// }

// static int bias_ic_id_read(struct i2c_client *client)
// {
//         uint8_t buf[1], id[1];
//         int ret= 0;

//         mutex_lock(&sm5109_mutex);
//         ret = sm5109_read_reg(client, QRD_LCD_VPOS_ADDRESS, buf);
//         if (ret < 0)
//                 pr_err("read device id failed\n");

//         pr_info("read id ret =%d, bias ic pos =0x%x\n", ret, buf[0]);
//         ret = sm5109_read_reg(client, OCP2131B_DEVICE_ID, id);
//         if (ret < 0) {
//                 pr_err("read ocp2131b device id failed\n");
//         } else {
//                 if (id[0] == 0x0D) {
//                         device_id = OCP2131B;
//                         pr_info("++++++current bias ic is ocp2131b\n");
//                         mutex_unlock(&sm5109_mutex);
//                         return ret;
//                 }
//         }

//         ret = sm5109_read_reg(client, AS9701_DEVICE_ID, id);
//         if (ret < 0) {
//                 pr_err("read AS9701 device id failed\n");
//         } else {
//                 if (id[0] == 0xF1) {
//                         device_id = AS9701;
//                         pr_info("++++++current bias ic is AS9701\n");
//                         mutex_unlock(&sm5109_mutex);
//                         return ret;
//                 }
//         }

//         device_id = LPS62701;
//         pr_info("++++++current bias ic is LPS62701\n");

//         mutex_unlock(&sm5109_mutex);
//         return ret;
// }

// static int bias_ic_apps_bit_read(struct i2c_client *client)
// {
//         int        ret = 0;
//         u8         val = 0;

//         if (unlikely(!client)) {
//                 pr_err("%ps: client(%p)", __builtin_return_address(0), client);
//                 return -EINVAL;
//         }

//         ret = sm5109_read_reg(client, 0x03, &val);
//         if (ret < 0)
//                 return ret;

//         if (0x40 == (val & 0x40))
//                 return APPS_BIT_TRUE;
//         else
//                 return APPS_BIT_FALSE;
// }

static int _lcm_i2c_write_bytes(unsigned char addr, unsigned char value)
{
        int ret = 0;
        struct i2c_client *client = _lcm_i2c_client;
        char write_data[2] = { 0 };

        if (client == NULL) {
                pr_debug("ERROR!! _lcm_i2c_client is null\n");
                return 0;
        }

        write_data[0] = addr;
        write_data[1] = value;
        ret = i2c_master_send(client, write_data, 2);
        if (ret < 0) {
                pr_info("[LCM][ERROR] i2c_master_send ret = %d", ret);
        }
        return ret;
}

static int _lcm_i2c_probe(struct i2c_client *client,
        const struct i2c_device_id *id)
{
        //int ret = 0;
        //int result = 0;

        pr_info("%s: enter, I2C address = 0x%x, flags = 0x%x\n", client->name, client->addr, client->flags);
        if (!client) {
                pr_err("client is NULL\n");
                return -EINVAL;
        }
        _lcm_i2c_client = client;
        // ret = bias_ic_id_read(client);
        // pr_info("ret_temp=%#x\n", ret);

        /* if (device_id == OCP2131B)
                result = _lcm_i2c_write_bytes (QRD_LCD_OCP_ADDRESS, 0x0A);
        pr_info("result_temp=%#x\n", result);*/

        /* Is the apps bit of bias correct in lk? */
        // if (!(APPS_BIT_TRUE == bias_ic_apps_bit_read(client)))
        //         pr_err("apps bit of bias_ic is error in lk");

        return 0;
}

static int _lcm_i2c_remove(struct i2c_client *client)
{
        _lcm_i2c_client = NULL;
        pr_debug("[LCM][I2C] _lcm_i2c_remove\n");
        i2c_unregister_device(client);
        return 0;
}

// void lcm_bias_set_control(int level)
// {
//         int control = 0x53;
//         int result;
//         struct i2c_client *client = _lcm_i2c_client;
//         /******************************/

//         switch (level) {
//         case 40:
//                 control = 0x03;
//                 break;
//         case 80:
//         default:
//                 control = 0x43;
//                 break;
//         }
//         result = _lcm_i2c_write_bytes (QRD_LCD_DIS_ADDRESS, control);
//         pr_info("result_temp=%#x\n", result);

//         /* Is the apps bit of bias correct in kernel? */
//         // if (!(APPS_BIT_TRUE == bias_ic_apps_bit_read(client)))
//         //         pr_err("apps bit of bias_ic is error in kernel");

//         return;
// }


int bias_set_pin_state(bool enable)
{
        struct pinctrl_state *pin_state;
        struct device *dev = &_lcm_i2c_client->dev;

        if (!dev->pins || !dev->pins->p)
                return -ENODEV;

        /* set i2c pinctrl sleep */
        pin_state = enable ? dev->pins->default_state : dev->pins->sleep_state;

        if (!IS_ERR_OR_NULL(pin_state)) {
                pinctrl_select_state(dev->pins->p, pin_state);
                pr_info("%s set pinctrl %s state\n", __func__, enable ? "default" : "sleep");
        } else {
                pr_err("%s pinctrl state is null\n", __func__);
        }

        return 0;
}
EXPORT_SYMBOL(bias_set_pin_state);

void lcm_bias_set_avdd_n_avee(int level)
{
        int avdd = 0x0f;
        int avee = 0x0f;
        int result;

        switch (level) {
        case 50:
                avdd = 0x0a;
                avee = 0x0a;
                break;
        case 58:
                avdd = 0x12;
                avee = 0x12;
                break;
        case 60:
                avdd = 0x14;
                avee = 0x14;
                break;
        case 55:
        default:
                avdd = 0x0f;
                avee = 0x0f;
                break;
        }

        result = _lcm_i2c_write_bytes (QRD_LCD_VPOS_ADDRESS, avdd);
        result = _lcm_i2c_write_bytes (QRD_LCD_VNEG_ADDRESS, avee);
        pr_info("set level = %d,result_temp=%#x\n", level, result);
        // if (!device_id)
        //         lcm_bias_set_control(80);

        return;
}
EXPORT_SYMBOL(lcm_bias_set_avdd_n_avee);
/*
 * module load/unload record keeping
 */
int lcm_bias_i2c_init(void)
{
        i2c_add_driver(&_lcm_i2c_driver);
        pr_debug("[LCM][I2C] _lcm_i2c_init success\n");

        return 0;
}
//EXPORT_SYMBOL(lcm_bias_i2c_init);

void lcm_bias_i2c_exit(void)
{
        pr_debug("[LCM][I2C] _lcm_i2c_exit\n");
        i2c_del_driver(&_lcm_i2c_driver);
}
//EXPORT_SYMBOL(lcm_bias_i2c_exit);

module_init(lcm_bias_i2c_init);
module_exit(lcm_bias_i2c_exit);

MODULE_AUTHOR("Lct123");
MODULE_DESCRIPTION("Unisoc LCM BIAS IC I2C Driver");
MODULE_LICENSE("GPL");