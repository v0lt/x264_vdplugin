/*****************************************************************************
 * common.h: misc common functions
 *****************************************************************************
 * Copyright (C) 2010-2017 x264vfw project
 *
 * Authors: Anton Mitrofanov <BugMaster@narod.ru>
 *
 * Copyright (C) 2026 v0lt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *****************************************************************************/

#ifndef X264VFW_COMMON_H
#define X264VFW_COMMON_H

#define _LARGEFILE_SOURCE 1
#define _FILE_OFFSET_BITS 64

#define WINVER 0x0600
#define _WIN32_WINNT 0x0600

#include "x264vfw_config.h"

#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>
#include <windows.h>
#include <wchar.h>

#include <algorithm>
#include <utility>
#include <string>
#include <vector>

#define X264_API_IMPORTS
#include <x264.h>

static_assert (X264_BIT_DEPTH == 0);     // 8 and 10 bit
static_assert (X264_CHROMA_FORMAT == 0); // all chroma formats

#ifdef HAVE_STDINT_H
#include <stdint.h>
#else
#include <inttypes.h>
#endif

#ifdef _MSC_VER
#define S_ISREG(x) (((x) & S_IFMT) == S_IFREG)
#else
#include <strings.h>
#endif

#if defined(__GNUC__) && (__GNUC__ > 4 || __GNUC__ == 4 && __GNUC_MINOR__>1)
#define attribute_align_arg __attribute__((force_align_arg_pointer))
#else
#define attribute_align_arg
#endif

#if X264VFW_DEBUG_OUTPUT
#define DPRINTF_BUF_SZ 2048
static inline void DPRINTF(const char *fmt, ...)
{
    va_list arg;
    char buf[DPRINTF_BUF_SZ];

    va_start(arg, fmt);
    memset(buf, 0, sizeof(buf));
    vsnprintf(buf, sizeof(buf) - 1, fmt, arg);
    va_end(arg);
    OutputDebugStringA(buf);
}
static inline void DVPRINTF(const char *fmt, va_list arg)
{
    char buf[DPRINTF_BUF_SZ];

    memset(buf, 0, sizeof(buf));
    vsnprintf(buf, sizeof(buf) - 1, fmt, arg);
    OutputDebugStringA(buf);
}
#else
static inline void DPRINTF(const char *fmt, ...) {}
static inline void DVPRINTF(const char *fmt, va_list arg) {}
#endif

#endif
