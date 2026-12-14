/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef __SBE_FRAME_RESCUE_H__
#define __SBE_FRAME_RESCUE_H__

#include <linux/hrtimer.h>
#include <linux/ktime.h>
#include <linux/kthread.h>

/* Forward declaration */
struct sbe_render_info;
struct hwui_frame_info;

/* Frame rescue check point ratios */
#define FRAME_RESCUE_HALF_VSYNC_RATIO   0.5f
#define FRAME_RESCUE_ONE_VSYNC_RATIO    1.0f

#define FRAME_SOURCE_HWUI                      1
#define FRAME_SOURCE_SINGLE_RENDER_DRAWFRAME   2
#define FRAME_SOURCE_SINGLE_RENDER_DISPATCH    3

/* Frame step definitions (ui+render) */
#define FRAME_STEP_BASIC                        -1
#define FRAME_STEP_DEFAULT                      FRAME_STEP_BASIC
#define FRAME_STEP_VSYNC_FOR_SBE_TO_APP_VSYNC  (FRAME_STEP_BASIC + 1)
#define FRAME_STEP_VSYNC_FOR_APP_TO_TRAVERSAL  (FRAME_STEP_BASIC + 2)
#define FRAME_STEP_DO_FRAME_TRAVERSAL          (FRAME_STEP_BASIC + 3)
#define FRAME_STEP_DRAW_FRAME_START            (FRAME_STEP_BASIC + 4)
#define FRAME_STEP_DO_FRAME_END                (FRAME_STEP_BASIC + 5)
#define FRAME_STEP_DRAW_FRAME_DEQUEUE_START    (FRAME_STEP_BASIC + 6)
#define FRAME_STEP_DRAW_FRAME_DEQUEUE_END      (FRAME_STEP_BASIC + 7)
#define FRAME_STEP_DRAW_FRAME_QUEUE_START      (FRAME_STEP_BASIC + 8)
#define FRAME_STEP_DRAW_FRAME_QUEUE_END        (FRAME_STEP_BASIC + 9)
#define FRAME_STEP_DRAW_FRAME_END              (FRAME_STEP_BASIC + 10)

/* Rescue type definitions (must match Java layer) */
#define RESCUE_TYPE_WAITING_ANIMATION_END (1 << 0)
#define RESCUE_TYPE_TRAVERSAL_OVER_VSYNC  (1 << 1)
#define RESCUE_TYPE_RUNNING               (1 << 2)
#define RESCUE_TYPE_COUNTINUE_RESCUE      (1 << 3)//KENREL
#define RESCUE_TYPE_WAITING_VSYNC         (1 << 4)
#define RESCUE_TYPE_TRAVERSAL_DYNAMIC     (1 << 5)//1
#define RESCUE_TYPE_OI                    (1 << 6)//FWK+KERNEL
#define RESCUE_TYPE_MAX_ENHANCE           (1 << 7)
#define RESCUE_TYPE_SECOND_RESCUE         (1 << 8)
#define RESCUE_TYPE_BUFFER_COUNT_FITLER   (1 << 9)//1
#define RESCUE_TYPE_PRE_ANIMATION         (1 << 10)//FWK
#define RESCUE_TYPE_ENABLE_MARGIN         (1 << 11)//1
#define RESCUE_TYPE_AI_RESCUE             (1 << 12)
#define RESCUE_TYPE_TRAVERSAL_HEAVY       (1 << 13)//FWK+KERNEL
#define RESCUE_TYPE_TIME_OUT              (1 << 14)//kernel
#define RESCUE_TYPE_DRAW_FRAME            (1 << 15)//kernel


// dynamic_rescue
#define DYNAMIC_RESCUE_TRAVERSAL          (1 << 0)
#define DYNAMIC_RESCUE_OBTAINVIEW         (1 << 1)
#define DYNAMIC_RESCUE_BUFFER_FILTER      (1 << 2)
#define DYNAMIC_RESCUE_TRAVERSAL_HEAVY    (1 << 3)
#define DYNAMIC_RESCUE_CONTINUE_RESCUE    (1 << 4)
#define DYNAMIC_RESCUE_SECOND_RESCUE      (1 << 5)
#define DYNAMIC_RESCUE_RUNNING_RESCUE     (1 << 6)
#define DYNAMIC_RESCUE_MARGIN             (1 << 7)

/* Rescue mode definitions (must match Java layer) */
#define SBE_RESCUE_MODE_END                    0
#define SBE_RESCUE_MODE_START                  1
#define SBE_RESCUE_MODE_TO_QUEUE_END           2
#define SBE_RESCUE_MODE_UPDATE_RESCUE_STRENGTH 3
#define SBE_RESUCE_MODE_NOTIFY_FRAME_INFO      4

/* SPECIAL_FRAME_ID definitions */
#define SPECIAL_FRAME_ID_PREFETCHER   1

/* Frame boost pool configuration */
#define FRAME_BOOST_POOL_SIZE 16
#define FRAME_BOOST_POOL_INVALID_INDEX -1

/**
 * Frame boost structure for encapsulating vsync boost related fields
 * This structure holds all the fields related to frame boost mechanism
 * that were previously directly in sbe_render_info
 */
struct sbe_frame_boost {
	int pid;                        /* Process ID */
	int tgid;                       /* Thread group ID */
	int ownerId;                    /* Owner ID */
	int bufferId;
	int rescue_next_frame;
	int update_frame_id;
	int buffer_filter_lead_drop_count;      /* count of lead drop during buffer filter */
	int buffer_filter_disable;
	int timer_pool_index;             /* Index of frame_boost in pool, -1 if not using pool */
	int disbale_running_rescue;

	/* Dynamic checkpoint adjustment for scroll optimization */
	int scroll_count;                         /* Total scroll count */
	int frame_count;                         /* Total scroll count */
	int current_scroll_heavy_frame_count;     /* Heavy frames in current scroll */
	int current_scroll_half_rescue_count;     /* Half rescues in current scroll */
	int dynamic_half_offset_adjustment;       /* Dynamic adjustment value for half_check */
	/* Pre-calculated threshold for heavy frame detection */
	unsigned long long heavy_frame_threshold_ns;

	/* vsync boost timers for emergency pull mechanism */
	struct hrtimer vsync_boost_half; /* first stage boost timer */
	struct hrtimer vsync_boost_one;  /* second stage boost timer */
	int vsync_boost_active;          /* flag to indicate if vsync boost is active */
	unsigned long long last_vsync_id; /* last received vsync ID */
	unsigned long long last_vsync_ts; /* last received vsync time */
	unsigned long long half_work_vsync_id; /* vsync ID when half timer was triggered */
	unsigned long long one_work_vsync_id;  /* vsync ID when one timer was triggered */
	unsigned long long half_check_delay;
	unsigned long long one_check_delay;
	u32 half_work_gen;               /* generation: incremented each arm of half timer */
	u32 half_work_fired_gen;         /* gen captured in half timer callback */
	u32 one_work_gen;                /* generation: incremented each arm of one timer */
	u32 one_work_fired_gen;          /* gen captured in one timer callback */


	/* rescue timeout timer (to stop lingering rescue) */
	struct hrtimer rescue_timeout_timer;      /* timeout timer for rescue */
	int rescue_timeout_active;                /* flag to indicate timeout timer active */
	u32 rescue_timeout_gen;                   /* generation counter: incremented each new timer arm */
	u32 rescue_timeout_fired_gen;             /* gen captured in timer callback; compared in work */

	/* buffer filter timer (delayed rescue for buffer filtering) */
	struct hrtimer buffer_filter_timer;       /* buffer filter timer */
	int buffer_filter_active;                 /* flag to indicate buffer filter timer active */
	unsigned long long buffer_filter_vsync_id; /* vsync ID for buffer filter validation */
	int buffer_filter_rescue_type;            /* rescue type that triggered buffer filter */
	unsigned long long buffer_filter_rescue_start_time; /* rescue start time when buffer filter triggered */
	u32 buffer_filter_gen;           /* generation: incremented each arm of buffer filter timer */
	u32 buffer_filter_fired_gen;     /* gen captured in buffer filter timer callback */
};

struct sbe_timer_pool_item {
	int pid;                        /* Process ID */
	int tgid;                       /* Thread group ID */
	int ownerId;                    /* Owner ID */
	int bufferId;
	int pool_index;                      /* Index in the pool */
	atomic_t timer_init;
	atomic_t in_use;                     /* 1 if in use, 0 if free */
	unsigned long long last_used_time;   /* Timestamp for LRU tracking */
	struct sbe_frame_boost *fb;
};

/* Request types for dedicated rescue thread */
enum sbe_rescue_request_type {
	SBE_RESCUE_REQ_NONE = 0,
	SBE_RESCUE_REQ_HALF,
	SBE_RESCUE_REQ_ONE,
	SBE_RESCUE_REQ_TIMEOUT,
	SBE_RESCUE_REQ_BUFFER_FILTER,
};

/* Request structure for dedicated rescue thread */
struct sbe_rescue_request {
	enum sbe_rescue_request_type type;
	struct sbe_frame_boost *frame_boost;
	struct list_head list;
	unsigned long long enqueue_time;  /* Timestamp when request was queued (ns) */
};

/* Frame boost pool management functions */
int sbe_frame_boost_pool_init(void);
void sbe_frame_boost_pool_exit(void);
struct sbe_timer_pool_item *sbe_get_timer_item_from_pool_locked(
		struct sbe_render_info *owner, int *pool_idx);

void update_frame_rescue_feature_option(int options);

/**
 * sbe_frame_rescue_ensure_frame_boost - Ensure per-render frame_boost exists
 * @render_info: Render thread info holder
 *
 * Lazily allocates and initializes the frame_boost container that hosts
 * hrtimers, work items and bookkeeping used by the rescue flow. Safe to
 * call multiple times; subsequent calls are no-ops when already initialized.
 *
 * Return:
 *  - 0 on success
 *  - -EINVAL if render_info is NULL
 *  - -ENOMEM when allocation fails
 */
int sbe_frame_rescue_ensure_frame_boost(struct sbe_render_info *render_info);

/**
 * sbe_do_rescue_timeout - Execute rescue action and manage timeout guard
 * @thr: Render thread info
 * @start: Rescue mode (SBE_RESCUE_MODE_START or SBE_RESCUE_MODE_END)
 * @enhance: Implementation-defined enhance value passed to sbe_do_rescue()
 * @rescue_type: Rescue flags (RESCUE_TYPE_*)
 * @rescue_target: Optional target timestamp (ns), 0 if unused
 * @frame_id: Associated frame identifier
 *
 * Invokes sbe_do_rescue() and maintains a timeout hrtimer/work to stop
 * lingering rescues. On START, cancels any previous timeout and arms a new
 * timer; on END, cancels the timeout if active. Feature flags may gate
 * certain rescue types.
 */
void sbe_do_rescue_timeout(struct sbe_render_info *thr, int start, int enhance,
				int rescue_type, unsigned long long rescue_target,
				unsigned long long frame_id);

/**
 * sbe_frame_rescue_cancel - Cancel active rescue timers
 * @render_info: Pointer to render info structure
 *
 * Cancels any active rescue timers for the given render info.
 */
void sbe_frame_rescue_cancel(struct sbe_render_info *render_info, int clear);

/* internal: half VSync rescue check is file-local (static) in sbe_frame_rescue.c */

/* internal: one VSync rescue check is file-local (static) in sbe_frame_rescue.c */

/**
 * sbe_frame_rescue_update_frame_info - Update frame information
 * @render_info: Pointer to render info structure
 * @rescue_mode: Rescue mode (used to identify NOTIFY_FRAME_INFO)
 * @frame_step: Current frame step (passed via enhance parameter)
 * @rescue_type: Rescue type flags (contains SBE_NOTIFY_TYPE encoded state)
 * @frame_interval_ns: Frame interval in nanoseconds
 * @rescue_target_time_ns: Target rescue time in nanoseconds
 *
 * Updates the frame information structure with latest state from userspace.
 * This should be called when receiving NOTIFY_FRAME_INFO type rescue calls.
 * NEW: rescue_mode identifies if this is NOTIFY_FRAME_INFO call
 * NEW: frame_step is passed via enhance parameter
 * NEW: State flags are decoded from rescue_type using SBE_NOTIFY_TYPE definitions
 *
 * Return: 0 on success, negative error code on failure
 */
int sbe_frame_rescue_update_frame_info(struct sbe_render_info *render_info,
				int rescue_mode,
				int frame_step,
				int rescue_type,
				unsigned long long frame_interval_ns,
				unsigned long long rescue_target_time_ns);

/**
 * sbe_frame_rescue_check_vsync_start - Check for running rescue emergency pull
 * @render_info: Pointer to render info structure
 * @vsync_id: Current VSync ID
 *
 * Checks if running message has timed out and needs emergency pull.
 * This is called on VSync event before starting normal rescue timers.
 *
 * Return: 1 if emergency pull was executed (caller should return early),
 *         0 if no emergency pull needed (continue normal flow),
 *         negative error code on failure
 */
int sbe_frame_rescue_check_vsync_start(struct sbe_render_info *render_info, int owner_id,
				unsigned long long vsync_id, unsigned long long ts);

/**
 * sbe_update_frame_step_for_frame_info - Update frame step for hwui frame info
 * @frame_info: Pointer to hwui frame info structure
 * @frame_step: New frame step to set (between FRAME_STEP_DEFAULT and FRAME_STEP_DRAW_FRAME_END)
 *
 * Updates the current frame step in the frame_info structure. The function enforces
 * monotonic progression of frame steps - a new step is only applied if it's greater
 * than or equal to the current step (except for FRAME_STEP_DEFAULT which can always
 * be set). This ensures frame steps progress forward through the rendering pipeline.
 *
 * Valid frame step range: FRAME_STEP_DEFAULT (-1) to FRAME_STEP_DRAW_FRAME_END (7)
 *
 * Frame step progression:
 * - FRAME_STEP_DEFAULT (-1): Initial/reset state
 * - FRAME_STEP_VSYNC_FOR_SBE_TO_APP_VSYNC (0): VSync received
 * - FRAME_STEP_VSYNC_FOR_APP_TO_TRAVERSAL (1): App processing VSync
 * - FRAME_STEP_DO_FRAME_TRAVERSAL (2): Frame traversal phase
 * - FRAME_STEP_DRAW_FRAME_START (3): Draw frame started
 * - FRAME_STEP_DO_FRAME_END (4): Frame processing completed
 * - FRAME_STEP_DRAW_FRAME_DEQUEUE_END (5): Buffer dequeue completed
 * - FRAME_STEP_DRAW_FRAME_QUEUE_START (6): Buffer queue started
 * - FRAME_STEP_DRAW_FRAME_END (7): Draw frame completed
 *
 * The function performs validation and only updates if:
 * 1. frame_info is not NULL
 * 2. frame_step is within valid range
 * 3. frame_step is FRAME_STEP_DEFAULT OR >= current step
 *
 * Note: This function is typically called from frame rendering callbacks to track
 * the current stage of frame processing for rescue decision making.
 */
void sbe_update_frame_step_for_frame_info(struct hwui_frame_info *frame_info, int frame_step);

void sbe_frame_rescue_on_receive_frame_info(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				int frame_status, unsigned long long ts);

/**
 * sbe_frame_rescue_on_frame_err - Handle frame error event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that encountered error
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when a frame error occurs. This function processes the error
 * and may cancel ongoing rescue operations for the affected frame.
 */
void sbe_frame_rescue_on_frame_err(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long frame_err_time,
				long long frame_flags);

/**
 * sbe_frame_rescue_on_frame_start - Handle frame start event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is starting
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when a frame starts. This function may initialize rescue
 * tracking for the new frame.
 */
void sbe_frame_rescue_on_frame_start(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long ts, long long frame_flags);

/**
 * sbe_frame_rescue_on_frame_end - Handle frame end event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is ending
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when a frame ends. This function may stop rescue operations
 * and clean up resources for the completed frame.
 */
void sbe_frame_rescue_on_frame_end(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long frame_end_time, long long frame_flags);

/**
 * sbe_frame_rescue_on_doframe_end - Handle doFrame end event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID for the doFrame that ended
 * @frame_flags: Frame flags containing frame status information
 *
 * Called when doFrame processing ends. This function updates frame
 * step information and may trigger rescue decisions based on the
 * frame's progress through the rendering pipeline.
 */
void sbe_frame_rescue_on_doframe_end(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				long long frame_flags);

/**
 * sbe_frame_rescue_on_qudeq - Handle queue/dequeue buffer event
 * @render_info: Pointer to render info structure
 * @qudeq: 0 for dequeue buffer, 1 for queue buffer
 * @startend: 1 for start, 0 for end
 * @frame_id: Frame ID associated with this event
 *
 * Called when queue/dequeue buffer events occur. This function updates
 * frame step information based on the qudeq and startend parameters:
 * - qudeq=0, startend=1: FRAME_STEP_DRAW_FRAME_DEQUEUE_START
 * - qudeq=0, startend=0: FRAME_STEP_DRAW_FRAME_DEQUEUE_END
 * - qudeq=1, startend=1: FRAME_STEP_DRAW_FRAME_QUEUE_START
 * - qudeq=1, startend=0: FRAME_STEP_DRAW_FRAME_QUEUE_END
 */
void sbe_frame_rescue_on_qudeq(struct sbe_render_info *render_info,
				int qudeq, unsigned int startend, unsigned long long ts);

/**
 * sbe_frame_rescue_on_drawframe_start - Handle draw frame start event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is starting draw
 * @ts: Timestamp of the event
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when draw frame starts. This function updates frame step to
 * FRAME_STEP_DRAW_FRAME_START.
 */
int sbe_frame_rescue_on_drawframe_start(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long ts, long long frame_flags);

/**
 * sbe_frame_rescue_on_dispatchframe_start - Handle dispatch frame start event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is starting dispatch
 * @ts: Timestamp of the event
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when dispatch frame starts. This function updates frame step to
 * FRAME_STEP_DRAW_FRAME_START for single render dispatch source.
 */
void sbe_frame_rescue_on_dispatchframe_start(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long ts, long long frame_flags);

/**
 * sbe_frame_rescue_on_dispatchframe_end - Handle dispatch frame end event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is ending dispatch
 * @ts: Timestamp of the event
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when dispatch frame ends. This function updates frame step to
 * FRAME_STEP_DRAW_FRAME_END for single render dispatch source.
 */
void sbe_frame_rescue_on_dispatchframe_end(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long ts, long long frame_flags);

int get_frame_rescue_enable(void);

/**
 * sbe_frame_rescue_on_buffer_count_update - React to buffer count change
 * @render_info: Render thread info (caller holds sbe_tree_lock)
 * @count: New buffer count value
 *
 * When buffer count drops below threshold while a buffer filter timer
 * is pending, cancel the timer and trigger rescue immediately.
 */
void sbe_frame_rescue_on_buffer_count_update(struct sbe_render_info *render_info,
				int count);

/**
 * sbe_frame_rescue_on_hwui_scroll - Handle HWUI scroll event
 * @render_info: Pointer to render info structure
 * @start: Scroll start (1) or end (0)
 * @mask: Action mask containing page type and scroll flags
 *
 * Called when HWUI scroll event occurs. When scroll ends (start==0),
 * this function checks if there's an active rescue and terminates it
 * with RESCUE_TYPE_TIME_OUT.
 */
void sbe_frame_rescue_on_hwui_scroll(struct sbe_render_info *render_info, int start, int mask);

/**
 * sbe_get_rescue_type_by_pid - Query recorded rescue_type for a PID
 * @pid: Process ID to query
 *
 * Queries the rescue_type that was recorded for the given PID during
 * the last rescue operation. This is typically called when processing
 * frame end notifications (start==2) to retrieve the rescue type.
 *
 * Return: rescue_type flags if found, 0 if not found or not recorded
 */
int sbe_get_rescue_type_by_pid(int pid);

/**
 * sbe_record_frameid_by_pid - Record frameID for a PID at DRAWFRAME_END
 * @pid: Process ID
 * @frameid: Frame ID to record
 *
 * Records the frameID for a given PID when DRAWFRAME_END event occurs
 * (start==2 in sbe_notify_hwui_frame_hint). This function should be called
 * from sbe_notify_hwui_frame_hint to record the frameID associated with
 * each PID at the DRAWFRAME_END stage.
 */
void sbe_record_frameid_by_pid(int pid, int frameid);

/**
 * sbe_get_frameid_by_pid - Query recorded frameID for a PID
 * @pid: Process ID to query
 *
 * Queries the frameID that was recorded for the given PID during
 * the last DRAWFRAME_END event (start==2 in sbe_notify_hwui_frame_hint).
 * This function can be used by sbe_frame_rescue to retrieve the frameID
 * associated with a specific PID.
 *
 * Return: frameID if found, 0 if not found or not recorded
 */
int sbe_get_frameid_by_pid(int pid);

/**
 * sbe_frame_rescue_init - Initialize frame rescue module
 *
 * Initializes the frame rescue subsystem.
 *
 * Return: 0 on success, negative error code on failure
 */
int sbe_frame_rescue_init(void);

/**
 * sbe_frame_rescue_exit - Cleanup frame rescue module
 *
 * Cleans up the frame rescue subsystem.
 */
void sbe_frame_rescue_exit(void);

#endif /* __SBE_FRAME_RESCUE_H__ */
