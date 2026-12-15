// SPDX-License-Identifier: GPL-2.0
/*
 * Sitronix ST7123 TDDI touch controller, MediaTek TPD driver (LibreHU).
 *
 * Written for LibreHU from two sources, no code copied from either:
 *  - the ST7123 I2C protocol published by Espressif, component espp/st7123touch (MIT licence):
 *    https://github.com/esp-cpp/espp/tree/main/components/st7123touch
 *  - the behaviour of the Sitronix driver of the stock Jancar UJC201 kernel (4.9.117+ #72), read from its
 *    disassembly: I2C address and chip id, length and checksum of the report, reset timings, power down bit,
 *    interrupt trigger.
 *
 * Touch reporting only (multi-touch protocol B). The stock driver also does firmware update, factory tests,
 * proximity, gestures and /proc nodes: not needed to use the screen, left out.
 *
 * Protocol (16-bit register addresses, most significant byte first, I2C address 0x55):
 *   0x0000  firmware version              0x0002  device control, bit 1 = power down
 *   0x0005  resolution, 4 bytes: x = (b0 & 0x3f) << 8 | b1, y = (b2 & 0x3f) << 8 | b3
 *   0x0009  maximum number of touches     0x00f0  misc info, bit 4 = the report carries a checksum
 *   0x00f4  chip id (0x85)
 *   0x0010  report, read in one go at each interrupt: 4-byte header, then one 7-byte record per touch
 *           (from 0x0014), then one checksum byte. Header byte 0: bit 7 = the chip asks for a reset,
 *           bit 3 = coordinates present. Record: byte 0 bit 7 = finger down, x = (b0 & 0x3f) << 8 | b1,
 *           y = (b2 & 0x3f) << 8 | b3. Reading through the last record releases the interrupt line.
 *
 * Coordinates are scaled from the chip resolution to the panel resolution (TPD_RES_X / TPD_RES_Y). The module
 * parameters swap_xy, invert_x and invert_y (command line st7123_tpd.<name>=1, or
 * /sys/module/st7123_tpd/parameters/<name> at run time) fix a panel mounted another way.
 *
 * Linked after the other TPD drivers (Makefile): the MediaTek TPD core tries it only when none of them found
 * its panel, so a unit with another controller never runs this code.
 */

#include <linux/bitops.h>
#include <linux/delay.h>
#include <linux/gpio.h>
#include <linux/i2c.h>
#include <linux/input.h>
#include <linux/input/mt.h>
#include <linux/interrupt.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_irq.h>
#include <linux/slab.h>

#include "tpd.h"

#define ST7123_NAME		"st7123"

#define ST7123_I2C_ADDR		0x55
#define ST7123_I2C_TRIES	2

#define ST7123_REG_FW_VERSION	0x0000
#define ST7123_REG_DEV_CTRL	0x0002
#define ST7123_DEV_CTRL_PWR_DOWN	BIT(1)
#define ST7123_REG_RESOLUTION	0x0005
#define ST7123_REG_MAX_TOUCHES	0x0009
#define ST7123_REG_REPORT	0x0010
#define ST7123_REG_MISC_INFO	0x00f0
#define ST7123_MISC_CHECKSUM	BIT(4)
#define ST7123_REG_CHIP_ID	0x00f4
#define ST7123_CHIP_ID		0x85

#define ST7123_HDR_LEN		4
#define ST7123_HDR_RESET	BIT(7)
#define ST7123_HDR_COORD	BIT(3)
#define ST7123_REC_LEN		7
#define ST7123_REC_DOWN		BIT(7)
#define ST7123_MAX_TOUCHES	10
#define ST7123_CHECKSUM_SEED	0x5a

#define ST7123_REPORT_LEN(n)	(ST7123_HDR_LEN + (n) * ST7123_REC_LEN + 1)

static bool swap_xy;
module_param(swap_xy, bool, 0644);
MODULE_PARM_DESC(swap_xy, "exchange the X and Y axes of the controller (before scaling)");
static bool invert_x;
module_param(invert_x, bool, 0644);
MODULE_PARM_DESC(invert_x, "mirror the X axis (after scaling)");
static bool invert_y;
module_param(invert_y, bool, 0644);
MODULE_PARM_DESC(invert_y, "mirror the Y axis (after scaling)");

struct st7123 {
	struct i2c_client *client;
	struct mutex lock;		/* I2C access, suspended */
	struct mutex pm_lock;		/* suspend / resume, irq_on; never taken by the interrupt thread */
	unsigned int irq;
	bool irq_on;
	bool suspended;
	bool checksum;
	u8 max_touches;
	u16 res_x;			/* controller resolution, 0 when unknown */
	u16 res_y;
	u8 wbuf[3];			/* register address (+ one value): kmalloc memory, DMA-safe */
	u8 rbuf[ST7123_REPORT_LEN(ST7123_MAX_TOUCHES)];
};

static struct st7123 *st7123_ts;

static int st7123_read(struct st7123 *ts, u16 reg, u8 *data, u16 len)
{
	struct i2c_msg msgs[2] = {
		{ .addr = ts->client->addr, .flags = 0, .len = 2, .buf = ts->wbuf },
		{ .addr = ts->client->addr, .flags = I2C_M_RD, .len = len, .buf = data },
	};
	int i, ret = -EIO;

	for (i = 0; i < ST7123_I2C_TRIES; i++) {
		ts->wbuf[0] = reg >> 8;
		ts->wbuf[1] = reg & 0xff;
		ret = i2c_transfer(ts->client->adapter, msgs, ARRAY_SIZE(msgs));
		if (ret == ARRAY_SIZE(msgs))
			return 0;
		msleep(20);
	}
	return ret < 0 ? ret : -EIO;
}

static int st7123_write_u8(struct st7123 *ts, u16 reg, u8 val)
{
	struct i2c_msg msg = {
		.addr = ts->client->addr, .flags = 0, .len = 3, .buf = ts->wbuf,
	};
	int i, ret = -EIO;

	for (i = 0; i < ST7123_I2C_TRIES; i++) {
		ts->wbuf[0] = reg >> 8;
		ts->wbuf[1] = reg & 0xff;
		ts->wbuf[2] = val;
		ret = i2c_transfer(ts->client->adapter, &msg, 1);
		if (ret == 1)
			return 0;
		msleep(8);
	}
	return ret < 0 ? ret : -EIO;
}

static int st7123_read_u8(struct st7123 *ts, u16 reg, u8 *val)
{
	int ret = st7123_read(ts, reg, ts->rbuf, 1);

	if (!ret)
		*val = ts->rbuf[0];
	return ret;
}

/* Reset line of the TPD pinctrl (GTP_RST_PORT), timings of the stock driver. */
static void st7123_hw_reset(unsigned int low_ms, unsigned int high_ms)
{
	tpd_gpio_output(GTP_RST_PORT, 0);
	msleep(low_ms);
	tpd_gpio_output(GTP_RST_PORT, 1);
	msleep(high_ms);
}

static int st7123_power_down(struct st7123 *ts, bool down)
{
	u8 ctrl;
	int ret;

	ret = st7123_read_u8(ts, ST7123_REG_DEV_CTRL, &ctrl);
	if (ret)
		return ret;
	if (down)
		ctrl |= ST7123_DEV_CTRL_PWR_DOWN;
	else
		ctrl &= ~ST7123_DEV_CTRL_PWR_DOWN;
	return st7123_write_u8(ts, ST7123_REG_DEV_CTRL, ctrl);
}

/* Checksum of the stock driver: 16-bit sum seeded with 0x5a, low byte rotated left by one bit after each byte. */
static u16 st7123_sum(u16 sum, const u8 *p, unsigned int len)
{
	while (len--) {
		u16 v = sum + *p++;

		sum = (v & 0xff00) | ((v << 1) & 0xfe) | ((v >> 7) & 0x01);
	}
	return sum;
}

static bool st7123_checksum_ok(struct st7123 *ts)
{
	const u8 *buf = ts->rbuf;
	unsigned int recs = ts->max_touches * ST7123_REC_LEN;
	u16 sum = st7123_sum(ST7123_CHECKSUM_SEED, buf, ST7123_HDR_LEN);

	if (buf[0] & ST7123_HDR_COORD)
		sum = st7123_sum(sum, buf + ST7123_HDR_LEN, recs);
	return (sum & 0xff) == buf[ST7123_HDR_LEN + recs];
}

static unsigned int st7123_scale(unsigned int v, unsigned int from, unsigned long to)
{
	if (from > 1 && to > 1 && from != to)
		v = v * (unsigned int)(to - 1) / (from - 1);
	return min_t(unsigned int, v, to ? to - 1 : 0);
}

static void st7123_map(struct st7123 *ts, unsigned int *x, unsigned int *y)
{
	unsigned int rx = ts->res_x, ry = ts->res_y;

	if (swap_xy) {
		swap(*x, *y);
		swap(rx, ry);
	}
	*x = st7123_scale(*x, rx, TPD_RES_X);
	*y = st7123_scale(*y, ry, TPD_RES_Y);
	if (invert_x)
		*x = TPD_RES_X - 1 - *x;
	if (invert_y)
		*y = TPD_RES_Y - 1 - *y;
}

/* Lift every finger: the slots not reported in this frame are dropped (INPUT_MT_DROP_UNUSED). */
static void st7123_release_all(void)
{
	input_mt_sync_frame(tpd->dev);
	input_sync(tpd->dev);
}

static irqreturn_t st7123_irq_thread(int irq, void *data)
{
	struct st7123 *ts = data;
	struct input_dev *input = tpd->dev;
	unsigned int i, x, y;
	const u8 *rec;
	int ret;

	mutex_lock(&ts->lock);
	if (ts->suspended)
		goto out;

	ret = st7123_read(ts, ST7123_REG_REPORT, ts->rbuf, ST7123_REPORT_LEN(ts->max_touches));
	if (ret) {
		/*
		 * Edge interrupt: a report left unread keeps INT low and no new edge comes. A reset of the
		 * controller releases the line (the stock driver has a watchdog thread for the same case).
		 */
		dev_err_ratelimited(&ts->client->dev, "report read error %d, resetting the controller\n", ret);
		st7123_release_all();
		st7123_hw_reset(10, 100);
		goto out;
	}

	if (ts->rbuf[0] & ST7123_HDR_RESET) {
		dev_warn(&ts->client->dev, "controller asks for a reset\n");
		st7123_release_all();
		st7123_hw_reset(10, 100);
		goto out;
	}

	if (ts->checksum && !st7123_checksum_ok(ts)) {
		dev_warn_ratelimited(&ts->client->dev, "report checksum error, report dropped\n");
		goto out;
	}

	if (ts->rbuf[0] & ST7123_HDR_COORD) {
		for (i = 0; i < ts->max_touches; i++) {
			rec = ts->rbuf + ST7123_HDR_LEN + i * ST7123_REC_LEN;
			if (!(rec[0] & ST7123_REC_DOWN))
				continue;
			x = ((rec[0] & 0x3f) << 8) | rec[1];
			y = ((rec[2] & 0x3f) << 8) | rec[3];
			st7123_map(ts, &x, &y);
			input_mt_slot(input, i);
			input_mt_report_slot_state(input, MT_TOOL_FINGER, true);
			input_report_abs(input, ABS_MT_POSITION_X, x);
			input_report_abs(input, ABS_MT_POSITION_Y, y);
			input_report_abs(input, ABS_MT_TOUCH_MAJOR, 1);
			input_report_abs(input, ABS_MT_PRESSURE, 255);
		}
	}
	input_mt_sync_frame(input);
	input_sync(input);
out:
	mutex_unlock(&ts->lock);
	return IRQ_HANDLED;
}

static int st7123_read_info(struct st7123 *ts)
{
	u8 fw = 0, misc = 0, *b = ts->rbuf;
	int ret;

	ret = st7123_read_u8(ts, ST7123_REG_MAX_TOUCHES, &ts->max_touches);
	if (ret)
		return ret;
	if (!ts->max_touches || ts->max_touches > ST7123_MAX_TOUCHES) {
		dev_warn(&ts->client->dev, "max touches %u, using %u\n", ts->max_touches, ST7123_MAX_TOUCHES);
		ts->max_touches = ST7123_MAX_TOUCHES;
	}

	if (!st7123_read(ts, ST7123_REG_RESOLUTION, b, 4)) {
		ts->res_x = ((b[0] & 0x3f) << 8) | b[1];
		ts->res_y = ((b[2] & 0x3f) << 8) | b[3];
	}
	if (!st7123_read_u8(ts, ST7123_REG_MISC_INFO, &misc))
		ts->checksum = !!(misc & ST7123_MISC_CHECKSUM);
	st7123_read_u8(ts, ST7123_REG_FW_VERSION, &fw);

	dev_info(&ts->client->dev, "fw 0x%02x, %u touches, %ux%u (panel %lux%lu), checksum %s\n", fw,
		 ts->max_touches, ts->res_x, ts->res_y, TPD_RES_X, TPD_RES_Y, ts->checksum ? "on" : "off");
	return 0;
}

static int st7123_request_irq(struct st7123 *ts)
{
	struct device_node *node;
	u32 debounce[2] = { 0, 0 };
	int ret;

	node = of_find_matching_node(NULL, touch_of_match);
	if (!node) {
		dev_err(&ts->client->dev, "no touch interrupt node\n");
		return -ENODEV;
	}
	if (!of_property_read_u32_array(node, "debounce", debounce, ARRAY_SIZE(debounce)))
		gpio_set_debounce(debounce[0], debounce[1]);
	ts->irq = irq_of_parse_and_map(node, 0);
	of_node_put(node);
	if (!ts->irq) {
		dev_err(&ts->client->dev, "no touch interrupt\n");
		return -ENODEV;
	}

	/* Falling edge, threaded, one shot: as the stock driver (INT goes low while a report waits). */
	ret = request_threaded_irq(ts->irq, NULL, st7123_irq_thread, IRQF_TRIGGER_FALLING | IRQF_ONESHOT,
				   ST7123_NAME, ts);
	if (ret) {
		dev_err(&ts->client->dev, "request_threaded_irq %u: %d\n", ts->irq, ret);
		return ret;
	}
	ts->irq_on = true;
	return 0;
}

static int st7123_i2c_probe(struct i2c_client *client, const struct i2c_device_id *id)
{
	unsigned short addr = client->addr;
	struct st7123 *ts;
	u8 chip_id = 0;
	int ret;

	if (!i2c_check_functionality(client->adapter, I2C_FUNC_I2C))
		return -ENODEV;

	ts = kzalloc(sizeof(*ts), GFP_KERNEL);
	if (!ts)
		return -ENOMEM;
	ts->client = client;
	mutex_init(&ts->lock);
	mutex_init(&ts->pm_lock);

	/* The touch node of the DT carries the address of the Goodix panel; the ST7123 answers at 0x55. */
	client->addr = ST7123_I2C_ADDR;

	tpd_gpio_as_int(GTP_INT_PORT);
	st7123_hw_reset(20, 120);

	ret = st7123_read_u8(ts, ST7123_REG_CHIP_ID, &chip_id);
	if (ret || chip_id != ST7123_CHIP_ID) {
		dev_info(&client->dev, "no ST7123 at 0x%02x (%d, id 0x%02x)\n", ST7123_I2C_ADDR, ret, chip_id);
		ret = -ENODEV;
		goto err;
	}

	ret = st7123_read_info(ts);
	if (ret) {
		dev_err(&client->dev, "device info read error %d\n", ret);
		goto err;
	}

	ret = input_mt_init_slots(tpd->dev, ts->max_touches, INPUT_MT_DIRECT | INPUT_MT_DROP_UNUSED);
	if (ret)
		goto err;
	input_set_abs_params(tpd->dev, ABS_MT_PRESSURE, 0, 255, 0, 0);

	i2c_set_clientdata(client, ts);
	st7123_ts = ts;

	ret = st7123_request_irq(ts);
	if (ret) {
		st7123_ts = NULL;
		goto err;
	}

	tpd_load_status = 1;
	dev_info(&client->dev, "Sitronix ST7123 ready\n");
	return 0;

err:
	client->addr = addr;	/* the next TPD driver probes the same client */
	kfree(ts);
	return ret;
}

static int st7123_i2c_remove(struct i2c_client *client)
{
	struct st7123 *ts = i2c_get_clientdata(client);

	if (ts) {
		free_irq(ts->irq, ts);
		st7123_ts = NULL;
		kfree(ts);
	}
	return 0;
}

static const struct i2c_device_id st7123_i2c_id[] = {
	{ ST7123_NAME, 0 },
	{ }
};

static const struct of_device_id st7123_dt_match[] = {
	{ .compatible = "mediatek,cap_touch" },
	{ }
};

static struct i2c_driver st7123_i2c_driver = {
	.driver = {
		.name = ST7123_NAME,
		.of_match_table = of_match_ptr(st7123_dt_match),
	},
	.probe = st7123_i2c_probe,
	.remove = st7123_i2c_remove,
	.id_table = st7123_i2c_id,
};

static void st7123_suspend(struct device *h)
{
	struct st7123 *ts = st7123_ts;

	if (!ts)
		return;
	mutex_lock(&ts->pm_lock);
	/* Outside ts->lock: disable_irq() waits for the interrupt thread, which takes ts->lock. */
	if (ts->irq_on) {
		disable_irq(ts->irq);
		ts->irq_on = false;
	}
	mutex_lock(&ts->lock);
	ts->suspended = true;
	if (st7123_power_down(ts, true))
		dev_warn(&ts->client->dev, "power down failed\n");
	st7123_release_all();
	mutex_unlock(&ts->lock);
	mutex_unlock(&ts->pm_lock);
}

static void st7123_resume(struct device *h)
{
	struct st7123 *ts = st7123_ts;

	if (!ts)
		return;
	/* TDDI: the touch part runs once the display is back; delay of the stock driver. */
	msleep(200);
	mutex_lock(&ts->pm_lock);
	mutex_lock(&ts->lock);
	st7123_hw_reset(10, 100);
	if (st7123_power_down(ts, false))
		dev_warn(&ts->client->dev, "power up failed\n");
	ts->suspended = false;
	mutex_unlock(&ts->lock);
	if (!ts->irq_on) {
		enable_irq(ts->irq);
		ts->irq_on = true;
	}
	mutex_unlock(&ts->pm_lock);
}

static int st7123_local_init(void)
{
	if (i2c_add_driver(&st7123_i2c_driver)) {
		pr_err(ST7123_NAME ": unable to add the i2c driver\n");
		return -1;
	}
	if (tpd_load_status == 0 || !st7123_ts) {
		/* Removed so that a later try of the TPD core (mtk_tpd.retry_probe) probes again. */
		i2c_del_driver(&st7123_i2c_driver);
		return -1;
	}
	/*
	 * The Himax driver, tried before this one, renames the input device ("no-use_tpd") even when it finds no
	 * panel; Android and LibreHU look for mtk-tpd.
	 */
	tpd->dev->name = TPD_DEVICE;
	if (tpd_dts_data.use_tpd_button)
		tpd_button_setting(tpd_dts_data.tpd_key_num, tpd_dts_data.tpd_key_local,
				   tpd_dts_data.tpd_key_dim_local);
	return 0;
}

static struct tpd_driver_t st7123_tpd_driver = {
	.tpd_device_name = ST7123_NAME,
	.tpd_local_init = st7123_local_init,
	.suspend = st7123_suspend,
	.resume = st7123_resume,
};

static int __init st7123_tpd_init(void)
{
	tpd_get_dts_info();
	if (tpd_driver_add(&st7123_tpd_driver) < 0) {
		pr_err(ST7123_NAME ": tpd_driver_add failed\n");
		return -ENODEV;
	}
	return 0;
}

static void __exit st7123_tpd_exit(void)
{
	tpd_driver_remove(&st7123_tpd_driver);
}

module_init(st7123_tpd_init);
module_exit(st7123_tpd_exit);

MODULE_DESCRIPTION("Sitronix ST7123 TDDI touch, MediaTek TPD (LibreHU)");
MODULE_LICENSE("GPL");
