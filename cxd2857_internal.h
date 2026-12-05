#ifndef CXD2857_INTERNAL_H
#define CXD2857_INTERNAL_H
#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/string.h>
#include <linux/types.h>
#include <media/dvb_frontend.h>
#include "cxd2857.h"
#include "cxd2857_priv.h"
#define ISDBS_SYMBOL_RATE 28860000
#define ISDBS3_SYMBOL_RATE 33756100
struct cxd_base {
	struct list_head cxdlist;
	struct i2c_adapter *i2c;
	struct mutex i2c_lock; //for two adapter at the same i2c bus
	u8 adr; //
	u32 count; //
	struct cxd2857_config config;
};

enum sony_tuner_state_t {
	SONY_TUNER_STATE_NONE,
	SONY_TUNER_STATE_T,
	SONY_TUNER_STATE_S,
};

struct cxd2878_dev {
	struct cxd_base *base;
	bool warm; //start
	struct dvb_frontend fe;
	enum sony_dtv_system_t system;
	enum sony_dtv_bandwidth_t bandwidth;
	u32 symbol_rate;
	enum sony_demod_state_t state;
	enum sony_tuner_state_t tuner_state;
	u8 slvt; //for slvt addr;
	u8 slvx; //addr
	u8 slvr; //addr
	u8 slvm; //addr
	u8 tuner_addr;
	enum sony_demod_chip_id_t chipid;
	enum sony_ascot3_chip_id_t tunerid;
	struct sony_demod_iffreq_config_t iffreqConfig;

	u32 atscNoSignalThresh;
	u32 atscSignalThresh;
	u32 tune_time;
};


int cxd2878_wrm(struct cxd2878_dev *, u8, u8, u8 *, u8);
int cxd2878_wr(struct cxd2878_dev *, u8, u8, u8);
int cxd2878_rdm(struct cxd2878_dev *, u8, u8, u8 *, u32);
int cxd2878_SetRegisterBits(struct cxd2878_dev *, u8, u8, u8, u8);
int cxd2878_SetBankAndRegisterBits(struct cxd2878_dev *, u8, u8, u8, u8, u8);
int cxd2878_i2c_repeater(struct cxd2878_dev *, bool);
int cxd2857_read_rssi_isdbt(struct cxd2878_dev *, u32, s32 *);
int cxd2857_read_rflevel_isdbs(struct cxd2878_dev *, u32, s32 *);
int cxd2857_read_cnr_isdbs3(struct cxd2878_dev *, s64 *);
int cxd2857_read_cnr_isdbs(struct cxd2878_dev *, s64 *);
int cxd2857_tune(struct cxd2878_dev *, u32);
int cxd2857_init(struct cxd2878_dev *);
int cxd2878_sleep(struct dvb_frontend *);
int cxd2878_tuneEnd(struct cxd2878_dev *);
int cxd2878_set_isdbt(struct dvb_frontend *);
int cxd2878_set_isdbs(struct dvb_frontend *);
int cxd2878_set_j83b(struct dvb_frontend *);
int cxd2878_set_isdbc(struct dvb_frontend *);
int cxd2878_set_dvbc(struct dvb_frontend *);
int cxd2878_set_dvbt(struct dvb_frontend *);
int cxd2878_set_dvbs(struct dvb_frontend *);
#endif
