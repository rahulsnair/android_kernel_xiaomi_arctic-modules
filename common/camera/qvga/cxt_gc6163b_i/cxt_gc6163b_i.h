#include "qvga_drv.h"

#define QVGA_DRV_NAME "cxt_gc6163b_i"

#define QVGA_AVDD_VOLTAGE_VAL       SPRD_QVGA_VDD_2800MV
//#define QVGA_DVDD_VOLTAGE_VAL       SPRD_QVGA_VDD_1200MV
#define QVGA_IOVDD_VOLTAGE_VAL      SPRD_QVGA_VDD_1800MV
#define QVGA_POWER_DOWN_PULSE_LEVEL 0
#define QVGA_RESET_PULSE_LEVEL      0
#define QVGA_MCLK 24

//i2c info
#define QVGA_I2C_SLAVE_ADDR 0x80
#define QVGA_I2C_BURST_MODE 4
#define QVGA_I2C_REG_BIT    SPRD_QVGA_I2C_VAL_8BIT|I2C_400K_FLAG_QVGA

//chip ID
#define QVGA_IC_PID_ADDR    0xf0
#define QVGA_IC_PID_VALUE   0xba
// #define QVGA_IC_VER_ADDR    0x3108
// #define QVGA_IC_VER_VALUE   0x6c

#define QVGA_IC_BV_ADDR     0x93
// #define BV_DATA_EN_REG         0xfe
// #define BV_DATA_EN_REG_VALUE   0x00

static int sprd_qvga_drv_ops_open(void *drvd);
static int sprd_qvga_drv_ops_close(void *drvd);
static int sprd_qvga_drv_ops_getbv(void *drvd, void* arg);
static int sprd_qvga_drv_identify(void *dev_info);
static int sprd_qvga_drv_power(void *dev_info, int power_state);
static int sprd_qvga_drv_ic_init(void *dev_info);

static const struct sprd_qvga_reg_tag read_bv_setting[] ={
		{0xfe, 0x00},
};

static const struct sprd_qvga_reg_tag hw_on_reset_setting[] ={
		{0xf1, 0x03},
		{0xfc, 0x12},
		{0xfe, 0x02},
		{0x01, 0x01},
};

static const struct sprd_qvga_reg_tag hw_off_reset_setting[] ={
		{0xf1, 0x00},
		{0xfc, 0x01},
		{0xfe, 0x02},
		{0x01, 0x00},
};

static const struct sprd_qvga_reg_tag gc6163b_init_setting[] = {
    /*2lan init setting
    clk_in = 24MHz
    mipi_clk =636MHz
    resolution =3264*2448
    fps = 30
    line_time = 1932/144000000  s
    min_line = 6
    ob_value = 64
    ob_value @ max_gain  =  64 @ 15.5
    bayer pattern=BGGR*/
    {0xfe, 0xa0},
    {0xfe, 0xa0},
    {0xfe, 0xa0},
    {0xf6, 0x00},
    {0xfa, 0x11},
    {0xfc, 0x12},
    {0xfe, 0x00},
    {0x03, 0x00},
    {0x04, 0xfa},
    {0x01, 0x41},
    {0x02, 0x12},
    {0x0f, 0x01},
    {0x0d, 0x30},
    {0x12, 0xc8},
    {0x14, 0x54},
    {0x15, 0x32},
    {0x16, 0x04},
    {0x17, 0x19},
    {0x1d, 0xb9},
    {0x1f, 0x15},
    {0x7a, 0x00},
    {0x7b, 0x14},
    {0x7d, 0x36},
    {0xfe, 0x10},
    {0x20, 0x7e},
    {0x22, 0x38},
    {0x24, 0x54},
    {0x26, 0x87},
    {0x2a, 0x2f},
    {0x37, 0x46},
    {0x3f, 0x18},
    {0x49, 0x40},
    {0x4a, 0x40},
    {0x4b, 0x40},
    {0x50, 0x3c},
    {0x52, 0x4f},
    {0x53, 0x81},
    {0x54, 0x43},
    {0x56, 0x78},
    {0x57, 0xaa},//20160901
    {0x58, 0xff},//20160901
    {0x5b, 0x60}, //dd&ee th
    {0x5c, 0x80}, //60/OT_th
    {0xab, 0x28},
    {0xac, 0xb5},
    {0x60, 0x45},
    {0x62, 0x68}, //20160901
    {0x63, 0x13}, //edge effect
    {0x64, 0x43},
    {0x65, 0x13}, //Y
    {0x66, 0x26},
    {0x67, 0x07},
    {0x68, 0xf5}, //Cb
    {0x69, 0xea},
    {0x6a, 0x21},
    {0x6b, 0x21}, //Cr
    {0x6c, 0xe4},
    {0x6d, 0xfb},
    {0x81, 0x30}, //cb
    {0x82, 0x30}, //cr
    {0x83, 0x4a}, //luma contrast
    {0x85, 0x06},  //luma offset
    {0x8d, 0x78}, //edge dec sa
    {0x8e, 0x25}, //autogray
    {0x90, 0x38},//20160901
    {0x92, 0x50}, //target
    {0x9d, 0x32},//STEP
    {0x9e, 0x61},//[7:4]margin  10fps
    {0x9f, 0xf4},
    {0xa3, 0x28}, //pregain
    {0xa4, 0x01},
    {0xb1, 0x1e}, //Y_to_C_diff
    {0xb3, 0x20}, //C_max
    {0xbd, 0x70}, //R_limit
    {0xbe, 0x58}, //G_limit
    {0xbf, 0xa0}, //B_limit
    {0x43, 0x80},
    {0xb0, 0xf2},
    {0xb5, 0x40},
    {0xb8, 0x05},
    {0xba, 0x60},
    {0xfe, 0x02},
    {0x01, 0x01}, //spi enable
    {0x02, 0x80},   //LSB & Falling edge sample; ddr disable
    {0x03, 0x20},	//1-wire
    {0x04, 0x20},   //[4] master_outformat
    {0x0a, 0x00},   //Data ID, 0x00-YUV422, 0x01-RGB565
    {0x13, 0x10},
    {0x24, 0x02}, //[1]sck_always [0]BT656
    {0x28, 0x03}, //clock_div_spi
    {0xfe, 0x00},
    {0xf1, 0x03}, //output enable
};

static struct sprd_qvga_reg_tab_tag init_reg_tab = {
	.qvga_reg_tab_ptr = (struct sprd_qvga_reg_tag *)gc6163b_init_setting,
	.reg_count = sizeof(gc6163b_init_setting)/sizeof(struct sprd_qvga_reg_tag),
};

static struct sprd_qvga_reg_tab_tag hw_on_reset_reg_tab = {
	.qvga_reg_tab_ptr = (struct sprd_qvga_reg_tag *)hw_on_reset_setting,
	.reg_count = sizeof(hw_on_reset_setting)/sizeof(struct sprd_qvga_reg_tag),
};

static struct sprd_qvga_reg_tab_tag hw_off_reset_reg_tab = {
	.qvga_reg_tab_ptr = (struct sprd_qvga_reg_tag *)hw_off_reset_setting,
	.reg_count = sizeof(hw_off_reset_setting)/sizeof(struct sprd_qvga_reg_tag),
};

static struct sprd_qvga_reg_tab_tag read_bv_reg_tab = {
	.qvga_reg_tab_ptr = (struct sprd_qvga_reg_tag *)read_bv_setting,
	.reg_count = sizeof(read_bv_setting)/sizeof(struct sprd_qvga_reg_tag),
};
