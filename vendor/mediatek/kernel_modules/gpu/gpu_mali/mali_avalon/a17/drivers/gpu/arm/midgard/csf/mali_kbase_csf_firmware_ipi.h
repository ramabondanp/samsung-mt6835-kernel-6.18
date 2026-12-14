#ifndef _KBASE_CSF_FIRMWARE_IPI_H_
#define _KBASE_CSF_FIRMWARE_IPI_H_

#if IS_ENABLED(CONFIG_MALI_MTK_NEURAL_COMPUTE)

#include <mali_kbase.h>
#include <linux/firmware.h>

struct mdw_gpu_ipi_msg {
	uint32_t version;          // version of the message
	uint64_t enq_cmd_id;       // enq cmd id (msut)
	uint32_t pid;              // pid  (must)
	uint32_t ret;              // results  0:sucess other:fail
	uint64_t start_ts_ns;      // start submit cmd time stamp
	uint32_t softlimit;        // preemption
	uint32_t boost_value;      // boost value
	uint64_t dvfs_target_time; // target time for dvfs
	uint64_t npu_start_ts_ns;  // start inference time stamp
	uint64_t npu_end_ts_ns;    // end inference time stamp
} __attribute__((__packed__));

typedef void (*ipi_handler_t)(void *data, unsigned int len, void *priv);
typedef int (*ipi_top_handler_t)(void *data, unsigned int len, void *priv);

enum apu_hw_sem_sys_id {
	APU_HW_SEM_SYS_APU = 0UL, /* mbox0 */
	APU_HW_SEM_SYS_GZ = 1UL, /* mbox1 */
	APU_HW_SEM_SYS_SCP = 3UL, /* mbox3 */
	APU_HW_SEM_SYS_APMCU = 11UL, /* mbox11 */
	APU_HW_SEM_SYS_GPU_LINUX = 15UL, /* mbox15 */
};

#define HW_SEM_TIMEOUT 			(1000) /* 1000 us */
#define IPI_TIMEOUT 			(2000000000) /* 2sec */

#define NPU_MEM_CTRL_SZ 		(4096UL)
#define NPU_MEM_CTRL14_OFFSET 	(14UL * NPU_MEM_CTRL_SZ)
#define NPU_MEM_CTRL15_OFFSET 	(15UL * NPU_MEM_CTRL_SZ)

/* APU MBOX */
#define APU_MBOX0_SZ 			(0x100000)
#define MBOX_WKUP_CFG 			(0x80)
#define MBOX_WKUP_MASK	  		(0x84)
#define MBOX_FUNC_CFG	   		(0xb0)
#define MBOX_DOMAIN_CFG	 		(0xe0)

/* apu_mbox register definition for mbox addr change*/
#define APU_MBOX_SEMA0_CTRL 	(0x090)
#define APU_MBOX_SEMA0_RST  	(0x094)
#define APU_MBOX_SEMA0_STA  	(0x098)
#define APU_MBOX_SEMA1_CTRL 	(0x0A0)
#define APU_MBOX_SEMA1_RST  	(0x0A4)
#define APU_MBOX_SEMA1_STA  	(0x0A8)
#define APU_MBOX_DUMMY 			(0x040)
#define APU_MBOX_OFFSET(i) 		(0x10000 * i)

#define APU_INBOX 				(0x0)
#define APU_OUTBOX 				(0x020)
#define APU_INBOX_IRQ 			(0x0C0)
#define APU_OUTBOX_IRQ 			(0x0C4)
#define APU_INBOX_IRQ_MASK 		(0x0D0)
#define APU_OUTBOX_IRQ_MASK 	(0x0D8)

#define WAIT_INBOX_TMO_MS 		(3000)

#define APU_SHARE_BUFFER_SIZE 	(256)

struct apu_mbox_hdr {
	unsigned int id;
	unsigned int len;
	unsigned int serial_no;
	unsigned int csum;
};

struct mtk_share_obj {
	u8 share_buf[APU_SHARE_BUFFER_SIZE];
};

struct apu_ipi_desc {
	ipi_handler_t handler;
	void *priv;
};

#define APU_MBOX_SLOT_SIZE  (4)
#define APU_MBOX_HDR_SLOTS \
		(sizeof(struct apu_mbox_hdr) / APU_MBOX_SLOT_SIZE)

typedef enum {
	APU_MBOX_ID  = 0,
	SAPU_MBOX_ID = 1,
	APU2_MBOX_ID = 2,
	SCP_MBOX_ID  = 3,
	GPU_MBOX_ID = 14,
	SGPU_MBOX_ID = 15,
	MAX_MBOX_ID  = 16,
} ENUM_APU_MBOX_ID;

enum {
	GPU_IPI_MIN  = (SGPU_MBOX_ID<<8) | 0,
	GPU_IPI_MIDDLEWARE,
	GPU_IPI_UT, /* need enable CFG_GPU_NPU_IPI_TEST_ENABLE in APUSYS */
	GPU_IPI_MAX,
};

int kbase_csf_firmware_mbox_init(struct kbase_device *kbdev);

int kbase_apusys_rv_pwr_ctrl_guard(struct kbase_device *kbdev, u32 op);

int kbase_apusys_rv_pwr_ctrl(struct kbase_device *kbdev, u32 tgid, u32 op);

uint32_t calculate_csum(void *data, u32 len);
void kbase_apu_mbox15_inbox_init(struct kbase_device *kbdev);
int kbase_apu_mbox15_wait_inbox(struct kbase_device *kbdev);
void kbase_apu_mbox15_write_inbox(struct kbase_device *kbdev, struct apu_mbox_hdr *hdr);

struct kbase_kcpu_command_queue;
int setup_vknc_sending_meta(struct kbase_device *kbdev, struct kbase_kcpu_command_queue *kcpu_queue, u64 sending_ipi_timestamp);
bool is_vknc_kcpu_queue(struct kbase_kcpu_command_queue *queue);
#endif  /* CONFIG_MALI_MTK_NEURAL_COMPUTE */

#endif /* _KBASE_CSF_FIRMWARE_IPI_H_ */
