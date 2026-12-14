#include <ged_dvfs.h>
#include "panthor_governor_device.h"
#include "panthor_governor_core_mask.h"
#include <mtk_gpu_utility.h>
#include "mtk_platform_dvfs.h"
#include <mtk_gpufreq.h>
#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
static struct panthor_governor_device *governor_device;
struct panthor_governor_device *mtk_get_governor_device(void)
{
	return governor_device;
}

void mtk_common_cal_gpu_utilization_ex(unsigned int *pui32Loading,
                                       unsigned int *pui32Block,
                                       unsigned int *pui32Idle,
                                       void *Util_Ex)
{

}

void MTKGPUFreq_change_notify(u32 clk_idx, u32 gpufreq)
{

}

void mtk_common_ged_dvfs_commit(unsigned long ui32NewFreqID,
                                GED_DVFS_COMMIT_TYPE eCommitType,
                                int *pbCommited)
{

}

void mtk_common_ged_dvfs_dual_commit(unsigned long gpuNewFreqID,
                                unsigned long stackNewFreqID,
                                int *pbCommited)
{

}

int mtk_common_ged_dvfs_get_gov_mask_support(void)
{
	return (unsigned int)ged_dvfs_get_gov_mask_support();
}

int mtk_common_ged_dvfs_get_gov_mask_enable(void)
{
	return (unsigned int)ged_dvfs_get_gov_mask_enable();
}

int mtk_common_ged_dvfs_get_desire_mask(void)
{
	return (unsigned int)ged_dvfs_get_desire_mask();
}

int mtk_common_ged_dvfs_set_gov_mask_enable(unsigned int enable)
{
	ged_dvfs_set_gov_mask_enable(enable);
	return 0;
}

#if IS_ENABLED(CONFIG_MALI_MTK_CORE_MASK_SET)
void mtk_set_mcu_core_mask(u64 mcu_core_mask)
{
	struct panthor_governor_device *mdev = (struct panthor_governor_device *)mtk_get_governor_device();
	struct panthor_governor_core_mask_client *sysfs_client;

	if (WARN_ON(IS_ERR_OR_NULL(mdev)))
		return;

	sysfs_client = mdev->core_mask;
	if (WARN_ON(IS_ERR_OR_NULL(sysfs_client)))
		return;

	panthor_governor_set_mcu_core_mask(sysfs_client, mcu_core_mask);
}
EXPORT_SYMBOL(mtk_set_mcu_core_mask);
#endif /* CONFIG_MALI_MTK_CORE_MASK_SET */

int mtk_set_core_mask(u64 core_mask)
{
	struct panthor_governor_device *mdev = (struct panthor_governor_device *)mtk_get_governor_device();
	struct panthor_governor_core_mask_client *sysfs_client;
	int ret = 0;
	u64 final_core_mask = 0;

	if (WARN_ON(IS_ERR_OR_NULL(mdev)))
		return 1;

	sysfs_client = mdev->core_mask;
	if (WARN_ON(IS_ERR_OR_NULL(sysfs_client)))
		return 1;

	final_core_mask = core_mask & (u64)gpufreq_get_shader_present();
	if (final_core_mask > 0 && mdev->core_mask->active)
	{
#if IS_ENABLED(CONFIG_MALI_MTK_CORE_MASK_SET)
		panthor_governor_core_mask_update(sysfs_client, core_mask);
#endif /* CONFIG_MALI_MTK_CORE_MASK_SET */
	}
	else
	{
		dev_info(mdev->dev, "Not set core mask, core_mask:%llx, gpufreq_shader_present:%llx\n", core_mask,(u64)gpufreq_get_shader_present());
		return 1;
	}

	return ret;
}

#endif /*CONFIG_MALI_MTK_DVFS_POLICY*/
void mtk_set_gpu_idle_time(unsigned int val){
	return;
}
int mtk_dvfs_init(struct panthor_governor_device *ptdev)
{
	if (IS_ERR_OR_NULL(ptdev))
		return -1;

#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	governor_device = ptdev;
	ged_dvfs_cal_gpu_utilization_ex_fp = mtk_common_cal_gpu_utilization_ex;
	mtk_notify_gpu_freq_change_fp = MTKGPUFreq_change_notify;
	ged_dvfs_gpu_freq_commit_fp = mtk_common_ged_dvfs_commit;
	ged_dvfs_gpu_freq_dual_commit_fp = mtk_common_ged_dvfs_dual_commit;
	ged_dvfs_set_gpu_core_mask_fp = mtk_set_core_mask;
#endif /* CONFIG_MALI_MTK_DVFS_POLICY */
	mtk_set_gpu_idle_fp = mtk_set_gpu_idle_time;
	dev_info(ptdev->dev, "mtk_dvfs_init - Initialize Done");
	return 0;
}