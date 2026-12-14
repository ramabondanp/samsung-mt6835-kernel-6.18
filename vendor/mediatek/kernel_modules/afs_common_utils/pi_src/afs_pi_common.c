// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2022 MediaTek Inc.
 */

#include <linux/tracepoint.h>
#include <linux/kthread.h>
#include <linux/completion.h>
#include <linux/ktime.h>
#include <linux/delay.h>
#include <linux/sched.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/mutex.h>
#include <linux/workqueue.h>
#include <trace/events/sched.h>
#include <linux/fs.h>
#include <linux/slab.h>
#include <linux/uaccess.h>
#include <linux/of.h>
#include <linux/string.h>
#include <linux/stdarg.h>
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/version.h>
#include <linux/string.h>
#include <apu_top.h>
#include <platform/mt6995_apupwr.h>

static struct kobject *afs_pi_kobject;

static struct hrtimer timer_pi;
static ktime_t kt_pi;
// void (*record_pi_end)(void);
// EXPORT_SYMBOL(record_pi_end);
void (*record_pi_stop_model_pppp)(int *rtn_val);
EXPORT_SYMBOL(record_pi_stop_model_pppp);
// static enum hrtimer_restart timer_pi_callback(struct hrtimer *timer)
// {
//     record_pi_end();
//     return HRTIMER_NORESTART;
// }
// void (*compare_pi)(char *buf, int *val);
// EXPORT_SYMBOL(compare_pi);
// void (*record_pi_count)(int *count);
// EXPORT_SYMBOL(record_pi_count);
// void (*pi_diff)(int idx, unsigned long *diff);
// EXPORT_SYMBOL(pi_diff);
// static ssize_t afs_pi_show_ori(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
// {
//   int idx;
//   compare_pi(buf, &idx);

//   if (idx < 0)
//     return sprintf(buf, "No record\n");
//   else {
//     int count = 0;
//     unsigned long diff = 0;
//     record_pi_count(&count);
//     pi_diff(0, &diff);
//     return sprintf(buf, "%d\n", idx);
//   }
// }
// void (*record_pi_model_info)(
//   int model_idx, 
//   unsigned long long *total_pppp_val, 
//   unsigned long long *total_tttt_val, 
//   unsigned long long *pppp_val, 
//   unsigned long long *tttt_val, 
//   unsigned long long *mmmm_val, 
//   int *meas_tttts, 
//   int *rtn_val);
// EXPORT_SYMBOL(record_pi_model_info);
void (*record_pi_get_model_length)(int *model_length);
EXPORT_SYMBOL(record_pi_get_model_length);
// void (*record_pi_compare_model_idx)(int *best_idx, int *rtn_val);
// EXPORT_SYMBOL(record_pi_compare_model_idx);
void (*record_pi_get_result)(int *best_idx, int *rtn_val);
EXPORT_SYMBOL(record_pi_get_result);
void (*record_pi_compare_thres)(int mode_idx, int *pi_flag, int *rtn_val);
EXPORT_SYMBOL(record_pi_compare_thres);
// void (*record_pi_get_status)(int model_idx, int type, int *status, int *rtn_val);
// EXPORT_SYMBOL(record_pi_get_status);
static int show_info = 2;
static int debug_info = -1;
static int off_info = 0;
static int pppp_error = 0;
static int buf_size = 1024;
static int switch_pi_flag = 0; // 0M1L2H -> 0ML1MM

static ssize_t afs_pi_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
  // if (buf == NULL)
  // {
  //   buf = (char *) kmalloc(sizeof(char) * buf_size, GFP_KERNEL);
  //   if (debug_info == 1)
  //   {
  //     pr_info("Perf cat cmd: Buffer is NULL, allocating new buffer, size: %d\n", buf_size);
  //   }
  // }
  // else
  // {
  //   buf_size = strlen(buf);
  //   if (debug_info == 1)
  //   {
  //     pr_info("Perf cat cmd: Buffer is not NULL, using existing buffer, size: %d\n", buf_size);
  //   }
  //   if (buf_size == 0)
  //   {
  //     buf_size = 1024;
  //     buf = (char *) kmalloc(sizeof(char) * buf_size, GFP_KERNEL);
  //     if (debug_info == 1)
  //     {
  //       pr_info("Perf cat cmd: Buffer size is 0, reallocating buffer, size: %d\n", buf_size);
  //     }
  //   }
  // }

  // pr_info("Perf cat cmd: Buffer size is %d\n", buf_size);
  
  if (show_info == 1)
  {
    int best_idx = -1, rtn_val = -1;
    // record_pi_compare_model_idx(&best_idx, &rtn_val);
    record_pi_get_result(&best_idx, &rtn_val);
    if (best_idx < 0 || rtn_val < 0)
    {
      best_idx = -1;
      // return sprintf(buf, "Perf Information error\n");
      // return sprintf(buf, "Perf Unable to get best model index.\n");
    }
    return snprintf(buf, buf_size, "%d\n", best_idx);
    // return snprintf(buf, sizeof(buf), "%d\n", best_idx);
    // return sprintf(buf, "Perf Best model index: %d\n", best_idx);
  }
  else if (show_info == 2)
  {
    return snprintf(buf, buf_size, "%d\n", pppp_error);
    // return snprintf(buf, sizeof(buf), "%d\n", pppp_error);
  }
  else if (show_info == 3)
  {
    return snprintf(buf, buf_size, "%d\n", switch_pi_flag);
  }
  return snprintf(buf, buf_size, "None\n");
  // return snprintf(buf, sizeof(buf), "None\n");
}
void (*record_pi_start)(const char *buf, int val);
EXPORT_SYMBOL(record_pi_start);
// static ssize_t afs_pi_store_ori(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
// {
//   int val, aa, bb;
//   bb = kstrtoint(buf, 10, &aa);
//   hrtimer_start(&timer_pi, kt_pi, HRTIMER_MODE_REL);
//   return count;
// }
void (*record_pi_init_model_records)(int input_model_length, int *rtn_val);
EXPORT_SYMBOL(record_pi_init_model_records);
// void (*record_pi_clear_model_records)(int input_model_length, int *rtn_val);
// EXPORT_SYMBOL(record_pi_clear_model_records);
void (*record_pi_init_model_info_v2)(
  int model_idx, 
  char *mmmm_msg, 
  int mmmm_msg_len, 
  char *infer_tttt_msg, 
  int infer_tttt_msg_len, 
  int meas_tttts, 
  int *rtn_val);
EXPORT_SYMBOL(record_pi_init_model_info_v2);
void (*record_pi_start_model_pppp)(int model_idx, int *rtn_val);
EXPORT_SYMBOL(record_pi_start_model_pppp);
void (*record_pi_set_model_pppp)(int model_idx, int *meas_tttts, int *rtn_val);
EXPORT_SYMBOL(record_pi_set_model_pppp);

static void enter_hjosh_block(int model_idx, int type, int *rtn_val)
{
  *rtn_val = -1;
  int get_lock = 0, release_lock = 0;

  if (npu_are_sram_data_perm_ctl(1))
	{
      get_lock = -1;
      pr_info("Perf sema block: failed to access\n");
      for (int i = 0; i < 100; i++)
      {
          usleep_range(20, 50);
          if (npu_are_sram_data_perm_ctl(1))
          {
            pr_info("Perf sema block: failed to access\n");
            get_lock = -1;
          }
          else
          {
            get_lock = 0;
            break;
          }
      }
      if  (get_lock < 0)
      {
        pppp_error = -85321;
        *rtn_val = -2;
        return;
      }   
  }
  
  pr_info("Perf sema block: succeeded to access\n");

  int pi_fail = 0;

  if (type == 0)
  {
    record_pi_start_model_pppp(model_idx, rtn_val);
    if (*rtn_val < 0)
    {
      pi_fail = 1;
    }
  }
  else if (type == 1)
  {
    record_pi_stop_model_pppp(rtn_val);
    if (*rtn_val < 0)
    {
      pi_fail = 1;
    }
  }

  if (npu_are_sram_data_perm_ctl(2))
  {
      release_lock = -1;
      pr_info("Perf sema block: failed to release\n");
      pppp_error = -85321;
      if (pi_fail == 0)
      {
        *rtn_val = -3;
      }
      return;
  }

  pr_info("Perf sema block: succeeded to release\n");

  if (pi_fail == 1)
  {
    pppp_error = -12358;
  }
  else
  {
    pppp_error = 0;
    *rtn_val = 0;
  }
  return;
}

static enum hrtimer_restart timer_pi_callback(struct hrtimer *timer)
{
    int rtn_val = -1;
    enter_hjosh_block(-1, 1, &rtn_val);
    // record_pi_stop_model_pppp(&rtn_val);
    return HRTIMER_NORESTART;
}

static ssize_t afs_pi_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{

  char *buf_str = kstrdup(buf, GFP_KERNEL);
  char *ptr_to_buf_str = buf_str;
  char *token = NULL;
  char *delimiters = ":";
  // int i = 0;
  // while ((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) 
  // {
  //   pr_info("Perf record Token %d = %s \n", i, token);
  //   i++;
  // }

  char *flag = strsep(&ptr_to_buf_str, delimiters);
  if (flag == NULL)
  {
    pppp_error = -12358;
    pr_info("Perf cmd: Invalid input format\n");
    pr_info("Perf cmd fail\n");
  }
  else if (strcmp(flag, "init") == 0) 
  {
    int token_val = -1, rtn_val = -1;
    if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) && ((rtn_val = kstrtoint(token, 10, &token_val)) == 0))
    {
      int func_rtn_val = -1;
      int model_length = 0;
      model_length = token_val;
      record_pi_init_model_records(model_length, &func_rtn_val);
      if (func_rtn_val < 0)
      {
        if (debug_info == 1)
        {
          pr_info("Perf init cmd: #dlas exceeds maximum\n");
        }
        pppp_error = -12358;
        pr_info("Perf init cmd fail\n");
      }
      else
      {
        if (debug_info == 1)
        {
          pr_info("Perf init cmd: #dlas = %d\n", model_length);
        }
        pppp_error = 0;
        pr_info("Perf init cmd succeed\n");
      }
    }
    else
    {
      if (debug_info == 1)
      {
        pr_info("Perf init cmd: Invalid input format\n");
      }
      pppp_error = -12358;
      pr_info("Perf init cmd fail\n");
    }
  }
  else if (strcmp(flag, "pgo") == 0)
  {
    int token_val = -1, rtn_val = -1;
    int action = -1;

    if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) && ((rtn_val = kstrtoint(token, 10, &token_val)) == 0))
    {
      action = token_val;
    }

    if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) || (action < 0))
    {
      if (debug_info == 1)
      {
        pr_info("Perf pgo cmd: Invalid input format\n");
      }
      pppp_error = -12358;
      pr_info("Perf pgo cmd fail\n");
    }
    else
    {
      if (action == 1)
      {
        npu_are_sram_data_perm_ctl(NDM_CTL_SWITCH_MDLA_PI_CFG | 0x2); // PIML as default for pgo
        if (debug_info == 1)
        {
          pr_info("Perf pgo cmd succeed to start\n");
        }
        pppp_error = 0;
        pr_info("Perf pgo cmd succeed\n");
      }
      else if (action == 0)
      {
        npu_are_sram_data_perm_ctl(NDM_CTL_SWITCH_MDLA_PI_CFG); // PIH as default for phone
        if (debug_info == 1)
        {
          pr_info("Perf pgo cmd succeed to end\n");
        }
        pppp_error = 0;
        pr_info("Perf pgo cmd succeed\n");
      }
      else
      {
        if (debug_info == 1)
        {
          pr_info("Perf pgo cmd: Invalid input format\n");
        }
        pppp_error = -12358;
        pr_info("Perf pgo cmd fail\n");
      }
    } 
  }
  else if (strcmp(flag, "info") == 0) 
  {
    int token_val = -1, rtn_val = -1;
    int arr[4], i = 0, length = 4;
    char *mmmm_msg = NULL, *infer_tttt_msg = NULL;

    while ((i < length) && ((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) && ((rtn_val = kstrtoint(token, 10, &token_val)) == 0))
    {
      arr[i] = token_val;
      // if (debug_info == 1)
      // {
      //   pr_info("Perf info cmd: token %d = %d\n", i, token_val);
      // }
      i++;
    }
    
    if (i == length)
    {
      if ((token = strsep(&ptr_to_buf_str, delimiters)) != NULL)
      {
        mmmm_msg = kstrdup(token, GFP_KERNEL);
        // if (debug_info == 1)
        // {
        //   pr_info("Perf info cmd: msg = %s\n", mmmm_msg);
        // }
      }
      if ((token = strsep(&ptr_to_buf_str, delimiters)) != NULL)
      {
        infer_tttt_msg = kstrdup(token, GFP_KERNEL);
        // if (debug_info == 1)
        // {
        //   pr_info("Perf info cmd: msg = %s\n", infer_tttt_msg);
        // }
      }
    }

    if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) || i < length || mmmm_msg == NULL || infer_tttt_msg == NULL)
    {
      if (debug_info == 1)
      {
        pr_info("Perf info cmd: Invalid input format\n");
      }
      pppp_error = -12358;
      pr_info("Perf info cmd fail\n");
    }
    else
    {
      int model_idx = -1, meas_tttts = -1, mmmm_msg_len = -1, infer_tttt_msg_len = -1;
      model_idx = arr[0];
      meas_tttts = arr[1];
      mmmm_msg_len = arr[2];
      infer_tttt_msg_len = arr[3];

      int num_models = 0;
      record_pi_get_model_length(&num_models);
      if (debug_info == 1)
      {
        pr_info("Perf info cmd: init #dlas = %d\n", num_models);
      }
      
      int func_rtn_val = -1;
      record_pi_init_model_info_v2(model_idx, mmmm_msg, mmmm_msg_len, infer_tttt_msg, infer_tttt_msg_len, meas_tttts, &func_rtn_val);
      if (func_rtn_val < 0)
      {
        if (func_rtn_val == -1)
        {
          if (debug_info == 1)
          {
            pr_info("Perf info cmd: init fail (index out of range)\n");
          }
        }
        else if (func_rtn_val == -2)
        {
          if (debug_info == 1)
          {
            pr_info("Perf info cmd: init fail (input msg error)\n");
          }
        }
        else if (func_rtn_val == -3)
        {
          if (debug_info == 1)
          {
            pr_info("Perf info cmd: init fail (input msg error)\n");
          }
        }
        else if (func_rtn_val == -4)
        {
          if (debug_info == 1)
          {
            pr_info("Perf info cmd: init fail (invalid msg)\n");
          }
        }
        else if (func_rtn_val == -5)
        {
          if (debug_info == 1)
          {
            pr_info("Perf info cmd: init fail (clear fail)\n");
          }
        }
        else if (func_rtn_val == -6)
        {
          if (debug_info == 1)
          {
            pr_info("Perf info cmd: init fail (input msg error)\n");
          }
        }
        pppp_error = -12358;
        pr_info("Perf info cmd fail\n");
      }
      else
      {
        // if (debug_info == 1)
        // {
        //   pr_info("Perf info cmd: for dla%d, mmmm_val = %llu uW, infer_tttt = %llu us, meas_tttts = %d\n", model_idx, mmmm_val, infer_tttt, meas_tttts);
        // }
        pppp_error = 0;
        pr_info("Perf info cmd succeed\n");
      }
      kfree(mmmm_msg);
      mmmm_msg = NULL;
      kfree(infer_tttt_msg);
      infer_tttt_msg = NULL;
    }
  }
  else if (strcmp(flag, "show") == 0)
  {
    int token_val = -1, rtn_val = -1;
    if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) && ((rtn_val = kstrtoint(token, 10, &token_val)) == 0))
    {
      show_info = token_val;
      if (debug_info == 1)
      {
        pr_info("Perf show cmd: show_info = %d\n", show_info);
      }
      pppp_error = 0;
      pr_info("Perf show cmd succeed\n");
    }
    else
    {
      if (debug_info == 1)
      {
        pr_info("Perf show cmd: Invalid input format\n");
      }
      pppp_error = -12358;
      pr_info("Perf show cmd fail\n");
    }
  }
  else if (strcmp(flag, "debug") == 0)
  {
    int token_val = -1, rtn_val = -1;
    if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) && ((rtn_val = kstrtoint(token, 10, &token_val)) == 0))
    {
      debug_info = token_val;
      if (debug_info == 1)
      {
        pr_info("Perf debug cmd: debug_info = %d\n", debug_info);
      }
      pppp_error = 0;
      pr_info("Perf debug cmd succeed\n");
    }
    else
    {
      if (debug_info == 1)
      {
        pr_info("Perf debug cmd: Invalid input format\n");
      }
      pppp_error = -12358;
      pr_info("Perf debug cmd fail\n");
    }
  }
  else if (strcmp(flag, "off") == 0)
  {
    int token_val = -1, rtn_val = -1;
    if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) && ((rtn_val = kstrtoint(token, 10, &token_val)) == 0))
    {
      off_info = token_val;
      if (off_info == 1)
      {
        npu_are_sram_data_perm_ctl(NDM_CTL_SET_ODPM_MODE);
        if (debug_info == 1)
        {
          pr_info("Perf off cmd: off_info = %d\n", off_info);
        }
      }
      pppp_error = 0;
      pr_info("Perf off cmd succeed\n");
    }
    else
    {
      if (debug_info == 1)
      {
        pr_info("Perf off cmd: Invalid input format\n");
      }
      pppp_error = -12358;
      pr_info("Perf off cmd fail\n");
    }
  }
  else if (strcmp(flag, "switch") == 0)
  {
    int token_val = -1, rtn_val = -1;
    if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) && ((rtn_val = kstrtoint(token, 10, &token_val)) == 0))
    {
      int model_idx = -1;
      model_idx = token_val;
      // 0M1L2H -> 0ML1MM
      if (switch_pi_flag <= 0) // PIML as default for pgo
      {
        npu_are_sram_data_perm_ctl(NDM_CTL_SWITCH_MDLA_PI_CFG | 0x2);
        switch_pi_flag = 0;
      }
      else if (switch_pi_flag == 1)  // PIMM
      {
        npu_are_sram_data_perm_ctl(NDM_CTL_SWITCH_MDLA_PI_CFG | 0x1);
      }
      // else if (switch_pi_flag == 2) // PIH
      // {
      //   npu_are_sram_data_perm_ctl(NDM_CTL_SWITCH_MDLA_PI_CFG);
      // }
      if (debug_info == 1)
      {
        pr_info("Perf switch cmd: dla%d, switch_info = %d\n", model_idx, switch_pi_flag);
      }
      switch_pi_flag *= -1;
      pppp_error = 0;
      pr_info("Perf switch cmd succeed\n");
    }
    else
    {
      if (debug_info == 1)
      {
        pr_info("Perf switch cmd: Invalid input format\n");
      }
      pppp_error = -12358;
      pr_info("Perf switch cmd fail\n");
    }
  }
  else if (strcmp(flag, "start") == 0)
  {
    int token_val = -1, rtn_val = -1;
    int model_idx = -1, meas_tttts = 0;

    if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL) && ((rtn_val = kstrtoint(token, 10, &token_val)) == 0))
    {
      model_idx = token_val;
      if (((token = strsep(&ptr_to_buf_str, delimiters)) != NULL))
      {
        if (debug_info == 1)
        {
          pr_info("Perf start cmd: Invalid input format\n");
        }
        pppp_error = -12358;
        pr_info("Perf start cmd fail\n");
      }
      else
      {
        int func_rtn_val = -1;
        record_pi_set_model_pppp(model_idx, &meas_tttts, &func_rtn_val);
        if (func_rtn_val < 0)
        {
          if (func_rtn_val == -1)
          {
            if (debug_info == 1)
            {
              pr_info("Perf start cmd: dla%d fail (index out of range)\n", model_idx);
            }
          }
          else if (func_rtn_val == -2)
          {
            if (debug_info == 1)
            {
              pr_info("Perf start cmd: dla%d fail (clear fail)\n", model_idx); 
            }
          }
          pppp_error = -12358;
          pr_info("Perf start cmd fail\n");
        }
        else
        {
          // start measuring
          int fail_flag = -1;

          for (int i = 0; i < meas_tttts; i++)
          {
            enter_hjosh_block(model_idx, 0, &func_rtn_val);
            
            if (func_rtn_val < 0)
            {
              fail_flag = 1;
              if (debug_info == 1)
              {
                if (func_rtn_val == -1)
                {
                  pr_info("Perf start cmd: dla%d fail (unknown error)\n", model_idx);
                }
                else if (func_rtn_val == -2)
                {
                  pr_info("Perf start cmd: dla%d fail to access\n", model_idx);
                }
                else if (func_rtn_val == -3)
                {
                  pr_info("Perf start cmd: dla%d fail to release\n", model_idx); 
                }
              }
              pppp_error = -12358;
              pr_info("Perf start cmd: dla%d at %d-th pppp fail to stop\n", model_idx, i);
              break;
            }
            else
            {
              msleep(1000);
              enter_hjosh_block(model_idx, 1, &func_rtn_val);
              
              if (func_rtn_val < 0)
              {
                fail_flag = 1;
                if (debug_info == 1)
                {
                  if (func_rtn_val == -1)
                  {
                    pr_info("Perf start cmd: dla%d fail (unknown error)\n", model_idx);
                  }
                  else if (func_rtn_val == -2)
                  {
                    pr_info("Perf start cmd: dla%d fail to access\n", model_idx);
                  }
                  else if (func_rtn_val == -3)
                  {
                    pr_info("Perf start cmd: dla%d fail to release\n", model_idx); 
                  }
                }
                pppp_error = -12358;
                pr_info("Perf start cmd: dla%d at %d-th pppp fail to stop\n", model_idx, i);
                break;
              }

              pppp_error = 0;
              pr_info("Perf start cmd: dla%d at %d-th pppp complete\n", model_idx, i);
            }
          }
          if (fail_flag > 0)
          {
            pppp_error = -12358;
            pr_info("Perf start cmd: dla%d fail\n", model_idx);
            pr_info("Perf start cmd fail\n");
          }
          else
          {
            if (switch_pi_flag > -1)
            {
              record_pi_compare_thres(model_idx, &switch_pi_flag, &func_rtn_val);
            }
            if (func_rtn_val < 0)
            {
              pppp_error = -12358;
              pr_info("Perf start cmd: dla%d fail to compare\n", model_idx);
              pr_info("Perf start cmd fail\n");
            }
            else
            {
              pppp_error = 0;
              pr_info("Perf start cmd: dla%d succeed\n", model_idx);
              pr_info("Perf start cmd succeed\n");
            }
          }
        }
      }
    }
    else
    {
      pppp_error = -12358;
      pr_info("Perf start cmd: Invalid input format\n");
      pr_info("Perf start cmd fail\n");
    }
  }
  else
  {
    pppp_error = -12358;
    pr_info("Perf input cmd: Invalid input format\n");
    pr_info("Perf input cmd fail\n");
  }

  ptr_to_buf_str = NULL;
  flag = NULL;
  token = NULL;
  kfree(buf_str);
  buf_str = NULL;
  // pr_info("Perf cmd count: %lu\n", count);
  return count;
}
static struct kobj_attribute afs_pi_attribute =
    __ATTR(afs_pi, 0600, afs_pi_show, afs_pi_store);

static int __init afs_pi_init(void) {
  int error = 0;

  afs_pi_kobject =
      kobject_create_and_add("afs_pi", kernel_kobj);
  if (!afs_pi_kobject)
    return -ENOMEM;

  error = sysfs_create_file(afs_pi_kobject, // for pi_exp
                            &afs_pi_attribute.attr);

#if (KERNEL_VERSION(6, 15, 0) > LINUX_VERSION_CODE)
  hrtimer_init(&timer_pi, CLOCK_MONOTONIC, HRTIMER_MODE_REL); // for pi_exp
  timer_pi.function = timer_pi_callback; // for pi_exp
#else
  hrtimer_setup(&timer_pi, timer_pi_callback, CLOCK_MONOTONIC, HRTIMER_MODE_REL); // for pi_exp
#endif
  kt_pi = ktime_set(1, 0); // for pi_exp

  return error;
}

static void __exit afs_pi_exit(void) {
  kobject_put(afs_pi_kobject);
}

module_init(afs_pi_init);
module_exit(afs_pi_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("MediaTek jank Detection");
MODULE_AUTHOR("MediaTek Inc.");
