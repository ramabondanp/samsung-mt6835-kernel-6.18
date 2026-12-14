/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2015-2019, MICROTRUST Incorporated
 * All Rights Reserved.
 *
 */

#ifndef TEEI_FP_H
#define TEEI_FP_H

#define fp_buffer_size 2048

#define ARGS_BLOCK_SIZE 1024

int send_fp_command(void *buffer, unsigned long size);
#endif
