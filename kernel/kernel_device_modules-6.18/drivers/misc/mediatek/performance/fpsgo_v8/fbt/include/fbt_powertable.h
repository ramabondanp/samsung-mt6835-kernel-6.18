/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __FBT_POWERTABLE_H__
#define __FBT_POWERTABLE_H__

#define FBT_POWER_TABLE_MATCH_POINT_NUM 5

struct power_table_point {
	int cpub_freq_mhz;
	int cpum_freq_mhz;
};

struct power_table {
	struct power_table_point *points;
	int num_points;
};


int fbt_perf_convert_diff_cluster(const unsigned int max_cap_cluster, const int max_cluster_opp_num,
	const unsigned int next_cluster, const int next_cluster_opp_num, unsigned int input_cluster,
	int input_cap, unsigned int output_cluster, int *output_cap);
/**
 * fbt_convert_big_cap_to_mid_cap - Convert big cluster capacity to middle cluster capacity
 * @max_cap_cluster: Max capacity cluster ID (big cluster)
 * @next_cluster: Next capacity cluster ID (middle cluster)
 * @big_cap: Big cluster capacity (0-1024)
 * @max_cap_cluster_opp_num: Number of OPPs in big cluster
 * @next_cluster_opp_num: Number of OPPs in middle cluster
 *
 * This function uses the power table match points and fbt_cluster_X2Y() to convert
 * big cluster capacity to equivalent middle cluster capacity with extrapolation:
 * 1. Convert big_cap to big_freq using fbt_cluster_X2Y(CAP->FREQ)
 * 2. If big_freq exceeds power table range, extrapolate using actual OPP 0 freq
 * 3. If big_freq below power table range, extrapolate using actual OPP (num-1) freq
 * 4. Otherwise, interpolate within power table
 * 5. Convert mid_freq to mid_cap using fbt_cluster_X2Y(FREQ->CAP)
 *
 * Return: Middle cluster capacity (0-1024), or negative on error
 */
int fbt_convert_big_cap_to_mid_cap(const unsigned int max_cap_cluster,
	const unsigned int next_cluster, int big_cap,
	int max_cap_cluster_opp_num, int next_cluster_opp_num);

/**
 * fbt_convert_mid_cap_to_big_cap - Convert middle cluster capacity to big cluster capacity
 * @max_cap_cluster: Max capacity cluster ID (big cluster)
 * @next_cluster: Next capacity cluster ID (middle cluster)
 * @mid_cap: Middle cluster capacity (0-1024)
 * @max_cap_cluster_opp_num: Number of OPPs in big cluster
 * @next_cluster_opp_num: Number of OPPs in middle cluster
 *
 * Reverse conversion from middle to big cluster capacity with extrapolation:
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
	int max_cap_cluster_opp_num, int next_cluster_opp_num);

#endif  // __FBT_POWERTABLE_H__

