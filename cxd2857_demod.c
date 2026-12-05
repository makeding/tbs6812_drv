// SPDX-License-Identifier: GPL-2.0-or-later
#include "cxd2857_internal.h"

static int cxd2878_setstreamoutput(struct cxd2878_dev *dev, int enable)
{
	int ret;
	u8 data = 0;
	/* slave    Bank    Addr    Bit    default    Name
	 * ---------------------------------------------------
	 * <SLV-T>  00h     A9h     [1:0]  2'b0       OREG_TSTLVALPSEL
	 */

	/* Set SLV-T Bank : 0x00 */
	if (cxd2878_wr(dev, dev->slvt, 0x00, 0x00) != 0) {
		goto err;
	}
	if (cxd2878_wr(dev, dev->slvt, 0xfe, 0x01) != 0) {
		goto err;
	}
	if (cxd2878_rdm(dev, dev->slvt, 0xA9, &data, 1) != 0) {
		goto err;
	}

	if ((data & 0x03) == 0x00) {
		/* TS output */
		/* Set SLV-T Bank : 0x00 */
		if (cxd2878_wr(dev, dev->slvt, 0x00, 0x00) != 0) {
			goto err;
		}
		/* Enable TS output */
		if (cxd2878_wr(dev, dev->slvt, 0xC3, enable ? 0x00 : 0x01) !=
		    0) {
			goto err;
		}
	} else if (data & 0x01) {
		/* TLV output */
		/* Set SLV-T Bank : 0x01 */
		if (cxd2878_wr(dev, dev->slvt, 0x00, 0x01) != 0) {
			goto err;
		}
		/* Enable TLV output */
		if (cxd2878_wr(dev, dev->slvt, 0xC0, enable ? 0x00 : 0x01) !=
		    0) {
			goto err;
		}
	}
	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: cxd2878_setstreamoutput error !",
		KBUILD_MODNAME);
	return ret;
}
static int cxd2878_setTSClkModeAndFreq(struct cxd2878_dev *dev)
{
	int ret;
	u8 serialTS;
	u8 tsRateCtrlOff = 0;
	u8 tsInOff = 0;

	struct sony_demod_ts_clk_configuration_t tsClkConfiguration;

	struct sony_demod_ts_clk_configuration_t serialTSClkSettings[2][6] = {
		{
			/* Gated Clock */
			/* OSERCKMODE  OSERDUTYMODE  OTSCKPERIOD  OREG_CKSEL_TSTLVIF                         */
			{ 3, 1, 8, 0 }, /* High Freq, full rate */
			{ 3, 1, 8, 1 }, /* Mid Freq,  full rate */
			{ 3, 1, 8, 2 }, /* Low Freq,  full rate */
			{ 0, 2, 16, 0 }, /* High Freq, half rate */
			{ 0, 2, 16, 1 }, /* Mid Freq,  half rate */
			{ 0, 2, 16, 2 } /* Low Freq,  half rate */
		},
		{
			/* Continuous Clock */
			/* OSERCKMODE  OSERDUTYMODE  OTSCKPERIOD  OREG_CKSEL_TSTLVIF                         */
			{ 1, 1, 8, 0 }, /* High Freq, full rate */
			{ 1, 1, 8, 1 }, /* Mid Freq,  full rate */
			{ 1, 1, 8, 2 }, /* Low Freq,  full rate */
			{ 2, 2, 16, 0 }, /* High Freq, half rate */
			{ 2, 2, 16, 1 }, /* Mid Freq,  half rate */
			{ 2, 2, 16, 2 } /* Low Freq,  half rate */
		}
	};

	struct sony_demod_ts_clk_configuration_t parallelTSClkSetting = {
		/* OSERCKMODE  OSERDUTYMODE  OTSCKPERIOD  OREG_CKSEL_TSTLVIF */
		0, 0, 8, 1
	};
	/* NOTE: For ISDB-S3, OREG_CKSEL_TSTLVIF should be 1 */

	//    struct sony_demod_ts_clk_configuration_t backwardsCompatibleSerialTSClkSetting [2] =
	//   {  /* OSERCKMODE  OSERDUTYMODE  OTSCKPERIOD  OREG_CKSEL_TSTLVIF                         */
	//       {      3,          1,            8,             1        }, /* Gated Clock          */
	//      {      1,          1,            8,             1        }  /* Continuous Clock     */
	//   };

	//    struct sony_demod_ts_clk_configuration_t backwardsCompatibleParallelTSClkSetting =
	//    {  /* OSERCKMODE  OSERDUTYMODE  OTSCKPERIOD  OREG_CKSEL_TSTLVIF */
	//               0,          0,            8,             1
	//   };

	ret = cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	if (ret)
		goto err;
	ret = cxd2878_rdm(dev, dev->slvt, 0xC4, &serialTS, 1);
	if (ret)
		goto err;
	if ((dev->system == SONY_DTV_SYSTEM_ISDBT) ||
	    (dev->system == SONY_DTV_SYSTEM_ISDBC) ||
	    (dev->system == SONY_DTV_SYSTEM_ISDBS) ||
	    (dev->system == SONY_DTV_SYSTEM_ISDBS3))
		tsRateCtrlOff = 1;
	if (dev->system == SONY_DTV_SYSTEM_ISDBS3)
		tsInOff = 1;

	cxd2878_SetRegisterBits(dev, dev->slvt, 0xD3, tsRateCtrlOff, 0x01);
	cxd2878_SetRegisterBits(dev, dev->slvt, 0xDE, tsInOff, 0x01);
	cxd2878_SetRegisterBits(dev, dev->slvt, 0xDA, 0x00, 0x01);
	if (serialTS & 0x80) {
		/* Serial TS */
		tsClkConfiguration = serialTSClkSettings[1][1];
	} else {
		/* Parallel TS */
		tsClkConfiguration = parallelTSClkSetting;
		tsClkConfiguration.tsClkPeriod = 0x08;
	}

	if (serialTS & 0x80) {
		/* Serial TS, so set serial TS specific registers */

		/* slave	Bank	Addr	Bit    default	  Name
		 * -----------------------------------------------------
		 * <SLV-T>	00h 	C4h 	[1:0]  2'b01	  OSERCKMODE
		 */
		cxd2878_SetRegisterBits(dev, dev->slvt, 0xC4,
					tsClkConfiguration.serialClkMode, 0x03);

		/* slave	Bank	Addr	Bit    default	  Name
		 * -------------------------------------------------------
		 * <SLV-T>	00h 	D1h 	[1:0]  2'b01	  OSERDUTYMODE
		 */
		cxd2878_SetRegisterBits(dev, dev->slvt, 0xD1,
					tsClkConfiguration.serialDutyMode,
					0x03);
	}

	ret = cxd2878_wr(dev, dev->slvt, 0xD9, tsClkConfiguration.tsClkPeriod);
	if (ret)
		goto err;
	/* Disable TS IF Clock */
	/* slave    Bank    Addr    Bit    default    Name
	 * -------------------------------------------------------
	 * <SLV-T>  00h     32h     [0]    1'b1       OREG_CK_TSTLVIF_EN
	 */
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x32, 0x00, 0x01);

	/* slave    Bank    Addr    Bit    default    Name
	 * -------------------------------------------------------
	 * <SLV-T>  00h     33h     [1:0]  2'b01      OREG_CKSEL_TSTLVIF
	 */
		cxd2878_SetRegisterBits(dev, dev->slvt, 0x33,
				tsClkConfiguration.clkSelTSIf, 0x03);

	/* Enable TS IF Clock */
	/* slave    Bank    Addr    Bit    default    Name
	 * -------------------------------------------------------
	 * <SLV-T>  00h     32h     [0]    1'b1       OREG_CK_TSTLVIF_EN
	 */
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x32, 0x01, 0x01);
	/* Set parity period enable / disable based on backwards compatible TS configuration.
         * These registers are set regardless of broadcasting system for simplicity.
         */
	/* Enable parity period for DVB-T */
	/* Set SLV-T Bank : 0x10 */
	ret = cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
	if (ret)
		goto err;

	/* slave    Bank    Addr    Bit    default    Name
	 * ---------------------------------------------------------------
	 * <SLV-T>  10h     66h     [0]    1'b1       OREG_TSIF_PCK_LENGTH
	 */
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x66, 0x01, 0x01);

	/* Enable parity period for DVB-C (but affect to ISDB-C/J.83B) */
	/* Set SLV-T Bank : 0x40 */
	ret = cxd2878_wr(dev, dev->slvt, 0x00, 0x40);
	if (ret)
		goto err;

	/* slave    Bank    Addr    Bit    default    Name
	 * ---------------------------------------------------------------
	 * <SLV-T>  40h     66h     [0]    1'b1       OREG_TSIF_PCK_LENGTH
	 */
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x66, 0x01, 0x01);

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: set TSClkModeAndFreq error !",
		KBUILD_MODNAME);
	return ret;
}
static int cxd2878_setTLVClkModeAndFreq(struct cxd2878_dev *dev)
{
	int ret;
	u8 serialTLV;

	struct sony_demod_ts_clk_configuration_t tlvClkConfiguration;

	struct sony_demod_ts_clk_configuration_t serialTLVClkSettings[2][6] = {
		{
			/* Gated Clock */
			{ 3, 1, 0, 3 }, /* High Freq, full rate */
			{ 3, 1, 1, 4 }, /* Mid Freq,  full rate */
			{ 3, 1, 2, 5 }, /* Low Freq,  full rate */
			{ 0, 2, 0, 3 }, /* High Freq, half rate */
			{ 0, 2, 1, 4 }, /* Mid Freq,  half rate */
			{ 0, 2, 2, 5 } /* Low Freq,  half rate */
		},
		{
			/* Continuous Clock */
			{ 1, 1, 0, 3 }, /* High Freq, full rate */
			{ 1, 1, 1, 4 }, /* Mid Freq,  full rate */
			{ 1, 1, 2, 5 }, /* Low Freq,  full rate */
			{ 2, 2, 0, 3 }, /* High Freq, half rate */
			{ 2, 2, 1, 4 }, /* Mid Freq,  half rate */
			{ 2, 2, 2, 5 } /* Low Freq,  half rate */
		}
	};

	struct sony_demod_ts_clk_configuration_t parallelTLVClkSetting = { 1, 1,
									   2,
									   4 };
	struct sony_demod_ts_clk_configuration_t
		twoBitParallelTLVClkSetting[3] = {
			{ 0, 0, 0, 3 },
			{ 0, 0, 1, 4 },
			{ 0, 0, 2, 5 },
		};
	ret = cxd2878_wr(dev, dev->slvt, 0x00, 0x01);
	if (ret)
		goto err;
	ret = cxd2878_rdm(dev, dev->slvt, 0xC1, &serialTLV, 1);
	if (ret)
		goto err;
	u8 twoBitParallel;
	ret = cxd2878_rdm(dev, dev->slvt, 0xCF, &twoBitParallel, 1);
	if (ret)
		goto err;
	if ((dev->system == SONY_DTV_SYSTEM_ISDBS3) && (serialTLV & 0x80))
		cxd2878_SetRegisterBits(dev, dev->slvt, 0xE7, 0x00, 0x01);
	else
		cxd2878_SetRegisterBits(dev, dev->slvt, 0xE7, 0x01, 0x01);
	if (serialTLV & 0x80) {
		/* Serial TLV */
		/* Intentional fall through */
		tlvClkConfiguration = serialTLVClkSettings[1][1];
	} else {
		/* Parallel TLV */
		if (twoBitParallel & 0x01) {
			tlvClkConfiguration = twoBitParallelTLVClkSetting[1];
		} else {
			tlvClkConfiguration = parallelTLVClkSetting;
			cxd2878_SetBankAndRegisterBits(dev, dev->slvt, 0x01,
						       0xc1, 0x00, 0x80);
			cxd2878_SetBankAndRegisterBits(dev, dev->slvt, 0x01,
						       0xcf, 0x00, 0x01);
		}
	}

	cxd2878_wr(dev, dev->slvt, 0x00, 0x56);
	ret = cxd2878_SetRegisterBits(dev, dev->slvt, 0x83,
				      tlvClkConfiguration.clkSelTSIf, 0x07);

	if (serialTLV & 0x80) {
		cxd2878_wr(dev, dev->slvt, 0x00, 0x01);
		cxd2878_SetRegisterBits(dev, dev->slvt, 0xC1,
					tlvClkConfiguration.serialClkMode,
					0x03);
		cxd2878_SetRegisterBits(dev, dev->slvt, 0xCC,
					tlvClkConfiguration.serialDutyMode,
					0x03);
	}
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x32, 0x00, 0x01);
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x33,
				tlvClkConfiguration.tsClkPeriod, 0x03);
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x32, 0x01, 0x01);
	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: set TLVClkModeAndFreq error !",
		KBUILD_MODNAME);
	return ret;
}
static int cxd2878_setTSDataPinHiZ(struct cxd2878_dev *dev, u8 enable)
{
	u8 data = 0, tsDataMask = 0;
	int ret = 0;

	/* slave    Bank    Addr    Bit    default    Name
     * ---------------------------------------------------
     * <SLV-T>  00h     A9h     [0]    1'b0       OREG_TSTLVSEL
     *
     * <SLV-T>  00h     C4h     [7]    1'b0       OSERIALEN
     * <SLV-T>  00h     C4h     [3]    1'b1       OSEREXCHGB7
     *
     * <SLV-T>  01h     C1h     [7]    1'b0       OTLV_SERIALEN
     * <SLV-T>  01h     C1h     [3]    1'b1       OTLV_SEREXCHGB7
     * <SLV-T>  01h     CFh     [0]    1'b0       OTLV_PAR2SEL
     * <SLV-T>  01h     EAh     [6:4]  3'b1       OTLV_PAR2_B1SET
     * <SLV-T>  01h     EAh     [2:0]  3'b0       OTLV_PAR2_B0SET
     */
	/* Set SLV-T Bank : 0x00 */
	if (cxd2878_wr(dev, dev->slvt, 0x00, 0x00) != 0) {
		goto err;
	}

	if (cxd2878_rdm(dev, dev->slvt, 0xA9, &data, 1) != 0) {
		goto err;
	}

	if (data & 0x01) {
		/* TLV output */
		/* Set SLV-T Bank : 0x01 */
		if (cxd2878_wr(dev, dev->slvt, 0x00, 0x01) != 0) {
			goto err;
		}

		if (cxd2878_rdm(dev, dev->slvt, 0xC1, &data, 1) != 0) {
			goto err;
		}

		switch (data & 0x88) {
		case 0x80:
			/* Serial TLV, output from TSDATA0 */
			tsDataMask = 0x01;
			break;
		case 0x88:
			/* Serial TLV, output from TSDATA7 */
			tsDataMask = 0x80;
			break;
		case 0x08:
		case 0x00:
		default:
			/* Parallel TLV */
			if (cxd2878_rdm(dev, dev->slvt, 0xCF, &data, 1) != 0) {
				goto err;
			}
			if (data & 0x01) {
				/* TLV 2bit-parallel */
				if (cxd2878_rdm(dev, dev->slvt, 0xEA, &data,
						1) != 0) {
					goto err;
				}
				tsDataMask =
					(0x01 << (data & 0x07)); /* LSB pin */
				tsDataMask |= (0x01 << ((data >> 4) &
							0x07)); /* MSB pin */
			} else {
				/* TLV 8bit-parallel */
				tsDataMask = 0xFF;
			}
			break;
		}
	} else

	{
		/* TS output */
		if (cxd2878_rdm(dev, dev->slvt, 0xC4, &data, 1) != 0) {
			goto err;
		}

		switch (data & 0x88) {
		case 0x80:
			/* Serial TS, output from TSDATA0 */
			tsDataMask = 0x01;
			break;
		case 0x88:
			/* Serial TS, output from TSDATA7 */
			tsDataMask = 0x80;
			break;
		case 0x08:
		case 0x00:
		default:
			/* Parallel TS */
			tsDataMask = 0xFF;
			break;
		}
	}
	/* slave	Bank	Addr	Bit    default	  Name
	 * ---------------------------------------------------
	 * <SLV-T>	 00h	81h    [7:0]	8'hFF	OREG_TSDATA_HIZ
	 */
	/* Set SLV-T Bank : 0x00 */
	if (cxd2878_wr(dev, dev->slvt, 0x00, 0x00) != 0) {
		goto err;
	}

	if (cxd2878_SetRegisterBits(dev, dev->slvt, 0x81,
				    (u8)(enable ? 0xFF : 0x00),
				    tsDataMask) != 0) {
		goto err;
	}

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: cxd2878_setTSDataPinHiZ error !",
		KBUILD_MODNAME);
	return ret;
}
int cxd2878_sleep(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;

	if (dev->state == SONY_DEMOD_STATE_ACTIVE) {
		cxd2878_setstreamoutput(dev, 0);
		cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
		cxd2878_SetRegisterBits(dev, dev->slvt, 0x80, 0x1F, 0x1F);
		cxd2878_setTSDataPinHiZ(dev, 1);

		switch (dev->system) {
		case SONY_DTV_SYSTEM_DVBT: {
			u8 data[] = { 0x01, 0x02 };
			cxd2878_wr(dev, dev->slvt, 0x00, 0x17);
			cxd2878_wrm(dev, dev->slvt, 0x38, data, 2);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x18);
			cxd2878_wr(dev, dev->slvt, 0x31, 0x00);
			goto sleep_terr_common;
		}
		case SONY_DTV_SYSTEM_DVBT2:
			cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
			cxd2878_wr(dev, dev->slvt, 0xa5, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x13);
			cxd2878_wr(dev, dev->slvt, 0x83, 0x40);
			cxd2878_wr(dev, dev->slvt, 0x86, 0x21);
			cxd2878_wr(dev, dev->slvt, 0x9f, 0xfb);
			goto sleep_terr_common;
		case SONY_DTV_SYSTEM_DVBC:
			cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
			cxd2878_wr(dev, dev->slvt, 0xa3, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x48);
			cxd2878_wr(dev, dev->slvt, 0x2c, 0x01);
sleep_terr_common:
			cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x18, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x49, 0x33);
			cxd2878_wr(dev, dev->slvt, 0x4b, 0x21);
			cxd2878_wr(dev, dev->slvt, 0xfe, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x2c, 0x00);
			cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x17, 0x01);
			break;
		case SONY_DTV_SYSTEM_ISDBC:
			cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
			cxd2878_wr(dev, dev->slvt, 0xa3, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x48);
			cxd2878_wr(dev, dev->slvt, 0x2c, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x40);
			cxd2878_wr(dev, dev->slvt, 0x14, 0x1f);
			cxd2878_wr(dev, dev->slvt, 0x1e, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x18, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x49, 0x33);
			cxd2878_wr(dev, dev->slvt, 0x4b, 0x21);
			cxd2878_wr(dev, dev->slvt, 0xfe, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x2c, 0x00);
			cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x17, 0x01);
			break;
		case SONY_DTV_SYSTEM_J83B: {
			u8 rates[] = { 0x09, 0x9a, 0x00, 0xee };

			cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
			cxd2878_wr(dev, dev->slvt, 0xa3, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x40);
			cxd2878_wr(dev, dev->slvt, 0x21, 0x00);
			cxd2878_wr(dev, dev->slvt, 0xc3, 0x00);
			cxd2878_wr(dev, dev->slvt, 0xb3, 0x02);
			cxd2878_wr(dev, dev->slvt, 0x1e, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x8e, 0x0e);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x41);
			cxd2878_wr(dev, dev->slvt, 0xcf, 0x77);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x40);
			cxd2878_wr(dev, dev->slvt, 0x14, 0x1f);
			cxd2878_wrm(dev, dev->slvt, 0x26, rates, 4);
			cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x18, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x49, 0x33);
			cxd2878_wr(dev, dev->slvt, 0x4b, 0x21);
			cxd2878_wr(dev, dev->slvt, 0xfe, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x2c, 0x00);
			cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x17, 0x01);
			break;
		}
		case SONY_DTV_SYSTEM_ISDBT: {
			cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
			cxd2878_wr(dev, dev->slvt, 0x69, 0x05);
			cxd2878_wr(dev, dev->slvt, 0x6B, 0x07);
			cxd2878_wr(dev, dev->slvt, 0x9D, 0x14);
			cxd2878_wr(dev, dev->slvt, 0xD3, 0x00);
			cxd2878_wr(dev, dev->slvt, 0xED, 0x01);
			cxd2878_wr(dev, dev->slvt, 0xE2, 0x4E);
			cxd2878_wr(dev, dev->slvt, 0xF2, 0x03);
			cxd2878_wr(dev, dev->slvt, 0xDE, 0x32);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x15);
			cxd2878_wr(dev, dev->slvt, 0xDE, 0x03);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x17);
			u8 data0[2] = { 0x01, 0x02 };
			cxd2878_wrm(dev, dev->slvt, 0x38, data0, 2);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x1E);
			cxd2878_wr(dev, dev->slvt, 0x73, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x63);
			cxd2878_wr(dev, dev->slvt, 0x81, 0x01);

			/* Set SLV-X Bank : 0x00 */
			cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
			/* TADC setting */
			cxd2878_wr(dev, dev->slvx, 0x18, 0x01);
			/* Set SLV-T Bank : 0x00 */
			cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
			/* TADC setting */
			cxd2878_wr(dev, dev->slvt, 0x49, 0x33);
			/* TADC setting */
			cxd2878_wr(dev, dev->slvt, 0x4B, 0x21);
			/* Demodulator SW reset */
			cxd2878_wr(dev, dev->slvt, 0xFE, 0x01);
			/* Disable demodulator clock */
			cxd2878_wr(dev, dev->slvt, 0x2C, 0x00);
			/* Set tstlv mode to default */
			cxd2878_wr(dev, dev->slvt, 0xA9, 0x00);
			/* Set demodulator mode to default */
			cxd2878_wr(dev, dev->slvx, 0x17, 0x01);
			break;
		}
		case SONY_DTV_SYSTEM_DVBS:
		case SONY_DTV_SYSTEM_DVBS2:
		case SONY_DTV_SYSTEM_ISDBS:
			cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x18, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x6a, 0x11);
			cxd2878_wr(dev, dev->slvt, 0x4b, 0x21);
			cxd2878_wr(dev, dev->slvx, 0x28, 0x13);
			cxd2878_wr(dev, dev->slvt, 0xfe, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x2c, 0x00);
			cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x2d, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x17, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x00, 0xa0);
			cxd2878_wr(dev, dev->slvt, 0xd7, 0xa0);
			break;
		case SONY_DTV_SYSTEM_ISDBS3: {
			cxd2878_wr(dev, dev->slvt, 0x00, 0xa3);
			u8 datax43[2] = { 0x0a, 0x0a };
			cxd2878_wrm(dev, dev->slvt, 0x43, datax43, 2);
			cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x18, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x6a, 0x11);
			cxd2878_wr(dev, dev->slvt, 0x4b, 0x21);
			cxd2878_wr(dev, dev->slvx, 0x28, 0x13);
			cxd2878_wr(dev, dev->slvt, 0xfe, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x2c, 0x00);
			cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
			cxd2878_wr(dev, dev->slvt, 0x2d, 0x00);
			cxd2878_wr(dev, dev->slvx, 0x17, 0x01);
			cxd2878_wr(dev, dev->slvt, 0x00, 0xa0);
			cxd2878_wr(dev, dev->slvt, 0xd7, 0xa0);
			break;
		}
		default:
			break;
		}
	}

	dev->state = SONY_DEMOD_STATE_SLEEP;
	dev->tuner_state = SONY_TUNER_STATE_NONE;
	dev->system = SONY_DTV_SYSTEM_UNKNOWN;

	return 0;
}
int cxd2878_tuneEnd(struct cxd2878_dev *dev)
{
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_wr(dev, dev->slvt, 0xFE, 0x01);
	cxd2878_setstreamoutput(dev, 1);

	return 0;
}
static int SLtoAIT_BandSetting(struct cxd2878_dev *dev)
{
	int ret = 0;
	u8 data[3], dataxd9[2];

	u8 nominalRate_8[5] = { /* TRCG Nominal Rate [37:0] */
				0x11, 0xB8, 0x00, 0x00, 0x00
	};

	u8 itbCoef_8[14] = {
		/*  COEF01 COEF02 COEF11 COEF12 COEF21 COEF22 COEF31 COEF32 COEF41 COEF42 COEF51 COEF52 COEF61 COEF62 */
		0x2F, 0xBA, 0x28, 0x9B, 0x28, 0x9D, 0x28,
		0xA1, 0x29, 0xA5, 0x2A, 0xAC, 0x29, 0xB5
	};

	u8 nominalRate_7[5] = { /* TRCG Nominal Rate [37:0] */
				0x14, 0x40, 0x00, 0x00, 0x00
	};
	u8 itbCoef_7[14] = {
		/*  COEF01 COEF02 COEF11 COEF12 COEF21 COEF22 COEF31 COEF32 COEF41 COEF42 COEF51 COEF52 COEF61 COEF62 */
		0x30, 0xB1, 0x29, 0x9A, 0x28, 0x9C, 0x28,
		0xA0, 0x29, 0xA2, 0x2B, 0xA6, 0x2B, 0xAD
	};
	u8 nominalRate_6[5] = { /* TRCG Nominal Rate [37:0] */
				0x17, 0xA0, 0x00, 0x00, 0x00
	};
	u8 itbCoef_6[14] = {
		/*  COEF01 COEF02 COEF11 COEF12 COEF21 COEF22 COEF31 COEF32 COEF41 COEF42 COEF51 COEF52 COEF61 COEF62 */
		0x31, 0xA8, 0x29, 0x9B, 0x27, 0x9C, 0x28,
		0x9E, 0x29, 0xA4, 0x29, 0xA2, 0x29, 0xA8
	};
	ret = cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
	if (ret)
		goto err;
	switch (dev->bandwidth) {
	case SONY_DTV_BW_8_MHZ:
		cxd2878_wrm(dev, dev->slvt, 0x9F, nominalRate_8, 5);
		cxd2878_wrm(dev, dev->slvt, 0xA6, itbCoef_8, 14);
		data[0] = (u8)((dev->iffreqConfig.configISDBT_8 >> 16) & 0xFF);
		data[1] = (u8)((dev->iffreqConfig.configISDBT_8 >> 8) & 0xFF);
		data[2] = (u8)(dev->iffreqConfig.configISDBT_8 & 0xFF);
		cxd2878_wrm(dev, dev->slvt, 0xB6, data, 3);
		cxd2878_wr(dev, dev->slvt, 0xD7, 0x00);
		dataxd9[0] = 0x13;
		dataxd9[1] = 0xFC;
		cxd2878_wrm(dev, dev->slvt, 0xD9, dataxd9, 2);
		cxd2878_wr(dev, dev->slvt, 0x00, 0x12);
		cxd2878_wr(dev, dev->slvt, 0x71, 3);
		cxd2878_wr(dev, dev->slvt, 0x00, 0x15);
		cxd2878_wr(dev, dev->slvt, 0xBE, 3);
		break;
	case SONY_DTV_BW_7_MHZ:
		cxd2878_wrm(dev, dev->slvt, 0x9F, nominalRate_7, 5);
		cxd2878_wrm(dev, dev->slvt, 0xA6, itbCoef_7, 14);

		data[0] = (u8)((dev->iffreqConfig.configISDBT_7 >> 16) & 0xFF);
		data[1] = (u8)((dev->iffreqConfig.configISDBT_7 >> 8) & 0xFF);
		data[2] = (u8)(dev->iffreqConfig.configISDBT_7 & 0xFF);
		cxd2878_wrm(dev, dev->slvt, 0xB6, data, 3);
		cxd2878_wr(dev, dev->slvt, 0xD7, 0x00);
		dataxd9[0] = 0x1A;
		dataxd9[1] = 0xFA;
		cxd2878_wrm(dev, dev->slvt, 0xD9, dataxd9, 2);
		cxd2878_wr(dev, dev->slvt, 0x00, 0x12);
		cxd2878_wr(dev, dev->slvt, 0x71, 3);
		cxd2878_wr(dev, dev->slvt, 0x00, 0x15);
		cxd2878_wr(dev, dev->slvt, 0xBE, 2);
		break;
	case SONY_DTV_BW_6_MHZ:
		cxd2878_wrm(dev, dev->slvt, 0x9F, nominalRate_6, 5);
		cxd2878_wrm(dev, dev->slvt, 0xA6, itbCoef_6, 14);
		data[0] = (u8)((dev->iffreqConfig.configISDBT_6 >> 16) & 0xFF);
		data[1] = (u8)((dev->iffreqConfig.configISDBT_6 >> 8) & 0xFF);
		data[2] = (u8)(dev->iffreqConfig.configISDBT_6 & 0xFF);
		cxd2878_wrm(dev, dev->slvt, 0xB6, data, 3);
		cxd2878_wr(dev, dev->slvt, 0xD7, 0x04); // OREG_CHANNEL_WIDTH
		dataxd9[0] = 0x1F;
		dataxd9[1] = 0x79;
		cxd2878_wrm(dev, dev->slvt, 0xD9, dataxd9, 2);
		cxd2878_wr(dev, dev->slvt, 0x00, 0x12);
		cxd2878_wr(dev, dev->slvt, 0x71, 7);
		cxd2878_wr(dev, dev->slvt, 0x00, 0x15);
		cxd2878_wr(dev, dev->slvt, 0xBE, 2);
		break;
	default:
		goto err;
	}

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: SLtoAIT_BandSetting error !",
		KBUILD_MODNAME);
	return ret;
}
static int SLtoAIT(struct cxd2878_dev *dev)
{
	int ret = 0;

	ret = cxd2878_setTSClkModeAndFreq(dev);
	if (ret)
		goto err;
	ret = cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	if (ret)
		goto err;
	cxd2878_wr(dev, dev->slvx, 0x17, 0x06);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_wr(dev, dev->slvt, 0xA9, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x2C, 0x01);
	cxd2878_wr(dev, dev->slvt, 0x4B, 0x74);
	cxd2878_wr(dev, dev->slvt, 0x49, 0x00);
	cxd2878_wr(dev, dev->slvx, 0x18, 0x00);

	cxd2878_wr(dev, dev->slvt, 0x00, 0x11); //  SLtoAIT commonsetting
	cxd2878_wr(dev, dev->slvt, 0x6A, 0x50);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
	cxd2878_wr(dev, dev->slvt, 0xA5, 0x01);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);

	u8 dataxce[2] = { 0x00, 0x00 };
	cxd2878_wrm(dev, dev->slvt, 0xCE, dataxce, 2);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
	cxd2878_wr(dev, dev->slvt, 0x69, 0x04);
	cxd2878_wr(dev, dev->slvt, 0x6B, 0x03);
	cxd2878_wr(dev, dev->slvt, 0x9D, 0x50);
	cxd2878_wr(dev, dev->slvt, 0xD3, 0x06);
	cxd2878_wr(dev, dev->slvt, 0xED, 0x00);
	cxd2878_wr(dev, dev->slvt, 0xE2, 0xCE);
	cxd2878_wr(dev, dev->slvt, 0xF2, 0x13);
	cxd2878_wr(dev, dev->slvt, 0xDE, 0x2E);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x15);
	cxd2878_wr(dev, dev->slvt, 0xDE, 0x02);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x17);

	u8 datax38[2] = { 0x00, 0x03 };
	cxd2878_wrm(dev, dev->slvt, 0x38, datax38, 2);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x1E);
	cxd2878_wr(dev, dev->slvt, 0x73, 0x68);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x63);
	cxd2878_wr(dev, dev->slvt, 0x81, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x11);

	u8 datax33[3] = { 0x00, 0x03, 0x3B };
	cxd2878_wrm(dev, dev->slvt, 0x33, datax33, 3);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x60);

	u8 dataxa8[2] = { 0xB7, 0x1B };
	cxd2878_wrm(dev, dev->slvt, 0xA8, dataxa8, 2); //end

	SLtoAIT_BandSetting(dev);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x80, 0x08, 0x1F);

	cxd2878_setTSDataPinHiZ(dev, 0);

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: SLtoAIT error !", KBUILD_MODNAME);
	return ret;
}
static int SLtoAIS(struct cxd2878_dev *dev)
{
	int ret = 0;

	ret = cxd2878_setTSClkModeAndFreq(dev);
	if (ret)
		goto err;
	ret = cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	if (ret)
		goto err;
	cxd2878_wr(dev, dev->slvx, 0x17, 0x0c);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x2d, 0x00);
	cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x2c, 0x01);
	cxd2878_wr(dev, dev->slvx, 0x28, 0x31);
	cxd2878_wr(dev, dev->slvt, 0x4b, 0x31);
	cxd2878_wr(dev, dev->slvt, 0x6a, 0x00);
	cxd2878_wr(dev, dev->slvx, 0x18, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x20, 0x01);

	u8 dataxce[2] = { 0x00, 0x00 };
	cxd2878_wrm(dev, dev->slvt, 0xCE, dataxce, 2);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xae);
	u8 datax20[3] = { 0x07, 0x37, 0x0a };
	cxd2878_wrm(dev, dev->slvt, 0x20, datax20, 3);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xa0);
	cxd2878_wr(dev, dev->slvt, 0xd7, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x80, 0x10, 0x1F);
	cxd2878_setTSDataPinHiZ(dev, 0);

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: SLtoAIS error !", KBUILD_MODNAME);
	return ret;
}
static int SLtoAIS3(struct cxd2878_dev *dev)
{
	int ret = 0;
	u8 tlv_output = 1;

	if (tlv_output)
		ret = cxd2878_setTLVClkModeAndFreq(dev);
	else
		ret = cxd2878_setTSClkModeAndFreq(dev);
	if (ret)
		goto err;
	ret = cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	if (ret)
		goto err;
	cxd2878_wr(dev, dev->slvx, 0x17, 0x0d);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x2d, 0x00);
	cxd2878_wr(dev, dev->slvt, 0xa9, !!tlv_output);
	cxd2878_wr(dev, dev->slvt, 0x2c, 0x01);
	cxd2878_wr(dev, dev->slvx, 0x28, 0x31);
	cxd2878_wr(dev, dev->slvt, 0x4b, 0x31);
	cxd2878_wr(dev, dev->slvt, 0x6a, 0x00);
	cxd2878_wr(dev, dev->slvx, 0x18, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x20, 0x01);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xa3);

	u8 datax43[2] = { 0xb, 0xb };
	cxd2878_wrm(dev, dev->slvt, 0x43, datax43, 2);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xae);
	u8 datax46[2] = { 0x04, 0x91 };
	cxd2878_wrm(dev, dev->slvt, 0x46, datax46, 2);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xb6);
	cxd2878_wr(dev, dev->slvt, 0x74, 0x59);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xd5);
	u8 datax61[5] = { 0x48, 0xfe, 0x4e, 0x6e, 0xfe };
	cxd2878_wrm(dev, dev->slvt, 0x61, datax61, 5);
	u8 datax67[2] = { 0x4e, 0x6e };
	cxd2878_wrm(dev, dev->slvt, 0x67, datax67, 2);
	u8 datax90[3] = { 0x10, 0x03, 0x10 };
	cxd2878_wrm(dev, dev->slvt, 0x90, datax90, 3);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xd6);
	u8 datax18[2] = { 0x33, 0xeb };
	cxd2878_wrm(dev, dev->slvt, 0x18, datax18, 2);
	cxd2878_wr(dev, dev->slvt, 0x1c, 0x59);
	cxd2878_wr(dev, dev->slvt, 0x1e, 0x6e);
	u8 datax21[4] = { 0x4e, 0x80, 0x80, 0x10 };
	cxd2878_wrm(dev, dev->slvt, 0x21, datax21, 4);
	u8 datax51[3] = { 0xb3, 0xb3, 0xc3 };
	cxd2878_wrm(dev, dev->slvt, 0x51, datax51, 3);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xda);
	cxd2878_wr(dev, dev->slvt, 0xbc, 0x02);
	u8 dataxd6[2] = { 0x60, 0x70 };
	cxd2878_wrm(dev, dev->slvt, 0xd6, dataxd6, 2);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xae);
	u8 datax20[3] = { 0x08, 0x70, 0x64 };
	cxd2878_wrm(dev, dev->slvt, 0x20, datax20, 3);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xda);
	cxd2878_wr(dev, dev->slvt, 0xcb, 0x01);
	cxd2878_wr(dev, dev->slvt, 0xc1, 0x01);
	cxd2878_wr(dev, dev->slvt, 0x00, 0xa0);
	cxd2878_wr(dev, dev->slvt, 0xd7, 0x00);
	cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	cxd2878_SetRegisterBits(dev, dev->slvt, 0x80, 0x10, 0x1F);
	cxd2878_setTSDataPinHiZ(dev, 0);

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: SLtoAIS3 error !", KBUILD_MODNAME);
	return ret;
}
int cxd2878_set_isdbt(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	int ret = 0;

	if (dev->base->config.LED_switch)
		dev->base->config.LED_switch(dev->base->i2c, 5);

	dev->bandwidth = (enum sony_dtv_bandwidth_t)(c->bandwidth_hz / 1000000);
	if ((dev->state == SONY_DEMOD_STATE_ACTIVE) &&
	    (dev->system == SONY_DTV_SYSTEM_ISDBT)) {
		/* Demodulator Active and set to ISDB-T mode */
		cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
		cxd2878_wr(dev, dev->slvt, 0xc3, 0x01);
		SLtoAIT_BandSetting(dev);

	} else if ((dev->state == SONY_DEMOD_STATE_ACTIVE) &&
		   (dev->system != SONY_DTV_SYSTEM_ISDBT)) {
		/* Demodulator Active but not ISDB-T mode */
		cxd2878_sleep(fe);
		dev->system = SONY_DTV_SYSTEM_ISDBT;
		SLtoAIT(dev);

	} else if (dev->state == SONY_DEMOD_STATE_SLEEP) {
		/* Demodulator in Sleep mode */
		dev->system = SONY_DTV_SYSTEM_ISDBT;

		SLtoAIT(dev);

	} else {
		goto err;
	}

	/* Update demodulator state */
	dev->state = SONY_DEMOD_STATE_ACTIVE;

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: set isdbt error !", KBUILD_MODNAME);
	return ret;
}

/* DVB-T/T2 register sequences adapted
int cxd2878_set_dvbt(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	bool t2 = c->delivery_system == SYS_DVBT2;
	enum sony_dtv_bandwidth_t bw;
	u8 nominal[5] = { 0, 0, 0, 0, 0 };
	u8 coef6[] = { 0x31, 0xa8, 0x29, 0x9b, 0x27, 0x9c, 0x28, 0x9e, 0x29, 0xa4, 0x29, 0xa2, 0x29, 0xa8 };
	u8 coef7[] = { 0x30, 0xb1, 0x29, 0x9a, 0x28, 0x9c, 0x28, 0xa0, 0x29, 0xa2, 0x2b, 0xa6, 0x2b, 0xad };
	u8 coef8[] = { 0x2f, 0xba, 0x28, 0x9b, 0x28, 0x9d, 0x28, 0xa1, 0x29, 0xa5, 0x2a, 0xac, 0x29, 0xb5 };
	u8 *coef = coef6;
	u8 d7, d9[2], guard[2] = { 0x00, 0x03 };
	u8 adc[] = { 0x01, 0x01 }, tsif[] = { 0x00, 0x03, 0x3b };
	u8 data[3];
	u32 iff;
	int ret;

	switch (c->bandwidth_hz) {
	case 1700000:
		if (!t2) return -EINVAL;
		bw = SONY_DTV_BW_1_7_MHZ; iff = dev->iffreqConfig.configDVBT2_1_7;
		nominal[0] = 0x1a; nominal[1] = 0x03; nominal[2] = 0xe8;
		nominal[3] = 0x8c; nominal[4] = 0xb3; d7 = 0x03;
		break;
	case 5000000:
		bw = SONY_DTV_BW_5_MHZ; iff = t2 ? dev->iffreqConfig.configDVBT2_5 : dev->iffreqConfig.configDVBT_5;
		nominal[0] = 0x21; nominal[1] = nominal[2] = nominal[3] = nominal[4] = 0x99;
		d7 = 0x06; d9[0] = 0x2c; d9[1] = 0xc2; break;
	case 6000000:
		bw = SONY_DTV_BW_6_MHZ; iff = t2 ? dev->iffreqConfig.configDVBT2_6 : dev->iffreqConfig.configDVBT_6;
		nominal[0] = 0x1c; d7 = 0x04; d9[0] = 0x25; d9[1] = 0x4c; break;
	case 7000000:
		bw = SONY_DTV_BW_7_MHZ; iff = t2 ? dev->iffreqConfig.configDVBT2_7 : dev->iffreqConfig.configDVBT_7;
		nominal[0] = 0x18; d7 = 0x02; d9[0] = 0x1f; d9[1] = 0xf8; coef = coef7; break;
	case 8000000:
		bw = SONY_DTV_BW_8_MHZ; iff = t2 ? dev->iffreqConfig.configDVBT2_8 : dev->iffreqConfig.configDVBT_8;
		nominal[0] = 0x15; d7 = 0x00; d9[0] = 0x15; d9[1] = 0x28;
		guard[0] = 0x01; guard[1] = 0x02; coef = coef8; break;
	default: return -EINVAL;
	}
	if (dev->state == SONY_DEMOD_STATE_ACTIVE)
		cxd2878_sleep(fe);
	dev->system = t2 ? SONY_DTV_SYSTEM_DVBT2 : SONY_DTV_SYSTEM_DVBT;
	dev->bandwidth = bw;
	ret = cxd2878_setTSClkModeAndFreq(dev);
	ret |= cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x17, t2 ? 0x02 : 0x01);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x2c, 0x01);
	ret |= cxd2878_wr(dev, dev->slvt, 0x4b, 0x74);
	ret |= cxd2878_wr(dev, dev->slvt, 0x49, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x18, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
	ret |= cxd2878_wr(dev, dev->slvt, 0x6a, 0x50);
	ret |= cxd2878_wrm(dev, dev->slvt, 0x33, tsif, sizeof(tsif));
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_wrm(dev, dev->slvt, 0xce, adc, sizeof(adc));
	if (t2) {
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x13);
		ret |= cxd2878_wr(dev, dev->slvt, 0x83, 0x10);
		ret |= cxd2878_wr(dev, dev->slvt, 0x86, 0x34);
		ret |= cxd2878_wr(dev, dev->slvt, 0x9f, 0xd8);
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x23);
		ret |= cxd2878_wr(dev, dev->slvt, 0xdb, 0x01);
		ret |= cxd2878_wr(dev, dev->slvt, 0xad, c->stream_id == NO_STREAM_ID_FILTER ? 0 : 1);
		ret |= cxd2878_wr(dev, dev->slvt, 0xaf, c->stream_id & 0xff);
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x2e);
		ret |= cxd2878_wr(dev, dev->slvt, 0x10, 0x00);
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x2b);
		ret |= cxd2878_wr(dev, dev->slvt, 0x9d, 0x2e);
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x20);
	} else {
		u8 reg[] = { 0x01, 0x14 };
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x18);
		ret |= cxd2878_wr(dev, dev->slvt, 0x31, 0x01);
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x13);
		ret |= cxd2878_wrm(dev, dev->slvt, 0x9c, reg, sizeof(reg));
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
		ret |= cxd2878_wr(dev, dev->slvt, 0x67, 0x00);
	}
	ret |= cxd2878_wrm(dev, dev->slvt, 0x9f, nominal, sizeof(nominal));
	if (t2) {
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x27);
		ret |= cxd2878_wr(dev, dev->slvt, 0x7a, bw == SONY_DTV_BW_1_7_MHZ ? 0x03 : 0x00);
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
	}
	ret |= cxd2878_wr(dev, dev->slvt, 0xa5, bw == SONY_DTV_BW_1_7_MHZ ? 0 : 1);
	if (bw != SONY_DTV_BW_1_7_MHZ)
		ret |= cxd2878_wrm(dev, dev->slvt, 0xa6, coef, sizeof(coef6));
	data[0] = iff >> 16; data[1] = iff >> 8; data[2] = iff;
	ret |= cxd2878_wrm(dev, dev->slvt, 0xb6, data, sizeof(data));
	ret |= cxd2878_wr(dev, dev->slvt, 0xd7, d7);
	if (!t2) {
		ret |= cxd2878_wrm(dev, dev->slvt, 0xd9, d9, sizeof(d9));
		ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x17);
		ret |= cxd2878_wrm(dev, dev->slvt, 0x38, guard, sizeof(guard));
	}
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_SetRegisterBits(dev, dev->slvt, 0x80, 0x08, 0x1f);
	ret |= cxd2878_setTSDataPinHiZ(dev, 0);
	dev->state = SONY_DEMOD_STATE_ACTIVE;
	return ret;
}

static void cxd2878_set_tsid(struct dvb_frontend *fe, u32 stream_id)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	/* ISDB-S output selects one TS; without an explicit ID use slot 0. */
	if (stream_id == NO_STREAM_ID_FILTER)
		stream_id = 0;
	cxd2878_wr(dev, dev->slvt, 0x00, 0xc0);
	u8 data[3] = { stream_id >> 8, stream_id & 0xff,
		       stream_id < 8 /* relative TS number */ };
	cxd2878_wrm(dev, dev->slvt, 0xe9, data, 3);
}

/* DVB-C Annex A: Sony CXD28xx SLtoAC and SLtoAC_BandSetting. */
int cxd2878_set_dvbc(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	u8 coeff6[] = { 0x31, 0xa8, 0x29, 0x9b, 0x27, 0x9c, 0x28,
		       0x9e, 0x29, 0xa4, 0x29, 0xa2, 0x29, 0xa8 };
	u8 coeff8[] = { 0x29, 0x9a, 0x28, 0x9e, 0x2f, 0xb9, 0x27,
		       0xa5, 0x28, 0xa9, 0x2b, 0xb0, 0x08, 0xd6 };
	u8 tsif[] = { 0x00, 0x03, 0x3b };
	u8 adc[] = { 0x01, 0x01 };
	u8 rate[] = { 0x00, 0x00, 0x00, 0xee };
	u32 iff;
	u8 ifdata[3];
	u8 *coeff;
	u8 nominal;
	enum sony_dtv_bandwidth_t bandwidth;
	int ret;

	switch (c->bandwidth_hz) {
	case 6000000:
		bandwidth = SONY_DTV_BW_6_MHZ;
		iff = dev->iffreqConfig.configDVBC_6;
		coeff = coeff6;
		nominal = 0x14;
		rate[0] = 0x07; rate[1] = 0x33;
		break;
	case 7000000:
		bandwidth = SONY_DTV_BW_7_MHZ;
		iff = dev->iffreqConfig.configDVBC_7;
		coeff = coeff8;
		nominal = 0x00;
		rate[0] = 0x08; rate[1] = 0x66;
		break;
	case 8000000:
		bandwidth = SONY_DTV_BW_8_MHZ;
		iff = dev->iffreqConfig.configDVBC_8;
		coeff = coeff8;
		nominal = 0x00;
		rate[0] = 0x09; rate[1] = 0x9a;
		break;
	default:
		return -EINVAL;
	}
	ifdata[0] = iff >> 16; ifdata[1] = iff >> 8; ifdata[2] = iff;
	if (dev->state == SONY_DEMOD_STATE_ACTIVE)
		cxd2878_sleep(fe);
	dev->system = SONY_DTV_SYSTEM_DVBC;
	dev->bandwidth = bandwidth;
	ret = cxd2878_setTSClkModeAndFreq(dev);
	ret |= cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x17, 0x04);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x2c, 0x01);
	ret |= cxd2878_wr(dev, dev->slvt, 0x4b, 0x74);
	ret |= cxd2878_wr(dev, dev->slvt, 0x49, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x18, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
	ret |= cxd2878_wr(dev, dev->slvt, 0x6a, 0x48);
	ret |= cxd2878_wrm(dev, dev->slvt, 0x33, tsif, sizeof(tsif));
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x48);
	ret |= cxd2878_wr(dev, dev->slvt, 0x2c, 0x03);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_wrm(dev, dev->slvt, 0xce, adc, sizeof(adc));
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa5, 0x01);
	ret |= cxd2878_wrm(dev, dev->slvt, 0xa6, coeff, sizeof(coeff6));
	ret |= cxd2878_wrm(dev, dev->slvt, 0xb6, ifdata, sizeof(ifdata));
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa3, nominal);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x40);
	ret |= cxd2878_wrm(dev, dev->slvt, 0x26, rate, sizeof(rate));
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_SetRegisterBits(dev, dev->slvt, 0x80, 0x08, 0x1f);
	ret |= cxd2878_setTSDataPinHiZ(dev, 0);
	dev->state = SONY_DEMOD_STATE_ACTIVE;
	return ret;
}

/* ISDB-C sequence based on px4_drv's CXD2856ER implementation (GPL-2.0). */
int cxd2878_set_isdbc(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	u8 coeff[] = { 0x31, 0xa8, 0x29, 0x9b, 0x27, 0x9c, 0x28,
		       0x9e, 0x29, 0xa4, 0x29, 0xa2, 0x29, 0xa8 };
	u8 rate[] = { 0x07, 0x08, 0x07, 0x08 };
	u8 data[3];
	u32 iff = dev->iffreqConfig.configDVBC_6;
	int ret;

	if (dev->state == SONY_DEMOD_STATE_ACTIVE)
		cxd2878_sleep(fe);
	dev->system = SONY_DTV_SYSTEM_ISDBC;
	dev->bandwidth = SONY_DTV_BW_6_MHZ;
	ret = cxd2878_wr(dev, dev->slvt, 0x00, 0x49);
	ret |= cxd2878_SetRegisterBits(dev, dev->slvt, 0x36, 0x00, 0x18);
	ret |= cxd2878_setTSClkModeAndFreq(dev);
	ret |= cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x17, 0x09);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x2c, 0x01);
	ret |= cxd2878_wr(dev, dev->slvt, 0x4b, 0x74);
	ret |= cxd2878_wr(dev, dev->slvt, 0x49, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x18, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
	ret |= cxd2878_wr(dev, dev->slvt, 0x6a, 0x48);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa5, 0x01);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
	data[0] = 0x00; data[1] = 0x03; data[2] = 0x3b;
	ret |= cxd2878_wrm(dev, dev->slvt, 0x33, data, 3);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x48);
	ret |= cxd2878_wr(dev, dev->slvt, 0x2c, 0x03);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	data[0] = 0x01; data[1] = 0x01;
	ret |= cxd2878_wrm(dev, dev->slvt, 0xce, data, 2);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
	ret |= cxd2878_wrm(dev, dev->slvt, 0xa6, coeff, sizeof(coeff));
	data[0] = iff >> 16; data[1] = iff >> 8; data[2] = iff;
	ret |= cxd2878_wrm(dev, dev->slvt, 0xb6, data, 3);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa3, 0x14);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x40);
	ret |= cxd2878_wr(dev, dev->slvt, 0x14, 0x14);
	ret |= cxd2878_wr(dev, dev->slvt, 0x1e, 0x80);
	ret |= cxd2878_wrm(dev, dev->slvt, 0x26, rate, sizeof(rate));
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_SetRegisterBits(dev, dev->slvt, 0x80, 0x08, 0x1f);
	ret |= cxd2878_setTSDataPinHiZ(dev, 0);
	dev->state = SONY_DEMOD_STATE_ACTIVE;
	return ret;
}

int cxd2878_set_j83b(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	u8 coeff[] = { 0x31, 0xa8, 0x29, 0x9b, 0x27, 0x9c, 0x28,
		       0x9e, 0x29, 0xa4, 0x29, 0xa2, 0x29, 0xa8 };
	u8 rate_56[] = { 0x07, 0x77, 0x07, 0x77 };
	u8 rate_us[] = { 0x07, 0x26, 0x06, 0xbe };
	u8 data[3];
	u32 iff;
	int ret;

	if (dev->state == SONY_DEMOD_STATE_ACTIVE)
		cxd2878_sleep(fe);
	dev->system = SONY_DTV_SYSTEM_J83B;
	/* DVB property cache can retain ISDB-C's 5.274 Msym/s across a
	 * delivery-system change; that is not a J.83B symbol rate. */
	dev->bandwidth = !c->symbol_rate || c->symbol_rate == 5274000 ||
		c->symbol_rate >= 5600000 ?
		SONY_DTV_BW_J83B_5_60_MSPS : SONY_DTV_BW_J83B_5_06_5_36_MSPS;
	iff = dev->bandwidth == SONY_DTV_BW_J83B_5_60_MSPS ?
		dev->iffreqConfig.configJ83B_5_60 : dev->iffreqConfig.configJ83B_5_06_5_36;
	data[0] = iff >> 16;
	data[1] = iff >> 8;
	data[2] = iff;
	ret = cxd2878_setTSClkModeAndFreq(dev);
	ret |= cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x17, 0x08);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x2c, 0x01);
	ret |= cxd2878_wr(dev, dev->slvt, 0x4b, 0x74);
	ret |= cxd2878_wr(dev, dev->slvt, 0x49, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x18, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
	ret |= cxd2878_wr(dev, dev->slvt, 0x6a, 0x48);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x10);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa5, 0x01);
	ret |= cxd2878_wrm(dev, dev->slvt, 0xa6, coeff, sizeof(coeff));
	ret |= cxd2878_wrm(dev, dev->slvt, 0xb6, data, sizeof(data));
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x40);
	ret |= cxd2878_wr(dev, dev->slvt, 0x21, 0x04);
	ret |= cxd2878_wr(dev, dev->slvt, 0xb3, 0x05);
	ret |= cxd2878_wr(dev, dev->slvt, 0x1e, 0x80);
	ret |= cxd2878_wr(dev, dev->slvt, 0x8e, 0x58);
	ret |= cxd2878_wr(dev, dev->slvt, 0x14,
		dev->bandwidth == SONY_DTV_BW_J83B_5_60_MSPS ? 0x10 : 0x14);
	ret |= cxd2878_wrm(dev, dev->slvt, 0x26,
		dev->bandwidth == SONY_DTV_BW_J83B_5_60_MSPS ? rate_56 : rate_us, 4);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x41);
	ret |= cxd2878_wr(dev, dev->slvt, 0xcf, 0x99);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x11);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa3, 0x14);
	data[0] = 0x00; data[1] = 0x03; data[2] = 0x3b;
	ret |= cxd2878_wrm(dev, dev->slvt, 0x33, data, 3);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	data[0] = 0x01; data[1] = 0x01;
	ret |= cxd2878_wrm(dev, dev->slvt, 0xce, data, 2);
	ret |= cxd2878_SetRegisterBits(dev, dev->slvt, 0x80, 0x08, 0x1f);
	ret |= cxd2878_setTSDataPinHiZ(dev, 0);
	dev->state = SONY_DEMOD_STATE_ACTIVE;
	return ret;
}

static int cxd2878_set_isdbs3(struct dvb_frontend *fe);

int cxd2878_set_dvbs(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	u32 rate = DIV_ROUND_CLOSEST_ULL((u64)c->symbol_rate * 16384, 1000000);
	u8 data[3] = { (rate >> 16) & 0x0f, rate >> 8, rate };
	int ret;

	if (dev->state == SONY_DEMOD_STATE_ACTIVE)
		cxd2878_sleep(fe);
	dev->system = c->delivery_system == SYS_DVBS2 ?
		SONY_DTV_SYSTEM_DVBS2 : SONY_DTV_SYSTEM_DVBS;
	ret = cxd2878_setTSClkModeAndFreq(dev);
	ret |= cxd2878_wr(dev, dev->slvx, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x17,
			  c->delivery_system == SYS_DVBS2 ? 0x0b : 0x0a);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x2d, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0xa9, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x2c, 0x01);
	ret |= cxd2878_wr(dev, dev->slvx, 0x28, 0x31);
	ret |= cxd2878_wr(dev, dev->slvt, 0x4b, 0x31);
	ret |= cxd2878_wr(dev, dev->slvt, 0x6a, 0x00);
	ret |= cxd2878_wr(dev, dev->slvx, 0x18, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x20, 0x01);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0xa0);
	ret |= cxd2878_wr(dev, dev->slvt, 0xd7, 0x00);
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0xae);
	ret |= cxd2878_wrm(dev, dev->slvt, 0x20, data, sizeof(data));
	ret |= cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
	ret |= cxd2878_SetRegisterBits(dev, dev->slvt, 0x80, 0x10, 0x1f);
	ret |= cxd2878_setTSDataPinHiZ(dev, 0);
	dev->state = SONY_DEMOD_STATE_ACTIVE;
	dev->symbol_rate = c->symbol_rate;
	return ret;
}

int cxd2878_set_isdbs(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	int ret = 0;

	u16 network_id = (c->stream_id >> 12) & 0xf;
	if (network_id == 0xb || network_id == 0xc) {
		return cxd2878_set_isdbs3(fe);
	}

	if (dev->base->config.LED_switch)
		dev->base->config.LED_switch(dev->base->i2c, 5);

	if ((dev->state == SONY_DEMOD_STATE_ACTIVE) &&
	    (dev->system == SONY_DTV_SYSTEM_ISDBS)) {
		/* Demodulator Active and set to ISDB-S mode */
		cxd2878_set_tsid(fe, c->stream_id);
		cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
		cxd2878_wr(dev, dev->slvt, 0xc3, 0x01);
	} else if ((dev->state == SONY_DEMOD_STATE_ACTIVE) &&
		   (dev->system != SONY_DTV_SYSTEM_ISDBS)) {
		/* Demodulator Active but not ISDB-S mode */
		cxd2878_sleep(fe);
		cxd2878_set_tsid(fe, c->stream_id);
		dev->system = SONY_DTV_SYSTEM_ISDBS;
		SLtoAIS(dev);

	} else if (dev->state == SONY_DEMOD_STATE_SLEEP) {
		/* Demodulator in Sleep mode */
		dev->system = SONY_DTV_SYSTEM_ISDBS;
		cxd2878_set_tsid(fe, c->stream_id);
		SLtoAIS(dev);

	} else {
		goto err;
	}

	/* Update demodulator state */
	dev->state = SONY_DEMOD_STATE_ACTIVE;
	dev->symbol_rate = ISDBS_SYMBOL_RATE;

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: set isdbs error !", KBUILD_MODNAME);
	return ret;
}

static void cxd2878_set_stream_id(struct dvb_frontend *fe, u32 stream_id)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	cxd2878_wr(dev, dev->slvt, 0x00, 0xd0);
	u8 data[2] = { stream_id >> 8, stream_id & 0xff };
	cxd2878_wrm(dev, dev->slvt, 0x87, data, 2);
}

static int cxd2878_set_isdbs3(struct dvb_frontend *fe)
{
	struct cxd2878_dev *dev = fe->demodulator_priv;
	struct dtv_frontend_properties *c = &fe->dtv_property_cache;
	int ret = 0;

	if (dev->base->config.LED_switch)
		dev->base->config.LED_switch(dev->base->i2c, 5);

	c->symbol_rate = ISDBS3_SYMBOL_RATE;
	if ((dev->state == SONY_DEMOD_STATE_ACTIVE) &&
	    (dev->system == SONY_DTV_SYSTEM_ISDBS3)) {
		/* Demodulator Active and set to ISDB-S3 mode */
		cxd2878_set_stream_id(fe, c->stream_id);
		u8 tlv_output = 1;
		if (tlv_output) {
			cxd2878_wr(dev, dev->slvt, 0x00, 0x01);
			cxd2878_wr(dev, dev->slvt, 0xc0, 0x01);
		} else {
			cxd2878_wr(dev, dev->slvt, 0x00, 0x00);
			cxd2878_wr(dev, dev->slvt, 0xc3, 0x01);
		}
	} else if ((dev->state == SONY_DEMOD_STATE_ACTIVE) &&
		   (dev->system != SONY_DTV_SYSTEM_ISDBS3)) {
		/* Demodulator Active but not ISDB-S3 mode */
		cxd2878_sleep(fe);
		cxd2878_set_stream_id(fe, c->stream_id);
		dev->system = SONY_DTV_SYSTEM_ISDBS3;
		SLtoAIS3(dev);

	} else if (dev->state == SONY_DEMOD_STATE_SLEEP) {
		/* Demodulator in Sleep mode */
		dev->system = SONY_DTV_SYSTEM_ISDBS3;
		cxd2878_set_stream_id(fe, c->stream_id);
		SLtoAIS3(dev);

	} else {
		goto err;
	}

	/* Update demodulator state */
	dev->state = SONY_DEMOD_STATE_ACTIVE;
	dev->symbol_rate = c->symbol_rate;

	return 0;
err:
	dev_err(&dev->base->i2c->dev, "%s: set isdbs3 error !", KBUILD_MODNAME);
	return ret;
}

