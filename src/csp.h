/*****************************************************************************
 * csp.h: colorspace conversion functions
 *****************************************************************************
 * Copyright (C) 2004-2017 x264vfw project
 *
 * Authors: Laurent Aimar <fenrir@via.ecp.fr>
 *          Anton Mitrofanov <BugMaster@narod.ru>
 *
 * Copyright (C) 2026 v0lt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *****************************************************************************/

#ifndef X264_CSP_H
#define X264_CSP_H

#include "common.h"

typedef int (*x264vfw_csp_t)( x264_image_t *, x264_image_t *, int i_width, int i_height );

typedef struct
{
    x264vfw_csp_t convert[X264_CSP_MAX];
} x264vfw_csp_function_t;

void x264vfw_csp_init( x264vfw_csp_function_t* pf, int i_x264_csp, int i_colmatrix, int b_fullrange );

typedef enum
{
    CSP_KEEP_I420,
    CSP_KEEP_I422,
    CSP_KEEP_I444,
    CSP_KEEP_RGB,
    CSP_KEEP_GRAY,
} csp_keep_enum;

#endif
