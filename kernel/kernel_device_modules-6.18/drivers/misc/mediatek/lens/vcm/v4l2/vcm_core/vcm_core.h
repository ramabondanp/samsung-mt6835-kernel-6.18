/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#ifndef __VCM_CORE_H__
#define __VCM_CORE_H__

#define CAM_MODULE_NAME "vcm_core"

#define AF_LOG_INFO(format, args...)                                               \
	pr_info("CAM_INFO: " CAM_MODULE_NAME ": %s : %d: " format"\n", __func__, __LINE__, ##args)

#define AF_LOG_DEBUG(format, args...)                                               \
	pr_debug("CAM_DBG: " CAM_MODULE_NAME ": %s : %d: " format"\n", __func__, __LINE__, ##args)

#define AF_LOG_WARN(format, args...)                                               \
	pr_info("CAM_WARN: " CAM_MODULE_NAME ": %s : %d: " format"\n", __func__, __LINE__, ##args)

#define AF_LOG_ERR(format, args...)                                               \
	pr_info("CAM_ERR: " CAM_MODULE_NAME ": %s : %d: " format"\n", __func__, __LINE__, ##args)

/* Control commnad */
#define VIDIOC_MTK_S_LENS_INFO \
_IOWR('V', BASE_VIDIOC_PRIVATE + 3, struct mtk_lens_info)
#define VIDIOC_MTK_G_VCM_RESUME _IO('V', BASE_VIDIOC_PRIVATE + 4)
#define VIDIOC_MTK_G_VCM_STANDBY _IO('V', BASE_VIDIOC_PRIVATE + 5)
#define VIDIOC_MTK_G_LENS_HALL    _IOWR('V', BASE_VIDIOC_PRIVATE + 6, struct mtk_vcm_data)
#define VIDIOC_MTK_G_VCM_INFO _IOWR('V', BASE_VIDIOC_PRIVATE + 7, struct cust_vcm_info)
#define VIDIOC_MTK_G_VCM_INFO_XML _IOWR('V', BASE_VIDIOC_PRIVATE + 8, struct mtk_actuator_info)

struct actuator_device;
struct acc_data_s;
typedef int (*af_set_position)(struct actuator_device *, u16);
typedef int (*af_power_on)(struct actuator_device *);
typedef int (*af_power_off)(struct actuator_device *);
typedef int (*af_release)(struct actuator_device *);
typedef int (*af_set_standby)(struct actuator_device *);
typedef int (*af_set_resume)(struct actuator_device *);
typedef int (*af_set_sensor_mode)(struct actuator_device *, int32_t *);
typedef int (*af_set_ui_mode)(struct actuator_device *, int32_t *);
typedef int (*af_set_phone_pose)(struct actuator_device *, struct acc_data_s *);
typedef int (*af_init)(struct actuator_device *);
typedef void (*af_standby_work)(struct work_struct *);
typedef void (*af_poweroff_work)(struct work_struct *);
typedef void (*af_post_poweron_work)(struct work_struct *);
typedef void (*af_stop_background_works)(struct actuator_device *);
typedef int (*af_soft_landing)(struct actuator_device *);
typedef int (*af_boot_poweron)(struct actuator_device *);
typedef int (*af_get_lens_hall)(struct actuator_device *, void *);
typedef int (*af_step_power_up)(struct actuator_device *);

enum LENS_STATUS {
	LENS_RELEASE,
	LENS_WORK,
	LENS_HOLD
};

enum ACTUATOR_STATUS {
	POWER_OFF_MODE,
	POWER_ON_MODE,
	ACTIVE_MODE,
	STANDBY_MODE,
};

enum PHONE_STATUS {
	PHONE_UP,
	PHONE_DOWN,
	PHONE_SCREEN_UP,
	PHONE_SCREEN_DOWN,
	PHONE_POWERKEY_UP,
	PHONE_POWERKEY_DOWN
};

enum APP_UI_MODE {
	PORTRAIT_FRONT   = 0,
	PHOTO            = 1,
	VIDEO            = 3,
	NIGHT            = 7,
	PANORAMA         = 8,
	VIDEO_SLOW       = 11,
	VIDEO_FAST       = 12,
	DOCUMENT         = 13,
	ADVANCED         = 16,
	AR_STICKER       = 24,
	SHORT_VIDEO      = 26,
	LIVE_PHOTO       = 28,
	REMOSAIC         = 29,
	JOVI             = 30,
	PORTRAIT_BACK    = 31,
	SUPER_MOON       = 32,
	DOCUMENT_NEW     = 33,
	FIXED_MACRO      = 34,
	MOTION_DEBLUR    = 35,
	STREAMER         = 39,
	STARRYSKY        = 40,
	MULTIEXPOSURE    = 42,
	VIDEO_PRO        = 51,
	DUAL_VIDEO       = 53,
	GROUPPHOTO       = 55,
	FOOD             = 57,
	TILTSHIFT        = 59,
	MOVIE_EFFECT     = 64,
	UNDER_WATER_PHOTO = 65,
	UNDER_WATER_VIDEO = 66,
	STAGE_VIDEO       = 69,
	STAGE             = 70,
	HUMANITY         = 71,
	MAX              = 255,
};

struct acc_data_s {
	int32_t x;
	int32_t y;
	int32_t z;
};

struct cust_vcm_info {
	int32_t sensor_mode;
	int32_t ui_mode;
	struct acc_data_s acc_data;
};

struct mtk_actuator_info {
	char actuator_name[32];
	int32_t origin_focus_pos;
	int32_t max_focus_pos;
	int32_t data_shift_value;
	int32_t vcm_bits;
	int32_t af_calib_bits;
};

struct regval_list {
	unsigned char reg_num;
	unsigned char value;
};

struct i2c_reg_array {
	u16 reg_addr;
	u16 reg_value;
	unsigned long delay_us;
};

struct VCM_Hall_data {
	unsigned int hall_value;
	uint64_t hall_timestamp;
};

struct mtk_vcm_data {
	struct VCM_Hall_data *p_vcm_data;
};

enum camera_power_seq_type {
	VIN,
	VDD,
	VDD1,
	VIO,
	VAF,
	VDIG,
	VANA,
	VMAX,
};

struct power_configure {
	enum camera_power_seq_type type;
	unsigned long delay_us;
	unsigned int min_voltage;
	unsigned int max_voltage;
};

enum softlanding_direction {
	NORMAL_DIRECTION = 1,
	REVERSE_DIRECTION = 2,
};
enum cust_reg_type {
	REG_TYPE_BYTE,
	REG_TYPE_WORD,
};

struct actuator_info {
	char           actuator_name[32];    // actuator name
	char           device_name[32];    // actuator name
	unsigned short slave_addr;       // i2c slave address
	u16             af_id_addr;
	u16             af_id;
	u16             dac_reg_addr;     // position register address
	unsigned int   data_shift_value; // DAC data shit value
	unsigned int   max_focus_pos;    // max DAC value for focus position
	unsigned int   origin_focus_pos; // original DAC value for focus position
	unsigned int   vcm_bits;
	unsigned int   af_calib_bits;
	unsigned int   focus_step;       // DAC step value
	unsigned int   move_steps;       // DAC step value
	unsigned int   move_delay_us;    // move delays;
	// hold af name, It should be configured only
	// when we need use hold af function and this parameter will decide
	// whether to create kernel device node
	char           hold_name[32];
	unsigned int   hold_dac_value;   // DAC value for hold af function
	struct power_configure *power_on_seq;
	struct power_configure *power_off_seq;
	unsigned int power_on_seq_size;
	unsigned int power_off_seq_size;
	u16 active_reg_addr;
	u16 active_reg_val;
	struct i2c_reg_array *active_setting;
	unsigned int active_setting_size;
	struct i2c_reg_array *standby_setting;
	unsigned int standby_setting_size;
	u16 hall_reg_addr;
	unsigned int max_power_up_step;
	unsigned int step_power_up_delay_us;
	enum softlanding_direction softlanding_direction;
	bool enable_i2c_seq_lock;
	struct i2c_reg_array *firmware_update_setting;
	unsigned int firmware_update_setting_size;
	struct i2c_reg_array *firmware_check_setting;
	unsigned int firmware_check_setting_size;
	u16 firmware_check_start_addr;
	u16 firmware_check_end_addr;
	bool is_ignore_firmware_update;
	enum cust_reg_type reg_addr_type;
	enum cust_reg_type reg_data_type;
	bool is_last_probe_af;
	bool is_probe_err;
	bool is_set_hall_value_before_active;
};

struct actuator_ops {
	af_set_position set_position;
	af_power_on power_on;
	af_power_off power_off;
	af_release release;
	af_power_off power_off_work;
	af_set_standby set_standby;
	af_set_resume  set_resume;
	af_set_sensor_mode set_sensormode;
	af_set_phone_pose set_phone_pose;
	af_init init;
	af_standby_work standby_work;
	af_poweroff_work poweroff_work;
	af_stop_background_works stop_background_works;
	af_post_poweron_work post_poweron_work;
	af_soft_landing soft_landing;
	af_boot_poweron boot_poweron;
	af_get_lens_hall get_lens_hall;
	af_step_power_up step_power_up;
	af_set_ui_mode set_ui_mode;
};

enum cust_softlanding_direction {
	NEAR_DIRECTION,
	FAR_DIRECTION,
	KEEP_DIRECTION,
};

/* actuator device structure */
struct actuator_device {
	struct v4l2_ctrl_handler ctrls;
	struct v4l2_subdev sd;
	struct v4l2_ctrl *focus;
	struct regulator *reg_list[VMAX];
	struct pinctrl *vcamaf_pinctrl;
	struct pinctrl_state *vcamaf_on;
	struct pinctrl_state *vcamaf_off;
	struct work_struct standby_work;
	struct work_struct poweroff_work;
	struct work_struct post_poweron_work;
	bool stop_flag; // NOTE: stop softlanding
	atomic_t during_poweron; // NOTE: tell poweroff work that we are inside poweron procedure
	atomic_t interrupted_flag; // NOTE: tell poweron procedure that power off work was interrupted
	wait_queue_head_t wait_queue;
	u32    work_status;
	u32    hold_lens_position;
	struct mutex a_mutex;
	bool   is_skip_standby;
	u32    sensor_mode;
	enum cust_softlanding_direction  cust_softlanding_direction;
	struct kobject hold_kobject;
	const struct actuator_ops *ops;
	const struct actuator_info *info;
	enum ACTUATOR_STATUS current_status;
};

const char *actuator_get_power_seq_name(enum camera_power_seq_type type);

struct actuator_device *ctrl_to_actuator_device(struct v4l2_ctrl *ctrl);

struct actuator_device *subdev_to_actuator_device(struct v4l2_subdev *subdev);

void actuator_subdev_cleanup(struct actuator_device *a_device);

int actuator_probe(struct i2c_client *client,
	struct actuator_ops *ops, struct actuator_info *info);

void actuator_remove(struct i2c_client *client);

int actuator_release(struct actuator_device *a_device);

int actuator_power_on(struct actuator_device *a_device);

int actuator_power_off(struct actuator_device *a_device);

int actuator_default_set_position(struct actuator_device *a_device, u16 val);

int actuator_default_get_position(struct actuator_device *a_device);

int _actuator_default_poweroff(struct actuator_device *a_device);

int actuator_default_poweroff(struct actuator_device *a_device);

int actuator_default_poweron(struct actuator_device *a_device);

void actuator_stop_background_works(struct actuator_device *a_device);

void actuator_default_standby_work(struct work_struct *work);

void actuator_default_poweroff_work(struct work_struct *work);

int actuator_default_get_hall_data(struct actuator_device *a_device,void *arg);

int actuator_default_set_standby(struct actuator_device *a_device);

int actuator_default_set_resume(struct actuator_device *a_device);

int actuator_default_init(struct actuator_device *a_device);

int actuator_default_release(struct actuator_device *a_device);

int actuator_default_softlanding(struct actuator_device *a_device);

int actuator_default_step_power_up(struct actuator_device *a_device);

int actuator_default_set_phone_pose(struct actuator_device *a_device, struct acc_data_s *acc_data);

int actuator_default_set_ui_mode(struct actuator_device *a_device, int32_t *ui_mode);

void actuator_default_post_poweron_work(struct work_struct *work);

int actuator_default_probe(struct i2c_client *client);
#endif
