/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2018-2020 Sultan Alsawaf <sultan@kerneltoast.com>.
 */
#ifndef _DEVFREQ_BOOST_H_
#define _DEVFREQ_BOOST_H_

#include <linux/types.h>

#ifdef CONFIG_DEVFREQ_BOOST
bool devfreq_boost_gpu_active(void);
void devfreq_boost_kick(void);
#else
static inline bool devfreq_boost_gpu_active(void)
{
	return false;
}
static inline void devfreq_boost_kick(void)
{
}
#endif

#endif /* _DEVFREQ_BOOST_H_ */
