// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/kernel.h>
#include <linux/bpf.h>
#include <linux/panic_notifier.h>
#include "internal.h"


#ifdef __aarch64__
/* Refer to frame_tail in arch/arm64/kernel/stacktrace.c */
struct frame_tail {
	struct frame_tail	__user *fp;
	unsigned long		lr;
}__attribute((packed));

/**
 * unwind_user_frame - Unwind a user stack frame and retrieve the previous frame pointer.
 * @tail: Pointer to the current user stack frame tail.
 * @cookie: Pointer to an unsigned long to store the link register (LR) value.
 *
 * This function attempts to safely read the next frame pointer from a user stack frame.
 * Refer to unwind_user_frame in arch/arm64/kernel/stacktrace.c
 *
 * Return: Pointer to the next frame tail on success,
 *         or NULL on failure or if the frame pointer does not progress up the stack.
 */
static struct frame_tail __user *
unwind_user_frame(struct frame_tail __user *tail, unsigned long *cookie)
{
	struct frame_tail buftail;
	unsigned long err;
	unsigned long lr;

	/* Also check accessibility of one struct frame_tail beyond */
	if (!access_ok(tail, sizeof(buftail)))
		return NULL;

	pagefault_disable();
	err = __copy_from_user_inatomic(&buftail, tail, sizeof(buftail));
	pagefault_enable();

	if (err)
		return NULL;

	lr = ptrauth_strip_user_insn_pac(buftail.lr);

	*cookie = lr;

	/*
	 * Frame pointers should strictly progress back up the stack
	 * (towards higher addresses).
	 */
	if (tail >= buftail.fp)
		return NULL;

	return buftail.fp;
}

/**
 * custom_stack_trace_save_user - Save user stack trace for a given task
 * @store: Pointer to buffer for saving stack frame addresses
 * @size: Maximum number of frames to save
 * @t: Target task_struct pointer
 *
 * This function saves the user space stack trace of the specified task
 * into the provided buffer.
 * Refer to stack_trace_save_user in arch/arm64/kernel/stacktrace.c
 *
 * Return: The number of stack frames saved to the buffer.
 */
static int custom_stack_trace_save_user(unsigned long *store,
					unsigned int size, struct task_struct *t)
{
	struct frame_tail __user *tmpfp;
	int frames;
	const struct pt_regs *regs = task_pt_regs(t);

	if (compat_user_mode(regs))
		return 0;

	store[0] = regs->user_regs.pc;
	store[1] = regs->user_regs.regs[30];

	tmpfp = (struct frame_tail __user *)regs->user_regs.regs[29];
	for (frames = 2;
	     tmpfp && !((unsigned long)tmpfp & 0x7) && frames < size;
	     frames++) {
		tmpfp = unwind_user_frame(tmpfp, &store[frames]);
	}
	return frames;
}

/**
 * dump_native_stack - Dump the native stack of current task
 */
static void dump_native_stack(void)
{
	unsigned long native_bt[16];
	unsigned int frames = 0, copied;
	struct mm_struct *mm;

	if (!user_mode(task_pt_regs(current))) {
		pr_info(" %s,%d:%s,fail in user_mode", __func__, current->pid,
			current->comm);
		return;
	}

	mm = get_task_mm(current);
	if (!mm) {
		pr_info(" %s,%d:%s, current_task->mm == NULL", __func__, current->pid,
			current->comm);
		return;
	}

	frames = custom_stack_trace_save_user(native_bt, 16, current);

	mmap_read_lock(mm);
	for (copied = 0; copied < frames; copied++) {
		const struct vm_area_struct *vma;

		vma = find_vma(mm, native_bt[copied]);
		if (vma && vma->vm_file) {
			char buf[256];
			char *p = d_path(file_user_path(vma->vm_file), buf, 256);

			if (!IS_ERR(p))
				pr_info("%d %s [+0x%lx]\n", copied, p,
					native_bt[copied] - vma->vm_start);
			else
				pr_info("%d d_path_error [+0x%lx]\n", copied,
					native_bt[copied] - vma->vm_start);
		} else {
			pr_info("%d not found file", copied);
		}
	}
	mmap_read_unlock(mm);
	mmput(mm);
}

static int panic_dump_handler(struct notifier_block *self, unsigned long ev, void *unused)
{
	// prevent infinite recursive loops
	static int dumping;

	if (!READ_ONCE(dumping) && is_global_init(current)) {
		WRITE_ONCE(dumping, 1);
		dump_native_stack();
		WRITE_ONCE(dumping, 0);
	}

	return 0;
}

static struct notifier_block panic_dump_nb = {
	.notifier_call = panic_dump_handler,
	.priority = INT_MAX - 2,
};
#endif /* __aarch64__ */

int __init dump_stack_user_init(void)
{
#ifdef __aarch64__
	atomic_notifier_chain_register(&panic_notifier_list, &panic_dump_nb);
#endif
	return 0;
}
