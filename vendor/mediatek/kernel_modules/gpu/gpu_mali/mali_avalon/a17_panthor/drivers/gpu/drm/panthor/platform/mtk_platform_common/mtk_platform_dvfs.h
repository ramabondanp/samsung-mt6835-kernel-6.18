#include <ged_dvfs.h>

#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
extern void (*ged_dvfs_cal_gpu_utilization_ex_fp)(unsigned int *pui32Loading,
             unsigned int *pui32Block, unsigned int *pui32Idle, void *Util_Ex);
extern void (*ged_dvfs_gpu_freq_commit_fp)(unsigned long ui32NewFreqID,
             GED_DVFS_COMMIT_TYPE eCommitType, int *pbCommited);
extern void (*ged_dvfs_gpu_freq_dual_commit_fp)(unsigned long gpuNewFreqID,
             unsigned long stackNewFreqID, int *pbCommited);

extern void (*mtk_notify_gpu_freq_change_fp)(u32 clk_idx, u32 gpufreq);
extern int (*ged_dvfs_set_gpu_core_mask_fp)(u64 core_mask);
#endif /*CONFIG_MALI_MTK_DVFS_POLICY*/
extern void (*mtk_set_gpu_idle_fp)(unsigned int val);

int mtk_dvfs_init(struct panthor_governor_device *ptdev);
#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
int mtk_common_ged_dvfs_get_gov_mask_support(void);
int mtk_common_ged_dvfs_get_gov_mask_enable(void);
int mtk_common_ged_dvfs_get_desire_mask(void);
int mtk_common_ged_dvfs_set_gov_mask_enable(unsigned int enable);
#endif /* CONFIG_MALI_MTK_DVFS_POLICY */

#if IS_ENABLED(CONFIG_MALI_MTK_CORE_MASK_SET)
void mtk_set_mcu_core_mask(u64 mcu_core_mask);
#endif /* CONFIG_MALI_MTK_CORE_MASK_SET */