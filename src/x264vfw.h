/*****************************************************************************
 * x264vfw.h: x264vfw main header
 *****************************************************************************
 * Copyright (C) 2003-2017 x264vfw project
 *
 * Authors: Justin Clay
 *          Laurent Aimar <fenrir@via.ecp.fr>
 *          Anton Mitrofanov <BugMaster@narod.ru>
 *
 * Copyright (C) 2026 v0lt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *****************************************************************************/

#ifndef X264VFW_X264VFW_H
#define X264VFW_X264VFW_H

#include "common.h"
#include <vfw.h>

#include "csp.h"
#include "x264cli.h"
#include "output/output.h"
#include "resource.h"
#include "vd2/plugin/vdplugin.h"
#include "vd2/plugin/vdinputdriver.h"

/* Name */
#define X264VFW_NAME_L L"x264"
#define X264VFW_DESC_L L"x264 - H.264/MPEG-4 AVC codec"

#define X264_DLL_NAME "libx264-" MAKE_STR(X264_BUILD) ".dll"

/* Codec FourCC */
#define FOURCC_X264 mmioFOURCC('X','2','6','4')

/* YUV 4:2:0 planar */
#define FOURCC_I420 mmioFOURCC('I','4','2','0')
#define FOURCC_IYUV mmioFOURCC('I','Y','U','V')
#define FOURCC_YV12 mmioFOURCC('Y','V','1','2')
/* YUV 4:2:2 planar */
#define FOURCC_YV16 mmioFOURCC('Y','V','1','6')
/* YUV 4:4:4 planar */
#define FOURCC_YV24 mmioFOURCC('Y','V','2','4')
/* YUV 4:2:0, with one Y plane and one packed U+V */
#define FOURCC_NV12 mmioFOURCC('N','V','1','2')
/* YUV 4:2:2 packed */
#define FOURCC_YUYV mmioFOURCC('Y','U','Y','V')
#define FOURCC_YUY2 mmioFOURCC('Y','U','Y','2')
#define FOURCC_UYVY mmioFOURCC('U','Y','V','Y')
#define FOURCC_HDYC mmioFOURCC('H','D','Y','C')

#define X264VFW_WEBSITE "http://sourceforge.net/projects/vdfiltermod/"

#define X264VFW_FORMAT_VERSION 4

/* Limits */
#define MAX_QUANT   51
#define MAX_BITRATE 999999

#define MAX_STATS_PATH   (MAX_PATH - 5) /* -5 because x264 adds ".temp" for the temp file */
#define MAX_CMDLINE      4096

/* Log level */
/* Use only with direct access to the CONFIG.i_log_level */
/* Otherwise use X264_LOG_* values */
#define X264VFW_LOG_NONE    0
#define X264VFW_LOG_ERROR   1
#define X264VFW_LOG_WARNING 2
#define X264VFW_LOG_INFO    3
#define X264VFW_LOG_DEBUG   4

/* Types */
typedef struct
{
    const char * const name;
    const char * const value;
} named_str_t;

typedef struct
{
    const char * const name;
    const DWORD value;
} named_fourcc_t;

typedef struct
{
    const char * const name;
    const int value;
} named_int_t;

/* CONFIG: VFW config */
typedef struct
{
    int i_format_version;
    /* Basic */
    int i_preset;
    int i_tuning;
    int i_profile;
    int i_level;
    int i_colorspace;
    int b_bitdepth10;
    int b_fastdecode;
    int b_zerolatency;
    /* Rate control */
    int i_encoding_type;
    int i_qp;
    int i_rf_constant;  /* 1pass VBR, nominal QP */
    int i_passbitrate;
    int i_pass;
    int b_fast1pass;    /* Turns off some flags during 1st pass */
    int b_createstats;  /* Creates the statsfile in single pass mode */
    int b_updatestats;  /* Updates the statsfile during 2nd pass */
    wchar_t stats[MAX_PATH];
    /* Output */
    int i_output_mode;
    int i_fourcc;
#if X264VFW_USE_VIRTUALDUB_HACK
    int b_vd_hack;
#else
    int reserved_b_vd_hack;
#endif
    wchar_t output_file[MAX_PATH];
    /* Sample Aspect Ratio */
    int i_sar_width;
    int i_sar_height;
    /* Debug */
    int i_log_level;
    int b_psnr;
    int b_ssim;
    int b_no_asm;
    int reserved_b_disable_decoder; // not used
    /* Extra command line */
    wchar_t extra_cmdline[MAX_CMDLINE];
} CONFIG;

typedef struct
{
    CONFIG config;
    HWND hMainDlg;
    HWND hHelpDlg;
    int b_dlg_updated;
    int b_save;
} CONFIG_DATA;

typedef struct {
    uint8_t *data[4];
    int linesize[4];
} VFWPicture;

/* CODEC: VFW codec instance */
typedef struct
{
    /* x264 handle */
    x264_t *h;

    /* Configuration GUI params */
    CONFIG config;

    /* Internal codec params */
    int b_encoder_error;
#if X264VFW_USE_BUGGY_APPS_HACK
    BITMAPINFOHEADER *prev_lpbiOutput;
    DWORD prev_output_biSizeImage;
    int b_check_size;
#endif
#if X264VFW_USE_VIRTUALDUB_HACK
    int b_use_vd_hack;
    DWORD save_fourcc;
#endif
    int b_no_output;
    int b_fast1pass;
    int b_user_ref;
    int i_frame_remain;
    int b_warn_frame_loss;
    int b_flush_delayed;
    int keyint;
    int i_colormatrix;
    int b_fullrange;

    /* Preset/Tuning/Profile */
    const char *preset;
    const char *tune;
    const char *profile;

    /* ICM_COMPRESS_FRAMES_INFO params */
    int i_frame_total;
    uint32_t i_fps_num;
    uint32_t i_fps_den;

    /* Colorspace conversion */
    x264vfw_csp_function_t csp;
    x264_picture_t conv_pic;

    /* Log console */
    HWND hCons;
    int b_visible;

    /* CLI output */
    int b_cli_output;
    const char *cli_output_file;
    const char *cli_output_muxer;
    cli_output_t cli_output;
    cli_output_opt_t cli_output_opt;
    hnd_t cli_hout;

    /* muxing */
    int b_global_header;
    int extradata_size;
    int sei_size;
    char* extradata;
    char* sei_data;
} CODEC;

/* Compress functions */
LRESULT x264vfw_compress_get_format(CODEC *, BITMAPINFO *, BITMAPINFO *, VDXPixmapLayout* layout=0);
LRESULT x264vfw_compress_get_size(CODEC *, BITMAPINFO *, BITMAPINFO *);
LRESULT x264vfw_compress_query(CODEC *, BITMAPINFO *, BITMAPINFO *, VDXPixmapLayout* layout=0);
LRESULT x264vfw_compress_begin(CODEC *, BITMAPINFO *, BITMAPINFO *, VDXPixmapLayout* layout=0);
LRESULT x264vfw_compress(CODEC *, ICCOMPRESS *, VDXPictureCompress* pc=0);
LRESULT x264vfw_compress_end(CODEC *);
LRESULT x264vfw_compress_frames_info(CODEC *, ICCOMPRESSFRAMES *);
void x264vfw_default_compress_frames_info(CODEC *);
LRESULT x264vfw_stream_control(CODEC *codec, VDXStreamControl *sc);
LRESULT x264vfw_get_stream_info(CODEC *codec, VDXStreamInfo *si);

/* Log functions */
void x264vfw_log_create(CODEC *codec);
void x264vfw_log_destroy(CODEC *codec);
void x264vfw_log(CODEC *codec, int i_level, const char *psz_fmt, ...);

/* Config functions */
void x264vfw_config_defaults(CONFIG *config);
void x264vfw_config_reg_load(CONFIG *config);
void x264vfw_config_reg_save(CONFIG *config);

/* Dialog callbacks */
INT_PTR CALLBACK x264vfw_callback_main(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
INT_PTR CALLBACK x264vfw_callback_about(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
INT_PTR CALLBACK x264vfw_callback_log(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
INT_PTR CALLBACK x264vfw_callback_help(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);

/* DLL instance */
extern HINSTANCE x264vfw_hInst;
/* DLL critical section */
extern CRITICAL_SECTION x264vfw_CS;

#endif
