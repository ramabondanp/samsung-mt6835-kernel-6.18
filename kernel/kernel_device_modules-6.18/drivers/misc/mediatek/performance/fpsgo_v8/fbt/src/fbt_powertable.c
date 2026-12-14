// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#include "fbt_powertable.h"

#if IS_ENABLED(CONFIG_MTK_CPUFREQ_SUGOV_EXT)
#include "sugov/cpufreq.h"
#else
/* Define enum if sugov is not available */
enum sugov_type {
	OPP,
	CAP,
	FREQ,
	PWR_EFF,
};
#endif

#include "fpsgo_frame_info.h"
#include "fpsgo_base.h"
#include "fbt_cpu.h"

enum fbt_perf_ret_type {
	OK,
	ERR_INVALID_INPUT,
};

static struct power_table_point cpu_table_match_points[FBT_POWER_TABLE_MATCH_POINT_NUM] = {
	{.cpub_freq_mhz = 300000, .cpum_freq_mhz = 800000},
	{.cpub_freq_mhz = 500000, .cpum_freq_mhz = 1000000},
	{.cpub_freq_mhz = 1000000, .cpum_freq_mhz = 1550000},
	{.cpub_freq_mhz = 1500000, .cpum_freq_mhz = 2400000},
	{.cpub_freq_mhz = 2000000, .cpum_freq_mhz = 3800000},
};

static struct power_table cpu_bm_reference_table = {
	.num_points = FBT_POWER_TABLE_MATCH_POINT_NUM,
	.points = cpu_table_match_points,
};

int fbt_perf_convert_diff_cluster(const unsigned int max_cap_cluster, const int max_cluster_opp_num,
	const unsigned int next_cluster, const int next_cluster_opp_num, unsigned int input_cluster,
	int input_cap, unsigned int output_cluster, int *output_cap)
{
	int perf2util = (input_cap << 10) / 100, output_util = 0;
	int ret = OK;

	if (!output_cap)
		return ERR_INVALID_INPUT;

	if (input_cluster == output_cluster) {
		ret = ERR_INVALID_INPUT;
		*output_cap = input_cap;
		goto out;
	}

	if (input_cluster == max_cap_cluster && output_cluster == next_cluster) {
		output_util = fbt_convert_big_cap_to_mid_cap(max_cap_cluster, next_cluster, perf2util,
			max_cluster_opp_num, next_cluster_opp_num);
		*output_cap = output_util * 100U >> 10;
	} else if (input_cluster == next_cluster && output_cluster == max_cap_cluster) {
		output_util = fbt_convert_mid_cap_to_big_cap(max_cap_cluster, next_cluster, perf2util,
			max_cluster_opp_num, next_cluster_opp_num);
		*output_cap = output_util * 100 >> 10;
	} else {
		ret = ERR_INVALID_INPUT;
		*output_cap = input_cap;
		goto out;
	}
out:
	fpsgo_main_trace("[%s] perf2util=%d, output_util=%d", __func__, perf2util, output_util);
	return ret;
}

/**
 * fbt_convert_big_cap_to_mid_cap - Convert big cluster capacity to middle cluster capacity
 * @max_cap_cluster: Max capacity cluster ID (big cluster)
 * @next_cluster: Next capacity cluster ID (middle cluster)
 * @big_cap: Big cluster capacity (0-1024)
 * @max_cap_cluster_opp_num: Number of OPPs in big cluster
 * @next_cluster_opp_num: Number of OPPs in middle cluster
 *
 * Algorithm with extrapolation for out-of-range frequencies:
 * 1. Convert big_cap to big_freq using fbt_cluster_X2Y(CAP->FREQ)
 * 2. If big_freq > points[n-1].cpub_freq_mhz, extrapolate using:
 *    - Big cluster: between points[n-1].cpub_freq and OPP 0 freq
 *    - Mid cluster: between points[n-1].cpum_freq and OPP 0 freq
 * 3. If big_freq < points[0].cpub_freq_mhz, extrapolate using:
 *    - Big cluster: between OPP (num-1) freq and points[0].cpub_freq
 *    - Mid cluster: between OPP (num-1) freq and points[0].cpum_freq
 * 4. Otherwise, interpolate within power table
 * 5. Convert mid_freq back to mid_cap using fbt_cluster_X2Y(FREQ->CAP)
 *
 * Return: Middle cluster capacity (0-1024), or negative on error
 */
int fbt_convert_big_cap_to_mid_cap(const unsigned int max_cap_cluster,
	const unsigned int next_cluster, int big_cap,
	int max_cap_cluster_opp_num, int next_cluster_opp_num)
{
	int i;
	int num_points = cpu_bm_reference_table.num_points;
	struct power_table_point *points = cpu_bm_reference_table.points;
	unsigned int big_freq = 0;
	unsigned int mid_freq = 0;
	int mid_cap = big_cap;

	/* Actual max/min frequencies from OPP table */
	unsigned int big_max_freq = 0;  /* OPP 0 */
	unsigned int big_min_freq = 0;  /* OPP num-1 */
	unsigned int mid_max_freq = 0;  /* OPP 0 */
	unsigned int mid_min_freq = 0;  /* OPP num-1 */
	unsigned int big_freq0 = 0;
	unsigned int big_freq1 = 0;
	unsigned int mid_freq0 = 0;
	unsigned int mid_freq1 = 0;
	long long slope_num, slope_den;

	/* Input validation */
	if (big_cap > 1024) {
		fpsgo_main_trace("[%s] Invalid big_cap=%u, clamping to 1024\n", __func__, big_cap);
		big_cap = 1024;
	}

	if (!points || num_points < 2) {
		fpsgo_main_trace("[%s] Invalid power table: points=%p, num_points=%d\n",
			__func__, points, num_points);
		return mid_cap;
	}

	if (max_cap_cluster_opp_num <= 0 || next_cluster_opp_num <= 0) {
		fpsgo_main_trace("[%s] Invalid OPP num: big=%d, mid=%d\n",
			__func__, max_cap_cluster_opp_num, next_cluster_opp_num);
		return mid_cap;
	}

	/* Step 1: Convert big capacity to big frequency */
	big_freq = fbt_cluster_X2Y(max_cap_cluster, big_cap, CAP, FREQ, 0, __func__);

	if (!big_freq) {
		fpsgo_main_trace("[%s] Failed to convert big_cap=%u to freq\n", __func__, big_cap);
		return mid_cap;
	}

	/* Get actual max/min frequencies from OPP table */
	big_max_freq = fbt_cluster_X2Y(max_cap_cluster, 0, OPP, FREQ, 0, __func__);
	big_min_freq = fbt_cluster_X2Y(max_cap_cluster, max_cap_cluster_opp_num,
		OPP, FREQ, 0, __func__);
	mid_max_freq = fbt_cluster_X2Y(next_cluster, 0, OPP, FREQ, 0, __func__);
	mid_min_freq = fbt_cluster_X2Y(next_cluster, next_cluster_opp_num,
		OPP, FREQ, 0, __func__);

	if (!big_max_freq || !big_min_freq || !mid_max_freq || !mid_min_freq) {
		fpsgo_main_trace("[%s] Failed to get cluster frequencies\n", __func__);
		return mid_cap;
	}

	/* Step 2 & 3: Find or extrapolate middle frequency */
	if (big_freq > points[num_points - 1].cpub_freq_mhz) {
		/*
		 * Extrapolate above power table range:
		 * Use segment between points[n-1] and actual max_freq (OPP 0)
		 */
		if (big_freq > big_max_freq)
			big_freq = big_max_freq;
		big_freq0 = points[num_points - 1].cpub_freq_mhz;
		big_freq1 = big_max_freq;
		mid_freq0 = points[num_points - 1].cpum_freq_mhz;
		mid_freq1 = mid_max_freq;

		if (big_freq1 <= big_freq0) {
			/* OPP 0 freq <= power table max, just use table max */
			mid_freq = mid_freq0;
		} else {
			slope_num = (long long)(mid_freq1 - mid_freq0);
			slope_den = (long long)(big_freq1 - big_freq0);
			mid_freq = mid_freq0 + (slope_num * (big_freq - big_freq0)) / slope_den;
		}
	} else if (big_freq < points[0].cpub_freq_mhz) {
		/*
		 * Extrapolate below power table range:
		 * Use segment between actual min_freq (OPP num-1) and points[0]
		 */
		if (big_freq < big_min_freq)
			big_freq = big_min_freq;
		big_freq0 = big_min_freq;
		big_freq1 = points[0].cpub_freq_mhz;
		mid_freq0 = mid_min_freq;
		mid_freq1 = points[0].cpum_freq_mhz;

		if (big_freq1 <= big_freq0) {
			/* power table min <= OPP num-1 freq, just use OPP freq */
			mid_freq = mid_freq0;
		} else {
			slope_num = (long long)(mid_freq1 - mid_freq0);
			slope_den = (long long)(big_freq1 - big_freq0);
			mid_freq = mid_freq0 + (slope_num * (big_freq - big_freq0)) / slope_den;
		}
	} else {
		/*
		 * Interpolate within power table range
		 */
		for (i = 0; i < num_points - 1; i++) {
			if (big_freq >= points[i].cpub_freq_mhz &&
				big_freq <= points[i + 1].cpub_freq_mhz) {
				big_freq0 = points[i].cpub_freq_mhz;
				big_freq1 = points[i + 1].cpub_freq_mhz;
				mid_freq0 = points[i].cpum_freq_mhz;
				mid_freq1 = points[i + 1].cpum_freq_mhz;

				if (big_freq1 == big_freq0) {
					mid_freq = mid_freq0;
				} else {
					slope_num = (long long)(mid_freq1 - mid_freq0);
					slope_den = (long long)(big_freq1 - big_freq0);
					mid_freq = mid_freq0 + (slope_num * (big_freq - big_freq0)) / slope_den;
				}
				break;
			}
		}

		if (mid_freq == 0) {
			fpsgo_main_trace("[%s] No segment found for big_freq=%u\n", __func__, big_freq);
			return big_cap;
		}
	}

	/* Step 4: Convert middle frequency back to middle capacity */
	mid_cap = fbt_cluster_X2Y(next_cluster, mid_freq, FREQ, CAP, 0, __func__);

	if (mid_cap < 0) {
		fpsgo_main_trace("[%s] Failed to convert mid_freq=%u to cap\n", __func__, mid_freq);
		return big_cap;
	}

	/* Clamp result to valid range */
	if (mid_cap > 1024)
		mid_cap = 1024;

	fpsgo_main_trace("[%s] big_cap=%u,big_freq=%u,mid_freq=%u,mid_cap=%d\n",
		__func__, big_cap, big_freq, mid_freq, mid_cap);
	fpsgo_main_trace("[%s] slope_n=%u,slope_den=%u,b_freq0=%u,b_freq1=%u,m_freq0=%u,m_freq1=%u",
		__func__, slope_num, slope_den, big_freq0, big_freq1, mid_freq0, mid_freq1);
	return mid_cap;
}

/**
 * fbt_convert_mid_cap_to_big_cap - Convert middle cluster capacity to big cluster capacity
 * @max_cap_cluster: Max capacity cluster ID (big cluster)
 * @next_cluster: Next capacity cluster ID (middle cluster)
 * @mid_cap: Middle cluster capacity (0-1024)
 * @max_cap_cluster_opp_num: Number of OPPs in big cluster
 * @next_cluster_opp_num: Number of OPPs in middle cluster
 *
 * Reverse conversion from mid to big cluster capacity with extrapolation:
 * 1. Convert mid_cap to mid_freq using fbt_cluster_X2Y(CAP->FREQ)
 * 2. If mid_freq exceeds power table range, extrapolate using actual OPP 0 freq
 * 3. If mid_freq below power table range, extrapolate using actual OPP (num-1) freq
 * 4. Otherwise, interpolate within power table
 * 5. Convert big_freq to big_cap using fbt_cluster_X2Y(FREQ->CAP)
 *
 * Return: Big cluster capacity (0-1024), or negative on error
 */
int fbt_convert_mid_cap_to_big_cap(const unsigned int max_cap_cluster,
	const unsigned int next_cluster, unsigned int mid_cap,
	int max_cap_cluster_opp_num, int next_cluster_opp_num)
{
	int i;
	int num_points = cpu_bm_reference_table.num_points;
	struct power_table_point *points = cpu_bm_reference_table.points;
	unsigned int mid_freq = 0;
	unsigned int big_freq = 0;
	int big_cap = mid_cap;

	/* Actual max/min frequencies from OPP table */
	unsigned int big_max_freq = 0;  /* OPP 0 */
	unsigned int big_min_freq = 0;  /* OPP num-1 */
	unsigned int mid_max_freq = 0;  /* OPP 0 */
	unsigned int mid_min_freq = 0;  /* OPP num-1 */
	unsigned int mid_freq0 = 0;
	unsigned int mid_freq1 = 0;
	unsigned int big_freq0 = 0;
	unsigned int big_freq1 = 0;
	long long slope_num, slope_den;

	/* Input validation */
	if (mid_cap > 1024) {
		fpsgo_main_trace("[%s] Invalid mid_cap=%u, clamping to 1024\n", __func__, mid_cap);
		mid_cap = 1024;
	}

	if (!points || num_points < 2) {
		fpsgo_main_trace("[%s] Invalid power table: points=%p, num_points=%d\n",
			__func__, points, num_points);
		return big_cap;
	}

	if (max_cap_cluster_opp_num <= 0 || next_cluster_opp_num <= 0) {
		fpsgo_main_trace("[%s] Invalid OPP num: big=%d, mid=%d\n",
			__func__, max_cap_cluster_opp_num, next_cluster_opp_num);
		return big_cap;
	}

	/* Step 1: Convert middle capacity to middle frequency */
	mid_freq = fbt_cluster_X2Y(next_cluster, mid_cap, CAP, FREQ, 0, __func__);

	if (!mid_freq) {
		fpsgo_main_trace("[%s] Failed to convert mid_cap=%u to freq\n", __func__, mid_cap);
		return big_cap;
	}

	/* Get actual max/min frequencies from OPP table */
	big_max_freq = fbt_cluster_X2Y(max_cap_cluster, 0, OPP, FREQ, 0, __func__);
	big_min_freq = fbt_cluster_X2Y(max_cap_cluster, max_cap_cluster_opp_num,
		OPP, FREQ, 0, __func__);
	mid_max_freq = fbt_cluster_X2Y(next_cluster, 0, OPP, FREQ, 0, __func__);
	mid_min_freq = fbt_cluster_X2Y(next_cluster, next_cluster_opp_num,
		OPP, FREQ, 0, __func__);

	if (!big_max_freq || !big_min_freq || !mid_max_freq || !mid_min_freq) {
		fpsgo_main_trace("[%s] Failed to get cluster frequencies\n", __func__);
		return big_cap;
	}

	/* Step 2 & 3: Find or extrapolate big frequency */
	if (mid_freq > points[num_points - 1].cpum_freq_mhz) {
		/*
		 * Extrapolate above power table range:
		 * Use segment between points[n-1] and actual max_freq (OPP 0)
		 */
		if (mid_freq > mid_max_freq)
			mid_freq = mid_max_freq;
		mid_freq0 = points[num_points - 1].cpum_freq_mhz;
		mid_freq1 = mid_max_freq;
		big_freq0 = points[num_points - 1].cpub_freq_mhz;
		big_freq1 = big_max_freq;

		if (mid_freq1 <= mid_freq0) {
			/* OPP 0 freq <= power table max, just use table max */
			big_freq = big_freq0;
		} else {
			slope_num = (long long)(big_freq1 - big_freq0);
			slope_den = (long long)(mid_freq1 - mid_freq0);
			big_freq = big_freq0 + (slope_num * (mid_freq - mid_freq0)) / slope_den;
		}
	} else if (mid_freq < points[0].cpum_freq_mhz) {
		/*
		 * Extrapolate below power table range:
		 * Use segment between actual min_freq (OPP num-1) and points[0]
		 */
		if (mid_freq < mid_min_freq)
			mid_freq = mid_min_freq;
		mid_freq0 = mid_min_freq;
		mid_freq1 = points[0].cpum_freq_mhz;
		big_freq0 = big_min_freq;
		big_freq1 = points[0].cpub_freq_mhz;

		if (mid_freq1 <= mid_freq0) {
			/* power table min <= OPP num-1 freq, just use OPP freq */
			big_freq = big_freq0;
		} else {
			slope_num = (long long)(big_freq1 - big_freq0);
			slope_den = (long long)(mid_freq1 - mid_freq0);
			big_freq = big_freq0 + (slope_num * (mid_freq - mid_freq0)) / slope_den;
		}
	} else {
		/*
		 * Interpolate within power table range
		 */
		for (i = 0; i < num_points - 1; i++) {
			if (mid_freq >= points[i].cpum_freq_mhz &&
				mid_freq <= points[i + 1].cpum_freq_mhz) {
				mid_freq0 = points[i].cpum_freq_mhz;
				mid_freq1 = points[i + 1].cpum_freq_mhz;
				big_freq0 = points[i].cpub_freq_mhz;
				big_freq1 = points[i + 1].cpub_freq_mhz;

				if (mid_freq1 == mid_freq0) {
					big_freq = big_freq0;
				} else {
					slope_num = (long long)(big_freq1 - big_freq0);
					slope_den = (long long)(mid_freq1 - mid_freq0);
					big_freq = big_freq0 + (slope_num * (mid_freq - mid_freq0)) / slope_den;
				}
				break;
			}
		}

		if (big_freq == 0) {
			fpsgo_main_trace("[%s] No segment found for mid_freq=%u\n", __func__, mid_freq);
			return big_cap;
		}
	}

	/* Step 4: Convert big frequency back to big capacity */
	big_cap = fbt_cluster_X2Y(max_cap_cluster, big_freq, FREQ, CAP, 0, __func__);

	if (big_cap < 0) {
		fpsgo_main_trace("[%s] Failed to convert big_freq=%u to cap\n", __func__, big_freq);
		return big_cap;
	}

	/* Clamp result to valid range */
	if (big_cap > 1024)
		big_cap = 1024;

	fpsgo_main_trace("[%s] big_cap=%u,big_freq=%u,mid_freq=%u,mid_cap=%d\n",
		__func__, big_cap, big_freq, mid_freq, mid_cap);
	fpsgo_main_trace("[%s] slope_n=%u,slope_den=%u,b_freq0=%u,b_freq1=%u,m_freq0=%u,m_freq1=%u",
		__func__, slope_num, slope_den, big_freq0, big_freq1, mid_freq0, mid_freq1);
	return big_cap;
}
