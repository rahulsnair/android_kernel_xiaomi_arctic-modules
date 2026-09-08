/*
 * @file   silead_fp_sprd.c
 * @brief  Contains silead_fp device implements for Spreadtrum platform.
 *
 *
 * Copyright 2016-2021 Gigadevice/Silead Inc.
 *
 * The code contained herein is licensed under the GNU General Public
 * License. You may obtain a copy of the GNU General Public License
 * Version 2 or later at the following locations:
 *
 * http://www.opensource.org/licenses/gpl-license.html
 * http://www.gnu.org/copyleft/gpl.html
 *
 * ------------------- Revision History ------------------------------
 * <author>    <date>   <version>     <desc>
 * Bill Yu    2018/12/2   0.1.0      Init version
 * Taobb      2019/6/6    0.1.1      Expand feature interface, irq pin set to reset pin
 * Bill Yu    2020/12/16  0.1.2      Allow GPIO ID number to be zero
 *
 */

#ifdef BSP_SIL_PLAT_SPRD

#ifndef __SILEAD_FP_SPRD__
#define __SILEAD_FP_SPRD__

#include <linux/of_irq.h>

static irqreturn_t silfp_irq_handler(int irq, void *dev_id);
static void silfp_work_func(struct work_struct *work);
static int silfp_input_init(struct silfp_data *fp_dev);

/* -------------------------------------------------------------------- */
/*                            power supply                              */
/* -------------------------------------------------------------------- */
static void silfp_hw_poweron(struct silfp_data *fp_dev)
{
    int err = 0;
    //LOG_MSG_DEBUG(INFO_LOG, "[%s] enter.\n", __func__);

#ifdef BSP_SIL_POWER_SUPPLY_REGULATOR
    /* Power control by Regulators(LDO) */
    if ( fp_dev->avdd_ldo ) {
        err = regulator_set_voltage(fp_dev->avdd_ldo, AVDD_MIN, AVDD_MAX);	/*set 2.8v*/
        err = regulator_enable(fp_dev->avdd_ldo);	/*enable regulator*/
        //pmic_set_register_value(PMIC_RG_VCAMA_CAL,0x0A);
    }
    if ( fp_dev->vddio_ldo ) {
        err = regulator_set_voltage(fp_dev->vddio_ldo, VDDIO_MIN, VDDIO_MAX);	/*set 1.8v*/
        err = regulator_enable(fp_dev->vddio_ldo);	/*enable regulator*/
        //pmic_set_register_value(PMIC_RG_VCAMA_CAL,0x0A);
    }
#endif /* BSP_SIL_POWER_SUPPLY_REGULATOR */

#ifdef BSP_SIL_POWER_SUPPLY_PINCTRL
    /* Power control by GPIOs */
    if ( fp_dev->pin.pins_avdd_h ) {
        err = pinctrl_select_state(fp_dev->pin.pinctrl, fp_dev->pin.pins_avdd_h);
    }
    if ( fp_dev->pin.pins_vddio_h ) {
        err = pinctrl_select_state(fp_dev->pin.pinctrl, fp_dev->pin.pins_vddio_h);
    }
#endif /* BSP_SIL_POWER_SUPPLY_PINCTRL */

#ifdef BSP_SIL_POWER_SUPPLY_GPIO
    if ( fp_dev->avdd_port >= 0 ) {
        err = gpio_direction_output(fp_dev->avdd_port, 1);
    }
    if ( fp_dev->vddio_port >= 0 ) {
        err = gpio_direction_output(fp_dev->vddio_port, 1);
    }
#endif /* BSP_SIL_POWER_SUPPLY_GPIO */
    fp_dev->power_is_off = 0;
    LOG_MSG_DEBUG(INFO_LOG, "%s: power supply ret:%d \n", __func__, err);
}

static void silfp_hw_poweroff(struct silfp_data *fp_dev)
{
    LOG_MSG_DEBUG(INFO_LOG, "[%s] enter.\n", __func__);
#ifdef BSP_SIL_POWER_SUPPLY_REGULATOR
    /* Power control by Regulators(LDO) */
    if ( fp_dev->avdd_ldo && (regulator_is_enabled(fp_dev->avdd_ldo) > 0)) {
        regulator_disable(fp_dev->avdd_ldo);    /*disable regulator*/
    }
    if ( fp_dev->vddio_ldo && (regulator_is_enabled(fp_dev->vddio_ldo) > 0)) {
        regulator_disable(fp_dev->vddio_ldo);   /*disable regulator*/
    }
#endif /* BSP_SIL_POWER_SUPPLY_REGULATOR */

#ifdef BSP_SIL_POWER_SUPPLY_PINCTRL
    /* Power control by GPIOs */
    //fp_dev->pin.pins_avdd_h = NULL;
    //fp_dev->pin.pins_vddio_h = NULL;
#endif /* BSP_SIL_POWER_SUPPLY_PINCTRL */

#ifdef BSP_SIL_POWER_SUPPLY_GPIO
    if ( fp_dev->avdd_port >= 0 ) {
        gpio_direction_output(fp_dev->avdd_port, 0);
    }
    if ( fp_dev->vddio_port >= 0 ) {
        gpio_direction_output(fp_dev->vddio_port, 0);
    }
#endif /* BSP_SIL_POWER_SUPPLY_GPIO */
    fp_dev->power_is_off = 1;
}

static void silfp_power_deinit(struct silfp_data *fp_dev)
{
    LOG_MSG_DEBUG(INFO_LOG, "[%s] enter.\n", __func__);
#ifdef BSP_SIL_POWER_SUPPLY_REGULATOR
    /* Power control by Regulators(LDO) */
    if ( fp_dev->avdd_ldo ) {
        regulator_disable(fp_dev->avdd_ldo);	/*disable regulator*/
        regulator_put(fp_dev->avdd_ldo);
        fp_dev->avdd_ldo = NULL;
    }
    if ( fp_dev->vddio_ldo ) {
        regulator_disable(fp_dev->vddio_ldo);	/*disable regulator*/
        regulator_put(fp_dev->vddio_ldo);
        fp_dev->vddio_ldo = NULL;
    }
#endif /* BSP_SIL_POWER_SUPPLY_REGULATOR */

#ifdef BSP_SIL_POWER_SUPPLY_PINCTRL
    /* Power control by GPIOs */
    fp_dev->pin.pins_avdd_h = NULL;
    fp_dev->pin.pins_vddio_h = NULL;
#endif /* BSP_SIL_POWER_SUPPLY_PINCTRL */

#ifdef BSP_SIL_POWER_SUPPLY_GPIO
    if ( fp_dev->avdd_port >= 0 ) {
        gpio_direction_output(fp_dev->avdd_port, 0);
        gpio_free(fp_dev->avdd_port);
        fp_dev->avdd_port = -1;
    }
    if ( fp_dev->vddio_port >= 0 ) {
        gpio_direction_output(fp_dev->vddio_port, 0);
        gpio_free(fp_dev->vddio_port);
        fp_dev->vddio_port = -1;
    }
#endif /* BSP_SIL_POWER_SUPPLY_GPIO */
}

/* -------------------------------------------------------------------- */
/*                            hardware reset                            */
/* -------------------------------------------------------------------- */
static void silfp_hw_reset(struct silfp_data *fp_dev, u8 delay)
{
    LOG_MSG_DEBUG(INFO_LOG, "[%s] enter, port=%d\n", __func__, fp_dev->rst_port);

    if ( fp_dev->rst_port >= 0 ) {
        gpio_direction_output(fp_dev->rst_port, 0);
        if (fp_dev->irq_no_use && fp_dev->int_port >= 0) {
            gpio_direction_output(fp_dev->int_port, 1);
        }
        mdelay((delay?delay:5)*RESET_TIME_MULTIPLE);
        gpio_direction_output(fp_dev->rst_port, 1);
        if (fp_dev->irq_no_use && fp_dev->int_port >= 0) {
            gpio_direction_output(fp_dev->int_port, 0);
        }

        mdelay((delay?delay:3)*RESET_TIME_MULTIPLE);
    }
}

/* -------------------------------------------------------------------- */
/*                            power  down                               */
/* -------------------------------------------------------------------- */
static void silfp_pwdn(struct silfp_data *fp_dev, u8 flag_avdd)
{
    LOG_MSG_DEBUG(INFO_LOG, "[%s] enter, port=%d\n", __func__, fp_dev->rst_port);

    if (SIFP_PWDN_FLASH == flag_avdd) {
        silfp_hw_poweroff(fp_dev);
        msleep(200*RESET_TIME_MULTIPLE);
        silfp_hw_poweron(fp_dev);
    }

    if ( fp_dev->rst_port >= 0 ) {
        gpio_direction_output(fp_dev->rst_port, 0);
        if (fp_dev->irq_no_use && fp_dev->int_port >= 0) {
            gpio_direction_output(fp_dev->int_port, 1);
        }
    }

    if (SIFP_PWDN_POWEROFF == flag_avdd) {
        silfp_hw_poweroff(fp_dev);
    }
}

/* -------------------------------------------------------------------- */
/*                         init/deinit functions                        */
/* -------------------------------------------------------------------- */
static int silfp_parse_dts(struct silfp_data* fp_dev)
{
    int ret;

    /* Get power settings */
#ifdef BSP_SIL_POWER_SUPPLY_PINCTRL
    fp_dev->pin.pins_avdd_h = pinctrl_lookup_state(fp_dev->pin.pinctrl, "avdd-enable");
    if (IS_ERR_OR_NULL(fp_dev->pin.pins_avdd_h)) {
        fp_dev->pin.pins_avdd_h = NULL;
        LOG_MSG_DEBUG(ERR_LOG, "%s can't find silfp avdd-enable\n", __func__);
        // Ignore error
    }

    fp_dev->pin.pins_vddio_h = pinctrl_lookup_state(fp_dev->pin.pinctrl, "vddio-enable");
    if (IS_ERR_OR_NULL(fp_dev->pin.pins_vddio_h)) {
        fp_dev->pin.pins_vddio_h = NULL;
        LOG_MSG_DEBUG(ERR_LOG, "%s can't find silfp vddio-enable\n", __func__);
        // Ignore error
    }
#endif /* BSP_SIL_POWER_SUPPLY_PINCTRL */

#ifdef BSP_SIL_POWER_SUPPLY_REGULATOR
    // Todo: use correct settings.
    fp_dev->avdd_ldo = regulator_get(&fp_dev->spi->dev, "avdd");
    fp_dev->vddio_ldo= regulator_get(&fp_dev->spi->dev, "vddio");
#endif /* BSP_SIL_POWER_SUPPLY_REGULATOR */

    /* Get the SPI Max speed */
    ret = of_property_read_u32(fp_dev->spi->dev.of_node,"spi-max-frequency", &fp_dev->pin.max_speed_hz);
    if (ret) {
        fp_dev->pin.max_speed_hz = 0;
        LOG_MSG_DEBUG(ERR_LOG, "Error getting spi max speed\n");
    }

    /* Get the QUP ID (#1-12) */
    ret = of_property_read_u32(fp_dev->spi->dev.of_node,"sprd,spi-id", &fp_dev->pin.qup_id);
    if (ret) {
        fp_dev->pin.spi_id = 0;
        LOG_MSG_DEBUG(ERR_LOG, "Error getting qup_id\n");
    }

    LOG_MSG_DEBUG(INFO_LOG, "[%s] done (%d).\n",__func__,ret);
    return ret;
}


static int silfp_set_spi(struct silfp_data *fp_dev, bool enable)
{
    int ret = -ENOENT;
    LOG_MSG_DEBUG(ERR_LOG, "%s: sprd no needed!\n", __func__);
    return ret;
}

static int silfp_irq_to_reset_init(struct silfp_data *fp_dev)
{
    int ret = 0;

    silfp_irq_disable(fp_dev);
    free_irq(fp_dev->irq, fp_dev);

    if (fp_dev->int_port >= 0) {
        gpio_free(fp_dev->int_port);
        ret = gpio_request(fp_dev->int_port, "SILFP_IRQ_TO_RST_PIN");
        if (ret < 0) {
            LOG_MSG_DEBUG(ERR_LOG, "[%s] Failed to request GPIO=%d, ret=%d",__func__,(s32)fp_dev->int_port, ret);
            return -ENODEV;
        } else {
            gpio_direction_output(fp_dev->int_port, 0);
        }
    }

    fp_dev->irq_no_use = 1;

    return ret;
}

static int silfp_set_feature(struct silfp_data *fp_dev, u8 feature)
{
    int ret = 0;

    switch (feature) {
    case FEATURE_FLASH_CS:
        LOG_MSG_DEBUG(INFO_LOG, "%s set feature flash cs\n", __func__);
        ret = silfp_irq_to_reset_init(fp_dev);
        break;

    default:
        break;
    }
    return ret;
}

static int silfp_resource_init(struct silfp_data *fp_dev, struct fp_dev_init_t *dev_info)
{
    int ret = 0;
    int irq_gpio, rst_gpio;
    mutex_lock(&fp_dev->init_lock);
    if (atomic_read(&fp_dev->init)) {
        atomic_inc(&fp_dev->init);
        mutex_unlock(&fp_dev->init_lock);
        LOG_MSG_DEBUG(DBG_LOG, "%s: already inited (%d)\n", __func__, atomic_read(&fp_dev->init));
        return 0;
    }
    silfp_parse_dts(fp_dev);
#ifdef BSP_SIL_POWER_SUPPLY_GPIO
    fp_dev->avdd_port = of_get_named_gpio(fp_dev->spi->dev.of_node, "avdd-gpios", 0);
    if (fp_dev->avdd_port >= 0) {
        ret = gpio_request(fp_dev->avdd_port, "SILFP_AVDD_PIN");
        if (ret) {
            LOG_MSG_DEBUG(ERR_LOG, "%s: avdd gpio_request fail %d\n", __func__, ret);
            goto err_out;
        }
        fp_dev->have_avdd_gpio = true;
        gpio_direction_output(fp_dev->avdd_port, 1);
    }
    fp_dev->vddio_port = of_get_named_gpio(fp_dev->spi->dev.of_node, "vddio-gpios", 0);
    if (fp_dev->vddio_port >= 0) {
        ret = gpio_request(fp_dev->vddio_port, "SILFP_VDDIO_PIN");
        if (ret) {
            LOG_MSG_DEBUG(ERR_LOG, "%s: vddio gpio_request fail %d\n", __func__, ret);
            goto err_out;
        }
        fp_dev->have_vddio_gpio = true;
        gpio_direction_output(fp_dev->vddio_port, 1);
    }
#endif
    irq_gpio = of_get_named_gpio(fp_dev->spi->dev.of_node, "fpirq-gpio", 0);
    if (irq_gpio < 0) {
        if (irq_gpio == -EPROBE_DEFER) { ret = irq_gpio; }
        else ret = -EINVAL;
        LOG_MSG_DEBUG(ERR_LOG, "%s: invalid fpirq-gpio (%d)\n", __func__, irq_gpio);
        goto err_out;
    }
    ret = gpio_request(irq_gpio, "SILFP_INT_IRQ");
    if (ret) {
        if (ret == -EPROBE_DEFER) { goto err_out; }
        LOG_MSG_DEBUG(ERR_LOG, "%s: request irq gpio fail %d\n", __func__, ret);
        goto err_out;
    }
    fp_dev->have_int_gpio = true;
    fp_dev->int_port = irq_gpio;
    gpio_direction_input(fp_dev->int_port);
    rst_gpio = of_get_named_gpio(fp_dev->spi->dev.of_node, "fprst-gpio", 0);
    if (rst_gpio >= 0) {
        ret = gpio_request(rst_gpio, "SILFP_RST_PIN");
        if (ret) {
            LOG_MSG_DEBUG(ERR_LOG, "%s: request rst gpio fail %d\n", __func__, ret);
            goto err_out;
        }
        fp_dev->have_rst_gpio = true;
        fp_dev->rst_port = rst_gpio;
    } else {
        fp_dev->rst_port = -1;
    }
    fp_dev->irq = gpio_to_irq(fp_dev->int_port);
    if (fp_dev->irq < 0) {
        ret = fp_dev->irq;
        LOG_MSG_DEBUG(ERR_LOG, "%s: gpio_to_irq fail %d\n", __func__, ret);
        goto err_out;
    }
    ret = request_irq(fp_dev->irq, silfp_irq_handler,
                      IRQ_TYPE_EDGE_RISING, "silfp", fp_dev);
    if (ret) {
        LOG_MSG_DEBUG(ERR_LOG, "%s: request_irq fail %d\n", __func__, ret);
        goto err_out;
    }
    fp_dev->have_irq = true;
    fp_dev->irq_is_disable = 0;
    enable_irq_wake(fp_dev->irq);
    silfp_irq_disable(fp_dev);
    /* Power sequence */
    silfp_hw_poweron(fp_dev);
    if (fp_dev->have_rst_gpio) {
        gpio_direction_output(fp_dev->rst_port, 0);
        mdelay(10);
        gpio_direction_output(fp_dev->rst_port, 1);
    }
    if (silfp_input_init(fp_dev)) {
        ret = -EINVAL;
        LOG_MSG_DEBUG(ERR_LOG, "%s: input init fail\n", __func__);
        goto err_out;
    }
    atomic_set(&fp_dev->init, 1);
    fp_dev->irq_no_use = 0;
    if (dev_info) {
        dev_info->reserve = PKG_SIZE << 12;
        if (fp_dev->pin.max_speed_hz)
            dev_info->speed = fp_dev->pin.max_speed_hz;
        if (fp_dev->pin.spi_id && fp_dev->pin.spi_id <= 32) {
            dev_info->dev_id = fp_dev->pin.spi_id;
            strncpy(dev_info->ta, TANAME, sizeof(dev_info->ta));
        }
    }
    mutex_unlock(&fp_dev->init_lock);
    return 0;
err_out:
    /* conditional cleanup */
    if (fp_dev->have_irq) {
        free_irq(fp_dev->irq, fp_dev);
        fp_dev->have_irq = false;
    }
    if (fp_dev->have_int_gpio) {
        gpio_free(fp_dev->int_port);
        fp_dev->int_port = -1;
        fp_dev->have_int_gpio = false;
    }
    if (fp_dev->have_rst_gpio) {
        gpio_free(fp_dev->rst_port);
        fp_dev->rst_port = -1;
        fp_dev->have_rst_gpio = false;
    }
#ifdef BSP_SIL_POWER_SUPPLY_GPIO
    if (fp_dev->have_vddio_gpio) {
        gpio_direction_output(fp_dev->vddio_port, 0);
        gpio_free(fp_dev->vddio_port);
        fp_dev->have_vddio_gpio = false;
        fp_dev->vddio_port = -1;
    }
    if (fp_dev->have_avdd_gpio) {
        gpio_direction_output(fp_dev->avdd_port, 0);
        gpio_free(fp_dev->avdd_port);
        fp_dev->have_avdd_gpio = false;
        fp_dev->avdd_port = -1;
    }
#endif
    atomic_set(&fp_dev->init, 0);
    mutex_unlock(&fp_dev->init_lock);
    return ret;
}

#endif /* __SILEAD_FP_SPRD__ */

#endif /* BSP_SIL_PLAT_SPRD */

/* End of file spilead_fp_sprd.c */
