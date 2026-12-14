// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2025 Arm ltd. */

#include <kunit/test.h>

#include "tests/panthor_kunit_helpers.h"

int panthor_mock_mmu_init(struct kunit *test)
{
	struct panthor_device *ptdev = panthor_kunit_helper_get_ptdev(test);
	struct panthor_mmu *mmu;

	if (!ptdev->props)
		KUNIT_ASSERT_EQ(test, panthor_mock_props_init(test), 0);

	/* Following 2 initializations are needed for the tests that create kernel BOs in FW VM */
	drmm_mutex_init(&ptdev->base, &ptdev->reclaim.lock);
	drm_gem_lru_init(&ptdev->reclaim.unused, &ptdev->reclaim.lock);

	mmu = kunit_kzalloc(test, sizeof(*mmu), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, mmu);

#ifndef CONFIG_DRM_PANTHOR_FW_SCHED
	INIT_LIST_HEAD(&mmu->as.lru_list);
#endif
	mutex_init(&mmu->as.slots_lock);
	INIT_LIST_HEAD(&mmu->vm.list);
	mutex_init(&mmu->vm.lock);

#ifdef CONFIG_DRM_PANTHOR_FW_SCHED
	idr_init(&mmu->vm.as_idr);
#endif
	ptdev->mmu = mmu;

	mmu->vm.wq = alloc_workqueue("panthor-vm-bind", WQ_UNBOUND, 0);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, mmu->vm.wq);

	return drmm_add_action_or_reset(&ptdev->base, panthor_mmu_release_wq, mmu->vm.wq);
}
