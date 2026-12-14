// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */
#include <linux/kernel.h>
#include <linux/errno.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/slab.h>
#include "videogo_sysfs.h"
#include "videogo_policy_table.h" // for scenario_table, policy_table
#include "videogo_utils.h" // for mtk_vgo_debug_log

// sysfs node for show/store callback、JSON parser/dump
static struct kobject *vgo_kobj;

static ssize_t param_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	int i, j, k, len = 0;

	for (i = 0; i < VGO_SCENARIO_COUNT; i++) {
		struct vgo_scenario *sc = &scenario_table[i];

		if (sc->name == NULL)
			continue;
		len += snprintf(buf + len, PAGE_SIZE - len, "[%-20s] enable=%d active=%d\n",
				sc->name, sc->enable, sc->active);

		for (j = 0; sc->policy_ids[j] != VGO_POLICY_END && j < VGO_POLICY_COUNT; j++) {
			int pid = sc->policy_ids[j];

			if (pid < 0 || pid >= VGO_POLICY_COUNT) {
				mtk_vgo_err("Invalid policy_id: %d", pid);
				continue;
			}

			len += snprintf(buf + len, PAGE_SIZE - len, "\t%-32s:\tenable=%d params=",
				policy_table[pid].name, sc->policy_enable[pid]);

			for (k = 0; k < policy_table[pid].param_cnt; k++)
				len += snprintf(buf + len, PAGE_SIZE - len, "%d ",
					sc->policy_params[pid][k]);

			if (policy_table[pid].version)
				len += snprintf(buf + len, PAGE_SIZE - len, " version=%d",
						policy_table[pid].version);

			len += snprintf(buf + len, PAGE_SIZE - len, "\n");
		}
	}
	return len;
}

static ssize_t param_store(struct kobject *kobj, struct kobj_attribute *attr,
							const char *buf, size_t count)
{
	char cmd[128], scenario_name[32], policy_name[32];
	int val[MAX_POLICY_PARAM], sid = -1, pid = -1, i, ret;
	char *p, *s, *token[8];
	int token_cnt = 0;

	// 1. 複製並分割輸入字串
	strscpy(cmd, buf, sizeof(cmd));
	cmd[sizeof(cmd) - 1] = '\0';
	p = cmd;

	// 2. 分割字串（空白分隔）
	while (token_cnt < 8) {
		s = strsep(&p, " \t\n");
		if (s == NULL)
			break;
		if (*s == '\0')
			continue;
		token[token_cnt++] = s;
	}

	if (token_cnt == 3 && strcmp(token[1], "enable") == 0) {
		// check scenario
		sid = find_scenario_by_name(token[0]);
		if (sid >= 0) {
			ret = kstrtoint(token[2], 10, &val[0]);
			if (ret)
				return -EINVAL;
			scenario_table[sid].enable = !!val[0];
			return count;
		}
		// check policy
		pid = find_policy_by_name(token[0]);
		if (pid >= 0) {
			ret = kstrtoint(token[2], 10, &val[0]);
			if (ret)
				return -EINVAL;
			policy_table[pid].enable = !!val[0];
			return count;
		}
		return -EINVAL;
	} else if (token_cnt == 4 && strcmp(token[2], "enable") == 0) {
		// [scenario name] [policy name] enable [val]
		strscpy(scenario_name, token[0], sizeof(scenario_name));
		scenario_name[sizeof(scenario_name) - 1] = '\0';
		strscpy(policy_name, token[1], sizeof(policy_name));
		policy_name[sizeof(policy_name) - 1] = '\0';
		ret = kstrtoint(token[3], 10, &val[0]);
		if (ret)
			return -EINVAL;

		sid = find_scenario_by_name(scenario_name);
		pid = find_policy_by_name(policy_name);
		if (sid < 0 || pid < 0)
			return -EINVAL;
		scenario_table[sid].policy_enable[pid] = !!val[0];
		return count;
	} else if (token_cnt >= 4 && strcmp(token[2], "params") == 0) {
		// [scenario name] [policy name] params [val1] [val2] [val3]
		strscpy(scenario_name, token[0], sizeof(scenario_name));
		scenario_name[sizeof(scenario_name) - 1] = '\0';
		strscpy(policy_name, token[1], sizeof(policy_name));
		policy_name[sizeof(policy_name) - 1] = '\0';

		sid = find_scenario_by_name(scenario_name);
		pid = find_policy_by_name(policy_name);
		if (sid < 0 || pid < 0)
			return -EINVAL;

		int param_cnt = policy_table[pid].param_cnt;

		if (token_cnt - 3 != param_cnt || policy_table[pid].allow_params_update == false)
			return -EINVAL; // check the param_cnt

		for (i = 0; i < param_cnt; i++) {
			if (i >= MAX_POLICY_PARAM)
				break;
			ret = kstrtoint(token[3 + i], 10, &val[i]);
			if (ret)
				return -EINVAL;
			scenario_table[sid].policy_params[pid][i] = val[i];
		}
		if (pid == VGO_GPU_FREQ_MIN)
			dts_gpu_min_opp_val = scenario_table[sid].policy_params[pid][0];
		return count;
	} else // format does not match
		return -EINVAL;
}
static struct kobj_attribute param_attribute = __ATTR(params, 0664, param_show, param_store);

static void json_strip_whitespace(char *s)
{
	// Strip the useless characters from the string, e.g., \n, whitespace, ...
	char *r = s, *w = s;
	bool in_str = false;

	while (*r) {
		if (in_str) {
			if (*r == '\\' && *(r + 1)) {
				*w++ = *r++;
				*w++ = *r++;
				continue;
			}
			if (*r == '"')
				in_str = false;
			*w++ = *r++;
		} else {
			if (*r == '"') {
				in_str = true;
				*w++ = *r++;
			} else if (*r == ' ' || *r == '\t' || *r == '\n' || *r == '\r') {
				r++;
			} else {
				*w++ = *r++;
			}
		}
	}
	*w = '\0';
}

static int parse_one_json_object(char *obj)
{
	char scenario_name[32];
	int sid = -1, pid;
	unsigned int enable = 0;
	int param[MAX_POLICY_PARAM];
	char *p, *policy_ptr;

	// Parse scenario name
	p = strstr(obj, "\"scenario\"");
	if (p) {
		char *colon = strchr(p + 10, ':');

		if (!colon || sscanf(colon + 1, " \"%31[^\"]", scenario_name) != 1) {
			mtk_vgo_err("scenario parse failed: sscanf find nothing");
			return -EINVAL;
		}
	} else {
		mtk_vgo_err("scenario parse failed: strstr find nothing");
		return -EINVAL;
	}

	sid = find_scenario_by_name(scenario_name);
	if (sid < 0) {
		mtk_vgo_err("scenario not found: %s", scenario_name);
		return -EINVAL;
	}

	// Parse scenario enable
	p = strstr(obj, "\"enable\"");
	if (p) {
		char *colon = strchr(p + 8, ':');

		if (colon && sscanf(colon + 1, " %11u", &enable) == 1)
			scenario_table[sid].enable = !!enable;
	}

	// Parse policies
	policy_ptr = strstr(obj, "\"policies\"");
	if (!policy_ptr) {
		mtk_vgo_err("no policies section");
		return -EINVAL;
	}

	p = policy_ptr;
	while ((p = strstr(p, "\""))) {
		p++; // skip "
		char policy_name[32];

		if (sscanf(p, "%31[^\"]", policy_name) != 1)
			break;

		// find policy id
		pid = find_policy_by_name(policy_name);
		if (pid < 0) {
			p++;
			continue;
		}

		// Parse policy enable
		char *enable_ptr = strstr(p, "\"enable\"");
		unsigned int policy_enable = 0;

		if (enable_ptr) {
			char *colon = strchr(enable_ptr + 8, ':');

			if (colon && sscanf(colon + 1, " %11u", &policy_enable) == 1)
				scenario_table[sid].policy_enable[pid] = !!policy_enable;
		}

		// Parse policy param
		char *param_ptr = strstr(p, "\"param\"");

		if (param_ptr) {
			int n = 0;
			char *arr_ptr = strchr(param_ptr, '[');

			if (arr_ptr) {
				arr_ptr++;
				while (n < policy_table[pid].param_cnt) {
					char *comma = strchr(arr_ptr, ',');
					char *bracket = strchr(arr_ptr, ']');
					char *end;
					char saved;
					int ret;

					if (comma && (!bracket || comma < bracket))
						end = comma;
					else
						end = bracket;
					if (!end)
						break;

					saved = *end;
					*end = '\0';
					ret = kstrtoint(arr_ptr, 10, &param[n]);
					*end = saved;
					if (ret) {
						mtk_vgo_err("parse param[%d] failed: \"%s\" ret=%d",
							n, arr_ptr, ret);
						break;
					}
					scenario_table[sid].policy_params[pid][n] = param[n];
					n++;

					if (saved == ']')
						break;
					arr_ptr = end + 1;
				}
				if (n != policy_table[pid].param_cnt) {
					mtk_vgo_err("policy %s param cnt mismatch: got %d expected %d",
						policy_table[pid].name, n, policy_table[pid].param_cnt);
					return -EINVAL;
				}
			}
		}
		p++;
	}
	return 0;
}

static ssize_t json_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	char *json;

	json = kmalloc(count + 1, GFP_KERNEL);
	if (!json)
		return -ENOMEM;
	memcpy(json, buf, count);
	json[count] = '\0';
	json_strip_whitespace(json);

	if (json[0] == '{') {
		// Parse one json object
		if (parse_one_json_object(json) < 0) {
			kfree(json);
			return -EINVAL;
		}
	} else if (json[0] == '[') {
		// Parse json object array
		char *cur = json + 1;

		while (*cur && *cur != ']') {
			if (*cur != '{') {
				cur++;
				continue;
			}
			char *start = cur;
			int depth = 0;

			// Check the legality of array & split one json object from it
			while (*cur) {
				if (*cur == '{')
					depth++;
				else if (*cur == '}')
					depth--;
				cur++;
				if (depth == 0)
					break;
			}
			if (depth != 0) {
				mtk_vgo_err("json array: unmatched braces");
				kfree(json);
				return -EINVAL;
			}
			char saved = *cur;

			// Parse one json object
			*cur = '\0';
			int ret = parse_one_json_object(start);

			*cur = saved;
			if (ret < 0) {
				kfree(json);
				return -EINVAL;
			}
		}
	} else {
		mtk_vgo_err("invalid json (expected '{' or '[')");
		kfree(json);
		return -EINVAL;
	}
	kfree(json);
	return count;
}

static ssize_t json_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	int scenario, policy, i, len = 0;
	bool first_scenario = true;

	len += snprintf(buf + len, PAGE_SIZE - len, "[\n");
	for (scenario = 0; scenario < VGO_SCENARIO_COUNT; scenario++) {
		struct vgo_scenario *sp = &scenario_table[scenario];
		int last_policy_idx = -1;

		if (sp->name == NULL)
			continue;

		if (!first_scenario)
			len += snprintf(buf + len, PAGE_SIZE - len, ",\n");
		first_scenario = false;

		len += snprintf(buf + len, PAGE_SIZE - len, "  {\n");
		len += snprintf(buf + len, PAGE_SIZE - len, "    \"scenario\": \"%s\",\n", sp->name);
		len += snprintf(buf + len, PAGE_SIZE - len, "    \"enable\": %d,\n", sp->enable);
		len += snprintf(buf + len, PAGE_SIZE - len, "    \"policies\": {\n");

		/* find index of last active policy for comma logic */
		for (policy = 0; policy < VGO_POLICY_COUNT; policy++) {
			if (sp->policy_ids[policy] == VGO_POLICY_END)
				break;
			last_policy_idx = policy;
		}

		for (policy = 0; policy <= last_policy_idx; policy++) {
			int pid = sp->policy_ids[policy];

			if (pid < 0 || pid >= VGO_POLICY_COUNT)
				break;

			struct vgo_policy *vp = &policy_table[pid];

			len += snprintf(buf + len, PAGE_SIZE - len, "      \"%s\": { \"enable\": %d, \"param\": [",
						vp->name, sp->policy_enable[pid]);
			for (i = 0; i < vp->param_cnt; i++) {
				len += snprintf(buf + len, PAGE_SIZE - len, "%d", sp->policy_params[pid][i]);
				if (i < vp->param_cnt - 1)
					len += snprintf(buf + len, PAGE_SIZE - len, ", ");
			}
			len += snprintf(buf + len, PAGE_SIZE - len, "] }");
			if (policy < last_policy_idx)
				len += snprintf(buf + len, PAGE_SIZE - len, ",\n");
			else
				len += snprintf(buf + len, PAGE_SIZE - len, "\n");
		}
		len += snprintf(buf + len, PAGE_SIZE - len, "    }\n");
		len += snprintf(buf + len, PAGE_SIZE - len, "  }");
	}
	len += snprintf(buf + len, PAGE_SIZE - len, "\n]\n");
	return len;
}
static struct kobj_attribute json_attribute = __ATTR(json, 0664, json_show, json_store);

static ssize_t debug_log_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	return snprintf(buf, PAGE_SIZE, "%d\n", mtk_vgo_debug_log ? 1 : 0);
}

static ssize_t debug_log_store(struct kobject *kobj, struct kobj_attribute *attr,
				const char *buf, size_t count)
{
	int val, ret;

	ret = kstrtoint(buf, 10, &val);
	if (ret)
		return -EINVAL;

	mtk_vgo_debug_log = !!val;
	return count;
}
static struct kobj_attribute debug_log_attribute = __ATTR(debug_log, 0664, debug_log_show, debug_log_store);

// Margin control CPU usage threshold sysfs attribute (unified interface)
static ssize_t margin_ctrl_value_show(struct kobject *kobj,
					struct kobj_attribute *attr, char *buf)
{
	int len = 0;

	len += snprintf(buf + len, PAGE_SIZE - len, "cpul_usage_lower:        %d\n", margin_cpul_usage_lower);
	len += snprintf(buf + len, PAGE_SIZE - len, "cpul_usage_upper:        %d\n", margin_cpul_usage_upper);
	len += snprintf(buf + len, PAGE_SIZE - len, "cpul_max_usage_thres:    %d\n", margin_cpul_max_usage_thres);
	len += snprintf(buf + len, PAGE_SIZE - len, "cpul_usage_high:         %d\n", margin_cpul_usage_high);
	len += snprintf(buf + len, PAGE_SIZE - len, "cooling_off_remain_time: %d\n", margin_cooling_off_remain_time);

	return len;
}

static ssize_t margin_ctrl_value_store(struct kobject *kobj,
					struct kobj_attribute *attr,
					const char *buf, size_t count)
{
	char cmd[128];
	char *p, *s, *token[4];
	int token_cnt = 0;
	int val, ret;

	// Copy and split input string
	strscpy(cmd, buf, sizeof(cmd));
	cmd[sizeof(cmd) - 1] = '\0';
	p = cmd;

	// Tokenize by space/tab/newline
	while (token_cnt < 4) {
		s = strsep(&p, " \t\n");
		if (s == NULL)
			break;
		if (*s == '\0')
			continue;
		token[token_cnt++] = s;
	}

	// Expected format: <param_name> <value>
	if (token_cnt != 2) {
		mtk_vgo_err("Invalid format. Usage: <param_name> <value>");
		return -EINVAL;
	}

	// Parse value
	ret = kstrtoint(token[1], 10, &val);
	if (ret)
		return -EINVAL;

	// Update parameter based on name
	if (!strcmp(token[0], "cpul_usage_lower")) {
		// Validate: must be positive and less than upper/high thresholds
		if (val < 0 || val >= margin_cpul_usage_upper || val >= margin_cpul_usage_high) {
			mtk_vgo_err("Invalid cpul_usage_lower=%d (must be 0 <= val < upper=%d and val < high=%d)",
					val, margin_cpul_usage_upper, margin_cpul_usage_high);
			return -EINVAL;
		}
		margin_cpul_usage_lower = val;
		mtk_vgo_info("cpul_usage_lower updated to %d", val);
	} else if (!strcmp(token[0], "cpul_usage_upper")) {
		// Validate: must be > lower and < high
		if (val <= margin_cpul_usage_lower || val >= margin_cpul_usage_high) {
			mtk_vgo_err("Invalid cpul_usage_upper=%d (must be lower=%d < val < high=%d)",
					val, margin_cpul_usage_lower, margin_cpul_usage_high);
			return -EINVAL;
		}
		margin_cpul_usage_upper = val;
		mtk_vgo_info("cpul_usage_upper updated to %d", val);
	} else if (!strcmp(token[0], "cpul_max_usage_thres")) {
		// Validate: percentage should be 0-100 range
		if (val < 0 || val > 100) {
			mtk_vgo_err("Invalid cpul_max_usage_thres=%d (must be 0-100)", val);
			return -EINVAL;
		}
		margin_cpul_max_usage_thres = val;
		margin_hist.usage_threshold = val;
		mtk_vgo_info("cpul_max_usage_thres updated to %d", val);
	} else if (!strcmp(token[0], "cpul_usage_high")) {
		// Validate: must be > upper and > lower
		if (val <= margin_cpul_usage_upper || val <= margin_cpul_usage_lower) {
			mtk_vgo_err("Invalid cpul_usage_high=%d (must be > upper=%d and > lower=%d)",
					val, margin_cpul_usage_upper, margin_cpul_usage_lower);
			return -EINVAL;
		}
		margin_cpul_usage_high = val;
		mtk_vgo_info("cpul_usage_high updated to %d", val);
	} else if (!strcmp(token[0], "cooling_off_remain_time")) {
		if (val < 0) {
			mtk_vgo_err("Invalid cooling_off_remain_time=%d (must be > lower=0)", val);
			return -EINVAL;
		}
		margin_cooling_off_remain_time = val;
		mtk_vgo_info("cooling_off_remain_time updated to %d", val);
	} else {
		mtk_vgo_err("Unknown parameter: %s", token[0]);
		return -EINVAL;
	}

	return count;
}

static struct kobj_attribute margin_ctrl_value_attribute =
	__ATTR(margin_ctrl_value, 0664, margin_ctrl_value_show, margin_ctrl_value_store);

// Margin history sysfs attribute
static ssize_t margin_history_show(struct kobject *kobj,
					struct kobj_attribute *attr, char *buf)
{
	int len = 0;
	int i;
	unsigned long flags;

	len += snprintf(buf + len, PAGE_SIZE - len,
			"Margin History (enabled=%d, threshold=%d%%):\n",
			margin_hist.enabled, margin_hist.usage_threshold);
	len += snprintf(buf + len, PAGE_SIZE - len,
			"Exploration: low_load_streak=%d/%d (explore after %d * 500ms = %d sec)\n",
			margin_hist.consecutive_low_load_count,
			margin_hist.explore_threshold,
			margin_hist.explore_threshold,
			margin_hist.explore_threshold / 2);
	len += snprintf(buf + len, PAGE_SIZE - len,
			"Index  Margin  Samples  Max Total      Max  Valid\n");
	len += snprintf(buf + len, PAGE_SIZE - len,
			"-----  ------  -------  ---------  -------  -----\n");

	spin_lock_irqsave(&margin_hist.lock, flags);

	for (i = 0; i < MARGIN_HISTORY_ENTRIES; i++) {
		struct margin_usage_entry *entry = &margin_hist.entries[i];

		if (entry->valid) {
			len += snprintf(buf + len, PAGE_SIZE - len,
					"  %d    %4d      %3d       %3d       %3d     Yes\n",
					i, entry->margin_value, entry->sample_count,
					entry->max_total_usage, entry->max_usage);
		} else {
			len += snprintf(buf + len, PAGE_SIZE - len,
					"  %d    %4d      %3d       N/A       N/A      No\n",
					i, entry->margin_value, entry->sample_count);
		}
	}

	spin_unlock_irqrestore(&margin_hist.lock, flags);

	return len;
}

static ssize_t margin_history_store(struct kobject *kobj,
					struct kobj_attribute *attr,
					const char *buf, size_t count)
{
	char cmd[128];
	char *p, *s, *token[4];
	int token_cnt = 0;
	int val, ret, i;
	unsigned long flags;

	// Copy and split input string
	strscpy(cmd, buf, sizeof(cmd));
	cmd[sizeof(cmd) - 1] = '\0';
	p = cmd;

	// Tokenize by space/tab/newline
	while (token_cnt < 4) {
		s = strsep(&p, " \t\n");
		if (s == NULL)
			break;
		if (*s == '\0')
			continue;
		token[token_cnt++] = s;
	}

	// Need at least one token (command)
	if (token_cnt < 1) {
		mtk_vgo_err("Invalid format. Commands: enable <0|1>, threshold <value>, clear, explore_threshold <value>");
		return -EINVAL;
	}

	// Handle commands
	if (!strcmp(token[0], "enable")) {
		if (token_cnt != 2) {
			mtk_vgo_err("Usage: enable <0|1>");
			return -EINVAL;
		}
		ret = kstrtoint(token[1], 10, &val);
		if (ret || (val != 0 && val != 1)) {
			mtk_vgo_err("Invalid value. Use 0 (disable) or 1 (enable)");
			return -EINVAL;
		}
		margin_hist.enabled = (bool)val;
		mtk_vgo_info("Margin history %s", val ? "enabled" : "disabled");

	} else if (!strcmp(token[0], "threshold")) {
		if (token_cnt != 2) {
			mtk_vgo_err("Usage: threshold <value>");
			return -EINVAL;
		}
		ret = kstrtoint(token[1], 10, &val);
		if (ret || val < 0 || val > 100) {
			mtk_vgo_err("Invalid threshold. Must be 0-100");
			return -EINVAL;
		}
		margin_hist.usage_threshold = val;
		mtk_vgo_info("Margin history threshold updated to %d%%", val);

	} else if (!strcmp(token[0], "clear")) {
		spin_lock_irqsave(&margin_hist.lock, flags);
		for (i = 0; i < MARGIN_HISTORY_ENTRIES; i++) {
			margin_hist.entries[i].max_total_usage = 0;
			margin_hist.entries[i].max_usage = 0;
			margin_hist.entries[i].sample_count = 0;
			margin_hist.entries[i].valid = false;
		}
		spin_unlock_irqrestore(&margin_hist.lock, flags);
		mtk_vgo_info("Margin history cleared");

	} else if (!strcmp(token[0], "explore_threshold")) {
		if (token_cnt != 2) {
			mtk_vgo_err("Usage: explore_threshold <value>");
			return -EINVAL;
		}
		ret = kstrtoint(token[1], 10, &val);
		if (ret || val < 1 || val > 1000) {
			mtk_vgo_err("Invalid explore_threshold. Must be 1-1000");
			return -EINVAL;
		}
		margin_hist.explore_threshold = val;
		mtk_vgo_info("Margin history explore_threshold updated to %d", val);

	} else {
		mtk_vgo_err("Unknown command: %s", token[0]);
		return -EINVAL;
	}

	return count;
}

static struct kobj_attribute margin_history_attribute =
	__ATTR(margin_history, 0664, margin_history_show, margin_history_store);

int videogo_sysfs_init(void)
{
	int retval;

	vgo_kobj = kobject_create_and_add("vgo_policy", kernel_kobj);
	if (!vgo_kobj)
		return -ENOMEM;

	retval = sysfs_create_file(vgo_kobj, &param_attribute.attr);
	retval |= sysfs_create_file(vgo_kobj, &json_attribute.attr);
	retval |= sysfs_create_file(vgo_kobj, &debug_log_attribute.attr);
	retval |= sysfs_create_file(vgo_kobj, &margin_ctrl_value_attribute.attr);
	retval |= sysfs_create_file(vgo_kobj, &margin_history_attribute.attr);

	return retval;
}

void videogo_sysfs_exit(void)
{
	kobject_put(vgo_kobj);
}
