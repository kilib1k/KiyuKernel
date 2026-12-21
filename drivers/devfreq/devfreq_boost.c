// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2018-2020 Sultan Alsawaf <sultan@kerneltoast.com>.
 *
 * GPU input boost for MediaTek MT6765 (GED driven GPU DVFS).
 */

#define pr_fmt(fmt) "devfreq_boost: " fmt

#include <linux/fb.h>
#include <linux/input.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/workqueue.h>
#include <linux/devfreq_boost.h>

#ifdef CONFIG_MTK_GPU_SUPPORT
extern void ged_dvfs_boost_gpu_freq(void);
#endif

enum {
	SCREEN_OFF,
	INPUT_BOOST
};

static unsigned long boost_state;
static unsigned int input_boost_duration_ms = 2000;
static struct delayed_work input_unboost;
static struct notifier_block fb_notif;

static void input_unboost_worker(struct work_struct *work)
{
	clear_bit(INPUT_BOOST, &boost_state);
}

bool devfreq_boost_gpu_active(void)
{
	return test_bit(INPUT_BOOST, &boost_state) &&
	       !test_bit(SCREEN_OFF, &boost_state);
}

void devfreq_boost_kick(void)
{
	if (test_bit(SCREEN_OFF, &boost_state) || !input_boost_duration_ms)
		return;

	if (test_and_set_bit(INPUT_BOOST, &boost_state) == 0) {
#ifdef CONFIG_MTK_GPU_SUPPORT
		ged_dvfs_boost_gpu_freq();
#endif
	}

	mod_delayed_work(system_unbound_wq, &input_unboost,
			 msecs_to_jiffies(input_boost_duration_ms));
}

static int fb_notifier_cb(struct notifier_block *nb, unsigned long action,
			  void *data)
{
	struct fb_event *evdata = data;
	int blank;

	if (action != FB_EVENT_BLANK || !evdata || !evdata->data)
		return NOTIFY_OK;

	blank = *(int *)evdata->data;

	if (blank == FB_BLANK_UNBLANK) {
		clear_bit(SCREEN_OFF, &boost_state);
	} else {
		set_bit(SCREEN_OFF, &boost_state);
		clear_bit(INPUT_BOOST, &boost_state);
		cancel_delayed_work(&input_unboost);
	}

	return NOTIFY_OK;
}

static void devfreq_boost_input_event(struct input_handle *handle,
				      unsigned int type, unsigned int code,
				      int value)
{
	devfreq_boost_kick();
}

static int devfreq_boost_input_connect(struct input_handler *handler,
				       struct input_dev *dev,
				       const struct input_device_id *id)
{
	struct input_handle *handle;
	int ret;

	handle = kzalloc(sizeof(*handle), GFP_KERNEL);
	if (!handle)
		return -ENOMEM;

	handle->dev = dev;
	handle->handler = handler;
	handle->name = "devfreq_boost_handle";

	ret = input_register_handle(handle);
	if (ret)
		goto free_handle;

	ret = input_open_device(handle);
	if (ret)
		goto unregister_handle;

	return 0;

unregister_handle:
	input_unregister_handle(handle);
free_handle:
	kfree(handle);
	return ret;
}

static void devfreq_boost_input_disconnect(struct input_handle *handle)
{
	input_close_device(handle);
	input_unregister_handle(handle);
	kfree(handle);
}

static const struct input_device_id devfreq_boost_ids[] = {
	/* Multi-touch touchscreen */
	{
		.flags = INPUT_DEVICE_ID_MATCH_EVBIT |
			INPUT_DEVICE_ID_MATCH_ABSBIT,
		.evbit = { BIT_MASK(EV_ABS) },
		.absbit = { [BIT_WORD(ABS_MT_POSITION_X)] =
			BIT_MASK(ABS_MT_POSITION_X) |
			BIT_MASK(ABS_MT_POSITION_Y) }
	},
	/* Touchpad */
	{
		.flags = INPUT_DEVICE_ID_MATCH_KEYBIT |
			INPUT_DEVICE_ID_MATCH_ABSBIT,
		.keybit = { [BIT_WORD(BTN_TOUCH)] = BIT_MASK(BTN_TOUCH) },
		.absbit = { [BIT_WORD(ABS_X)] =
			BIT_MASK(ABS_X) | BIT_MASK(ABS_Y) }
	},
	/* Keypad */
	{
		.flags = INPUT_DEVICE_ID_MATCH_EVBIT,
		.evbit = { BIT_MASK(EV_KEY) }
	},
	{ }
};

static struct input_handler devfreq_boost_input_handler = {
	.event		= devfreq_boost_input_event,
	.connect	= devfreq_boost_input_connect,
	.disconnect	= devfreq_boost_input_disconnect,
	.name		= "devfreq_boost_handler",
	.id_table	= devfreq_boost_ids
};

static int __init devfreq_boost_init(void)
{
	int ret;

	INIT_DELAYED_WORK(&input_unboost, input_unboost_worker);

	ret = input_register_handler(&devfreq_boost_input_handler);
	if (ret) {
		pr_err("Failed to register input handler, err: %d\n", ret);
		return ret;
	}

	fb_notif.notifier_call = fb_notifier_cb;
	fb_notif.priority = INT_MAX;
	ret = fb_register_client(&fb_notif);
	if (ret) {
		pr_err("Failed to register fb notifier, err: %d\n", ret);
		input_unregister_handler(&devfreq_boost_input_handler);
		return ret;
	}

	return 0;
}
late_initcall(devfreq_boost_init);

module_param(input_boost_duration_ms, uint, 0644);
MODULE_PARM_DESC(input_boost_duration_ms, "GPU input boost duration in milliseconds");
MODULE_DESCRIPTION("GPU input boost driver");
MODULE_LICENSE("GPL v2");
