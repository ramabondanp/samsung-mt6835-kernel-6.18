// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2023 Collabora Ltd */
/* Copyright 2025 ARM Limited. All rights reserved. */

#include <drm/drm_file.h>
#include <drm/drm_gem.h>
#include <drm/drm_managed.h>
#include <drm/drm_print.h>
#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
#include <drm/arm_panthor_drm.h>
#else
#include <drm/panthor_drm.h>
#endif /* CONFIG_MALI_MTK_COMMON */

#include <linux/bitops.h>
#include <linux/circ_buf.h>
#include <linux/clk-provider.h>
#include <linux/clk.h>
#include <linux/pm_runtime.h>

#include "panthor_device.h"
#include "panthor_fw.h"
#include "panthor_fw_common.h"
#ifdef CONFIG_DRM_PANTHOR_FW_SCHED
#include "am/panthor_fw.h"
#include "am/panthor_fw_iface.h"
#else
#include "csf/panthor_fw.h"
#include "csf/panthor_fw_iface.h"
#endif
#include "panthor_gem.h"
#include "panthor_gpu.h"
#include "panthor_hw.h"
#include "panthor_mmu.h"
#include "panthor_perf.h"
#include "panthor_props.h"
#include "panthor_regs.h"
#include "panthor_trace.h"

#if IS_ENABLED(CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT)
#include <platform/mtk_platform_common/mtk_platform_logbuffer_redirect.h>
#endif /* CONFIG_MALI_MTK_LOG_BUFFER_REDIRECT */

/**
 * PANTHOR_PERF_EM_BITS - Number of bits in a user-facing enable mask. This must correspond
 *                        to the maximum number of counters available for selection on the newest
 *                        Mali GPUs (128 as of the Mali-Gx15).
 */
#define PANTHOR_PERF_EM_BITS (BITS_PER_TYPE(u64) * 2)

/**
 * PANTHOR_CTR_TIMESTAMP_LO - The first architecturally mandated counter of every block type
 *                            contains the low 32-bits of the TIMESTAMP value.
 */
#define PANTHOR_CTR_TIMESTAMP_LO (0)

/**
 * PANTHOR_CTR_TIMESTAMP_HI - The register offset containinig the high 32-bits of the TIMESTAMP
 *                            value.
 */
#define PANTHOR_CTR_TIMESTAMP_HI (1)

/**
 * PANTHOR_CTR_PRFCNT_EN - The register offset containing the enable mask for the enabled counters
 *                         that were written to memory.
 */
#define PANTHOR_CTR_PRFCNT_EN (2)

/**
 * PANTHOR_HEADER_COUNTERS - The first four counters of every block type are architecturally
 *                           defined to be equivalent. The fourth counter is always reserved,
 *                           and should be zero and as such, does not have a separate define.
 *
 *                           These are the only four counters that are the same between different
 *                           blocks and are consistent between different architectures.
 */
#define PANTHOR_HEADER_COUNTERS (4)

/**
 * PANTHOR_CTR_SAMPLE_REASON - The metadata block has a single value in position three which
 *                             indicates the reason a sample was taken.
 */
#define PANTHOR_CTR_SAMPLE_REASON (3)

/**
 * PANTHOR_HW_COUNTER_SIZE - The size of a hardware counter in the FW ring buffer.
 */
#define PANTHOR_HW_COUNTER_SIZE (sizeof(u32))

/**
 * PANTHOR_PERF_RINGBUF_SLOTS_MIN - The minimum permitted number of slots in the Panthor perf
 *                                  ring buffer.
 */
#define PANTHOR_PERF_RINGBUF_SLOTS_MIN (16)

/**
 * PANTHOR_PERF_RINGBUF_SLOTS_MAX - The maximum permitted number of slots in the Panthor perf
 *                                  ring buffer.
 */
#define PANTHOR_PERF_RINGBUF_SLOTS_MAX (256)

/**
 * PANTHOR_PERF_PERIODIC_MIN_SAMPLE_NS - The minimum interval between two samples, in nanoseconds.
 *                                       This corresponds to a 10 kHz sampling rate.
 */
#define PANTHOR_PERF_PERIODIC_MIN_SAMPLE_NS (100 * NSEC_PER_USEC)

static unsigned int perf_ringbuf_slots = 32;

static int perf_ringbuf_slots_set(const char *val, const struct kernel_param *kp)
{
	unsigned int slots;
	int ret = kstrtouint(val, 0, &slots);

	if (ret)
		return ret;

	if (!is_power_of_2(slots))
		return -EINVAL;

	return param_set_uint_minmax(val, kp, 16, 256);
}

static const struct kernel_param_ops perf_ringbuf_ops = {
	.set = perf_ringbuf_slots_set,
	.get = param_get_uint,
};
module_param_cb(perf_ringbuf_slots, &perf_ringbuf_ops, &perf_ringbuf_slots, 0400);
MODULE_PARM_DESC(perf_ringbuf_slots,
		 "Power of two slots allocated for the Panthor perf kernel-FW ringbuffer");

enum panthor_perf_session_state {
	/** @PANTHOR_PERF_SESSION_ACTIVE: The session is active and can be used for sampling. */
	PANTHOR_PERF_SESSION_ACTIVE = 0,

	/**
	 * @PANTHOR_PERF_SESSION_OVERFLOW: The session encountered an overflow in one of the
	 *                                 counters during the last sampling period. This flag
	 *                                 gets propagated as part of samples emitted for this
	 *                                 session, to ensure the userspace client can gracefully
	 *                                 handle this data corruption.
	 */
	PANTHOR_PERF_SESSION_OVERFLOW,

	/* Must be last */
	PANTHOR_PERF_SESSION_MAX,
};

struct panthor_perf_enable_masks {
	/**
	 * @mask: Array of bitmasks indicating the counters userspace requested, where
	 *        one bit represents a single counter. Used to build the firmware configuration
	 *        and ensure that userspace clients obtain only the counters they requested.
	 */
	unsigned long mask[DRM_PANTHOR_PERF_BLOCK_MAX][BITS_TO_LONGS(PANTHOR_PERF_EM_BITS)];
};

struct panthor_perf_counter_block {
	struct drm_panthor_perf_block_header header;
	u64 counters[];
};

/**
 * enum session_sample_type - Enum of the types of samples a session can request.
 */
enum session_sample_type {
	/** @SAMPLE_TYPE_NONE: A sample has not been requested by this session. */
	SAMPLE_TYPE_NONE,

	/** @SAMPLE_TYPE_INITIAL: An initial sample has been requested by this session. */
	SAMPLE_TYPE_INITIAL,

	/** @SAMPLE_TYPE_REGULAR: A regular sample has been requested by this session. */
	SAMPLE_TYPE_REGULAR,

	/**
	 * @SAMPLE_TYPE_PERIODIC: A periodic sample is a sample that does not need to
	 *                        be re-requested after the sample is emitted. This
	 *                        sample type must be "sticky" in the sense of only
	 *                        being clearable by a STOP request, which is in practice
	 *                        a manual sample request.
	 */
	SAMPLE_TYPE_PERIODIC,
};

/*
 * enum sample_reason - The reason for the sample provided by FW.
 */
enum sample_reason {
	/**
	 * @SAMPLE_REASON_NONE: This sample reason is emitted in the following cases:
	 *			1. When the sample was requested by the user.
	 *			2. When the sample was due to a block-level power state transition.
	 *			3. As a transition from a non-counting region, like the ones
	 *			   indicated by @SAMPLE_REASON_BEFORE_PROTM,
	 *			   @SAMPLE_REASON_BEFORE_HALT and @SAMPLE_REASON_BEFORE_SUSPEND.
	 *			Cases 1 and 3 differ by the sample reason transitions: the former
	 *			will have a @SAMPLE_REASON_NONE followed by a @SAMPLE_REASON_NONE,
	 *			whereas the latter will have one of the mentioned non-counting
	 *			region states followed by the @SAMPLE_REASON_NONE. Case 2 differs
	 *			by having the PRFCNT_EN change from its previous value to zero.
	 */
	SAMPLE_REASON_NONE,

	/**
	 * @SAMPLE_REASON_BEFORE_PROTM: The sample was emitted right before the GPU transitions to
	 *				protected mode, in order to preserve all previous counter
	 *				data.
	 */
	SAMPLE_REASON_BEFORE_PROTM,

	/**
	 * @SAMPLE_REASON_BEFORE_HALT: The sample was emitted right before the MCU transitions to
	 *			       a HALTed state.
	 */
	SAMPLE_REASON_BEFORE_HALT,

	/**
	 * @SAMPLE_REASON_BEFORE_SUSPEND: The sample was emitted right before the MCU transitions
	 *				  to a SUSPENDed state.
	 */
	SAMPLE_REASON_BEFORE_SUSPEND,

	/**
	 * @SAMPLE_REASON_BEFORE_YIELD: The sample was emitted right before the AM yields the
	 *				access window.
	 */
	SAMPLE_REASON_BEFORE_YIELD,

	/**
	 * @SAMPLE_REASON_AFTER_WARM_BOOT: The sample was emitted right after a successful warm
	 *				   boot.
	 */
	SAMPLE_REASON_AFTER_WARM_BOOT,
};

struct panthor_perf_session {
	DECLARE_BITMAP(state, PANTHOR_PERF_SESSION_MAX);

	/**
	 * @pending_sample_request: The type of sample request that is currently pending:
	 *                          - when a sample is not requested, the data should be accumulated
	 *                            into the next slot of its ring buffer, but the extract index
	 *                            should not be updated, and the user-space session must
	 *                            not be signaled.
	 *                          - when an initial sample is requested, the data must not be
	 *                            emitted into the target ring buffer and the userspace client
	 *                            must not be notified.
	 *                          - when a regular sample is requested, the data must be emitted
	 *                            into the target ring buffer, and the userspace client must
	 *                            be signalled.
	 */
	enum session_sample_type pending_sample_request;

	/**
	 * @user_sample_size: The size of a single sample as exposed to userspace. For the sake of
	 *                    simplicity, the current implementation exposes the same structure
	 *                    as provided by firmware, after annotating the sample and the blocks,
	 *                    and zero-extending the counters themselves (to account for in-kernel
	 *                    accumulation).
	 *
	 *                    This may also allow further memory-optimizations of compressing the
	 *                    sample to provide only requested blocks, if deemed to be worth the
	 *                    additional complexity.
	 */
	size_t user_sample_size;

	/**
	 * @accum_idx: The last insert index indicates whether the current sample
	 *                   needs zeroing before accumulation. This is used to disambiguate
	 *                   between accumulating into an intermediate slot in the user ring buffer
	 *                   and zero-ing the buffer before copying data over.
	 */
	u32 accum_idx;

	/**
	 * @sample_freq_ns: Requested period between subsequent sample requests. Zero indicates that
	 *                  userspace will be responsible for requesting samples.
	 */
	u64 sample_freq_ns;

	/**
	 * @computed_interval_ns: The best interval that can be achieved given the currently
	 *                        configured sessions. This will be rounded down to the nearest
	 *                        granule of the lowest sampling period across all sessions,
	 *                        corresponding to the same or higher frequency than the user
	 *                        requested.
	 */
	u64 computed_interval_ns;

	/**
	 * @last_sample_time: The CPU-side time the last sample was taken, used to compute the
	 *                    deadline for the next periodic sample. Obtained from a monotonic
	 *                    raw clock.
	 */
	u64 last_sample_time;

	/** @sample_start_ns: Sample request time, obtained from a monotonic raw clock. */
	u64 sample_start_ns;

	/** @sample_start_cycles: Total cycles elapsed for every clock at sample start time. */
	u64 sample_start_cycles[PANTHOR_CLOCKS_DOMAIN_MAX];

	/**
	 * @user_data: Opaque handle passed in when starting a session, requesting a sample (for
	 *             manual sampling sessions only) and when stopping a session. This handle
	 *             allows the disambiguation of a sample in the ringbuffer.
	 */
	u64 user_data;

	/**
	 * @eventfd: Event file descriptor context used to signal userspace of a new sample
	 *           being emitted.
	 */
	struct eventfd_ctx *eventfd;

	/**
	 * @enabled_counters: This session's requested counters. Note that these cannot change
	 *                    for the lifetime of the session.
	 */
	struct panthor_perf_enable_masks *enabled_counters;

	/** @ringbuf_slots: Slots in the user-facing ringbuffer. */
	size_t ringbuf_slots;

	/** @ring_buf: BO for the userspace ringbuffer. */
	struct drm_gem_object *ring_buf;

	/**
	 * @control_buf: BO for the insert and extract indices.
	 */
	struct drm_gem_object *control_buf;

	/** @control: The mapped insert and extract indices. */
	struct drm_panthor_perf_ringbuf_control *control;

	/** @samples: The mapping of the @ring_buf into the kernel's VA space. */
	u8 *samples;

	/**
	 * @pending: The list node used by the sampler to track the sessions that have not yet
	 *           received a sample.
	 */
	struct list_head pending;

	/**
	 * @sessions: The list node used by the sampler to track the sessions waiting for a sample.
	 */
	struct list_head sessions;

	/**
	 * @pfile: The panthor file which was used to create a session, used for the postclose
	 *         handling and to prevent a misconfigured userspace from closing unrelated
	 *         sessions.
	 */
	struct panthor_file *pfile;

	/**
	 * @ref: Session reference count. The sample delivery to userspace is asynchronous, meaning
	 *       the lifetime of the session must extend at least until the sample is exposed to
	 *       userspace.
	 */
	struct kref ref;
};

struct panthor_perf_buffer_descriptor {
	/**
	 * @block_size: The size of a single block in the FW ring buffer, equal to
	 *              sizeof(u32) * counters_per_block.
	 */
	size_t block_size;

	/**
	 * @buffer_size: The total size of the buffer, equal to (#hardware blocks +
	 *               #firmware blocks) * block_size.
	 */
	size_t buffer_size;

	/**
	 * @available_blocks: Bitmask indicating the blocks supported by the hardware and firmware
	 *                    combination. Note that this can also include blocks that will not
	 *                    be exposed to the user.
	 */
	DECLARE_BITMAP(available_blocks, DRM_PANTHOR_PERF_BLOCK_MAX);
	struct {
		/** @offset: Starting offset of a block of type @type in the FW ringbuffer. */
		size_t offset;

		/** @block_count: Number of blocks of the given @type, starting at @offset. */
		size_t block_count;

		/** @phys_mask: Bitmask of the physically available blocks. */
		u64 phys_mask;

		/** @clock_id: The clock used to derive the cycle count for this block. */
		enum drm_panthor_perf_clock clock_id;
	} blocks[DRM_PANTHOR_PERF_BLOCK_MAX];
};

/**
 * struct clk_diff - Record of a clock rate change. Putting multiple such records together
 *                   enables estimating the number of cycles elapsed during a given sample,
 *                   even around multiple DVFS transitions.
 */
struct clk_diff {
	/**
	 * @prev_freq: The previous frequency the clock was operating at. Used for cases where
	 *             the amount of history is not sufficient to ensure that the cycle count
	 *             can be accurately estimated.
	 */
	u64 prev_freq;

	/** @curr_freq: The frequency the clock is changing to. */
	u64 curr_freq;

	/** @ts: Time at which the change started. */
	ktime_t ts;

	/** @cycles_elapsed: Total cycles elapsed at the time of rate change. */
	u64 cycles_elapsed;
};

/**
 * MAX_CLK_DIFFS - Maximum number of clock rate change history items maintained by default.
 */
#define MAX_CLK_DIFFS (1 << 5)

/**
 * struct panthor_perf_sampler - Interface to de-multiplex firmware interaction and handle
 *                               global interactions.
 */
struct panthor_perf_sampler {
	/**
	 * @enabled_clients: The number of clients concurrently requesting samples. To ensure that
	 *                   one client cannot deny samples to another, we must ensure that clients
	 *                   are effectively reference counted.
	 */
	atomic_t enabled_clients;

	/**
	 * @sample_handled: Synchronization point between the interrupt bottom half and the
	 *                  main sampler interface. Must be re-armed solely on a new request
	 *                  coming to the sampler.
	 */
	struct completion sample_handled;

	/** @rb: Kernel BO in the FW AS containing the sample ringbuffer. */
	struct panthor_kernel_bo *rb;

	/**
	 * @sample_slots: Number of slots for samples in the FW ringbuffer. Could be static,
	 *		  but may be useful to customize for low-memory devices.
	 */
	size_t sample_slots;

	/** @em: Combined enable mask for all of the active sessions. */
	struct panthor_perf_enable_masks *em;

	/**
	 * @desc: Buffer descriptor for a sample in the FW ringbuffer. Note that this buffer
	 *        at current time does some interesting things with the zeroth block type. On
	 *        newer FW revisions, the first counter block of the sample is the METADATA block,
	 *        which contains a single value indicating the reason the sample was taken (if
	 *        any). This block must not be exposed to userspace, as userspace does not
	 *        have sufficient context to interpret it. As such, this block type is not
	 *        added to the uAPI, but we still use it in the kernel.
	 */
	struct panthor_perf_buffer_descriptor desc;

	/**
	 * @sample: Pointer to an upscaled and annotated sample that may be emitted to userspace.
	 *          This is used both as an intermediate buffer to do the zero-extension of the
	 *          32-bit counters to 64-bits and as a storage buffer in case the sampler
	 *          requests an additional sample that was not requested by any of the top-level
	 *          sessions (for instance, when changing the enable masks).
	 */
	u8 *sample;

	/**
	 * @prev_sample_reason: The reason the previous sample was taken, used to track
	 *                      system-wide state transitions between invocations of the
	 *                      sample handling.
	 */
	enum sample_reason prev_sample_reason;

	/**
	 * @sampler_lock: Lock used to guard the list of sessions and the sampler configuration.
	 *                In particular, it guards the @session_list and the @em.
	 *
	 */
	struct mutex sampler_lock;

	/** @session_list: List of all sessions. */
	struct list_head session_list;

	/** @pend_lock: Lock used to guard the list of sessions with pending samples. */
	spinlock_t pend_lock;

	/** @pending_samples: List of sessions requesting samples. */
	struct list_head pending_samples;

	/** @sample_requested: A sample has been requested. */
	bool sample_requested;

	/** @set_config: The set that will be configured onto the hardware. */
	u8 set_config;

	/**
	 * @last_fw_sample_time: The timestamp of the latest FW sample, to be used to set
	 *                       the start timestamp of the subsequent user sample.
	 */
	u64 last_fw_sample_time;

	/** @periodic_sampling: Data needed for periodic sampling. */
	struct {
		/**
		 * @periodic_sampling.interval_ns: The interval between successive
		 *                                 timer invocations in nanoseconds.
		 */
		ktime_t interval_ns;

		/**
		 * @periodic_sampling.timer: High-resolution timer used to request samples.
		 */
		struct hrtimer timer;

		/**
		 * @periodic_sampling.timer_active: Flag to enable/disable the timer.
		 */
		bool timer_active;
	} periodic_sampling;

	/**
	 * @ptdev: Backpointer to the Panthor device, needed to ring the global doorbell and
	 *         interface with FW.
	 */
	struct panthor_device *ptdev;

	/** @sample_workq: Workqueue to handle and accumulate samples. */
	struct workqueue_struct *sample_workq;

	/** @sample_work: Worker to consume available FW samples and expose them to the user. */
	struct work_struct sample_work;

	/**
	 * @clks: Clock cycle estimation data. The structures are independently modifiable under
	 * their own locks to avoid races between the rate notifier triggering and a sample
	 * being taken.
	 */
	struct {
		/**
		 * @enabled_clks: Bitmap of clocks enabled on the current system.
		 */
		DECLARE_BITMAP(enabled_clks, PANTHOR_CLOCKS_DOMAIN_MAX);

		/** @clks.clk: Clock cycle estimation for each of the possible clocks. */
		struct perf_clk_data {
			/** @clks.clk.lock: Lock used to guard the entire sub-structure. */
			spinlock_t lock;

			/** @clks.clk.clk_diffs: Rolling history of clock rate changes. */
			struct clk_diff clk_diffs[MAX_CLK_DIFFS];

			/** @clks.clk.diff_start: First clock rate change in @clk_diffs. */
			u32 diff_start;

			/** @clks.clk.diff_end: Last clock rate change in @clk_diffs. */
			u32 diff_end;

			/**
			 * @clks.clk.nb: Notifier used to receive clock rate change notifications.
			 */
			struct notifier_block nb;
		} clk[PANTHOR_CLOCKS_DOMAIN_MAX];
	} clks;
};

struct panthor_perf {
	/** @next_session: The ID of the next session. */
	u32 next_session;

	/** @session_range: The number of sessions supported at a time. */
	struct xa_limit session_range;

	/**
	 * @sessions: Global map of sessions, accessed by their ID.
	 */
	struct xarray sessions;

	/** @sampler: FW control interface. */
	struct panthor_perf_sampler sampler;
};

static size_t get_annotated_block_size(size_t counters_per_block)
{
	return struct_size_t(struct panthor_perf_counter_block, counters, counters_per_block);
}

static size_t session_get_user_sample_size(const struct drm_panthor_perf_info *const info)
{
	const size_t block_size = get_annotated_block_size(info->counters_per_block);
	const size_t block_nr = info->cshw_blocks + info->fw_blocks +
		info->tiler_blocks + info->memsys_blocks + info->shader_blocks +
		info->neural_blocks;

	return sizeof(struct drm_panthor_perf_sample_header) + (block_size * block_nr);
}

/**
 * PANTHOR_PERF_COUNTERS_PER_BLOCK - On CSF architectures pre-11.x, the number of counters
 * per block was hardcoded to be 64. Arch 11.0 onwards supports the PRFCNT_FEATURES GPU register,
 * which indicates the same information.
 */
#define PANTHOR_PERF_COUNTERS_PER_BLOCK (64)

static void panthor_perf_info_init(struct panthor_device *ptdev)
{
	struct panthor_fw_global_iface *glb_iface = panthor_fw_get_glb_iface(ptdev);
	struct drm_panthor_perf_info *const perf_info = &ptdev->perf_info;

	if (PERFCNT_FEATURES_MD_SIZE(glb_iface->control->perfcnt_features))
		perf_info->flags |= DRM_PANTHOR_PERF_BLOCK_STATES_SUPPORT;

	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_PRFCNT_FEATURES))
		perf_info->counters_per_block = PANTHOR_PERF_COUNTERS_PER_BLOCK;
	else {
		u64 features;

		if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_GPU_DISCOVER))
			features = gpu_read64(ptdev, GPU_PRFCNT_FEATURES);
		else
			features = gpu_read64(ptdev, DISCOVER_PRFCNT_FEATURES);

		perf_info->counters_per_block = PRFCNT_FEATURES_COUNTER_BLOCK_SIZE(features) /
			PANTHOR_HW_COUNTER_SIZE;
	}

	perf_info->sample_header_size = sizeof(struct drm_panthor_perf_sample_header);
	perf_info->block_header_size = sizeof(struct drm_panthor_perf_block_header);

	if (GLB_PERFCNT_FW_SIZE(glb_iface->control->perfcnt_size))
		perf_info->fw_blocks = 1;

	perf_info->cshw_blocks = 1;
	perf_info->tiler_blocks = 1;

	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_GPU_DISCOVER))
		perf_info->memsys_blocks = GPU_MEM_FEATURES_L2_SLICES(ptdev->gpu_info.mem_features);
	else {
		u64 l2_features = ptdev->gpu_info.l2_features_hi;

		l2_features = (l2_features << 32) | ptdev->gpu_info.l2_features;
		perf_info->memsys_blocks = GPU_L2_FEATURES_SLICES(l2_features);
	}

	perf_info->shader_blocks = hweight64(ptdev->gpu_info.shader_present);

	if (ptdev->gpu_info.gpu_features & GPU_FEATURES_NX)
		perf_info->neural_blocks = hweight64(ptdev->gpu_info.neural_present);
	else
		perf_info->neural_blocks = 0;

	perf_info->sample_size = session_get_user_sample_size(perf_info);

	if (ptdev->clks.core.clk)
		perf_info->supported_clocks |= BIT(DRM_PANTHOR_PERF_CLOCK_TOPLEVEL);
	if (ptdev->clks.coregroup.clk)
		perf_info->supported_clocks |= BIT(DRM_PANTHOR_PERF_CLOCK_COREGROUP);
	if (ptdev->clks.stacks.clk)
		perf_info->supported_clocks |= BIT(DRM_PANTHOR_PERF_CLOCK_SHADER);
	if (ptdev->clks.neural.clk)
		perf_info->supported_clocks |= BIT(DRM_PANTHOR_PERF_CLOCK_NEURAL);
}

static struct panthor_perf_enable_masks *panthor_perf_create_em(struct panthor_device *ptdev,
		struct drm_panthor_perf_cmd_setup *setup_args)
{
	struct panthor_perf_enable_masks *em __free(kfree) = kmalloc(sizeof(*em), GFP_KERNEL);
	if (!em)
		return ERR_PTR(-ENOMEM);

	bitmap_from_arr64(em->mask[DRM_PANTHOR_PERF_BLOCK_FW],
			setup_args->fw_enable_mask, PANTHOR_PERF_EM_BITS);
	bitmap_from_arr64(em->mask[DRM_PANTHOR_PERF_BLOCK_CSHW],
			setup_args->cshw_enable_mask, PANTHOR_PERF_EM_BITS);
	bitmap_from_arr64(em->mask[DRM_PANTHOR_PERF_BLOCK_TILER],
			setup_args->tiler_enable_mask, PANTHOR_PERF_EM_BITS);
	bitmap_from_arr64(em->mask[DRM_PANTHOR_PERF_BLOCK_MEMSYS],
			setup_args->memsys_enable_mask, PANTHOR_PERF_EM_BITS);
	bitmap_from_arr64(em->mask[DRM_PANTHOR_PERF_BLOCK_SHADER],
			setup_args->shader_enable_mask, PANTHOR_PERF_EM_BITS);

	if (ptdev->gpu_info.gpu_features & GPU_FEATURES_NX)
		bitmap_from_arr64(em->mask[DRM_PANTHOR_PERF_BLOCK_NEURAL],
				setup_args->neural_enable_mask, PANTHOR_PERF_EM_BITS);
	else {
		bitmap_zero(em->mask[DRM_PANTHOR_PERF_BLOCK_NEURAL], PANTHOR_PERF_EM_BITS);

		if (setup_args->neural_enable_mask[0] || setup_args->neural_enable_mask[1])
			return ERR_PTR(-EINVAL);
	}

	return no_free_ptr(em);
}

static void panthor_perf_em_add(struct panthor_perf_enable_masks *dst_em,
		const struct panthor_perf_enable_masks *const src_em)
{
	size_t i = 0;

	for (i = DRM_PANTHOR_PERF_BLOCK_FIRST; i <= DRM_PANTHOR_PERF_BLOCK_LAST; i++)
		bitmap_or(dst_em->mask[i], dst_em->mask[i], src_em->mask[i], PANTHOR_PERF_EM_BITS);
}

static u64 session_read_extract_idx(struct panthor_perf_session *session)
{
	/*
	 * Userspace will update their own extract index to indicate that a sample is consumed
	 * from the ringbuffer, and we must ensure we read the latest value.
	 */
	return smp_load_acquire(&session->control->extract_idx);
}

static void session_write_insert_idx(struct panthor_perf_session *session, u64 idx)
{
	/* Userspace needs the insert index to know where to look for the sample. */
	smp_store_release(&session->control->insert_idx, idx);
}

static u64 session_read_insert_idx(struct panthor_perf_session *session)
{
	/*
	 * Userspace is able to write to the insert index, since it is mapped
	 * on the same page as the extract index. This should not happen
	 * in regular operation.
	 */
	return smp_load_acquire(&session->control->insert_idx);
}

static void session_get(struct panthor_perf_session *session)
{
	kref_get(&session->ref);
}

static void session_free(struct kref *ref)
{
	struct panthor_perf_session *session = container_of(ref, typeof(*session), ref);

	if (session->samples && session->ring_buf) {
		struct iosys_map map = IOSYS_MAP_INIT_VADDR(session->samples);

		drm_gem_vunmap(session->ring_buf, &map);
		drm_gem_object_put(session->ring_buf);
	}

	if (session->control && session->control_buf) {
		struct iosys_map map = IOSYS_MAP_INIT_VADDR(session->control);

		drm_gem_vunmap(session->control_buf, &map);
		drm_gem_object_put(session->control_buf);
	}

	kfree(session->enabled_counters);

	eventfd_ctx_put(session->eventfd);

	kfree(session);
}

static void session_put(struct panthor_perf_session *session)
{
	kref_put(&session->ref, session_free);
}

/**
 * session_find - Find a session associated with the given session ID and
 *                panthor_file.
 * @pfile: Panthor file.
 * @perf: Panthor perf.
 * @sid: Session ID.
 *
 * The reference count of a valid session is increased to ensure it does not disappear
 * in the window between the XA lock being dropped and the internal session functions
 * being called.
 *
 * Return: valid session pointer or an ERR_PTR.
 */
static struct panthor_perf_session *session_find(struct panthor_file *pfile,
		struct panthor_perf *perf, u32 sid)
{
	struct panthor_perf_session *session;

	trace_panthor_device_generic_work_guard(pfile->ptdev, "perf", "session_find");

	if (!perf)
		return ERR_PTR(-EINVAL);

	xa_lock(&perf->sessions);
	session = xa_load(&perf->sessions, sid);

	if (!session || xa_is_err(session)) {
		xa_unlock(&perf->sessions);
		return ERR_PTR(-EBADF);
	}

	if (session->pfile != pfile) {
		xa_unlock(&perf->sessions);
		return ERR_PTR(-EINVAL);
	}

	session_get(session);
	xa_unlock(&perf->sessions);

	return session;
}

static u32 compress_enable_mask(u32 counters, const unsigned long *const src)
{
	size_t i;
	u32 result = 0;
	const unsigned long ctr_per_bit = counters / BITS_PER_TYPE(u32);

	for_each_set_bit(i, src, counters) {
		const unsigned long pos = div_u64(i, ctr_per_bit);

		result |= BIT(pos);
	}

	return result;
}

static void expand_enable_mask(u32 em, u32 counters, unsigned long *const dst)
{
	size_t i;
	const unsigned long ctrs_per_bit = counters / BITS_PER_TYPE(u32);
	DECLARE_BITMAP(emb, BITS_PER_TYPE(u32));

	bitmap_from_arr32(emb, &em, BITS_PER_TYPE(u32));

	for_each_set_bit(i, emb, BITS_PER_TYPE(u32))
		bitmap_set(dst, i * ctrs_per_bit, ctrs_per_bit);
}

static enum drm_panthor_perf_block_type
panthor_perf_block_get_type(struct panthor_perf_buffer_descriptor *const desc, size_t offset)
{
	unsigned long type;

	for_each_set_bit(type, desc->available_blocks, DRM_PANTHOR_PERF_BLOCK_MAX) {
		const size_t block_start = desc->blocks[type].offset;
		const size_t block_count = desc->blocks[type].block_count;
		const size_t block_end = desc->blocks[type].offset +
			desc->block_size * block_count;

		if (!block_count)
			continue;

		if ((offset >= block_start) && (offset < block_end))
			return type;
	}

	return DRM_PANTHOR_PERF_BLOCK_MAX;
}

static u32 panthor_perf_block_get_id(struct panthor_perf_buffer_descriptor *const desc,
				     enum drm_panthor_perf_block_type type,
				     size_t offset)
{
	return div_u64(offset - desc->blocks[type].offset, desc->block_size);
}

/**
 * panthor_perf_block_is_available - Check whether the current block instance is available.
 *
 * @desc:   Buffer descriptor
 * @type:   Current block type
 * @offset: Offset into a FW sample
 *
 * Some types of blocks, like shader cores, may be physically sparse: certain cores may be fused
 * off and unavailable to be used. To simplify the handling of the performance counters in hardware,
 * the sample size is determined by the maximum number of available shader cores, not by the current
 * hardware's configuration. This means that a GPU with shader core mask 0b101101 would size its
 * buffer in the same fashion as a GPU with the shader core mask 0b111000. The regions of memory
 * corresponding to the fused off shader cores will be zeroed, so they can be skipped.
 *
 * Return: True if the block instance is available, false otherwise.
 */
static bool panthor_perf_block_is_available(struct panthor_perf_buffer_descriptor *const desc,
					    enum drm_panthor_perf_block_type type,
					    size_t offset)
{
	DECLARE_BITMAP(phys_mask, 64) = { BITMAP_FROM_U64(desc->blocks[type].phys_mask) };
	const u32 id = panthor_perf_block_get_id(desc, type, offset);

	return test_bit(id, phys_mask);
}

static u8 panthor_perf_get_global_block_states(enum sample_reason curr_sample_reason,
					       enum sample_reason prev_sample_reason,
					       u32 enable_mask)
{
	u8 block_states = DRM_PANTHOR_PERF_BLOCK_STATE_UNKNOWN;

	if (curr_sample_reason == SAMPLE_REASON_NONE ||
			curr_sample_reason == SAMPLE_REASON_AFTER_WARM_BOOT) {
		block_states |= DRM_PANTHOR_PERF_BLOCK_STATE_NORMAL |
			 DRM_PANTHOR_PERF_BLOCK_STATE_AVAILABLE;
	}

	if (curr_sample_reason == SAMPLE_REASON_BEFORE_PROTM ||
			prev_sample_reason == SAMPLE_REASON_BEFORE_PROTM)
		block_states |= DRM_PANTHOR_PERF_BLOCK_STATE_PROTECTED;

	if (curr_sample_reason == SAMPLE_REASON_BEFORE_HALT)
		block_states |= DRM_PANTHOR_PERF_BLOCK_STATE_OFF;

	if (curr_sample_reason == SAMPLE_REASON_BEFORE_SUSPEND)
		block_states |= DRM_PANTHOR_PERF_BLOCK_STATE_OFF;

	if (curr_sample_reason == SAMPLE_REASON_BEFORE_YIELD)
		block_states |= DRM_PANTHOR_PERF_BLOCK_STATE_UNAVAILABLE;

	return block_states;
}

static u8 panthor_perf_get_instance_block_states(enum drm_panthor_perf_block_type type,
						 u32 enable_mask)
{
	u8 block_states = DRM_PANTHOR_PERF_BLOCK_STATE_UNKNOWN;

	if (type == DRM_PANTHOR_PERF_BLOCK_SHADER ||
			type == DRM_PANTHOR_PERF_BLOCK_NEURAL)
		block_states |= !!enable_mask ? DRM_PANTHOR_PERF_BLOCK_STATE_ON :
			DRM_PANTHOR_PERF_BLOCK_STATE_OFF;
	else
		block_states |= DRM_PANTHOR_PERF_BLOCK_STATE_ON;

	return block_states;
}

static void panthor_perf_handle_fw_sample(struct panthor_device *ptdev, u8 *fw_sample)
{
	struct panthor_perf *perf = ptdev->perf;
	struct panthor_perf_sampler *sampler = &ptdev->perf->sampler;
	const size_t ann_block_size =
		get_annotated_block_size(ptdev->perf_info.counters_per_block);
	enum sample_reason prev_sample_reason = sampler->prev_sample_reason;
	enum sample_reason curr_sample_reason = SAMPLE_REASON_NONE;
	u8 glb_blk_stt = 0;

	for (size_t fw_off = 0, ann_off = sizeof(struct drm_panthor_perf_sample_header);
			fw_off < sampler->desc.buffer_size;
			fw_off += sampler->desc.block_size)

	{
		struct panthor_perf_counter_block *blk =
			(typeof(blk))(perf->sampler.sample + ann_off);
		u32 *const block = (u32 *)(fw_sample + fw_off);
		const u32 prfcnt_en = block[PANTHOR_CTR_PRFCNT_EN];

		enum drm_panthor_perf_block_type type =
			panthor_perf_block_get_type(&sampler->desc, fw_off);

		if (type == DRM_PANTHOR_PERF_BLOCK_MAX) {
			drm_err(&ptdev->base,
					"Block misidentified when consuming sample!");
			continue;
		}

		if (!panthor_perf_block_is_available(&sampler->desc, type, fw_off))
			continue;

		if (type == DRM_PANTHOR_PERF_BLOCK_METADATA) {
			curr_sample_reason = block[PANTHOR_CTR_SAMPLE_REASON];

			glb_blk_stt = panthor_perf_get_global_block_states(
					curr_sample_reason,
					prev_sample_reason,
					prfcnt_en);

			/*
			 * The host must clear the SAMPLE_REASON to acknowledge it has
			 * consumed the sample.
			 */
			block[PANTHOR_CTR_SAMPLE_REASON] = 0;
			continue;
		}

		enum drm_panthor_perf_clock clk = sampler->desc.blocks[type].clock_id;
		DECLARE_BITMAP(expanded_em, PANTHOR_PERF_EM_BITS) = { 0 };

		expand_enable_mask(prfcnt_en, ptdev->perf_info.counters_per_block,
				   expanded_em);

		const u32 idx = panthor_perf_block_get_id(&sampler->desc, type, fw_off);
		const u8 block_states = glb_blk_stt
			| panthor_perf_get_instance_block_states(type, prfcnt_en);

		blk->header = (struct drm_panthor_perf_block_header) {
			.clock = clk,
			.block_idx = idx,
			.block_type = type,
			.block_states = block_states,
		};
		bitmap_to_arr64(blk->header.enable_mask, expanded_em, PANTHOR_PERF_EM_BITS);

		trace_panthor_device_generic_work_begin(ptdev, "perf", "copy_data");
		/*
		 * The four header counters must be treated differently, because they are
		 * not additive. For the fourth, the assignment does not matter, as it
		 * is reserved and should be zero.
		 */
		blk->counters[PANTHOR_CTR_TIMESTAMP_LO] = block[PANTHOR_CTR_TIMESTAMP_LO];
		blk->counters[PANTHOR_CTR_TIMESTAMP_HI] = block[PANTHOR_CTR_TIMESTAMP_HI];
		blk->counters[PANTHOR_CTR_PRFCNT_EN] = block[PANTHOR_CTR_PRFCNT_EN];

		/*
		 * The host must clear PRFCNT_EN to acknowledge it has consumed the sample.
		 */
		block[PANTHOR_CTR_PRFCNT_EN] = 0;

		for (size_t k = PANTHOR_HEADER_COUNTERS;
				k < ptdev->perf_info.counters_per_block;
				k++)
			blk->counters[k] += block[k];
		trace_panthor_device_generic_work_end(ptdev, "perf", "copy_data");

		if (type == DRM_PANTHOR_PERF_BLOCK_CSHW) {
			const u64 gpu_timestamp = (blk->counters[PANTHOR_CTR_TIMESTAMP_HI] << 32) |
				blk->counters[PANTHOR_CTR_TIMESTAMP_LO];
			sampler->last_fw_sample_time = panthor_gpu_to_cpu_time(ptdev,
									       gpu_timestamp);
		}

		ann_off += ann_block_size;
	}

	sampler->prev_sample_reason = curr_sample_reason;
}

static void panthor_perf_handle_fw_samples(struct panthor_device *ptdev, u32 extract_idx,
					   u32 insert_idx)
{
	struct panthor_perf_sampler *sampler = &ptdev->perf->sampler;
	u32 i;

	trace_panthor_device_generic_work_guard(ptdev, "perf", "handle_sample");

	for (i = extract_idx; i != insert_idx; i++) {
		u32 slot = i % sampler->sample_slots;
		u8 *fw_sample = (u8 *)sampler->rb->kmap + slot * sampler->desc.buffer_size;

		panthor_perf_handle_fw_sample(ptdev, fw_sample);
	}
}

static size_t panthor_perf_get_fw_reported_size(struct panthor_device *ptdev)
{
	struct panthor_fw_global_iface *glb_iface = panthor_fw_get_glb_iface(ptdev);

	size_t fw_size = GLB_PERFCNT_FW_SIZE(glb_iface->control->perfcnt_size);
	size_t hw_size = GLB_PERFCNT_HW_SIZE(glb_iface->control->perfcnt_size);
	size_t md_size = PERFCNT_FEATURES_MD_SIZE(glb_iface->control->perfcnt_features);

	return md_size + fw_size + hw_size;
}

#define PANTHOR_PERF_SET_BLOCK_DESC_DATA(__desc, __type, __blk_count, __phys_mask, __offset, \
										__clock_id) \
	({ \
		(__desc)->blocks[(__type)].offset = (__offset); \
		(__desc)->blocks[(__type)].block_count = (__blk_count);  \
		(__desc)->blocks[(__type)].phys_mask = (__phys_mask);   \
		(__desc)->blocks[(__type)].clock_id = (__clock_id);   \
		if ((__blk_count))                                    \
			set_bit((__type), (__desc)->available_blocks); \
		(__offset) + ((__desc)->block_size) * (__blk_count); \
	 })

static size_t get_reserved_shader_core_blocks(struct panthor_device *ptdev)
{
	const u64 sc_mask = ptdev->gpu_info.shader_present;

	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_GPU_DISCOVER))
		return fls64(sc_mask);
	else
		return ptdev->perf_info.shader_blocks;
}

#define BLK_MASK(x) GENMASK_ULL((x)-1, 0)

static u64 get_shader_core_mask(struct panthor_device *ptdev)
{
	const u64 sc_mask = ptdev->gpu_info.shader_present;

	if (!panthor_hw_has_feature(ptdev, PANTHOR_HW_FEATURE_GPU_DISCOVER))
		return sc_mask;
	else
		return BLK_MASK(ptdev->perf_info.shader_blocks);
}

static u64 phys_mask_to_virt_mask(u64 main_mask, u64 subset_mask)
{
	const unsigned long parent_mask[] = {
		BITMAP_FROM_U64(main_mask),
	};
	u64 cur_bit;
	u64 virt_mask = 0;

	for_each_set_bit(cur_bit, parent_mask, BITS_PER_TYPE(u64)) {
		if (subset_mask & BIT_MASK(cur_bit)) {
			const u64 lower_mask = GENMASK_ULL(cur_bit, 0);
			const u64 vid = hweight64(main_mask & lower_mask) - 1;

			virt_mask |= BIT_MASK(vid);
		}
	}
	return virt_mask;
}

static u64 get_nx_compressed_mask(struct panthor_device *ptdev)
{
	const u64 sc_mask = ptdev->gpu_info.shader_present;
	const u64 nx_mask = ptdev->gpu_info.neural_present;

	return phys_mask_to_virt_mask(sc_mask, nx_mask);
}

static int panthor_perf_setup_fw_buffer_desc(struct panthor_device *ptdev,
		struct panthor_perf_sampler *sampler)
{
	const struct drm_panthor_perf_info *const info = &ptdev->perf_info;
	const size_t block_size = info->counters_per_block * PANTHOR_HW_COUNTER_SIZE;
	struct panthor_perf_buffer_descriptor *desc = &sampler->desc;
	const size_t fw_sample_size = panthor_perf_get_fw_reported_size(ptdev);
	size_t offset = 0;

	trace_panthor_device_generic_work_guard(ptdev, "perf", "setup_fw_buffer_desc");

	desc->block_size = block_size;

	for (enum drm_panthor_perf_block_type type = 0; type < DRM_PANTHOR_PERF_BLOCK_MAX; type++) {
		switch (type) {
		case DRM_PANTHOR_PERF_BLOCK_METADATA:
			if (info->flags & DRM_PANTHOR_PERF_BLOCK_STATES_SUPPORT)
				offset = PANTHOR_PERF_SET_BLOCK_DESC_DATA(desc, type, 1,
						BLK_MASK(1), offset,
						DRM_PANTHOR_PERF_CLOCK_TOPLEVEL);
			break;
		case DRM_PANTHOR_PERF_BLOCK_FW:
			offset = PANTHOR_PERF_SET_BLOCK_DESC_DATA(desc, type, info->fw_blocks,
					BLK_MASK(info->fw_blocks), offset,
					DRM_PANTHOR_PERF_CLOCK_TOPLEVEL);
			break;
		case DRM_PANTHOR_PERF_BLOCK_CSHW:
			offset = PANTHOR_PERF_SET_BLOCK_DESC_DATA(desc, type, info->cshw_blocks,
					BLK_MASK(info->cshw_blocks), offset,
					DRM_PANTHOR_PERF_CLOCK_TOPLEVEL);
			break;
		case DRM_PANTHOR_PERF_BLOCK_TILER:
			offset = PANTHOR_PERF_SET_BLOCK_DESC_DATA(desc, type, info->tiler_blocks,
					BLK_MASK(info->tiler_blocks), offset,
					DRM_PANTHOR_PERF_CLOCK_TOPLEVEL);
			break;
		case DRM_PANTHOR_PERF_BLOCK_MEMSYS:
			offset = PANTHOR_PERF_SET_BLOCK_DESC_DATA(desc, type, info->memsys_blocks,
					BLK_MASK(info->memsys_blocks), offset,
					DRM_PANTHOR_PERF_CLOCK_TOPLEVEL);
			break;
		case DRM_PANTHOR_PERF_BLOCK_SHADER:
			{
				enum drm_panthor_perf_clock clock_id;
				const struct drm_panthor_perf_info *perf_info = &ptdev->perf_info;

				if (perf_info->supported_clocks &
					BIT(DRM_PANTHOR_PERF_CLOCK_SHADER))
					clock_id = DRM_PANTHOR_PERF_CLOCK_SHADER;
				else if (perf_info->supported_clocks &
					BIT(DRM_PANTHOR_PERF_CLOCK_COREGROUP))
					clock_id = DRM_PANTHOR_PERF_CLOCK_COREGROUP;
				else
					clock_id = DRM_PANTHOR_PERF_CLOCK_TOPLEVEL;

				offset = PANTHOR_PERF_SET_BLOCK_DESC_DATA(desc, type,
						get_reserved_shader_core_blocks(ptdev),
						get_shader_core_mask(ptdev),
						offset, clock_id);
				break;
			}
		case DRM_PANTHOR_PERF_BLOCK_NEURAL:
			/**
			 * We use the shader core count for both the shader cores and the neural
			 * Accelerators, since the performance counter output buffer structure
			 * dictates that the space reserved for Neural Accelerator blocks should be
			 * 1:1 with the amount of space reserved for shader cores, with empty
			 * counter blocks being zeroed.
			 */
			if (ptdev->gpu_info.gpu_features & GPU_FEATURES_NX) {
				enum drm_panthor_perf_clock clock_id;
				const struct drm_panthor_perf_info *perf_info = &ptdev->perf_info;

				if (perf_info->supported_clocks &
					BIT(DRM_PANTHOR_PERF_CLOCK_NEURAL))
					clock_id = DRM_PANTHOR_PERF_CLOCK_NEURAL;
				else if (perf_info->supported_clocks &
					BIT(DRM_PANTHOR_PERF_CLOCK_COREGROUP))
					clock_id = DRM_PANTHOR_PERF_CLOCK_COREGROUP;
				else
					clock_id = DRM_PANTHOR_PERF_CLOCK_TOPLEVEL;

				offset = PANTHOR_PERF_SET_BLOCK_DESC_DATA(desc, type,
						get_reserved_shader_core_blocks(ptdev),
						get_nx_compressed_mask(ptdev), offset, clock_id);
			}
			break;
		case DRM_PANTHOR_PERF_BLOCK_MAX:
			drm_WARN_ON_ONCE(&ptdev->base,
					"DRM_PANTHOR_PERF_BLOCK_MAX should be unreachable!");
			break;
		}
	}

	/* Computed size is not the same as the reported size, so we should not proceed in
	 * initializing the sampling session.
	 */
	if (offset != fw_sample_size) {
		drm_err(&ptdev->base, "Computed offset %zu does not match FW offset %zu",
				offset, fw_sample_size);
		return -EINVAL;
	}

	desc->buffer_size = offset;

	return 0;
}

static void panthor_perf_sampler_start_timer(struct panthor_perf_sampler *sampler)
{
	lockdep_assert_held(&sampler->sampler_lock);

	/*
	 * The sampling period is started at and reset to half a second to avoid counter overflow
	 * on a fast MCU.
	 */
	u64 common_sampling_period_ns = div_u64(NSEC_PER_SEC, 2);
	struct list_head *pos;

	list_for_each(pos, &sampler->session_list) {
		struct panthor_perf_session *session = list_entry(pos,
				struct panthor_perf_session, sessions);
		const u64 sample_freq_ns = session->sample_freq_ns;

		if (test_bit(PANTHOR_PERF_SESSION_ACTIVE, session->state) &&
				sample_freq_ns)
			common_sampling_period_ns = MIN(common_sampling_period_ns, sample_freq_ns);
	}

	const u64 curr_time_ns = ktime_get_raw_ns();

	list_for_each(pos, &sampler->session_list) {
		struct panthor_perf_session *session = list_entry(pos, struct panthor_perf_session,
								  sessions);
		const u64 sample_freq_ns = session->sample_freq_ns;

		if (sample_freq_ns) {
			const u64 comp_interval_ns = rounddown(session->sample_freq_ns,
							       common_sampling_period_ns);

			session->computed_interval_ns = comp_interval_ns;
			session->last_sample_time = curr_time_ns;
		}
	}

	if (!sampler->periodic_sampling.timer_active) {
		sampler->periodic_sampling.timer_active = true;
		sampler->periodic_sampling.interval_ns = common_sampling_period_ns;
		hrtimer_start(&sampler->periodic_sampling.timer,
			      ns_to_ktime(sampler->periodic_sampling.interval_ns),
			      HRTIMER_MODE_REL);
	}
}

static void panthor_perf_sampler_stop_timer(struct panthor_perf_sampler *sampler)
{
	lockdep_assert_held(&sampler->sampler_lock);

	if (sampler->periodic_sampling.timer_active) {
		sampler->periodic_sampling.timer_active = false;
		hrtimer_cancel(&sampler->periodic_sampling.timer);
	}
}

static void panthor_perf_sampler_recompute_timer(struct panthor_perf_sampler *sampler)
{
	guard(mutex)(&sampler->sampler_lock);

	panthor_perf_sampler_stop_timer(sampler);
	panthor_perf_sampler_start_timer(sampler);
}

static int panthor_perf_fw_stop_sampling(struct panthor_perf_sampler *sampler)
{
	struct panthor_device *ptdev = sampler->ptdev;
	struct panthor_fw_global_iface *glb_iface = panthor_fw_get_glb_iface(ptdev);
	u32 acked;
	int ret;

	lockdep_assert_held(&sampler->sampler_lock);

	trace_panthor_device_generic_work_guard(ptdev, "perf", "fw_stop_sampling");

	panthor_perf_sampler_stop_timer(sampler);

	flush_work(&sampler->sample_work);

	if (~READ_ONCE(glb_iface->input->req) & GLB_PERFCNT_ENABLE)
		return 0;

	panthor_fw_update_reqs(ptdev->fw_glb_iface_lock, glb_iface, req, 0, GLB_PERFCNT_ENABLE);
	gpu_write(ptdev, CSF_DOORBELL(CSF_GLB_DOORBELL_ID), 1);
	ret = panthor_fw_glb_wait_acks(ptdev, GLB_PERFCNT_ENABLE, &acked, FW_REQ_TIMEOUT_MS);
	if (ret)
		drm_warn(&ptdev->base, "Could not disable performance counters");

	return ret;
}

static int panthor_perf_fw_start_sampling(struct panthor_perf_sampler *sampler)
{
	struct panthor_device *ptdev = sampler->ptdev;
	struct panthor_fw_global_iface *glb_iface = panthor_fw_get_glb_iface(ptdev);
	u32 acked;
	int ret;

	trace_panthor_device_generic_work_guard(ptdev, "perf", "fw_start_sampling");

	/**
	 * The spec mandates that the host zero the PRFCNT_EXTRACT register before an enable
	 * operation, and each (re-)enable will require an enable-disable pair to program
	 * the new changes onto the FW interface.
	 */
	WRITE_ONCE(glb_iface->input->perfcnt_extract, 0);

	if (READ_ONCE(glb_iface->input->req) & GLB_PERFCNT_ENABLE)
		return 0;

	panthor_fw_update_reqs(ptdev->fw_glb_iface_lock, glb_iface,
			req, GLB_PERFCNT_ENABLE, GLB_PERFCNT_ENABLE);
	gpu_write(ptdev, CSF_DOORBELL(CSF_GLB_DOORBELL_ID), 1);
	ret = panthor_fw_glb_wait_acks(ptdev, GLB_PERFCNT_ENABLE, &acked, FW_REQ_TIMEOUT_MS);
	if (ret)
		drm_warn(&ptdev->base, "Could not enable performance counters");

	panthor_perf_sampler_start_timer(sampler);

	return ret;
}

static void panthor_perf_fw_write_config(struct panthor_perf_sampler *sampler,
		struct panthor_perf_enable_masks *em)
{
	struct panthor_fw_global_iface *glb_iface = panthor_fw_get_glb_iface(sampler->ptdev);
	const struct drm_panthor_perf_info *info = &sampler->ptdev->perf_info;
	const u32 counters = info->counters_per_block;
	const u32 hdr_bits = PANTHOR_HEADER_COUNTERS /
			    (info->counters_per_block / BITS_PER_TYPE(u32));
	u32 perfcnt_config;

	trace_panthor_device_generic_work_guard(sampler->ptdev, "perf", "fw_write_em");

	glb_iface->input->perfcnt_csf_enable =
		compress_enable_mask(counters, em->mask[DRM_PANTHOR_PERF_BLOCK_CSHW]) | hdr_bits;
	glb_iface->input->perfcnt_shader_enable =
		compress_enable_mask(counters, em->mask[DRM_PANTHOR_PERF_BLOCK_SHADER]) | hdr_bits;
	glb_iface->input->perfcnt_mmu_l2_enable =
		compress_enable_mask(counters, em->mask[DRM_PANTHOR_PERF_BLOCK_MEMSYS]) | hdr_bits;
	glb_iface->input->perfcnt_tiler_enable =
		compress_enable_mask(counters, em->mask[DRM_PANTHOR_PERF_BLOCK_TILER]) | hdr_bits;
	glb_iface->input->perfcnt_fw_enable =
		compress_enable_mask(counters, em->mask[DRM_PANTHOR_PERF_BLOCK_FW]);
	if (glb_iface->input->perfcnt_fw_enable)
		glb_iface->input->perfcnt_fw_enable |= hdr_bits;

#ifndef CONFIG_DRM_PANTHOR_FW_SCHED
	/* Explicitly always disable CSG counters. */
	glb_iface->input->perfcnt_csg_enable = 0;
#endif

	glb_iface->input->perfcnt_neural_enable =
		compress_enable_mask(counters, em->mask[DRM_PANTHOR_PERF_BLOCK_NEURAL]);
	if (sampler->ptdev->gpu_info.gpu_features & GPU_FEATURES_NX)
		glb_iface->input->perfcnt_neural_enable |= hdr_bits;

#ifndef CONFIG_DRM_PANTHOR_FW_SCHED
	WRITE_ONCE(glb_iface->input->perfcnt_as, panthor_vm_jasid(panthor_fw_vm(sampler->ptdev)));
#endif
	WRITE_ONCE(glb_iface->input->perfcnt_base, panthor_kernel_bo_gpuva(sampler->rb));

	perfcnt_config = GLB_PERFCNT_CONFIG_SIZE(perf_ringbuf_slots);
	perfcnt_config |= GLB_PERFCNT_CONFIG_SET(sampler->set_config);
	if (sampler->ptdev->perf_info.flags & DRM_PANTHOR_PERF_BLOCK_STATES_SUPPORT)
		perfcnt_config |= GLB_PERFCNT_METADATA_ENABLE;

	WRITE_ONCE(glb_iface->input->perfcnt_config, perfcnt_config);
}

static void panthor_perf_fw_write_sampler_config(struct panthor_perf_sampler *sampler)
{
	panthor_perf_fw_write_config(sampler, sampler->em);
}

static s64 panthor_clk_get_cycles_elapsed(ktime_t start, ktime_t end, u64 rate)
{
	const ktime_t ts_diff = ktime_sub(end, start);
	struct timespec64 ts = ktime_to_timespec64(ts_diff);

	return rate * ts.tv_sec + mul_u64_u64_div_u64(ts.tv_nsec, rate, NSEC_PER_SEC);
}

static u64 panthor_clk_diff_cycles_elapsed(struct clk_diff *const rate, ktime_t curr_ts)
{
	return rate->cycles_elapsed + panthor_clk_get_cycles_elapsed(rate->ts, curr_ts,
								     rate->curr_freq);
}

static u64 panthor_perf_clk_get_cycles(struct perf_clk_data *clkd, ktime_t ts)
{
	guard(spinlock_irqsave)(&clkd->lock);

	const u64 diff_start = clkd->diff_start;
	const u64 diff_end = clkd->diff_end;

	/* Case 1: The buffer did not contain enough history to accurately estimate
	 *         the number of clock cycles. In this case, estimate based on
	 *         the last known clock frequency.
	 */
	if (ts < clkd->clk_diffs[diff_start].ts) {
		struct clk_diff *diff = &clkd->clk_diffs[diff_start];

		return diff->cycles_elapsed +
			panthor_clk_get_cycles_elapsed(diff->ts, ts, diff->prev_freq);
	}

	/* Case 2: The sample is being taken sometime after the last clock change. In this
	 *         case, this is straight-forward, and we can estimate the clock cycles based
	 *         solely off the current frequency.
	 */
	if (clkd->clk_diffs[diff_end].ts < ts)
		return panthor_clk_diff_cycles_elapsed(&clkd->clk_diffs[diff_end], ts);

	/* Case 3: The sample is being taken sometime during the window of recorded history.
	 *         Use the estimation from one of the samples.
	 */
	for (u64 i = diff_start; i != diff_end; i = (i + 1) % MAX_CLK_DIFFS) {
		if (clkd->clk_diffs[i].ts <= ts && ts < clkd->clk_diffs[(i + 1) % MAX_CLK_DIFFS].ts)
			return panthor_clk_diff_cycles_elapsed(&clkd->clk_diffs[i], ts);
	}

	return 0;
}

static void session_write_clock_samples(struct panthor_perf_sampler *sampler,
					struct panthor_perf_session *session,
					struct drm_panthor_perf_sample_header *hdr)
{
	u64 *const cycle_entry[] = {
		[DRM_PANTHOR_PERF_CLOCK_TOPLEVEL] = &hdr->toplevel_clock_cycles,
		[DRM_PANTHOR_PERF_CLOCK_COREGROUP] = &hdr->coregroup_clock_cycles,
		[DRM_PANTHOR_PERF_CLOCK_SHADER] = &hdr->shader_clock_cycles,
		[DRM_PANTHOR_PERF_CLOCK_NEURAL] = &hdr->neural_clock_cycles
	};

	for (size_t i = 0; i < PANTHOR_CLOCKS_DOMAIN_MAX; i++) {
		if (test_bit(i, sampler->clks.enabled_clks)) {
			struct perf_clk_data *clkd = &sampler->clks.clk[i];
			const ktime_t ts = hdr->timestamp_end_ns;

			*cycle_entry[i] = abs_diff(panthor_perf_clk_get_cycles(clkd, ts),
						   session->sample_start_cycles[i]);
		} else {
			*cycle_entry[i] = 0;
		}
	}
}

static void session_populate_sample_header(struct panthor_device *ptdev,
					   struct panthor_perf_sampler *sampler,
					   struct panthor_perf_session *session,
					   struct drm_panthor_perf_sample_header *hdr,
					   u8 set, u32 flags)
{
	*hdr = (struct drm_panthor_perf_sample_header) {
		.block_set = set,
		.user_data = session->user_data,
		.flags = flags,
		.timestamp_start_ns = session->sample_start_ns,
		.timestamp_end_ns = sampler->last_fw_sample_time,
	};

	session_write_clock_samples(sampler, session, hdr);
}

static void session_update_sample_header(struct panthor_device *ptdev,
					 struct panthor_perf_sampler *sampler,
					 struct panthor_perf_session *session,
					 struct drm_panthor_perf_sample_header *hdr)
{
	hdr->timestamp_end_ns = sampler->last_fw_sample_time;
	hdr->user_data = session->user_data;

	session_write_clock_samples(sampler, session, hdr);
}

typedef void (*block_callback)(struct panthor_perf_session *session,
			       struct panthor_perf_counter_block *src,
			       struct panthor_perf_counter_block *dst,
			       size_t counters_per_block);

static void session_call_per_block(const struct drm_panthor_perf_info *info,
				   struct panthor_perf_session *session,
				   block_callback cb, u8 *src, u8 *dst)
{
	const size_t block_size = get_annotated_block_size(info->counters_per_block);
	const size_t data_size =
		info->sample_size - sizeof(struct drm_panthor_perf_sample_header);

	for (size_t off = 0; off < data_size; off += block_size) {
		struct panthor_perf_counter_block *src_blk = (typeof(src_blk))(src + off);
		struct panthor_perf_counter_block *dst_blk = (typeof(dst_blk))(dst + off);

		cb(session, src_blk, dst_blk, info->counters_per_block);
	}
}

static void accumulate_block(struct panthor_perf_session *session,
			     struct panthor_perf_counter_block *src,
			     struct panthor_perf_counter_block *dst,
			     size_t counters_per_block)
{
	DECLARE_BITMAP(mask, PANTHOR_PERF_EM_BITS);

	bitmap_from_arr64(mask, dst->header.enable_mask, PANTHOR_PERF_EM_BITS);
	bitmap_clear(mask, 0, PANTHOR_HEADER_COUNTERS);

	dst->counters[PANTHOR_CTR_TIMESTAMP_HI] =
		src->counters[PANTHOR_CTR_TIMESTAMP_HI];
	dst->counters[PANTHOR_CTR_TIMESTAMP_LO] =
		src->counters[PANTHOR_CTR_TIMESTAMP_LO];

	for (size_t ctr_idx = PANTHOR_HEADER_COUNTERS; ctr_idx < counters_per_block; ctr_idx++)
		if (test_bit(ctr_idx, mask))
			dst->counters[ctr_idx] += src->counters[ctr_idx];
}

/**
 * session_accumulate_sample - Accumulate the counters that are requested by the session
 *                             into the target buffer.
 *
 * @ptdev: Panthor device
 * @sampler: Perf sampler
 * @session: Perf session
 * @session_sample: Starting offset of the sample in the userspace mapping.
 * @sampler_sample: Starting offset of the sample in the sampler intermediate buffer.
 *
 * The hardware supports counter selection at the granularity of 1 bit per 4 counters, and there
 * is a single global FW frontend to program the counter requests from multiple sessions. This may
 * lead to a large disparity between the requested and provided counters for an individual client.
 * To remove this cross-talk, we patch out the counters that have not been requested by this
 * session and update the PRFCNT_EN, the header counter containing a bitmask of enabled counters,
 * accordingly.
 */
static void session_accumulate_sample(struct panthor_device *ptdev,
				      struct panthor_perf_sampler *sampler,
				      struct panthor_perf_session *session, u8 *session_sample,
				      u8 *sampler_sample)
{
	const struct drm_panthor_perf_info *const perf_info = &ptdev->perf_info;
	const size_t sample_header_size = sizeof(struct drm_panthor_perf_sample_header);

	session_update_sample_header(ptdev, sampler, session,
			(struct drm_panthor_perf_sample_header *)session_sample);

	session_sample += sample_header_size;
	sampler_sample += sample_header_size;

	session_call_per_block(perf_info, session, accumulate_block, sampler_sample,
			       session_sample);
}

static void panthor_perf_fw_request_sample(struct panthor_perf_sampler *sampler)
{
	struct panthor_fw_global_iface *glb_iface = panthor_fw_get_glb_iface(sampler->ptdev);

	panthor_fw_toggle_reqs(sampler->ptdev->fw_glb_iface_lock, glb_iface,
			req, ack, GLB_PERFCNT_SAMPLE);
	gpu_write(sampler->ptdev, CSF_DOORBELL(CSF_GLB_DOORBELL_ID), 1);
}

static void populate_sample(struct panthor_perf_session *session,
			    struct panthor_perf_counter_block *src,
			    struct panthor_perf_counter_block *dst,
			    size_t counters)
{
	DECLARE_BITMAP(em_diff, PANTHOR_PERF_EM_BITS);
	const enum drm_panthor_perf_block_type type = src->header.block_type;
	unsigned long *blk_em = session->enabled_counters->mask[type];

	bitmap_from_arr64(em_diff, dst->header.enable_mask, PANTHOR_PERF_EM_BITS);
	bitmap_clear(em_diff, 0, PANTHOR_HEADER_COUNTERS);
	bitmap_andnot(em_diff, em_diff, blk_em, PANTHOR_PERF_EM_BITS);

	dst->counters[PANTHOR_CTR_PRFCNT_EN] = compress_enable_mask(counters, blk_em);

	for (size_t ctr_idx = PANTHOR_HEADER_COUNTERS; ctr_idx < counters; ctr_idx++) {
		if (test_bit(ctr_idx, em_diff))
			dst->counters[ctr_idx] = 0;
	}

	bitmap_to_arr64(dst->header.enable_mask, blk_em, PANTHOR_PERF_EM_BITS);
}

/**
 * session_populate_sample - Write out a new sample into a previously populated slot in the user
 *                           ringbuffer and update both the header of the block and the PRFCNT_EN
 *                           counter to contain only the selected subset of counters for that block.
 *
 * @ptdev: Panthor device
 * @sampler: Perf sampler
 * @session: Perf session
 * @session_sample: Pointer aligned to the start of the data section of the sample in the targeted
 *                  slot.
 * @sampler_sample: Pointer aligned to the start of the data section of the intermediate sampler
 *                  buffer.
 *
 * When a new sample slot is targeted, it must be cleared of the data already existing there,
 * enabling a direct copy from the intermediate buffer and then zeroing out any counters
 * that are not required for the current session.
 */
static void session_populate_sample(struct panthor_device *ptdev,
				    struct panthor_perf_sampler *sampler,
				    struct panthor_perf_session *session, u8 *session_sample,
				    u8 *sampler_sample)
{
	const struct drm_panthor_perf_info *const perf_info = &ptdev->perf_info;
	const size_t sample_header_size = sizeof(struct drm_panthor_perf_sample_header);

	memcpy(session_sample, sampler_sample, perf_info->sample_size);
	session_populate_sample_header(ptdev, sampler, session,
			(struct drm_panthor_perf_sample_header *)session_sample,
			ptdev->perf->sampler.set_config, 0);

	sampler_sample += sample_header_size;
	session_sample += sample_header_size;

	session_call_per_block(perf_info, session, populate_sample, sampler_sample,
			       session_sample);
}

static bool session_has_space(struct panthor_perf_session *session, u32 needed)
{
	const u64 insert = session_read_insert_idx(session);
	const u64 extract = session_read_extract_idx(session);
	const u64 gap = insert - extract;

	/* Special case: the CIRC_* macros assume that head == tail can either mean empty or full.
	 * Since both the head and tail are u64s in this case, the overflow cases can be ignored,
	 * meaning head == tail -> the ring buffer is empty.
	 */
	if (!gap)
		return true;

	if (gap >= session->ringbuf_slots)
		return false;

	return (CIRC_SPACE(insert, extract, session->ringbuf_slots) + 1) >= needed;
}

static void session_copy_sample(struct panthor_device *ptdev,
		struct panthor_perf_session *session)
{
	struct panthor_perf *perf = ptdev->perf;
	struct panthor_perf_sampler *sampler = &perf->sampler;
	const size_t sample_size = ptdev->perf_info.sample_size;
	const u32 slots = session->ringbuf_slots;
	u8 *new_sample;

	trace_panthor_device_generic_work_guard(ptdev, "perf", "session_copy_sample");

	if (READ_ONCE(session->pending_sample_request) == SAMPLE_TYPE_INITIAL)
		return;

	const u64 insert_idx = session_read_insert_idx(session);

	new_sample = session->samples + (insert_idx % slots) * sample_size;

	if (session->accum_idx != insert_idx) {
		session_populate_sample(ptdev, sampler, session, new_sample, perf->sampler.sample);
		session->accum_idx = insert_idx;
	} else
		session_accumulate_sample(ptdev, sampler, session, new_sample,
					  perf->sampler.sample);
}

static int session_mark_overflow(struct panthor_device *ptdev,
		struct panthor_perf_session *session)
{
	struct panthor_perf *perf = ptdev->perf;
	struct panthor_perf_sampler *sampler = &perf->sampler;
	const size_t sample_size = ptdev->perf_info.sample_size;
	const u32 slots = session->ringbuf_slots;
	u8 *new_sample;

	trace_panthor_device_generic_work_guard(ptdev, "perf", "session_mark_overflow");

	if (!session_has_space(session, 1))
		return -ENOSPC;

	const u64 insert_idx = session_read_insert_idx(session);

	new_sample = session->samples + (insert_idx % slots) * sample_size;

	session_populate_sample_header(ptdev, sampler, session,
			(struct drm_panthor_perf_sample_header *)new_sample,
			ptdev->perf->sampler.set_config, DRM_PANTHOR_PERF_SAMPLE_OVERFLOW);

	set_bit(PANTHOR_PERF_SESSION_OVERFLOW, session->state);

	return 0;
}

static bool session_should_emit_periodic(struct panthor_perf_session *const session)
{
	const u64 current_time_ns = ktime_get_raw_ns();
	const bool past_deadline = (current_time_ns - session->sample_start_ns) >
		session->computed_interval_ns;
	const bool has_extra_space = session_has_space(session, 2);

	return past_deadline && has_extra_space;
}

static void session_publish_sample(struct panthor_perf_session *session)
{
	const u64 insert_idx = session_read_insert_idx(session);

	session_write_insert_idx(session, insert_idx + 1);

	/* Since we are about to notify userspace, we must ensure that all changes to memory
	 * are visible.
	 */
	wmb();

	eventfd_signal(session->eventfd);
}

static void session_write_start_cycles(struct panthor_perf_sampler *sampler,
					struct panthor_perf_session *session)
{
	for (size_t i = 0; i < PANTHOR_CLOCKS_DOMAIN_MAX; i++) {
		if (test_bit(i, sampler->clks.enabled_clks)) {
			struct perf_clk_data *clkd = &sampler->clks.clk[i];
			const ktime_t start_ns = session->sample_start_ns;

			session->sample_start_cycles[i] = panthor_perf_clk_get_cycles(clkd,
										      start_ns);
		} else {
			session->sample_start_cycles[i] = 0;
		}
	}
}

static void session_emit_sample(struct panthor_perf_sampler *sampler,
				struct panthor_perf_session *session)
{
	const enum session_sample_type type = READ_ONCE(session->pending_sample_request);

	switch (type) {
	case SAMPLE_TYPE_NONE:
		return;
	case SAMPLE_TYPE_REGULAR:
		session_publish_sample(session);
		fallthrough;
	case SAMPLE_TYPE_INITIAL:
		WRITE_ONCE(session->pending_sample_request, SAMPLE_TYPE_NONE);
		session->sample_start_ns = sampler->last_fw_sample_time;
		session_write_start_cycles(sampler, session);
		return;
	case SAMPLE_TYPE_PERIODIC:
		if (session_should_emit_periodic(session)) {
			session_publish_sample(session);
			session->sample_start_ns = sampler->last_fw_sample_time;
			session_write_start_cycles(sampler, session);
		}
	}
}

static void sampler_emit_samples(struct panthor_device *ptdev,
				 struct panthor_perf_sampler *sampler)
{
	scoped_guard(spinlock_irqsave, &sampler->pend_lock) {
		struct list_head *pos, *tmp;

		list_for_each_safe(pos, tmp, &sampler->pending_samples) {
			struct panthor_perf_session *session = list_entry(pos,
					struct panthor_perf_session, pending);

			session_emit_sample(sampler, session);

			if (READ_ONCE(session->pending_sample_request) != SAMPLE_TYPE_PERIODIC) {
				list_del(pos);
				session_put(session);
			}
		}
		sampler->sample_requested = false;
	}

	complete(&sampler->sample_handled);
}

static void sampler_handle_fw_samples(struct panthor_device *ptdev,
				      struct panthor_perf_sampler *sampler)
{
	struct panthor_fw_global_iface *glb_iface = panthor_fw_get_glb_iface(ptdev);
	const u32 extract_idx = READ_ONCE(glb_iface->input->perfcnt_extract);
	const u32 insert_idx = READ_ONCE(glb_iface->output->perfcnt_insert);
	bool request_sample = false;

	/* If the sample was requested around a reset, some time may be needed
	 * for the FW interface to be updated, so we reschedule a sample
	 * and return immediately.
	 */
	if (insert_idx == extract_idx) {
		scoped_guard(spinlock_irqsave, &sampler->pend_lock) {
			request_sample = sampler->sample_requested;
		}
		if (request_sample)
			panthor_perf_fw_request_sample(sampler);
		return;
	}

	panthor_perf_handle_fw_samples(ptdev, extract_idx, insert_idx);
	WRITE_ONCE(glb_iface->input->perfcnt_extract, insert_idx);

	scoped_guard(mutex, &sampler->sampler_lock)
	{
		struct list_head *pos;

		list_for_each(pos, &sampler->session_list) {
			struct panthor_perf_session *session = list_entry(pos,
					struct panthor_perf_session, sessions);

			session_copy_sample(ptdev, session);
		}
	}

	sampler_emit_samples(ptdev, sampler);

	memset(sampler->sample, 0, ptdev->perf_info.sample_size);
}

static void sampler_handle_fw_overflow(struct panthor_device *ptdev,
				       struct panthor_perf_sampler *sampler)
{
	struct panthor_fw_global_iface *glb_iface = panthor_fw_get_glb_iface(ptdev);
	const u32 insert_idx = READ_ONCE(glb_iface->output->perfcnt_insert);

	WRITE_ONCE(glb_iface->input->perfcnt_extract, insert_idx);

	scoped_guard(mutex, &sampler->sampler_lock)
	{
		struct list_head *pos;

		list_for_each(pos, &sampler->session_list) {
			struct panthor_perf_session *session = list_entry(pos,
					struct panthor_perf_session, sessions);

			session_mark_overflow(ptdev, session);
		}
	}

	sampler_emit_samples(ptdev, sampler);
}

void panthor_perf_report_irq(struct panthor_device *ptdev, u32 status)
{
	struct panthor_perf *const perf = ptdev->perf;
	struct panthor_perf_sampler *sampler;
	bool sample_requested;

	trace_panthor_device_generic_work_guard(ptdev, "perf", "report_irq");

	if (!(status & JOB_INT_GLOBAL_IF))
		return;

	if (!perf)
		return;

	sampler = &perf->sampler;

	scoped_guard(spinlock_irqsave, &sampler->pend_lock)
		sample_requested = sampler->sample_requested;

	if (sample_requested)
		queue_work(sampler->sample_workq, &sampler->sample_work);
}

static void panthor_perf_sample_worker(struct work_struct *work)
{
	struct panthor_perf_sampler *sampler = container_of(work, struct panthor_perf_sampler,
							    sample_work);
	struct panthor_device *const ptdev = sampler->ptdev;
	struct panthor_fw_global_iface *const glb_iface = panthor_fw_get_glb_iface(ptdev);
	bool sample_requested;

	const u32 ack = READ_ONCE(glb_iface->output->ack);
	const u32 req = READ_ONCE(glb_iface->input->req);

	scoped_guard(spinlock_irqsave, &sampler->pend_lock)
		sample_requested = sampler->sample_requested;

	if ((sample_requested && (req & GLB_PERFCNT_SAMPLE) == (ack & GLB_PERFCNT_SAMPLE)) ||
			((req ^ ack) & GLB_PERFCNT_THRESHOLD))
		sampler_handle_fw_samples(ptdev, sampler);
	else if ((req ^ ack) & GLB_PERFCNT_OVERFLOW)
		sampler_handle_fw_overflow(ptdev, sampler);
}

static bool sampler_requested(struct panthor_perf_sampler *sampler)
{
	bool requested_sample = false;

	lockdep_assert_held(&sampler->pend_lock);

	if (!sampler->sample_requested) {
		reinit_completion(&sampler->sample_handled);
		sampler->sample_requested = true;
		requested_sample = true;
	}

	return requested_sample;
}

static enum hrtimer_restart periodic_sampler(struct hrtimer *timer)
{
	struct panthor_perf_sampler *sampler = container_of(timer, struct panthor_perf_sampler,
			periodic_sampling.timer);
	bool request_sample = false;

	scoped_guard(spinlock_irqsave, &sampler->pend_lock)
		request_sample = sampler_requested(sampler);

	if (request_sample)
		panthor_perf_fw_request_sample(sampler);

	if (sampler->periodic_sampling.timer_active)
		hrtimer_forward_now(&sampler->periodic_sampling.timer,
				ns_to_ktime(sampler->periodic_sampling.interval_ns));

	return sampler->periodic_sampling.timer_active ? HRTIMER_RESTART : HRTIMER_NORESTART;
}

static void panthor_perf_clk_add_diff(struct perf_clk_data *clkd, ktime_t ts, u64 prev_freq,
				     u64 curr_freq)
{
	const u64 diff_start = clkd->diff_start;
	const u64 diff_end = clkd->diff_end;
	const u64 next_diff = (diff_end + 1) % MAX_CLK_DIFFS;
	struct clk_diff *last_change = &clkd->clk_diffs[diff_end];
	struct clk_diff *curr_change = &clkd->clk_diffs[next_diff];

	/* If there's no space, we discard the oldest sample in history. */
	if (!CIRC_SPACE(diff_end, diff_start, MAX_CLK_DIFFS))
		clkd->diff_start = (clkd->diff_start + 1) % MAX_CLK_DIFFS;

	*curr_change = (struct clk_diff) {
		.prev_freq = prev_freq,
		.curr_freq = curr_freq,
		.ts = ts,
		.cycles_elapsed = panthor_clk_diff_cycles_elapsed(last_change, ts),
	};
	clkd->diff_end = next_diff;
}

static int panthor_perf_clk_not_callback(struct notifier_block *nb, unsigned long event,
					 void *data)
{
	struct perf_clk_data *clkd = container_of(nb, struct perf_clk_data, nb);
	struct clk_notifier_data *cd = data;

	if (event == POST_RATE_CHANGE)
		return NOTIFY_DONE;

	guard(spinlock_irqsave)(&clkd->lock);

	const ktime_t change_ts = ktime_get_raw_ns();

	panthor_perf_clk_add_diff(clkd, change_ts, cd->old_rate, cd->new_rate);

	return NOTIFY_OK;
}

static int panthor_perf_clk_init(struct panthor_device *ptdev,
		struct panthor_perf_sampler *sampler)
{
	int ret;
	size_t i;
	struct {
		enum panthor_clk_domain_id id;
		struct clk *clk;
	} clk_map[] = {
		{ PANTHOR_CLOCKS_CORE_DOMAIN_ID, ptdev->clks.core.clk },
		{ PANTHOR_CLOCKS_STACKS_DOMAIN_ID, ptdev->clks.stacks.clk },
		{ PANTHOR_CLOCKS_COREGROUP_DOMAIN_ID, ptdev->clks.coregroup.clk },
		{ PANTHOR_CLOCKS_NEURAL_DOMAIN_ID, ptdev->clks.neural.clk },
	};

	const ktime_t ts = ktime_get_raw_ns();

	for (i = 0; i < ARRAY_SIZE(clk_map); i++) {
		enum panthor_clk_domain_id id = clk_map[i].id;
		struct clk *clk = clk_map[i].clk;

		if (!clk)
			continue;

		struct perf_clk_data *clkd = &sampler->clks.clk[i];
		struct notifier_block *nb = &clkd->nb;

		spin_lock_init(&clkd->lock);
		set_bit(id, sampler->clks.enabled_clks);

		clkd->clk_diffs[clkd->diff_end++] = (struct clk_diff) {
			.curr_freq = clk_get_rate(clk),
			.ts = ts,
			.cycles_elapsed = 0,
		};

		nb->notifier_call = panthor_perf_clk_not_callback;

		ret = clk_notifier_register(clk, nb);
		if (ret) {
			drm_err(&ptdev->base, "Could not register notifier on clock %d.", id);
			goto err;
		}
	}

	return 0;
err:
	while (i-- > 0) {
		enum panthor_clk_domain_id id = clk_map[i].id;
		struct clk *clk = clk_map[i].clk;

		clk_notifier_unregister(clk, &sampler->clks.clk[id].nb);
	}
	return ret;
}

static int panthor_perf_sampler_init(struct panthor_perf_sampler *sampler,
		struct panthor_device *ptdev)
{
	struct panthor_perf_enable_masks *em;
	struct panthor_kernel_bo *bo;
	struct workqueue_struct *wq;
	u8 *sample;
	int ret;

	trace_panthor_device_generic_work_guard(ptdev, "perf", "sampler_init");

	ret = panthor_perf_setup_fw_buffer_desc(ptdev, sampler);
	if (ret) {
		drm_err(&ptdev->base,
				"Failed to setup descriptor for FW ring buffer, err = %d", ret);
		return ret;
	}

	bo = panthor_kernel_bo_create(ptdev, panthor_fw_vm(ptdev),
			sampler->desc.buffer_size * perf_ringbuf_slots,
			DRM_PANTHOR_BO_NO_MMAP, 0,
			DRM_PANTHOR_VM_BIND_OP_MAP_NOEXEC |
			DRM_PANTHOR_VM_BIND_OP_MAP_UNCACHED,
			PANTHOR_VM_KERNEL_AUTO_VA, "perf_sampler");

	if (IS_ERR_OR_NULL(bo))
		return IS_ERR(bo) ? PTR_ERR(bo) : -ENOMEM;

	ret = panthor_kernel_bo_vmap(bo);
	if (ret)
		goto cleanup_bo;

	const size_t sample_size = ptdev->perf_info.sample_size;

	if (!sample_size) {
		ret = -EINVAL;
		goto cleanup_vmap;
	}

	em = kzalloc(sizeof(*em), GFP_KERNEL);
	if (!em) {
		ret = -ENOMEM;
		goto cleanup_vmap;
	}

	wq = alloc_workqueue("panthor_perf_wq", WQ_HIGHPRI | WQ_UNBOUND, 1);
	if (!wq) {
		ret = -EINVAL;
		goto cleanup_em;
	}

	sample = kzalloc(sample_size, GFP_KERNEL);
	if (!sample) {
		ret = -ENOMEM;
		goto cleanup_wq;
	}

	INIT_WORK(&sampler->sample_work, panthor_perf_sample_worker);
	sampler->rb = bo;
	sampler->sample = sample;
	sampler->sample_slots = perf_ringbuf_slots;
	sampler->em = em;
	sampler->sample_workq = wq;
	sampler->periodic_sampling.interval_ns = div_u64(NSEC_PER_SEC, 2);
	hrtimer_setup(&sampler->periodic_sampling.timer, periodic_sampler, CLOCK_MONOTONIC,
		      HRTIMER_MODE_REL);

	mutex_init(&sampler->sampler_lock);
	spin_lock_init(&sampler->pend_lock);
	INIT_LIST_HEAD(&sampler->session_list);
	INIT_LIST_HEAD(&sampler->pending_samples);
	init_completion(&sampler->sample_handled);
	sampler->last_fw_sample_time = U64_MAX;

	ret = panthor_perf_clk_init(ptdev, sampler);
	if (ret)
		goto cleanup_sample;

	sampler->ptdev = ptdev;

	return 0;

cleanup_sample:
	kfree(sample);

cleanup_wq:
	destroy_workqueue(wq);

cleanup_em:
	kfree(em);

cleanup_vmap:
	panthor_kernel_bo_vunmap(bo);

cleanup_bo:
	panthor_kernel_bo_destroy(bo);

	return ret;
}

static int sampler_enable_locked(struct panthor_perf_sampler *sampler)
{
	lockdep_assert_held(&sampler->sampler_lock);

	if (!atomic_read(&sampler->enabled_clients))
		return 0;

	panthor_perf_fw_write_sampler_config(sampler);
	return panthor_perf_fw_start_sampling(sampler);
}

static int sampler_enable(struct panthor_perf_sampler *sampler)
{
	guard(mutex)(&sampler->sampler_lock);

	return sampler_enable_locked(sampler);
}

static int sampler_disable_locked(struct panthor_perf_sampler *sampler)
{
	lockdep_assert_held(&sampler->sampler_lock);

	if (!atomic_read(&sampler->enabled_clients))
		return 0;

	return panthor_perf_fw_stop_sampling(sampler);
}

static int sampler_disable(struct panthor_perf_sampler *sampler)
{
	guard(mutex)(&sampler->sampler_lock);

	return sampler_disable_locked(sampler);
}

static void panthor_perf_clk_term(struct panthor_device *ptdev,
				  struct panthor_perf_sampler *sampler)
{
	struct {
		enum panthor_clk_domain_id id;
		struct clk *clk;
	} clk_map[] = {
		{ PANTHOR_CLOCKS_CORE_DOMAIN_ID, ptdev->clks.core.clk },
		{ PANTHOR_CLOCKS_STACKS_DOMAIN_ID, ptdev->clks.stacks.clk },
		{ PANTHOR_CLOCKS_COREGROUP_DOMAIN_ID, ptdev->clks.coregroup.clk },
		{ PANTHOR_CLOCKS_NEURAL_DOMAIN_ID, ptdev->clks.neural.clk },
	};

	for (size_t i = 0; i < ARRAY_SIZE(clk_map); i++) {
		enum panthor_clk_domain_id id = clk_map[i].id;
		struct clk *clk = clk_map[i].clk;

		if (!test_bit(id, sampler->clks.enabled_clks))
			continue;

		clk_notifier_unregister(clk, &sampler->clks.clk[i].nb);
	}
}

static void panthor_perf_sampler_term(struct panthor_perf_sampler *sampler)
{
	int ret;
	bool requested;

	trace_panthor_device_generic_work_guard(sampler->ptdev, "perf", "sampler_term");

	if (sampler->periodic_sampling.timer_active)
		hrtimer_cancel(&sampler->periodic_sampling.timer);

	panthor_perf_clk_term(sampler->ptdev, sampler);

	scoped_guard(spinlock_irqsave, &sampler->pend_lock)
		requested = sampler->sample_requested;

	if (requested)
		wait_for_completion_killable(&sampler->sample_handled);

	ret = sampler_disable(sampler);
	if (ret)
		drm_err(&sampler->ptdev->base, "Failed to disable performance counter sampling!");

	disable_work_sync(&sampler->sample_work);

	destroy_workqueue(sampler->sample_workq);

	panthor_kernel_bo_vunmap(sampler->rb);
	panthor_kernel_bo_destroy(sampler->rb);

	kfree(sampler->sample);
	kfree(sampler->em);
}

static void sampler_compute_enable_mask(struct panthor_perf_sampler *sampler)
{
	lockdep_assert_held(&sampler->sampler_lock);

	struct list_head *snode;
	struct panthor_perf_enable_masks em = {};

	list_for_each(snode, &sampler->session_list)
	{
		struct panthor_perf_session *session =
			container_of(snode, typeof(*session), sessions);

		panthor_perf_em_add(&em, session->enabled_counters);
	}

	*sampler->em = em;
}

static int panthor_perf_sampler_add(struct panthor_perf_sampler *sampler,
		struct panthor_perf_session *session,
		u8 set)
{
	int ret = 0;

	trace_panthor_device_generic_work_guard(sampler->ptdev, "perf", "sampler_add");

	scoped_guard(mutex, &sampler->sampler_lock) {
		/* Early check for whether a new set can be configured. */
		if (!atomic_read(&sampler->enabled_clients))
			sampler->set_config = set;
		else
			if (sampler->set_config != set)
				return -EBUSY;
	}

	ret = panthor_device_resume_and_get(sampler->ptdev);
	if (ret)
		return ret;

	ret = sampler_disable(sampler);
	if (ret)
		goto drop_pm_ref;

	session_get(session);
	scoped_guard(mutex, &sampler->sampler_lock) {
		list_add_tail(&session->sessions, &sampler->session_list);
		sampler_compute_enable_mask(sampler);
	}
	atomic_inc(&sampler->enabled_clients);

	ret = sampler_enable(sampler);
	if (ret)
		goto drop_pm_ref;

	return ret;
drop_pm_ref:
	ret = pm_runtime_put(sampler->ptdev->base.dev);

	return ret;
}

static int panthor_perf_sampler_remove_session(struct panthor_perf_sampler *sampler,
		struct panthor_perf_session *session)
{
	trace_panthor_device_generic_work_guard(sampler->ptdev, "perf", "sampler_remove_session");

	scoped_guard(mutex, &sampler->sampler_lock) {
		list_del_init(&session->sessions);
		session_put(session);

		sampler_compute_enable_mask(sampler);
	}

	/*
	 * Even if the disable fails,  the session must be removed, so the error
	 * is ignored.
	 */
	sampler_disable_locked(sampler);

	atomic_dec(&sampler->enabled_clients);
	pm_runtime_put_sync(sampler->ptdev->base.dev);

	return sampler_enable_locked(sampler);
}

/**
 * panthor_perf_init - Initialize the performance counter subsystem.
 * @ptdev: Panthor device
 *
 * The performance counters require the FW interface to be available to setup the
 * sampling ringbuffers, so this must be called only after FW is initialized.
 *
 * Return: 0 on success, negative error code on failure.
 */
int panthor_perf_init(struct panthor_device *ptdev)
{
	struct panthor_perf *perf __free(kfree) = NULL;
	int ret;

	if (!ptdev)
		return -EINVAL;

	panthor_perf_info_init(ptdev);

	perf = kzalloc(sizeof(*perf), GFP_KERNEL);
	if (!perf)
		return -ENOMEM;

	xa_init_flags(&perf->sessions, XA_FLAGS_ALLOC);

	perf->session_range = (struct xa_limit) {
		.min = 0,
		.max = 16,
	};

	ret = panthor_perf_sampler_init(&perf->sampler, ptdev);
	if (ret)
		return ret;

	drm_info(&ptdev->base, "Performance counter subsystem initialized");

	ptdev->perf = no_free_ptr(perf);

	return ret;
}

static int sampler_set_type(struct panthor_perf_sampler *sampler,
			    struct panthor_perf_session *session,
			    enum session_sample_type type)
{
	const enum session_sample_type session_type = READ_ONCE(session->pending_sample_request);

	lockdep_assert_held(&sampler->pend_lock);

	/*
	 * If a previous sample has not been handled yet, the session cannot request another
	 * sample. If this happens too often, the requested sample rate is too high.
	 *
	 * For periodic sessions, a manual sample will overwrite the periodic nature of it
	 * to manually generate a stop sample.
	 */
	if (session_type == SAMPLE_TYPE_REGULAR || session_type == SAMPLE_TYPE_INITIAL)
		return -EBUSY;

	WRITE_ONCE(session->pending_sample_request, type);

	/* Periodic sessions are already attached to the list, so don't need to be re-added. */
	if (session_type != SAMPLE_TYPE_PERIODIC) {
		session_get(session);
		list_add_tail(&session->pending, &sampler->pending_samples);
	}

	return 0;
}

static int sampler_request(struct panthor_perf_sampler *sampler,
			   struct panthor_perf_session *session,
			   enum session_sample_type type, u64 user_data)
{
	int ret;
	bool request_sample = false;

	scoped_guard(spinlock_irqsave, &sampler->pend_lock) {
		ret = sampler_set_type(sampler, session, type);
		if (ret)
			return ret;

		request_sample = sampler_requested(sampler);

		session->user_data = user_data;
	}

	if (request_sample)
		panthor_perf_fw_request_sample(sampler);

	return 0;
}

/**
 * panthor_perf_sampler_request_initial - Request an initial sample.
 * @sampler: Panthor sampler
 * @session: Target session
 *
 * Perform a synchronous sample that gets immediately discarded. This sets a baseline at the point
 * of time a new session is started, to avoid having counters from before the session.
 *
 * Return: 0 on success, -ETIMEDOUT on wait failure, and -EBUSY if the session is already waiting
 *         for a sample.
 */
static int panthor_perf_sampler_request_initial(struct panthor_perf_sampler *sampler,
		struct panthor_perf_session *session)
{
	int ret = sampler_request(sampler, session, SAMPLE_TYPE_INITIAL, 0);

	if (ret)
		return ret;

	return wait_for_completion_timeout(&sampler->sample_handled,
			msecs_to_jiffies(FW_REQ_TIMEOUT_MS)) > 0 ? 0 : -ETIMEDOUT;
}

/**
 * panthor_perf_sampler_request_sample - Request a counter sample for the userspace client.
 * @sampler: Panthor sampler
 * @session: Target session
 * @user_data: User data to be attached to the sample.
 *
 * A session that has already requested a sample cannot request another one until the previous
 * sample has been delivered.
 *
 * Return:
 * * %0       - The sample has been requested successfully.
 * * %-EBUSY  - The target session has already requested a sample and has not received it yet.
 */
static int panthor_perf_sampler_request_sample(struct panthor_perf_sampler *sampler,
					       struct panthor_perf_session *session,
					       u64 user_data)
{
	return sampler_request(sampler, session, SAMPLE_TYPE_REGULAR, user_data);
}

static int session_validate_set(u8 set)
{
	if (set > DRM_PANTHOR_PERF_SET_TERTIARY)
		return -EINVAL;

	if (set == DRM_PANTHOR_PERF_SET_PRIMARY)
		return 0;

	if (set > DRM_PANTHOR_PERF_SET_PRIMARY)
		return capable(CAP_PERFMON) ? 0 : -EACCES;

	return -EINVAL;
}

/**
 * panthor_perf_session_setup - Create a user-visible session.
 *
 * @ptdev: Handle to the panthor device.
 * @perf: Handle to the perf control structure.
 * @setup_args: Setup arguments passed in via ioctl.
 * @pfile: Panthor file associated with the request.
 *
 * Creates a new session associated with the session ID returned. When initialized, the
 * session must explicitly request sampling to start with a successive call to PERF_CONTROL.START.
 *
 * Return: non-negative session identifier on success or negative error code on failure.
 */
int panthor_perf_session_setup(struct panthor_device *ptdev, struct panthor_perf *perf,
		struct drm_panthor_perf_cmd_setup *setup_args,
		struct panthor_file *pfile)
{
	struct panthor_perf_session *session;
	struct drm_gem_object *ringbuffer;
	struct drm_gem_object *control;
	const size_t slots = setup_args->sample_slots;
	struct panthor_perf_enable_masks *em;
	struct iosys_map rb_map, ctrl_map;
	size_t user_sample_size;
	u32 session_id;
	int ret;

	trace_panthor_device_generic_work_guard(ptdev, "perf", "session_setup");

	ret = session_validate_set(setup_args->block_set);
	if (ret) {
		drm_err(&ptdev->base, "Did not meet requirements for set %d\n",
				setup_args->block_set);
		return ret;
	}

	session = kzalloc(sizeof(*session), GFP_KERNEL);
	if (!session)
		return -ENOMEM;

	ringbuffer = drm_gem_object_lookup(pfile->drm_file, setup_args->ringbuf_handle);
	if (!ringbuffer) {
		drm_err(&ptdev->base, "Could not find handle %d!\n", setup_args->ringbuf_handle);
		ret = -EINVAL;
		goto cleanup_session;
	}

	control = drm_gem_object_lookup(pfile->drm_file, setup_args->control_handle);
	if (!control) {
		drm_err(&ptdev->base, "Could not find handle %d!\n", setup_args->control_handle);
		ret = -EINVAL;
		goto cleanup_ringbuf;
	}

	if (!is_power_of_2(slots)) {
		drm_err(&ptdev->base, "Slot (%zu) is not a power of 2!", slots);
		ret = -EINVAL;
		goto cleanup_control;
	}

	if (slots < PANTHOR_PERF_RINGBUF_SLOTS_MIN || slots > PANTHOR_PERF_RINGBUF_SLOTS_MAX) {
		drm_err(&ptdev->base, "Slots (%zu) not within permitted range [%u, %u]",
			slots, PANTHOR_PERF_RINGBUF_SLOTS_MIN, PANTHOR_PERF_RINGBUF_SLOTS_MAX);
		ret = -EINVAL;
		goto cleanup_control;
	}

	user_sample_size = ptdev->perf_info.sample_size * slots;

	if (ringbuffer->size != PFN_ALIGN(user_sample_size)) {
		drm_err(&ptdev->base, "Incorrect ringbuffer size from userspace: user %zu vs kernel %lu\n",
				ringbuffer->size, PFN_ALIGN(user_sample_size));
		ret = -ENOMEM;
		goto cleanup_control;
	}

	ret = drm_gem_vmap(ringbuffer, &rb_map);
	if (ret)
		goto cleanup_control;

	ret = drm_gem_vmap(control, &ctrl_map);
	if (ret)
		goto cleanup_ring_map;

	session->eventfd = eventfd_ctx_fdget(setup_args->fd);
	if (IS_ERR(session->eventfd)) {
		drm_err(&ptdev->base, "Invalid eventfd %d!\n", setup_args->fd);
		ret = PTR_ERR_OR_ZERO(session->eventfd) ?: -EINVAL;
		goto cleanup_control_map;
	}

	em = panthor_perf_create_em(ptdev, setup_args);
	if (IS_ERR(em)) {
		ret = PTR_ERR(em);
		goto cleanup_eventfd;
	}

	if (setup_args->sample_freq_ns) {
		const u64 sample_interval_ns = setup_args->sample_freq_ns;
		const u64 clamped_interval_ns = clamp(sample_interval_ns,
						      PANTHOR_PERF_PERIODIC_MIN_SAMPLE_NS,
						      sample_interval_ns);

		setup_args->sample_freq_ns = clamped_interval_ns;
	}

	kref_init(&session->ref);
	INIT_LIST_HEAD(&session->sessions);
	INIT_LIST_HEAD(&session->pending);
	session->enabled_counters = em;
	session->sample_freq_ns = setup_args->sample_freq_ns;
	session->user_sample_size = user_sample_size;
	session->ring_buf = ringbuffer;
	session->ringbuf_slots = slots;
	session->control_buf = control;
	session->pfile = pfile;
	session->accum_idx = U32_MAX;
	session->control = ctrl_map.vaddr;
	session->samples = rb_map.vaddr;

	*session->control = (struct drm_panthor_perf_ringbuf_control) { 0 };

	ret = panthor_perf_sampler_add(&perf->sampler, session, setup_args->block_set);
	if (ret)
		goto cleanup_em;

	ret = xa_alloc_cyclic(&perf->sessions, &session_id, session, perf->session_range,
			&perf->next_session, GFP_KERNEL);
	if (ret < 0) {
		drm_err(&ptdev->base, "System session limit exceeded.\n");
		ret = -EBUSY;
		goto cleanup_sampler_remove;
	}

	return (int)session_id;

cleanup_sampler_remove:
	panthor_perf_sampler_remove_session(&perf->sampler, session);

cleanup_em:
	kfree(em);

cleanup_eventfd:
	eventfd_ctx_put(session->eventfd);

cleanup_control_map:
	drm_gem_vunmap(control, &ctrl_map);

cleanup_ring_map:
	drm_gem_vunmap(ringbuffer, &rb_map);

cleanup_control:
	drm_gem_object_put(control);

cleanup_ringbuf:
	drm_gem_object_put(ringbuffer);

cleanup_session:
	kfree(session);

	return ret;
}

static int session_stop(struct panthor_perf *perf, struct panthor_perf_session *session,
		u64 user_data)
{
	int ret;

	if (!test_bit(PANTHOR_PERF_SESSION_ACTIVE, session->state))
		return 0;

	/* Must have at least one slot remaining in the ringbuffer to sample. */
	if (WARN_ON_ONCE(!session_has_space(session, 1)))
		return -ENOSPC;

	ret = panthor_perf_sampler_request_sample(&perf->sampler, session, user_data);
	if (ret)
		return ret;

	bitmap_zero(session->state, PANTHOR_PERF_SESSION_MAX);

	/* Remove the contribution of this session to the timer callback. At this point, the
	 * state will be set correctly.
	 */
	if (session->sample_freq_ns)
		panthor_perf_sampler_recompute_timer(&perf->sampler);

	return 0;
}

static int session_start(struct panthor_perf *perf, struct panthor_perf_session *session,
		u64 user_data)
{
	int err;

	if (test_bit(PANTHOR_PERF_SESSION_ACTIVE, session->state))
		return 0;

	err = panthor_perf_sampler_request_initial(&perf->sampler, session);
	if (err)
		return err;

	/*
	 * For manual sampling sessions, a start command does not correspond to a sample,
	 * and so the user data gets discarded.
	 */
	if (session->sample_freq_ns) {
		session->user_data = user_data;

		err = sampler_set_type(&perf->sampler, session, SAMPLE_TYPE_PERIODIC);
		if (!err)
			set_bit(PANTHOR_PERF_SESSION_ACTIVE, session->state);
		panthor_perf_sampler_recompute_timer(&perf->sampler);
	} else {
		set_bit(PANTHOR_PERF_SESSION_ACTIVE, session->state);
	}

	return err;
}

static int session_sample(struct panthor_perf *perf, struct panthor_perf_session *session,
		u64 user_data)
{
	if (!test_bit(PANTHOR_PERF_SESSION_ACTIVE, session->state))
		return 0;

	if (test_bit(PANTHOR_PERF_SESSION_OVERFLOW, session->state))
		return -EACCES;

	/* Manual sampling for periodic sessions is forbidden. */
	if (session->sample_freq_ns)
		return -EINVAL;

	/*
	 * Must have at least two slots remaining in the ringbuffer to sample: one for
	 * the current sample, and one for a stop sample, since a stop command should
	 * always be acknowledged by taking a final sample and stopping the session.
	 */
	if (!session_has_space(session, 2))
		return -ENOSPC;

	return panthor_perf_sampler_request_sample(&perf->sampler, session, user_data);
}

static int session_destroy(struct panthor_perf *perf, struct panthor_perf_session *session)
{
	int ret = panthor_perf_sampler_remove_session(&perf->sampler, session);

	session_put(session);

	return ret;
}

static int session_teardown(struct panthor_perf *perf, struct panthor_perf_session *session)
{
	if (test_bit(PANTHOR_PERF_SESSION_ACTIVE, session->state))
		return -EINVAL;

	if (READ_ONCE(session->pending_sample_request) == SAMPLE_TYPE_NONE)
		return -EBUSY;

	return session_destroy(perf, session);
}

/**
 * panthor_perf_session_teardown - Teardown the session associated with the @sid.
 * @pfile: Open panthor file.
 * @perf: Handle to the perf control structure.
 * @sid: Session identifier.
 *
 * Destroys a stopped session where the last sample has been explicitly consumed
 * or discarded. Active sessions will be ignored.
 *
 * Return: 0 on success, negative error code on failure.
 */
int panthor_perf_session_teardown(struct panthor_file *pfile, struct panthor_perf *perf, u32 sid)
{
	int err;
	struct panthor_perf_session *session;

	trace_panthor_device_generic_work_guard(pfile->ptdev, "perf", "session_teardown");

	xa_lock(&perf->sessions);
	session = __xa_erase(&perf->sessions, sid);

	if (xa_is_err(session)) {
		err = xa_err(session);
		goto restore;
	}

	if (!session) {
		err = -EBADF;
		goto restore;
	}

	if (session->pfile != pfile) {
		err = -EINVAL;
		goto restore;
	}

	session_get(session);
	xa_unlock(&perf->sessions);

	err = session_teardown(perf, session);

	session_put(session);

	return err;

restore:
	__xa_store(&perf->sessions, sid, session, GFP_KERNEL);
	xa_unlock(&perf->sessions);

	return err;
}

/**
 * panthor_perf_session_start - Start sampling on a stopped session.
 * @pfile: Open panthor file.
 * @perf: Handle to the panthor perf control structure.
 * @sid: Session identifier for the desired session.
 * @user_data: An opaque value passed in from userspace.
 *
 * A session counts as stopped when it is created or when it is explicitly stopped after being
 * started. Starting an active session is treated as a no-op.
 *
 * The @user_data parameter will be associated with all subsequent samples for a periodic
 * sampling session and will be ignored for manual sampling ones in favor of the user data
 * passed in the PERF_CONTROL.SAMPLE ioctl call.
 *
 * Return: 0 on success, negative error code on failure.
 */
int panthor_perf_session_start(struct panthor_file *pfile, struct panthor_perf *perf,
		u32 sid, u64 user_data)
{
	struct panthor_perf_session *session = session_find(pfile, perf, sid);
	int err;

	trace_panthor_device_generic_work_guard(pfile->ptdev, "perf", "session_start");

	if (IS_ERR_OR_NULL(session))
		return IS_ERR(session) ? PTR_ERR(session) : -EINVAL;

	err = session_start(perf, session, user_data);

	session_put(session);

	return err;
}

/**
 * panthor_perf_session_stop - Stop sampling on an active session.
 * @pfile: Open panthor file.
 * @perf: Handle to the panthor perf control structure.
 * @sid: Session identifier for the desired session.
 * @user_data: An opaque value passed in from userspace.
 *
 * A session counts as active when it has been explicitly started via the PERF_CONTROL.START
 * ioctl. Stopping a stopped session is treated as a no-op.
 *
 * To ensure data is not lost when sampling is stopping, there must always be at least one slot
 * available for the final automatic sample, and the stop command will be rejected if there is not.
 *
 * The @user_data will always be associated with the final sample.
 *
 * Return: 0 on success, negative error code on failure.
 */
int panthor_perf_session_stop(struct panthor_file *pfile, struct panthor_perf *perf,
		u32 sid, u64 user_data)
{
	struct panthor_perf_session *session = session_find(pfile, perf, sid);
	int err;

	trace_panthor_device_generic_work_guard(pfile->ptdev, "perf", "session_stop");

	if (IS_ERR_OR_NULL(session))
		return IS_ERR(session) ? PTR_ERR(session) : -EINVAL;

	err = session_stop(perf, session, user_data);

	session_put(session);

	return err;
}

/**
 * panthor_perf_session_sample - Request a sample on a manual sampling session.
 * @pfile: Open panthor file.
 * @perf: Handle to the panthor perf control structure.
 * @sid: Session identifier for the desired session.
 * @user_data: An opaque value passed in from userspace.
 *
 * Only an active manual sampler is permitted to request samples directly. Failing to meet either
 * of these conditions will cause the sampling request to be rejected. Requesting a manual sample
 * with a full ringbuffer will see the request being rejected.
 *
 * The @user_data will always be unambiguously associated one-to-one with the resultant sample.
 *
 * Return: 0 on success, negative error code on failure.
 */
int panthor_perf_session_sample(struct panthor_file *pfile, struct panthor_perf *perf,
		u32 sid, u64 user_data)
{
	struct panthor_perf_session *session = session_find(pfile, perf, sid);
	int err;

	trace_panthor_device_generic_work_guard(pfile->ptdev, "perf", "session_sample");

	if (IS_ERR_OR_NULL(session))
		return IS_ERR(session) ? PTR_ERR(session) : -EINVAL;

	err = session_sample(perf, session, user_data);

	session_put(session);

	return err;
}

/**
 * panthor_perf_session_destroy - Destroy a sampling session associated with the @pfile.
 * @perf: Handle to the panthor perf control structure.
 * @pfile: The file being closed.
 *
 * Must be called when the corresponding userspace process is destroyed and cannot close its
 * own sessions. As such, we offer no guarantees about data delivery.
 */
void panthor_perf_session_destroy(struct panthor_file *pfile, struct panthor_perf *perf)
{
	unsigned long sid;
	struct panthor_perf_session *session;

	if (!pfile || !perf)
		return;

	trace_panthor_device_generic_work_guard(pfile->ptdev, "perf", "session_destroy");

	xa_for_each(&perf->sessions, sid, session)
	{
		if (session->pfile == pfile) {
			session_destroy(perf, session);
			xa_erase(&perf->sessions, sid);
		}
	}
}

/**
 * panthor_perf_suspend - Prepare the performance counter subsystem for system suspend.
 * @ptdev: Panthor device.
 *
 * Indicate to the performance counters that the system is suspending.
 *
 * This function must not be used to handle MCU power state transitions: just before MCU goes
 * from on to any inactive state, an automatic sample will be performed by the firmware, and
 * the performance counter firmware state will be restored on warm boot.
 *
 * Return: 0 on success, negative error code on failure.
 */
int panthor_perf_suspend(struct panthor_device *ptdev)
{
	struct panthor_perf *perf = ptdev->perf;

	if (!perf)
		return 0;

	return sampler_disable(&perf->sampler);
}

/**
 * panthor_perf_resume - Resume the performance counter subsystem after system resumption.
 * @ptdev: Panthor device.
 *
 * Indicate to the performance counters that the system has resumed. This must not be used
 * to handle MCU state transitions, for the same reasons as detailed in the kerneldoc for
 * @panthor_perf_suspend.
 *
 * Return: 0 on success, negative error code on failure.
 */
int panthor_perf_resume(struct panthor_device *ptdev)
{
	struct panthor_perf *perf = ptdev->perf;

	if (!perf)
		return 0;

	return sampler_enable(&perf->sampler);
}

/**
 * panthor_perf_unplug - Terminate the performance counter subsystem.
 * @ptdev: Panthor device.
 *
 * This function will terminate the performance counter control structures and any remaining
 * sessions, after waiting for any pending interrupts.
 */
void panthor_perf_unplug(struct panthor_device *ptdev)
{
	struct panthor_perf *perf = ptdev->perf;

	if (!perf)
		return;

	if (!xa_empty(&perf->sessions)) {
		unsigned long sid;
		struct panthor_perf_session *session;

		drm_err(&ptdev->base,
				"Performance counter sessions active when unplugging the driver!");

		xa_for_each(&perf->sessions, sid, session)
			session_destroy(perf, session);
	}

	xa_destroy(&perf->sessions);

	panthor_perf_sampler_term(&perf->sampler);

	kfree(ptdev->perf);

	ptdev->perf = NULL;
}

void panthor_perf_pre_reset(struct panthor_device *ptdev)
{
	struct panthor_perf_sampler *sampler;

	if (!ptdev || !ptdev->perf)
		return;

	sampler = &ptdev->perf->sampler;

	sampler_disable(sampler);
}

void panthor_perf_post_reset(struct panthor_device *ptdev)
{
	struct panthor_perf_sampler *sampler;

	if (!ptdev || !ptdev->perf)
		return;

	sampler = &ptdev->perf->sampler;

	sampler_enable(sampler);
}

#if IS_ENABLED(CONFIG_DRM_PANTHOR_KUNIT_TEST) && !IS_ENABLED(CONFIG_DRM_PANTHOR_FW_SCHED)
#include "tests/panthor_perf.c"
#endif
