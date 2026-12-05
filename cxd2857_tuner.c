// SPDX-License-Identifier: GPL-2.0-or-later
#include "cxd2857_internal.h"
#include <linux/moduleparam.h>

static bool flets_wrapper;
module_param(flets_wrapper, bool, 0444);
MODULE_PARM_DESC(flets_wrapper, "Tune BS14 on a direct FLET'S TV feed");

static struct sony_freia_terr_adjust_param_t
	g_terr_param_table_cxd2857[SONY_FREIA_TERR_TV_SYSTEM_NUM] = {
		[SONY_FREIA_DTV_ISDBT_6] = { AUTO, 0x07, 0x0d, 0x0d, 0x0d, 0x03,
					     0x03, 0x03, 0x00, BW_6, OFFSET(-9),
					     OFFSET(-5), AUTO, AUTO },
		[SONY_FREIA_DTV_ISDBT_7] = { AUTO, 0x07, 0x0d, 0x0d, 0x0d, 0x03,
					     0x03, 0x03, 0x00, BW_7, OFFSET(-7),
					     OFFSET(-6), AUTO, AUTO },
		[SONY_FREIA_DTV_ISDBT_8] = { AUTO, 0x07, 0x0d, 0x0d, 0x0d, 0x03,
					     0x03, 0x03, 0x00, BW_8, OFFSET(-5),
					     OFFSET(-7), AUTO, AUTO },
#define DVB_T_PARAM(bw, freq, width) { AUTO, 0x06, 0x0b, 0x0b, 0x0b, 0x03, 0x03, 0x03, 0x00, bw, OFFSET(freq), OFFSET(width), AUTO, AUTO }
		[SONY_FREIA_DTV_DVBT_5] = DVB_T_PARAM(BW_6, -8, -3),
		[SONY_FREIA_DTV_DVBT_6] = DVB_T_PARAM(BW_6, -8, -3),
		[SONY_FREIA_DTV_DVBT_7] = DVB_T_PARAM(BW_7, -6, -5),
		[SONY_FREIA_DTV_DVBT_8] = DVB_T_PARAM(BW_8, -4, -6),
		[SONY_FREIA_DTV_DVBT2_1_7] = DVB_T_PARAM(BW_1_7, -10, -10),
		[SONY_FREIA_DTV_DVBT2_5] = DVB_T_PARAM(BW_6, -8, -3),
		[SONY_FREIA_DTV_DVBT2_6] = DVB_T_PARAM(BW_6, -8, -3),
		[SONY_FREIA_DTV_DVBT2_7] = DVB_T_PARAM(BW_7, -6, -5),
		[SONY_FREIA_DTV_DVBT2_8] = DVB_T_PARAM(BW_8, -4, -6),
#undef DVB_T_PARAM
		[SONY_FREIA_DTV_CABLE_6] = { AUTO, 0x03, 0x0b, 0x0b, 0x0b, 0x03,
					      0x03, 0x03, 0x00, BW_6, OFFSET(-6),
					      OFFSET(-4), AUTO, AUTO },
		[SONY_FREIA_DTV_CABLE_8] = { AUTO, 0x03, 0x0b, 0x0b, 0x0b, 0x03,
					      0x03, 0x03, 0x00, BW_8, OFFSET(-2),
					      OFFSET(-3), AUTO, AUTO },
		[SONY_FREIA_DTV_SKP_OPT] = { AUTO, 0x03, 0x0b, 0x0b, 0x0b, 0x03,
					      0x03, 0x03, 0x00, BW_6, OFFSET(-5),
					      OFFSET(2), AUTO, AUTO },
	};

int cxd2857_tune(struct cxd2878_dev *dev, u32 frequencykHz)
{
	int ret;
	enum sony_freia_tv_system_t tvSystem;
	enum sony_tuner_state_t tuner_state = SONY_TUNER_STATE_NONE;

	switch (dev->system) {
	case SONY_DTV_SYSTEM_DVBT:
	case SONY_DTV_SYSTEM_DVBT2: {
		bool t2 = dev->system == SONY_DTV_SYSTEM_DVBT2;
		switch (dev->bandwidth) {
		case SONY_DTV_BW_1_7_MHZ: tvSystem = SONY_FREIA_DTV_DVBT2_1_7; break;
		case SONY_DTV_BW_5_MHZ: tvSystem = t2 ? SONY_FREIA_DTV_DVBT2_5 : SONY_FREIA_DTV_DVBT_5; break;
		case SONY_DTV_BW_6_MHZ: tvSystem = t2 ? SONY_FREIA_DTV_DVBT2_6 : SONY_FREIA_DTV_DVBT_6; break;
		case SONY_DTV_BW_7_MHZ: tvSystem = t2 ? SONY_FREIA_DTV_DVBT2_7 : SONY_FREIA_DTV_DVBT_7; break;
		case SONY_DTV_BW_8_MHZ: tvSystem = t2 ? SONY_FREIA_DTV_DVBT2_8 : SONY_FREIA_DTV_DVBT_8; break;
		default: goto err;
		}
		tuner_state = SONY_TUNER_STATE_T;
		frequencykHz /= 1000;
		break;
	}
	case SONY_DTV_SYSTEM_ISDBT:
		switch (dev->bandwidth) {
		case SONY_DTV_BW_6_MHZ:
			tvSystem = SONY_FREIA_DTV_ISDBT_6;
			break;
		case SONY_DTV_BW_7_MHZ:
			tvSystem = SONY_FREIA_DTV_ISDBT_7;
			break;
		case SONY_DTV_BW_8_MHZ:
			tvSystem = SONY_FREIA_DTV_ISDBT_8;
			break;
		default:
			tvSystem = SONY_FREIA_DTV_ISDBT_6;
			break;
		}
		tuner_state = SONY_TUNER_STATE_T;
		frequencykHz /= 1000;
		break;
	case SONY_DTV_SYSTEM_J83B:
		tvSystem = dev->bandwidth == SONY_DTV_BW_J83B_5_60_MSPS ?
			SONY_FREIA_DTV_SKP_OPT : SONY_FREIA_DTV_CABLE_6;
		tuner_state = SONY_TUNER_STATE_T;
		frequencykHz /= 1000;
		break;
	case SONY_DTV_SYSTEM_ISDBC:
		tvSystem = SONY_FREIA_DTV_CABLE_6;
		tuner_state = SONY_TUNER_STATE_T;
		frequencykHz /= 1000;
		break;
	case SONY_DTV_SYSTEM_DVBC:
		tvSystem = dev->bandwidth == SONY_DTV_BW_6_MHZ ?
			SONY_FREIA_DTV_CABLE_6 : SONY_FREIA_DTV_CABLE_8;
		tuner_state = SONY_TUNER_STATE_T;
		frequencykHz /= 1000;
		break;

	case SONY_DTV_SYSTEM_ISDBS:
		tvSystem = SONY_FREIA_STV_ISDBS;
		tuner_state = SONY_TUNER_STATE_S;
		break;
	case SONY_DTV_SYSTEM_DVBS:
	case SONY_DTV_SYSTEM_DVBS2:
		tvSystem = SONY_FREIA_STV_DVBS2;
		tuner_state = SONY_TUNER_STATE_S;
		break;
	case SONY_DTV_SYSTEM_ISDBS3:
		/* Measured BS14 translation; other transponders pass through. */
		if (flets_wrapper && frequencykHz == 2471820)
			frequencykHz = 637000;
		tvSystem = SONY_FREIA_STV_ISDBS3;
		tuner_state = SONY_TUNER_STATE_S;
		break;
	default:
	case SONY_DTV_SYSTEM_UNKNOWN:
		goto err;
	}

	if (dev->tuner_state == SONY_TUNER_STATE_T &&
	    tuner_state == SONY_TUNER_STATE_S) {
		u8 data[] = { 0x15, 0x00, 0x00 };
		cxd2878_wr(dev, dev->tuner_addr, 0x74, 0x02);
		cxd2878_SetRegisterBits(dev, dev->tuner_addr, 0x67, 0x00, 0xfe);
		cxd2878_wrm(dev, dev->tuner_addr, 0x5e, data, 3);
		cxd2878_wr(dev, dev->tuner_addr, 0x88, 0x00);
		cxd2878_wr(dev, dev->tuner_addr, 0x87, 0xc0);
	}
	dev->tuner_state = tuner_state;
	if (tuner_state == SONY_TUNER_STATE_S) {
		ret = cxd2878_wr(dev, dev->tuner_addr, 0x15, 0x12);
		if (ret)
			goto err;
		u8 data[] = { 0x00, 0x00 };
		cxd2878_wrm(dev, dev->tuner_addr, 0x6a, data, 2);
		u8 if_out_sel[] = { 0x12, 0xf9, 0x0f, 0x25, 0x44 };
		cxd2878_wrm(dev, dev->tuner_addr, 0x74, if_out_sel, 5);
		cxd2878_wr(dev, dev->tuner_addr, 0x75, 0xf9);
		cxd2878_wr(dev, dev->tuner_addr, 0x40, 0x07);
		cxd2878_wr(dev, dev->tuner_addr, 0x41, 0x07);
		cxd2878_wr(dev, dev->tuner_addr, 0x45, 0x03);
		cxd2878_wr(dev, dev->tuner_addr, 0x48, 0x07);
		u8 data0x04[8] = { 0xc4, 0x40 };
		data0x04[2] = dev->base->config.tuner_xtal ==
					      SONY_ASCOT3_XTAL_24000KHz ?
				      0x03 :
				      0x02;
		if (tvSystem == SONY_FREIA_STV_ISDBS3) {
			data0x04[3] = 0x00;
			data0x04[4] = 0xb4;
			data0x04[5] = 0x78;
			data0x04[6] = 0x08;
			data0x04[7] = 0x30;
		} else {
			data0x04[3] = 0x80;
			data0x04[4] = 0x70;
			data0x04[5] = 0x1e;
			data0x04[6] = 0x02;
			data0x04[7] = 0x24;
		}
		cxd2878_wrm(dev, dev->tuner_addr, 0x04, data0x04, 8);
		u32 f = (frequencykHz + 2) / 4;
		if (2150000 < frequencykHz &&
		    tvSystem == SONY_FREIA_STV_ISDBS3) {
			// left
			cxd2878_wr(dev, dev->tuner_addr, 0x45, 0x02);
			cxd2878_wr(dev, dev->tuner_addr, 0x01, 0x03);
			u8 data0x0c[10] = { 0xfc, 0x32, 0x9e, 0x16, 0x00,
					    0x00, 0x00, 0xff, 0x00, 0x01 };
			data0x0c[4] = (u8)(f & 0xFF);
			data0x0c[5] = (u8)((f >> 8) & 0xFF);
			data0x0c[6] = (u8)((f >> 16) & 0xF);
			cxd2878_wrm(dev, dev->tuner_addr, 0x0c, data0x0c, 10);
		} else {
			cxd2878_wr(dev, dev->tuner_addr, 0x43, 0x04);
			cxd2878_wr(dev, dev->tuner_addr, 0x01, 0x01);
			u8 data0x0c[10] = { 0xfe, 0x22, 0x9e, 0x16, 0x00,
					    0x00, 0x00, 0xff, 0x00, 0x01 };
			data0x0c[4] = (u8)(f & 0xFF);
			data0x0c[5] = (u8)((f >> 8) & 0xFF);
			data0x0c[6] = (u8)((f >> 16) & 0xF);
			cxd2878_wrm(dev, dev->tuner_addr, 0x0c, data0x0c, 10);
		}
		msleep(10);
		cxd2878_wr(dev, dev->tuner_addr, 0x05, 0x00);
		cxd2878_wr(dev, dev->tuner_addr, 0x04, 0xc0);
	} else {
		ret = cxd2878_wr(dev, dev->tuner_addr, 0x01, 0x00);
		if (ret)
			goto err;
		if (dev->system == SONY_DTV_SYSTEM_J83B) {
			u8 cable_data[] = { 0xfc, 0x87, 0xcf };

			cxd2878_wrm(dev, dev->tuner_addr, 0x3c, cable_data, 3);
			cxd2878_wr(dev, dev->tuner_addr, 0x52, 0x78);
			cxd2878_wr(dev, dev->tuner_addr, 0x8b, 0x05);
		}

		u8 if_out_sel[] = { 0x12, 0xf9, 0x0f, 0x05, 0x44 };
		cxd2878_wrm(dev, dev->tuner_addr, 0x74, if_out_sel, 5);

		u8 cdata[] = { 0xc4, 0x40 };
		cxd2878_wrm(dev, dev->tuner_addr, 0x87, cdata, 2);

		cxd2878_wr(dev, dev->tuner_addr, 0x79, 0xa1);
		cxd2878_wr(dev, dev->tuner_addr, 0x7d, 0x00);
		cxd2878_wr(dev, dev->tuner_addr, 0x8d, 0x00);
		cxd2878_wr(dev, dev->tuner_addr, 0x8e, 0x08);
		u8 data0x91[] = { 0x0a, 0x0f };
		cxd2878_wrm(dev, dev->tuner_addr, 0x91, data0x91, 2);
		u8 data0x9c[] = { 0x90, 0x00 };
		cxd2878_wrm(dev, dev->tuner_addr, 0x9c, data0x9c, 2);
		u8 data0x5e[] = { 0xee, 0x02, 0x9e, 0x67, 0x00,
				  0x38, 0x1e, 0x02, 0x24 };
		data0x5e[4] = dev->base->config.tuner_xtal ==
					      SONY_ASCOT3_XTAL_24000KHz ?
				      0x03 :
				      0x02;
		cxd2878_wrm(dev, dev->tuner_addr, 0x5e, data0x5e, 9);
		ret = cxd2878_SetRegisterBits(dev, dev->tuner_addr, 0x67, 0x00,
					      0x02);
		if (ret)
			goto err;
		/*0x68~0x78*/
		u8 tmp[17];
		tmp[0] = 0x00;

		if (g_terr_param_table_cxd2857[tvSystem].RF_GAIN == AUTO)
			tmp[1] = 0x80;
		else
			tmp[1] = (u8)((g_terr_param_table_cxd2857[tvSystem]
					       .RF_GAIN
				       << 4) &
				      0x70);

		/* IF_BPF_GC setting */
		tmp[1] |= (u8)(g_terr_param_table_cxd2857[tvSystem].IF_BPF_GC &
			       0x0F);
		/* Setting for internal RFAGC (0x6A, 0x6B, 0x6C) */
		tmp[2] = 0x00; /* Normal operation */
		if (frequencykHz <= 172000) {
			tmp[3] = (u8)(g_terr_param_table_cxd2857[tvSystem]
					      .RFOVLD_DET_LV1_VL &
				      0x0F);
			tmp[4] = (u8)(g_terr_param_table_cxd2857[tvSystem]
					      .IFOVLD_DET_LV_VL &
				      0x07);
		} else if (frequencykHz <= 464000) {
			tmp[3] = (u8)(g_terr_param_table_cxd2857[tvSystem]
					      .RFOVLD_DET_LV1_VH &
				      0x0F);
			tmp[4] = (u8)(g_terr_param_table_cxd2857[tvSystem]
					      .IFOVLD_DET_LV_VH &
				      0x07);
		} else {
			tmp[3] = (u8)(g_terr_param_table_cxd2857[tvSystem]
					      .RFOVLD_DET_LV1_U &
				      0x0F);
			tmp[4] = (u8)(g_terr_param_table_cxd2857[tvSystem]
					      .IFOVLD_DET_LV_U &
				      0x07);
		}
		tmp[4] |= 0x30;
		/* Setting for IF frequency and bandwidth */
		/* IF filter center frequency offset (IF_BPF_F0) (0x6D) */
		tmp[5] = (u8)((g_terr_param_table_cxd2857[tvSystem].IF_BPF_F0
			       << 4) &
			      0x30);
		/* IF filter band width (BW) (0x6D) */
		tmp[5] |= (u8)(g_terr_param_table_cxd2857[tvSystem].BW & 0x03);
		/* IF frequency offset value (FIF_OFFSET) (0x6E) */
		tmp[6] = (u8)(g_terr_param_table_cxd2857[tvSystem].FIF_OFFSET &
			      0x1F);
		/* IF band width offset value (BW_OFFSET) (0x6F) */
		tmp[7] = (u8)(g_terr_param_table_cxd2857[tvSystem].BW_OFFSET &
			      0x1F);
		/* RF tuning frequency setting (0x70, 0x71, 0x72) */
		tmp[8] = (u8)(frequencykHz & 0xFF); /* FRF_L */
		tmp[9] = (u8)((frequencykHz >> 8) & 0xFF); /* FRF_M */
		tmp[10] = (u8)((frequencykHz >> 16) &
			       0x1F); /* FRF_H (bit[4:0]) */

		tmp[11] = 0xFF;
		tmp[12] = 0x11;
		ret = cxd2878_wrm(dev, dev->tuner_addr, 0x68, tmp, 13);
		if (ret)
			goto err;

		msleep(50);

		cxd2878_wr(dev, dev->tuner_addr, 0x88, 0x00);
		cxd2878_wr(dev, dev->tuner_addr, 0x87, 0xc0);
	}
	return 0;

err:
	dev_err(&dev->base->i2c->dev, "%s: Tuner cxd2857 tuner error !",
		KBUILD_MODNAME);
	return ret;
}

int cxd2857_init(struct cxd2878_dev *dev)
{
	int ret = 0;
	u8 tunerid = 0x00, rdata = 0x00;
	u8 data[20];

	ret = cxd2878_rdm(dev, dev->tuner_addr, 0x7F, &tunerid, 1);
	if (ret)
		goto err;
	dev_info(&dev->base->i2c->dev, "tuner id is 0x%x", (tunerid & 0xFC));

	//x_pon
	cxd2878_wr(dev, dev->tuner_addr, 0x01, 0x00);
	cxd2878_wr(dev, dev->tuner_addr, 0x67, 0x00);
	cxd2878_wr(dev, dev->tuner_addr, 0x43, 0x06);
	cxd2878_wr(dev, dev->tuner_addr, 0x45, 0x02);

	u8 dataT[3] = { 0x15, 0x00, 0x00 };
	cxd2878_wrm(dev, dev->tuner_addr, 0x5E, &dataT[0], 3);

	cxd2878_wr(dev, dev->tuner_addr, 0x0c, 0x14);
	cxd2878_wr(dev, dev->tuner_addr, 0x0d, 0x00);

	u8 cdata[2] = { 0x7a, 0x01 };
	cxd2878_wrm(dev, dev->tuner_addr, 0x99, cdata, 2);

	/*regs 0x81~0x94*/
	data[0] = dev->base->config.tuner_xtal == SONY_ASCOT3_XTAL_24000KHz ?
			  0x18 :
			  0x10; //frequency setting for crystal oscillator(0x81)
	/*Driver current setting for crystal oscillator (0x82)*/
	/*Load capacitance setting for crystal oscillator (0x83)*/

	data[1] =
		0x84; // if use extra reference ,0x00 ; if use internal 0x80|(xosc_sel&0x1F)
	/*setting for REFOUT signal output(0x84)*/

	data[1] = 0x84;
	data[2] = 0xa4;
	data[3] = 0x80;
	/* GPIO0, GPIO1 port setting (0x85, 0x86) */
	/* GPIO setting should be done by sony_ascot3_SetGPO after initialization */
	data[4] = 0x01;
	if (dev->base->config.tuner_index > 1) {
		data[1] = 0;
		data[2] = 0;
		data[3] = 0;
		data[4] = 0x00;
	}
	data[5] = 0x10;

	/* Clock enable for internal logic block (0x87) */
	data[6] = 0xc4;

	/* Start CPU boot-up (0x88) */
	data[7] = 0x40;

	/* For burst-write (0x89) */
	data[8] = 0x10;

	/* Setting for internal RFAGC (0x8A, 0x8B, 0x8C) */
	data[9] = 0x00;
	data[10] = 0x45;
	data[11] = 0x75;
	/* Setting for analog block (0x8D) */
	data[12] = 0x07;

	/* Initial setting for internal analog block (0x8E, 0x8F, 0x90, 0x91, 0x92, 0x93, 0x94) */
	data[13] = 0x08;
	data[14] = 0x00;
	data[15] = 0x00;
	data[16] = 0x10;
	data[17] = 0x20;
	data[18] = 0x0A;
	data[19] = 0x00;

	ret = cxd2878_wrm(dev, dev->tuner_addr, 0x81, data, 20);
	if (ret)
		goto err;

	cxd2878_wr(dev, dev->tuner_addr, 0x9b, 0x00);

	msleep(10);
	/* Check CPU_STT (0x1A) */
	cxd2878_rdm(dev, dev->tuner_addr, 0x1A, &rdata, 1);
	if (rdata != 0x00) /* CPU_STT != 0x00 and CPU_ERR != 0x00 */
		goto err;
	cxd2878_wr(dev, dev->tuner_addr, 0x74, 0x12);
	cxd2878_wr(dev, dev->tuner_addr, 0x67, 0x00);
	cxd2878_wr(dev, dev->tuner_addr, 0x88, 0x00);
	cxd2878_wr(dev, dev->tuner_addr, 0x87, 0xc0);
	cxd2878_wr(dev, dev->tuner_addr, 0x80, 0x01);
	cxd2878_wr(dev, dev->tuner_addr, 0x41, 0x07);
	cxd2878_wr(dev, dev->tuner_addr, 0x42, 0x00);
	cxd2878_wr(dev, dev->tuner_addr, 0x46, 0x00);
	u8 tmp2[2] = { 0x02, 0x01 };
	cxd2878_wrm(dev, dev->tuner_addr, 0x7b, tmp2, 2);
	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: Tuner freia i2c error !",
		KBUILD_MODNAME);
	return ret;
}
