//SPX-License-Identifier: GPL-2.0-or-later
/*
 * Sony CXD2857
 * Copyright (c) 2024 otya <otya281@gmail.com>
 * Copyright (c) 2021 Davin zhang <Davin@tbsdtv.com> www.Turbosight.com
 */
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/slab.h>
#include <linux/types.h>
#include <media/dvb_frontend.h>
#include <linux/mutex.h>

#include "cxd2857.h"
#include "cxd2857_internal.h"

static LIST_HEAD(cxdlist);

static const u8 log2LookUp[] = {
	0,  /* 0 */ 4, /* 0.04439 */
	9,  /* 0.08746 */ 13, /* 0.12928 */
	17, /* 0.16993 */ 21, /* 0.20945 */
	25, /* 0.24793 */ 29, /* 0.28540 */
	32, /* 0.32193 */ 36, /* 0.35755 */
	39, /* 0.39232 */ 43, /* 0.42627 */
	46, /* 0.45943 */ 49, /* 0.49185 */
	52, /* 0.52356 */ 55, /* 0.55249 */
	58, /* 0.58496 */ 61, /* 0.61471 */
	64, /* 0.64386 */ 67, /* 0.67246 */
	70, /* 0.70044 */ 73, /* 0.72792 */
	75, /* 0.75489 */ 78, /* 0.78136 */
	81, /* 0.80736 */ 83, /* 0.83289 */
	86, /* 0.85798 */ 88, /* 0.88264 */
	91, /* 0.90689 */ 93, /* 0.93074 */
	95, /* 0.95420 */ 98 /* 0.97728 */
};

static u32 sony_math_log2(u32 x)
{
	u8 count = 0;
	u8 index = 0;
	u32 xval = x;

	/* Get the MSB position. */
	for (x >>= 1; x > 0; x >>= 1) {
		count++;
	}

	x = count * 100;

	if (count > 0) {
		if (count <= MAX_BIT_PRECISION) {
			/* Mask the bottom bits. */
			index = (u8)(xval << (MAX_BIT_PRECISION - count)) &
				FRAC_BITMASK;
			x += log2LookUp[index];
		} else {
			/* Mask the bits just below the radix. */
			index = (u8)(xval >> (count - MAX_BIT_PRECISION)) &
				FRAC_BITMASK;
			x += log2LookUp[index];
		}
	}

	return (x);
}
static u32 sony_math_log10(u32 x)
{
	/* log10(x) = log2 (x) / log2 (10) */
	/* Note uses: logN (x) = logM (x) / logM (N) */
	return ((100 * sony_math_log2(x) + LOG2_10_100X / 2) / LOG2_10_100X);
}
/*write multi registers*/
int cxd2878_wrm(struct cxd2878_dev *dev, u8 addr, u8 reg, u8 *buf,
		       u8 len)
{
	int ret;
	u8 b0[50];
	b0[0] = reg;
	memcpy(&b0[1], buf, len);
	struct i2c_msg msg = {
		.addr = addr,
		.flags = 0,
		.buf = b0,
		.len = len + 1,
	};
	ret = i2c_transfer(dev->base->i2c, &msg, 1);
	if (ret < 0) {
		dev_warn(&dev->base->i2c->dev,
			 "%s: i2c wrm err(%i) @0x%02x (len=%d)\n",
			 KBUILD_MODNAME, ret, reg, len);
		return ret;
	}

	//printk("wrm : addr = 0x%x args=%*ph\n",addr*2,len+1,b0);
	return 0;
}
/*write one register*/
int cxd2878_wr(struct cxd2878_dev *dev, u8 addr, u8 reg, u8 data)
{
	return cxd2878_wrm(dev, addr, reg, &data, 1);
}
/*read one or more registers*/
int cxd2878_rdm(struct cxd2878_dev *dev, u8 addr, u8 reg, u8 *buf,
		       u32 len)
{
	int ret;
	struct i2c_msg msg[] = {
		{ .addr = addr, .flags = 0, .buf = &reg, .len = 1 },
		{ .addr = addr, .flags = I2C_M_RD, .buf = buf, .len = len }
	};

	ret = i2c_transfer(dev->base->i2c, msg, 2);
	if (ret < 0) {
		dev_warn(&dev->base->i2c->dev,
			 "%s: i2c rdm err(%i) @0x%02x (len=%d)\n",
			 KBUILD_MODNAME, ret, addr, len);
		return ret;
	}

	//printk("rdm :addr = 0x%x,reg =0x%x data=%*ph\n",addr*2,reg,len,buf);

	return 0;
}
int cxd2878_SetRegisterBits(struct cxd2878_dev *dev, u8 slaveaddress,
				   u8 registerAddr, u8 data, u8 mask)
{
	int ret;
	u8 rdata = 0x00;

	if (mask == 0)
		return 0;

	if (mask != 0xFF) {
		ret = cxd2878_rdm(dev, slaveaddress, registerAddr, &rdata, 1);
		if (ret)
			return ret;
		data = ((data & mask) | (rdata & (mask ^ 0xFF)));
	}

	//	printk("%s: data = 0x%x",__FUNCTION__,data);
	ret = cxd2878_wr(dev, slaveaddress, registerAddr, data);

	if (ret)
		goto err;

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "set bank and registerbits error.\n");
	return ret;
}
int cxd2878_SetBankAndRegisterBits(struct cxd2878_dev *dev,
					  u8 slaveAddress, u8 bank,
					  u8 registerAddress, u8 value,
					  u8 bitMask)
{
	int ret;

	ret = cxd2878_wr(dev, slaveAddress, 0x00, bank);
	if (ret)
		goto err;

	ret = cxd2878_SetRegisterBits(dev, slaveAddress, registerAddress, value,
				      bitMask);
	if (ret)
		goto err;

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "set bank and registerbits error.\n");
	return ret;
}

int cxd2878_i2c_repeater(struct cxd2878_dev *dev, bool enable)
{
	int ret;

	ret = cxd2878_wr(dev, dev->slvx, 0x08, enable ? 1 : 0);
	if (ret)
		goto err;

	msleep(20);

	return 0;

err:
	dev_err(&dev->base->i2c->dev, "%s : %sable thee repeater failed! \n",
		KBUILD_MODNAME, enable ? "en" : "dis");
	return ret;
}

static int cxd2878_init(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;

	int ret;

	mutex_lock(&dev->base->i2c_lock);

	if (dev->warm)
		goto warm_start;
	//clear all registers
	ret = cxd2878_wr(dev, dev->slvx, 0x02, 0x00);
	if (ret)
		goto err;

	msleep(4);

	cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	cxd2878_wr(dev, dev->slvx, 0x10, 0x01);
	cxd2878_wr(dev, dev->slvx, 0x18, 0x01);
	cxd2878_wr(dev, dev->slvx, 0x28, 0x13);
	cxd2878_wr(dev, dev->slvx, 0x17, 0x01);
	//init setting for crystal oscillator
	cxd2878_wr(dev, dev->slvx, 0x1D, 0x00);
	/* Clock mode setting */
	cxd2878_wr(dev, dev->slvx, 0x14, dev->base->config.xtal);
	cxd2878_wr(dev, dev->slvx, 0x1c, 0x03);
	msleep(6);
	cxd2878_wr(dev, dev->slvx, 0x50, 0x00);
	msleep(5);
	cxd2878_wr(dev, dev->slvx, 0x10, 0x00);
	msleep(5);

	dev->state = SONY_DEMOD_STATE_SLEEP;

	/*setup tuner i2c bus*/
	cxd2878_SetBankAndRegisterBits(dev, dev->slvx, 0x00, 0x1A, 0x01, 0xFF);
	msleep(2);

	//init internal tuner
	cxd2878_i2c_repeater(dev, 1);

	if (dev->chipid == SONY_DEMOD_CHIP_ID_CXD2857)
		cxd2857_init(dev);

	cxd2878_i2c_repeater(dev, 0);

	if (dev->chipid == SONY_DEMOD_CHIP_ID_CXD2857 &&
	    dev->base->config.tlv_mode) {
		cxd2878_SetBankAndRegisterBits(dev, dev->slvt, 0xa0, 0xb9, 0x01,
					       0x01);

		cxd2878_SetBankAndRegisterBits(dev, dev->slvt, 0x01, 0xc1, 0x00,
					       0x80); // serial disable
		cxd2878_SetBankAndRegisterBits(dev, dev->slvt, 0x01, 0xcf, 0x00,
					       0x01); // 8-bit parallel

		cxd2878_SetBankAndRegisterBits(dev, dev->slvt, 0x01, 0xc1, 0x00,
					       0x10); // MSB TSDATA[7]

		cxd2878_SetBankAndRegisterBits(dev, dev->slvt, 0x00, 0xc4, 0x00,
					       0x80);

		cxd2878_SetBankAndRegisterBits(dev, dev->slvt, 0x01, 0xc8, 0x00,
					       0x08);
		cxd2878_wr(dev, dev->slvx, 0x00, 0x01);
		cxd2878_wr(dev, dev->slvx, 0xf3, 0x02);
		cxd2878_SetBankAndRegisterBits(dev, dev->slvx, 0x00, 0xa5, 0x04,
					       0x0f);
		cxd2878_SetBankAndRegisterBits(dev, dev->slvx, 0x00, 0x82, 0x00,
					       1 << 2);
		cxd2878_SetBankAndRegisterBits(dev, dev->slvx, 0x00, 0x81, 0xff,
					       0);
	} else {
		ret = -EINVAL;
		goto err;
	}

warm_start:
	dev->warm = 1;

	c->cnr.len = 1;
	c->cnr.stat[0].scale = FE_SCALE_NOT_AVAILABLE;
	c->post_bit_error.len = 1;
	c->post_bit_error.stat[0].scale = FE_SCALE_NOT_AVAILABLE;
	c->post_bit_count.len = 1;
	c->post_bit_count.stat[0].scale = FE_SCALE_NOT_AVAILABLE;

	mutex_unlock(&dev->base->i2c_lock);

	return 0;
err:
	mutex_unlock(&dev->base->i2c_lock);
	dev_err(&dev->base->i2c->dev, "%s:Init failed!", KBUILD_MODNAME);

	return ret;
}

static int cxd2878_read_status(struct dvb_frontend *fe, enum fe_status *status)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	int ret = 0;
	u8 data = 0;
	u8 syncstat, tslockstat, unlockdetected;
	u32 per = 0;
	u8 tmp[2];
	u16 tmp16 = 0;
	s32 rflevel, snr = 0;
	u8 data3[3];

	mutex_lock(&dev->base->i2c_lock);

	*status = 0;
	switch (c->delivery_system) {
	case SYS_DVBT:
	case SYS_DVBT2:
		ret = cxd2878_wr(dev, dev->slvt, 0x00,
				 c->delivery_system == SYS_DVBT2 ? 0x20 : 0x10);
		ret |= cxd2878_rdm(dev, dev->slvt, 0x10, &data, 1);
		if (!(data & 0x10) && (data & 0x07) >= 6 && (data & 0x20))
			*status = FE_HAS_SIGNAL | FE_HAS_CARRIER | FE_HAS_VITERBI |
				  FE_HAS_SYNC | FE_HAS_LOCK;
		break;
	case SYS_DVBC_ANNEX_A:
	case SYS_DVBC_ANNEX_B:
	case SYS_DVBC_ANNEX_C:
		ret = cxd2878_wr(dev, dev->slvt, 0x00, 0x40);
		ret |= cxd2878_rdm(dev, dev->slvt, 0x88, &syncstat, 1);
		ret |= cxd2878_rdm(dev, dev->slvt, 0x10, &data, 1);
		if ((syncstat & 0x01) && (data & 0x20))
			*status = FE_HAS_SIGNAL | FE_HAS_CARRIER |
				  FE_HAS_VITERBI | FE_HAS_SYNC | FE_HAS_LOCK;
		break;
	case SYS_DVBS:
	case SYS_DVBS2:
		ret = cxd2878_wr(dev, dev->slvt, 0x00, 0xa0);
		ret |= cxd2878_rdm(dev, dev->slvt, 0x11, &data, 1);
		if (data & 0x04)
			*status = FE_HAS_SIGNAL | FE_HAS_CARRIER |
				  FE_HAS_VITERBI | FE_HAS_SYNC | FE_HAS_LOCK;
		break;
	case SYS_ISDBT:
		cxd2878_wr(dev, dev->slvt, 0x00, 0x60);
		cxd2878_rdm(dev, dev->slvt, 0x10, &data, 1);

		unlockdetected = (u8)((data & 0x10) ? 1 : 0);
		syncstat = (u8)((data & 0x02) ? 1 : 0);
		tslockstat = (u8)((data & 0x01) ? 1 : 0);

		if (!unlockdetected && syncstat && tslockstat)
			*status = FE_HAS_SIGNAL | FE_HAS_CARRIER |
				  FE_HAS_VITERBI | FE_HAS_SYNC | FE_HAS_LOCK;
		else
			*status = FE_HAS_SIGNAL | FE_HAS_CARRIER;
		break;
	case SYS_ISDBS: {
		if (dev->system == SONY_DTV_SYSTEM_ISDBS3) {
			cxd2878_wr(dev, dev->slvt, 0x00, 0xa0);
			cxd2878_rdm(dev, dev->slvt, 0x10, data3, 2);
			// u8 agclockstat = (u8)((data3[0] & 0x20)? 1 : 0);
			u8 tstlvlockstat = (u8)((data3[1] & 0x40) ? 1 : 0);
			// u8 tmcclockstat = (u8)((data3[1] & 0x80) ? 1 : 0);

			if (tstlvlockstat)
				*status = FE_HAS_SIGNAL | FE_HAS_CARRIER |
					  FE_HAS_VITERBI | FE_HAS_SYNC |
					  FE_HAS_LOCK;
			else
				*status = FE_HAS_SIGNAL | FE_HAS_CARRIER;
		} else {
			cxd2878_wr(dev, dev->slvt, 0x00, 0xa0);
			cxd2878_rdm(dev, dev->slvt, 0x10, data3, 3);
			// u8 agclockstat = (u8)((data3[0] & 0x20)? 1 : 0);
			u8 tslockstat = (u8)((data3[2] & 0x40) ? 1 : 0);
			// u8 tmcclockstat = (u8)((data3[2] & 0x20) ? 1 : 0);

			if (tslockstat)
				*status = FE_HAS_SIGNAL | FE_HAS_CARRIER |
					  FE_HAS_VITERBI | FE_HAS_SYNC |
					  FE_HAS_LOCK;
			else
				*status = FE_HAS_SIGNAL | FE_HAS_CARRIER;
		}
		break;
	}
	default:
		ret = -EINVAL;
		goto err;
	}

	/*rf signal*/
	c->strength.len = 0;
	switch (c->delivery_system) {
	case SYS_ISDBT:
		ret |= cxd2878_i2c_repeater(dev, 1);
		ret |= cxd2857_read_rssi_isdbt(dev, c->frequency / 1000,
					       &rflevel);
		ret |= cxd2878_i2c_repeater(dev, 0);
		c->strength.len = 1;
		c->strength.stat[0].scale = FE_SCALE_DECIBEL;
		c->strength.stat[0].svalue = rflevel * 10 - 4500;
		break;
	case SYS_ISDBS:
		ret |= cxd2857_read_rflevel_isdbs(dev, c->frequency, &rflevel);
		c->strength.len = 1;
		c->strength.stat[0].scale = FE_SCALE_DECIBEL;
		c->strength.stat[0].svalue = rflevel;
		break;
	default:
		break;
	}

	c->cnr.len = 1;
	c->cnr.stat[0].scale = FE_SCALE_NOT_AVAILABLE;

	switch (c->delivery_system) {
	case SYS_ISDBS:
		if (dev->system == SONY_DTV_SYSTEM_ISDBS3) {
			ret |= cxd2857_read_cnr_isdbs3(dev,
						       &c->cnr.stat[0].svalue);
		} else {
			ret |= cxd2857_read_cnr_isdbs(dev,
						      &c->cnr.stat[0].svalue);
		}
		if (!ret) {
			c->cnr.len = 1;
			c->cnr.stat[0].scale = FE_SCALE_DECIBEL;
		}
		ret = 0;
		break;
	default:
		break;
	}
	if (!(*status & FE_HAS_LOCK)) {
		mutex_unlock(&dev->base->i2c_lock);
		return ret;
	}

	if (c->delivery_system == SYS_ISDBT && (*status & FE_HAS_VITERBI) &&
	    c->cnr.stat[0].scale == FE_SCALE_NOT_AVAILABLE) {
		switch (c->delivery_system) {
		case SYS_ISDBT:
			cxd2878_wr(dev, dev->slvt, 0x00, 0x60);
			cxd2878_rdm(dev, dev->slvt, 0x28, tmp, 2);
			tmp16 = tmp[0] << 8 | tmp[1];
			snr = 100 * (s32)sony_math_log10(tmp16) - 9031;
			break;
		default:
			break;
		}
		c->cnr.len = 2;
		c->cnr.stat[0].scale = FE_SCALE_DECIBEL;
		c->cnr.stat[0].uvalue = snr - 1500;
		c->cnr.stat[1].scale = FE_SCALE_RELATIVE;
		c->cnr.stat[1].uvalue = (30 - ((snr - 1500) / 1000)) * 10;
		c->cnr.stat[1].uvalue =
			min(max((snr - 1500) / 1000 * 24 / 10, 0), 100) * 656;
		if (c->cnr.stat[1].uvalue > 0xffff)
			c->cnr.stat[1].uvalue = 0xffff;
	}

	if (*status & FE_HAS_LOCK) {
		u32 packeterr = 0, period = 0, Q = 0, R = 0;
		u8 datapacketerr[6], datapacketnum[2];

		switch (c->delivery_system) {
		case SYS_ISDBT:
			cxd2878_wr(dev, dev->slvt, 0x00, 0x40);
			cxd2878_rdm(dev, dev->slvt, 0x1F, datapacketerr, 6);
			cxd2878_rdm(dev, dev->slvt, 0x5B, datapacketnum, 2);
			period =
				((u32)datapacketnum[0] << 8) + datapacketnum[1];
			if (!period)
				break;
			packeterr =
				((u32)datapacketerr[0] << 8) + datapacketerr[1];
			Q = (packeterr * 1000) / period;
			R = (packeterr * 1000) % period;
			R *= 1000;
			Q = Q * 1000 + R / period;
			R = R % period;
			if ((period != 1) && (R >= period / 2))
				per = Q + 1;
			else
				per = Q;

			break;
		default:
			break;
		}
		c->post_bit_error.stat[0].scale = FE_SCALE_COUNTER;
		c->post_bit_error.stat[0].uvalue = per;
		c->post_bit_count.stat[0].scale = FE_SCALE_COUNTER;
		c->post_bit_count.stat[0].uvalue = period;
	}

	c->post_bit_count.len = 1;
	c->post_bit_error.len = 1;

	mutex_unlock(&dev->base->i2c_lock);

	return 0;
err:
	mutex_unlock(&dev->base->i2c_lock);
	dev_err(&dev->base->i2c->dev, "%s:read status failed!", KBUILD_MODNAME);
	return ret;
}

static int cxd2878_set_frontend(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	int ret = 0;

	dev_dbg(&dev->base->i2c->dev,
		"delivery_system=%u modulation=%u frequency=%u bandwidth_hz=%u symbol_rate=%u inversion=%u stream_id=%d\n",
		c->delivery_system, c->modulation, c->frequency,
		c->bandwidth_hz, c->symbol_rate, c->inversion, c->stream_id);

	mutex_lock(&dev->base->i2c_lock);

	if (!dev->warm)
		cxd2878_init(fe);

	if (dev->base->config.RF_switch)
		dev->base->config.RF_switch(dev->base->i2c,
					    dev->base->config.rf_port, 1);
	if (dev->base->config.TS_switch)
		dev->base->config.TS_switch(dev->base->i2c, 1);

	switch (c->delivery_system) {
	case SYS_DVBT:
	case SYS_DVBT2:
		ret = cxd2878_set_dvbt(fe);
		break;
	case SYS_DVBC_ANNEX_A:
		ret = cxd2878_set_dvbc(fe);
		break;
	case SYS_DVBC_ANNEX_B:
		ret = cxd2878_set_j83b(fe);
		break;
	case SYS_DVBC_ANNEX_C:
		ret = cxd2878_set_isdbc(fe);
		break;
	case SYS_DVBS:
	case SYS_DVBS2:
		ret = cxd2878_set_dvbs(fe);
		break;
	case SYS_ISDBT:
		ret = cxd2878_set_isdbt(fe);
		break;
	case SYS_ISDBS:
		ret = cxd2878_set_isdbs(fe);
		break;
	default:
		goto err;
	}
	if (ret)
		goto err;

	// set tuner
	ret |= cxd2878_i2c_repeater(dev, 1);
	if (dev->chipid == SONY_DEMOD_CHIP_ID_CXD2857)
		ret |= cxd2857_tune(dev, c->frequency); //unit khz

	ret |= cxd2878_i2c_repeater(dev, 0);
	ret |= cxd2878_tuneEnd(dev);

	if (ret)
		goto err;

	mutex_unlock(&dev->base->i2c_lock);

	msleep(20);

	return 0;
err:
	mutex_unlock(&dev->base->i2c_lock);
	dev_err(&dev->base->i2c->dev, "%s:set frontend failed!",
		KBUILD_MODNAME);
	return ret;
}
static int cxd2878_tune(struct dvb_frontend *fe, bool re_tune,
			unsigned int mode_flags, unsigned int *delay,
			enum fe_status *status)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	int ret = 0;

	if (re_tune) {
		ret = cxd2878_set_frontend(fe);
		if (ret)
			return ret;
		dev->tune_time = jiffies;
	}
	*delay = HZ;

	ret = cxd2878_read_status(fe, status);
	if (ret)
		return ret;

	if (*status & FE_HAS_LOCK)
		return 0;

	return 0;
}

#ifdef TBS_DVB_EXTENSION
static int cxd2878_set_property(struct dvb_frontend *fe, u32 cmd, u32 data)
{
	int ret = 0;
	switch (cmd) {
	case DTV_DELIVERY_SYSTEM:
		switch (data) {
		default:
		case SYS_DVBT:
		case SYS_DVBT2:
			fe->ops.info.frequency_min_hz = 174 * MHz;
			fe->ops.info.frequency_max_hz = 868 * MHz;
			fe->ops.info.frequency_stepsize_hz = 250000;
			break;
		case SYS_ISDBT:
			fe->ops.info.frequency_min_hz = 42 * MHz;
			fe->ops.info.frequency_max_hz = 1002 * MHz;
			fe->ops.info.frequency_stepsize_hz = 0;
			break;
		case SYS_ISDBS:
			fe->ops.info.frequency_min_hz = 1032 * MHz;
			fe->ops.info.frequency_max_hz = 3224 * MHz;
			fe->ops.info.frequency_stepsize_hz = 0;
			break;
		case SYS_DVBC_ANNEX_A:
		case SYS_DVBC_ANNEX_B:
		case SYS_DVBC_ANNEX_C:
			fe->ops.info.frequency_min_hz = 47 * MHz;
			fe->ops.info.frequency_max_hz = 862 * MHz;
			fe->ops.info.frequency_stepsize_hz = 62500;
			fe->ops.info.symbol_rate_min = 1700000;
			fe->ops.info.symbol_rate_max = 7200000;
			break;
		case SYS_ATSC:
			fe->ops.info.frequency_min_hz = 54 * MHz;
			fe->ops.info.frequency_max_hz = 858 * MHz;
			fe->ops.info.frequency_stepsize_hz = 62500;
			break;
		}
	}

	return ret;
}
#endif
static enum dvbfe_algo cxd2878_get_algo(struct dvb_frontend *fe)
{
	return DVBFE_ALGO_HW;
}
static int cxd2878_read_ber(struct dvb_frontend *fe, u32 *ber)
{
	struct dtv_frontend_properties *p = &fe->dtv_property_cache;

	if (p->post_bit_error.stat[0].scale == FE_SCALE_COUNTER &&
	    p->post_bit_count.stat[0].scale == FE_SCALE_COUNTER)
		*ber = (u32)p->post_bit_count.stat[0].uvalue ?
			       (u32)p->post_bit_error.stat[0].uvalue /
				       (u32)p->post_bit_count.stat[0].uvalue :
			       0;

	return 0;
}
static int cxd2878_read_signal_strength(struct dvb_frontend *fe, u16 *strength)
{
	struct dtv_frontend_properties *p = &fe->dtv_property_cache;
	int i;

	*strength = 0;
	for (i = 0; i < p->strength.len; i++)
		if (p->strength.stat[i].scale == FE_SCALE_RELATIVE)
			*strength = (u16)p->strength.stat[i].uvalue;

	return 0;
}
static int cxd2878_read_snr(struct dvb_frontend *fe, u16 *snr)
{
	struct dtv_frontend_properties *p = &fe->dtv_property_cache;
	int i;

	*snr = 0;
	for (i = 0; i < p->cnr.len; i++)
		if (p->cnr.stat[i].scale == FE_SCALE_RELATIVE)
			*snr = (u16)p->cnr.stat[i].uvalue;

	return 0;
}

static int cxd2878_read_ucblocks(struct dvb_frontend *fe, u32 *ucblocks)
{
	*ucblocks = 0;

	return 0;
}
#ifdef TBS_DVB_EXTENSION
static void cxd2878_spi_read(struct dvb_frontend *fe, struct ecp3_info *ecp3inf)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;

	if (dev->base->config.read_properties)
		dev->base->config.read_properties(dev->base->i2c, ecp3inf->reg,
						  &(ecp3inf->data));

	return;
}

static void cxd2878_spi_write(struct dvb_frontend *fe,
			      struct ecp3_info *ecp3inf)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;

	if (dev->base->config.write_properties)
		dev->base->config.write_properties(dev->base->i2c, ecp3inf->reg,
						   ecp3inf->data);
	return;
}
static void cxd2878_eeprom_read(struct dvb_frontend *fe,
				struct eeprom_info *eepinf)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;

	if (dev->base->config.read_eeprom)
		dev->base->config.read_eeprom(dev->base->i2c, eepinf->reg,
					      &(eepinf->data));
	return;
}

static void cxd2878_eeprom_write(struct dvb_frontend *fe,
				 struct eeprom_info *eepinf)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;

	if (dev->base->config.write_eeprom)
		dev->base->config.write_eeprom(dev->base->i2c, eepinf->reg,
					       eepinf->data);

	return;
}
#endif
static void cxd2878_release(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	dev->base->count--;
	if (dev->base->count == 0) {
		list_del(&dev->base->cxdlist);
		kfree(dev->base);
	}
	kfree(dev);
}

static const struct dvb_frontend_ops cxd2878_ops = {
	.delsys = {SYS_ISDBT, SYS_ISDBS, SYS_DVBS, SYS_DVBS2, SYS_DVBT2, SYS_DVBC_ANNEX_A, SYS_DVBC_ANNEX_B, SYS_DVBC_ANNEX_C},
	.info = {
			.name = "SONY CXD2857",
			.frequency_min_hz = 45*MHz,
			.frequency_max_hz = 3224*MHz,
			.frequency_stepsize_hz = 1 * kHz,
			.symbol_rate_min = 1000000,
			.symbol_rate_max = 60000000,
		    .caps = FE_CAN_INVERSION_AUTO |
				FE_CAN_FEC_1_2 |
				FE_CAN_FEC_2_3 |
				FE_CAN_FEC_3_4 |
				FE_CAN_FEC_4_5 |
				FE_CAN_FEC_5_6	|
				FE_CAN_FEC_7_8	|
				FE_CAN_FEC_AUTO |
				FE_CAN_QPSK |
				FE_CAN_QAM_16 |
				FE_CAN_QAM_32 |
				FE_CAN_QAM_64 |
				FE_CAN_QAM_AUTO |
				FE_CAN_TRANSMISSION_MODE_AUTO |
				FE_CAN_GUARD_INTERVAL_AUTO |
				FE_CAN_HIERARCHY_AUTO |
				FE_CAN_2G_MODULATION |
				FE_CAN_RECOVER |
				FE_CAN_MUTE_TS,
	},

			.init 				= cxd2878_init,
			.sleep				= cxd2878_sleep,
			.release			= cxd2878_release,
			.set_frontend			= cxd2878_set_frontend,
			.tune				= cxd2878_tune,
			.get_frontend_algo		= cxd2878_get_algo,
			
			.read_status 			= cxd2878_read_status,
			.read_signal_strength		= cxd2878_read_signal_strength,
			.read_ber  			= cxd2878_read_ber,
			.read_snr			= cxd2878_read_snr,
			.read_ucblocks			= cxd2878_read_ucblocks,

#ifdef TBS_DVB_EXTENSION
			.set_property			= cxd2878_set_property,

			.spi_read			= cxd2878_spi_read,
			.spi_write			= cxd2878_spi_write,
			.eeprom_read			= cxd2878_eeprom_read,
			.eeprom_write			= cxd2878_eeprom_write,
#endif
};

static struct cxd_base *match_base(struct i2c_adapter *i2c, u8 adr)
{
	struct cxd_base *p;

	list_for_each_entry(p, &cxdlist, cxdlist)
		if (p->i2c == i2c && p->adr != adr)
			return p;
	return NULL;
}
struct dvb_frontend *cxd2857_attach(const struct cxd2857_config *config,
				    struct i2c_adapter *i2c)
{
	struct cxd2878_dev *dev;
	struct cxd_base *base;

	u16 id;
	u8 data[2];
	dev = kzalloc(sizeof(struct cxd2878_dev), GFP_KERNEL);
	if (!dev)
		goto err;

	dev->slvt = config->addr_slvt;
	dev->slvx = config->addr_slvt + 2;
	dev->slvr = config->addr_slvt - 0x20;
	dev->slvm = config->addr_slvt - 0x54;
	dev->tuner_addr = config->tuner_addr;

	dev->state = SONY_DEMOD_STATE_UNKNOWN;
	dev->system = SONY_DTV_SYSTEM_UNKNOWN;

	dev->iffreqConfig.configDVBT_5 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(3.6);
	dev->iffreqConfig.configDVBT_6 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(3.6);
	dev->iffreqConfig.configDVBT_7 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(4.2);
	dev->iffreqConfig.configDVBT_8 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(4.8);

	dev->iffreqConfig.configDVBT2_1_7 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(3.5);
	dev->iffreqConfig.configDVBT2_5 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(3.6);
	dev->iffreqConfig.configDVBT2_6 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(3.6);
	dev->iffreqConfig.configDVBT2_7 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(4.2);
	dev->iffreqConfig.configDVBT2_8 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(4.8);

	dev->iffreqConfig.configDVBC_6 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(3.7);
	dev->iffreqConfig.configDVBC_7 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(4.9);
	dev->iffreqConfig.configDVBC_8 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(4.9);

	dev->iffreqConfig.configATSC = SONY_DEMOD_ATSC_MAKE_IFFREQ_CONFIG(3.7);

	dev->iffreqConfig.configISDBT_6 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(3.55);
	dev->iffreqConfig.configISDBT_7 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(4.15);
	dev->iffreqConfig.configISDBT_8 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(4.75);

	dev->iffreqConfig.configJ83B_5_06_5_36 =
		SONY_DEMOD_MAKE_IFFREQ_CONFIG(3.7);
	dev->iffreqConfig.configJ83B_5_60 = SONY_DEMOD_MAKE_IFFREQ_CONFIG(3.75);

	dev->atscNoSignalThresh = 0x7FFB61;
	dev->atscSignalThresh = 0x7C4926;
	dev->warm = 0;

	memcpy(&dev->fe.ops, &cxd2878_ops, sizeof(struct dvb_frontend_ops));
	dev->fe.demodulator_priv = dev;

	base = match_base(i2c, config->addr_slvt);
	if (base) {
		base->count++;
		dev->base = base;
	} else {
		base = kzalloc(sizeof(struct cxd_base), GFP_KERNEL);
		if (!base)
			goto err1;
		base->i2c = i2c;
		base->config = *config;
		base->adr = config->addr_slvt;
		base->count = 1;
		mutex_init(&base->i2c_lock);
		dev->base = base;
		list_add(&base->cxdlist, &cxdlist);
	}
	cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	cxd2878_rdm(dev, dev->slvx, 0xFB, &data[0], 1);
	cxd2878_rdm(dev, dev->slvx, 0xFD, &data[1], 1);

	id = ((data[0] & 0x03) << 8) | data[1];

	switch (id) {
	case SONY_DEMOD_CHIP_ID_CXD2857: /**< CXD2857 */
		dev_info(&i2c->dev, "Detect CXD2857 chip.");
		break;
	case SONY_DEMOD_CHIP_ID_UNKNOWN: /**< Unknown */
		dev_err(&i2c->dev, "%s:Can not detect the chip.\n",
			KBUILD_MODNAME);
		goto err1;
		break;
	}
	dev->chipid = id;

	dev_dbg(&i2c->dev, "%s: attaching frontend successfully.\n",
		KBUILD_MODNAME);

	return &dev->fe;

err1:
	kfree(dev);
err:
	dev_err(&i2c->dev, "%s:error attaching frontend.\n", KBUILD_MODNAME);
	return NULL;
}

EXPORT_SYMBOL_GPL(cxd2857_attach);

MODULE_AUTHOR("Davin zhang <Davin@tbsdtv.com>, otya <otya281@gmail.com>");
MODULE_DESCRIPTION("SONY CXD2857 Demodulator + CXD2868 Tuner driver");
MODULE_LICENSE("GPL");
