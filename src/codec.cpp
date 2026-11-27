/*****************************************************************************
 * codec.c: main encoding/decoding functions
 *****************************************************************************
 * Copyright (C) 2003-2017 x264vfw project
 *
 * Copyright (C) 2026 v0lt
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 *****************************************************************************/

#include "x264vfw.h"

#include <assert.h>

#include "codec.h"
#include "compat/getopt.h"

typedef enum
{
    RANGE_AUTO = -1,
    RANGE_TV,
    RANGE_PC
} range_enum;

#ifdef _WIN32
/* Functions for dealing with Unicode on Windows. */
FILE *x264vfw_fopen(const char *filename, const char *mode)
{
    wchar_t filename_utf16[MAX_PATH];
    wchar_t mode_utf16[16];
    if (utf8_to_utf16(filename, filename_utf16) && utf8_to_utf16(mode, mode_utf16)) {
        FILE* stream;
        errno_t err = _wfopen_s(&stream, filename_utf16, mode_utf16);
        if (err == 0) {
            return stream;
        }
    }
    return NULL;
}

int x264vfw_rename(const char *oldname, const char *newname)
{
    wchar_t oldname_utf16[MAX_PATH];
    wchar_t newname_utf16[MAX_PATH];
    if (utf8_to_utf16(oldname, oldname_utf16) && utf8_to_utf16(newname, newname_utf16))
    {
        /* POSIX says that rename() removes the destination, but Win32 doesn't. */
        _wunlink(newname_utf16);
        return _wrename(oldname_utf16, newname_utf16);
    }
    return -1;
}

int x264vfw_stat(const char *path, x264vfw_struct_stat *buf)
{
    wchar_t path_utf16[MAX_PATH];
    if (utf8_to_utf16(path, path_utf16))
        return _wstati64(path_utf16, buf);
    return -1;
}

int x264vfw_is_pipe(const char *path)
{
    wchar_t path_utf16[MAX_PATH];
    if (utf8_to_utf16(path, path_utf16))
        return WaitNamedPipeW(path_utf16, 0);
    return 0;
}
#endif

/* Return a valid x264 colorspace or X264_CSP_NONE if it is not supported */
static int get_csp(BITMAPINFOHEADER *hdr)
{
    switch (hdr->biCompression)
    {
    case FOURCC_I420:
    case FOURCC_IYUV:
        return X264_CSP_I420;

    case FOURCC_YV12:
        return X264_CSP_YV12;

    case FOURCC_YV16:
        return X264_CSP_YV16;

    case FOURCC_YV24:
        return X264_CSP_YV24;

    case FOURCC_NV12:
        return X264_CSP_NV12;

    case FOURCC_YUYV:
    case FOURCC_YUY2:
        return X264_CSP_YUYV;

    case FOURCC_UYVY:
    case FOURCC_HDYC:
        return X264_CSP_UYVY;

    case BI_RGB:
    {
        const int i_vflip = hdr->biHeight < 0 ? 0 : X264_CSP_VFLIP;
        if (hdr->biBitCount == 24) {
            return X264_CSP_BGR | i_vflip;
        }
        if (hdr->biBitCount == 32) {
            return X264_CSP_BGRA | i_vflip;
        }
        return X264_CSP_NONE;
    }

    default:
        return X264_CSP_NONE;
    }
}

static int get_csp(const VDXPixmapLayout* layout)
{
  switch (layout->format)
  {
    case nsVDXPixmap::kPixFormat_YUV420_Planar:
          return X264_CSP_YV12;

    case nsVDXPixmap::kPixFormat_YUV422_Planar:
          return X264_CSP_YV16;

    case nsVDXPixmap::kPixFormat_YUV444_Planar:
          return X264_CSP_YV24;

    case nsVDXPixmap::kPixFormat_XRGB8888:
      {
          int i_vflip = layout->pitch < 0 ? X264_CSP_VFLIP : 0;
          return X264_CSP_BGRA | i_vflip;
      }

    case nsVDXPixmap::kPixFormat_YUV420_Planar16:
          return X264_CSP_YV12 | X264_CSP_HIGH_DEPTH;

    case nsVDXPixmap::kPixFormat_YUV422_Planar16:
          return X264_CSP_YV16 | X264_CSP_HIGH_DEPTH;

    case nsVDXPixmap::kPixFormat_YUV444_Planar16:
          return X264_CSP_YV24 | X264_CSP_HIGH_DEPTH;

    case nsVDXPixmap::kPixFormat_XRGB64:
      {
          int i_vflip = layout->pitch < 0 ? X264_CSP_VFLIP : 0;
          return X264_CSP_BGRA | i_vflip | X264_CSP_HIGH_DEPTH;
      }

    case nsVDXPixmap::kPixFormat_Y8:
          return X264_CSP_I400;

    case nsVDXPixmap::kPixFormat_Y16:
          return X264_CSP_I400 | X264_CSP_HIGH_DEPTH;

      default:
          return X264_CSP_NONE;
  }
}

static int get_allowed_csp(CODEC *codec, BITMAPINFOHEADER *hdr, const VDXPixmapLayout* layout=0)
{
    int i_csp_keep = codec->config.i_colorspace;
    int i_csp = layout ? get_csp(layout) : get_csp(hdr);
    switch (i_csp & X264_CSP_MASK)
    {
        case X264_CSP_I420:
        case X264_CSP_YV12:
            return (i_csp_keep == CSP_KEEP_I420) ? i_csp : X264_CSP_NONE;

        //case X264_CSP_I422:
        case X264_CSP_YV16:
            return (i_csp_keep == CSP_KEEP_I422) ? i_csp : X264_CSP_NONE;

        //case X264_CSP_I444:
        case X264_CSP_YV24:
            return (i_csp_keep == CSP_KEEP_I444) ? i_csp : X264_CSP_NONE;

        case X264_CSP_NV12:
            return (i_csp_keep == CSP_KEEP_I420) ? i_csp : X264_CSP_NONE;

        case X264_CSP_YUYV:
        case X264_CSP_UYVY:
            return (i_csp_keep == CSP_KEEP_I422) ? i_csp : X264_CSP_NONE;

        case X264_CSP_BGR:
        case X264_CSP_BGRA:
            return (i_csp_keep == CSP_KEEP_RGB) ? i_csp : X264_CSP_NONE;

        case X264_CSP_I400:
            return (i_csp_keep == CSP_KEEP_GRAY) ? i_csp : X264_CSP_NONE;

        default:
            return X264_CSP_NONE;
    }
}

static int choose_output_csp(int i_csp, int b_keep_input_csp)
{
    i_csp &= X264_CSP_MASK;
    switch (i_csp)
    {
        case X264_CSP_I420:
        case X264_CSP_YV12:
            return X264_CSP_I420;

        //case X264_CSP_I422:
        case X264_CSP_YV16:
            return b_keep_input_csp ? X264_CSP_I422 : X264_CSP_I420;

        //case X264_CSP_I444:
        case X264_CSP_YV24:
            return b_keep_input_csp ? X264_CSP_I444 : X264_CSP_I420;

        case X264_CSP_NV12:
            return X264_CSP_NV12;

        case X264_CSP_YUYV:
        case X264_CSP_UYVY:
            return b_keep_input_csp ? X264_CSP_I422 : X264_CSP_I420;

        case X264_CSP_BGR:
            return b_keep_input_csp ? X264_CSP_BGR : X264_CSP_I420;

        case X264_CSP_BGRA:
            return b_keep_input_csp ? X264_CSP_BGRA : X264_CSP_I420;

        case X264_CSP_I400:
            return X264_CSP_I400;

        default:
            return X264_CSP_I420;
    }
}

static int get_output_csp(int i_csp)
{
    const int hd_flag = (i_csp & X264_CSP_HIGH_DEPTH);
    i_csp &= X264_CSP_MASK;
    switch (i_csp)
    {
        case X264_CSP_I420:
        case X264_CSP_YV12:
            return X264_CSP_I420 | hd_flag;

        case X264_CSP_YV16:
            return  X264_CSP_I422 | hd_flag;

        case X264_CSP_YV24:
            return X264_CSP_I444 | hd_flag;

        case X264_CSP_BGRA:
            return X264_CSP_BGRA | hd_flag;

        case X264_CSP_I400:
            return X264_CSP_I400 | hd_flag;

        default:
            return 0;
    }
}

static int x264vfw_img_fill(x264_image_t *img, uint8_t *ptr, int i_csp, int width, int height, const VDXPixmapLayout* layout=0)
{
    const int BPP = (i_csp & X264_CSP_HIGH_DEPTH) ? 2 : 1;

    i_csp &= X264_CSP_MASK;
    switch (i_csp)
    {
        case X264_CSP_I420:
        case X264_CSP_YV12:
            height = (height + 1) & ~1;
            width = (width + 1) & ~1;
            img->i_plane     = 3;
            img->i_stride[0] = width * BPP;
            img->i_stride[1] =
            img->i_stride[2] = width / 2 * BPP;
            img->plane[0]    = ptr;
            img->plane[1]    = img->plane[0] + img->i_stride[0] * height;
            img->plane[2]    = img->plane[1] + img->i_stride[1] * height / 2;
            break;

        //case X264_CSP_I422:
        case X264_CSP_YV16:
            width = (width + 1) & ~1;
            img->i_plane     = 3;
            img->i_stride[0] = width * BPP;
            img->i_stride[1] =
            img->i_stride[2] = width / 2 * BPP;
            img->plane[0]    = ptr;
            img->plane[1]    = img->plane[0] + img->i_stride[0] * height;
            img->plane[2]    = img->plane[1] + img->i_stride[1] * height;
            break;

        //case X264_CSP_I444:
        case X264_CSP_YV24:
            img->i_plane     = 3;
            img->i_stride[0] =
            img->i_stride[1] =
            img->i_stride[2] = width * BPP;
            img->plane[0]    = ptr;
            img->plane[1]    = img->plane[0] + img->i_stride[0] * height;
            img->plane[2]    = img->plane[1] + img->i_stride[1] * height;
            break;

        case X264_CSP_NV12:
            height = (height + 1) & ~1;
            width = (width + 1) & ~1;
            img->i_plane     = 2;
            img->i_stride[0] =
            img->i_stride[1] = width;
            img->plane[0]    = ptr;
            img->plane[1]    = img->plane[0] + img->i_stride[0] * height;
            break;

        case X264_CSP_YUYV:
        case X264_CSP_UYVY:
            width = (width + 1) & ~1;
            img->i_plane     = 1;
            img->i_stride[0] = 2 * width;
            img->plane[0]    = ptr;
            break;

        case X264_CSP_BGR:
            img->i_plane     = 1;
            img->i_stride[0] = ((3 * width + 3) & ~3) * BPP;
            img->plane[0]    = ptr;
            break;

        case X264_CSP_BGRA:
            img->i_plane     = 1;
            img->i_stride[0] = 4 * width * BPP;
            img->plane[0]    = ptr;
            break;

        case X264_CSP_I400:
            img->i_plane     = 1;
            img->i_stride[0] = width * BPP;
            img->plane[0]    = ptr;
            break;

        default:
            return -1;
    }

    if (layout) {
        img->i_stride[0] = (int)layout->pitch;
        img->i_stride[1] = (int)layout->pitch2;
        img->i_stride[2] = (int)layout->pitch3;
        img->plane[0] = ptr + layout->data;
        img->plane[1] = ptr + layout->data2;
        img->plane[2] = ptr + layout->data3;
        switch (i_csp)
        {
            case X264_CSP_YV12:
            case X264_CSP_YV16:
            case X264_CSP_YV24:
              std::swap(img->i_stride[1], img->i_stride[2]);
              std::swap(img->plane[1], img->plane[2]);
              break;
        }
    }

    return 0;
}

static int supported_fourcc(DWORD fourcc)
{
    for (size_t i = 0; i < std::size(x264vfw_fourcc_table); i++) {
        if (fourcc == x264vfw_fourcc_table[i].value) {
            return TRUE;
        }
    }
    return FALSE;
}

/* Return the output format of the compressed data */
LRESULT x264vfw_compress_get_format(CODEC *codec, BITMAPINFO *lpbiInput, BITMAPINFO *lpbiOutput, VDXPixmapLayout* layout)
{
    BITMAPINFOHEADER *outhdr = &lpbiOutput->bmiHeader;
    CONFIG           *config = &codec->config;
    int              iWidth;
    int              iHeight;

    int extra_size = 0;
    if (codec->b_global_header && codec->h) {
      extra_size = (codec->extradata_size+1) & ~1;
    }

    if (!lpbiOutput)
        return sizeof(BITMAPINFOHEADER)+extra_size;

    if (layout) {
      if (get_csp(layout) == X264_CSP_NONE)
          return ICERR_BADFORMAT;
      iWidth  = layout->w;
      iHeight = layout->h;
    } else {
      BITMAPINFOHEADER *inhdr = &lpbiInput->bmiHeader;
      if (get_csp(inhdr) == X264_CSP_NONE)
          return ICERR_BADFORMAT;
      iWidth  = inhdr->biWidth;
      iHeight = abs(inhdr->biHeight);
    }

    if (iWidth <= 0 || iHeight <= 0)
        return ICERR_BADFORMAT;
    /* We need x2 width/height */
    if (iWidth % 2 || iHeight % 2)
        return ICERR_BADFORMAT;

    memset(outhdr, 0, sizeof(BITMAPINFOHEADER));
    outhdr->biSize        = sizeof(BITMAPINFOHEADER);
    outhdr->biWidth       = iWidth;
    outhdr->biHeight      = iHeight;
    outhdr->biPlanes      = 1;
    outhdr->biBitCount    = 24;
    /*outhdr->biCompression = config->i_fourcc >= 0 && config->i_fourcc < COUNT_FOURCC
                            ? x264vfw_fourcc_table[config->i_fourcc].value
                            : x264vfw_fourcc_table[0].value;*/
    outhdr->biCompression = x264vfw_fourcc_table[0].value;
    outhdr->biSizeImage   = (DWORD)x264vfw_compress_get_size(codec, lpbiInput, lpbiOutput);

    if (extra_size) {
      uint8* p = ((uint8*)outhdr)+sizeof(BITMAPINFOHEADER);
      memset(p,0,extra_size);
      memcpy(p,codec->extradata,codec->extradata_size);
    }

    return ICERR_OK;
}

/* Return the maximum number of bytes a single compressed frame can occupy */
LRESULT x264vfw_compress_get_size(CODEC *codec, BITMAPINFO *lpbiInput, BITMAPINFO *lpbiOutput)
{
    const int BPP = (codec && codec->config.b_bitdepth10 == 1) ? 2 : 1;
    return ((lpbiOutput->bmiHeader.biWidth + 15) & ~15) * ((lpbiOutput->bmiHeader.biHeight + 31) & ~31) * 3 * BPP + 4096;
}

/* Test if the driver can compress a specific input format to a specific output format */
LRESULT x264vfw_compress_query(CODEC *codec, BITMAPINFO *lpbiInput, BITMAPINFO *lpbiOutput, VDXPixmapLayout* layout)
{
    BITMAPINFOHEADER *outhdr = &lpbiOutput->bmiHeader;
    int              iWidth;
    int              iHeight;

    if (layout) {
      if (get_allowed_csp(codec, 0, layout) == X264_CSP_NONE)
          return ICERR_BADFORMAT;
      iWidth  = layout->w;
      iHeight = layout->h;
    } else {
      BITMAPINFOHEADER *inhdr = &lpbiInput->bmiHeader;
      if (get_allowed_csp(codec, inhdr) == X264_CSP_NONE)
          return ICERR_BADFORMAT;
      iWidth  = inhdr->biWidth;
      iHeight = abs(inhdr->biHeight);
    }

    if (iWidth <= 0 || iHeight <= 0)
        return ICERR_BADFORMAT;
    /* We need x2 width/height */
    if (iWidth % 2 || iHeight % 2)
        return ICERR_BADFORMAT;

    if (!lpbiOutput)
        return ICERR_OK;

    if (iWidth != outhdr->biWidth || iHeight != outhdr->biHeight)
        return ICERR_BADFORMAT;

    if (!supported_fourcc(outhdr->biCompression))
        return ICERR_BADFORMAT;

    return ICERR_OK;
}

CODEC* g_codec;
VDLogProc g_logProc;

/* Log functions */
void x264vfw_log_create(CODEC *codec)
{
    x264vfw_log_destroy(codec);
    if(g_logProc) return;
    if (codec->config.i_log_level > X264VFW_LOG_NONE)
        codec->hCons = CreateDialogW(x264vfw_hInst, MAKEINTRESOURCEW(IDD_LOG), GetDesktopWindow(), x264vfw_callback_log);
    if(codec->hCons) g_codec = codec;
}

void x264vfw_log_destroy(CODEC *codec)
{
    if (codec->hCons)
    {
        DestroyWindow(codec->hCons);
        codec->hCons = NULL;
    }
    codec->b_visible = FALSE;
    g_codec = 0;
}

static void x264vfw_log_internal(CODEC *codec, const char *name, int i_level, const char *psz_fmt, va_list arg)
{
    char msg[2048];
    wchar_t utf16_msg[2048];
    const char *s_level;

    switch (i_level)
    {
        case X264_LOG_ERROR:
            s_level = "error";
            break;

        case X264_LOG_WARNING:
            s_level = "warning";
            break;

        case X264_LOG_INFO:
            s_level = g_logProc ? 0:"info";
            break;

        case X264_LOG_DEBUG:
            s_level = "debug";
            break;

        default:
            s_level = g_logProc ? 0:"unknown";
            break;
    }
    memset(msg, 0, sizeof(msg));
    if (s_level)
        snprintf(msg, sizeof(msg) - 1, "%s [%s]: ", name, s_level);
    else
        snprintf(msg, sizeof(msg) - 1, "%s: ", name);
    vsnprintf(msg + strlen(msg), sizeof(msg) - strlen(msg) - 1, psz_fmt, arg);

    /* convert UTF-8 to wide chars */
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, msg, -1, utf16_msg, sizeof(utf16_msg)) &&
        !MultiByteToWideChar(CP_ACP, 0, msg, -1, utf16_msg, sizeof(utf16_msg)))
    {
#if X264VFW_DEBUG_OUTPUT
        OutputDebugStringA("x264vfw [error]: log msg to unicode conversion failed\n");
        OutputDebugStringA(msg);
#endif
        return;
    }

#if X264VFW_DEBUG_OUTPUT
    OutputDebugStringW(utf16_msg);
#endif

    if(g_logProc){
        /* Strip final linefeeds (required) */
        int idx = (int)wcslen(utf16_msg) - 1;
        while (idx >= 0 && (utf16_msg[idx] == L'\n' || utf16_msg[idx] == L'\r'))
            utf16_msg[idx--] = 0;
        int type = VD_LOG_INFO;
        if(i_level==X264_LOG_WARNING) type = VD_LOG_WARNING;
        if(i_level==X264_LOG_ERROR) type = VD_LOG_ERROR;
        g_logProc(type,utf16_msg);
    }

    if (codec && codec->hCons)
    {
        int  idx;
        HWND h_console;
        HDC  hdc;

        /* Strip final linefeeds (required) */
        idx = (int)wcslen(utf16_msg) - 1;
        while (idx >= 0 && (utf16_msg[idx] == L'\n' || utf16_msg[idx] == L'\r'))
            utf16_msg[idx--] = 0;

        if (!codec->b_visible)
        {
            ShowWindow(codec->hCons, SW_SHOWNORMAL);
            codec->b_visible = TRUE;
        }
        h_console = GetDlgItem(codec->hCons, IDC_LOG_CONSOLE);
        idx = (int)SendMessageW(h_console, LB_ADDSTRING, 0, (LPARAM)utf16_msg);

        /* Make sure that the last added item is visible (autoscroll) */
        if (idx >= 0)
            SendMessage(h_console, LB_SETTOPINDEX, (WPARAM)idx, 0);

        hdc = GetDC(h_console);
        if (hdc)
        {
            HFONT hfntDefault;
            SIZE  sz;

            if (wcslen(utf16_msg) < std::size(utf16_msg) - 1) {
                wcscat_s(utf16_msg, L"X"); /* Otherwise item may be clipped */
            }
            hfntDefault = (HFONT)SelectObject(hdc, (HFONT)SendMessage(h_console, WM_GETFONT, 0, 0));
            GetTextExtentPoint32W(hdc, utf16_msg, (int)wcslen(utf16_msg), &sz);
            if (sz.cx > SendMessage(h_console, LB_GETHORIZONTALEXTENT, 0, 0))
                SendMessage(h_console, LB_SETHORIZONTALEXTENT, (WPARAM)sz.cx, 0);
            SelectObject(hdc, hfntDefault);
            ReleaseDC(h_console, hdc);
        }
    }
}

void x264vfw_cli_log(void *p_private, const char *name, int i_level, const char *psz_fmt, ...)
{
    CODEC *codec = (CODEC*)p_private;
    va_list arg;
    va_start(arg, psz_fmt);
    if (codec && (i_level <= codec->config.i_log_level - 1))
    {
        if (!codec->hCons)
            x264vfw_log_create(codec);
        x264vfw_log_internal(codec, name, i_level, psz_fmt, arg);
    }
    else
        x264vfw_log_internal(NULL, name, i_level, psz_fmt, arg);
    va_end(arg);
}

void x264vfw_log(CODEC *codec, int i_level, const char *psz_fmt, ...)
{
    va_list arg;
    va_start(arg, psz_fmt);
    if (codec && (i_level <= codec->config.i_log_level - 1))
    {
        if (!codec->hCons)
            x264vfw_log_create(codec);
        x264vfw_log_internal(codec, "x264", i_level, psz_fmt, arg);
    }
    else
        x264vfw_log_internal(NULL, "x264", i_level, psz_fmt, arg);
    va_end(arg);
}

static void x264vfw_log_callback(void *p_private, int i_level, const char *psz_fmt, va_list arg)
{
    x264vfw_log_internal((CODEC*)p_private, "x264", i_level, psz_fmt, arg);
}

extern void x264_log_default( void *p_unused, int i_level, const char *psz_fmt, va_list arg )
{
    x264vfw_log_internal(g_codec, "x264", i_level, psz_fmt, arg);
}

typedef enum
{
    OPT_FRAMES = 256,
    OPT_SEEK,
    OPT_QPFILE,
    OPT_THREAD_INPUT,
    OPT_QUIET,
    OPT_NOPROGRESS,
    OPT_LONGHELP,
    OPT_PROFILE,
    OPT_PRESET,
    OPT_TUNE,
    OPT_FASTFIRSTPASS,
    OPT_SLOWFIRSTPASS,
    OPT_FULLHELP,
    OPT_FPS,
    OPT_MUXER,
    OPT_DEMUXER,
    OPT_INDEX,
    OPT_INTERLACED,
    OPT_TCFILE_IN,
    OPT_TCFILE_OUT,
    OPT_TIMEBASE,
    OPT_PULLDOWN,
    OPT_LOG_LEVEL,
    OPT_DTS_COMPRESSION,
    OPT_OUTPUT_CSP,
    OPT_RANGE,
#if X264VFW_USE_VIRTUALDUB_HACK
    OPT_VD_HACK,
#endif
    OPT_NO_OUTPUT
} OptionsOPT;

static char short_options[] = "8A:B:b:f:hI:i:m:o:p:q:r:t:Vvw";
static struct option long_options[] =
{
    { "help",              no_argument,       NULL, 'h'                 },
    { "longhelp",          no_argument,       NULL, OPT_LONGHELP        },
    { "fullhelp",          no_argument,       NULL, OPT_FULLHELP        },
    { "version",           no_argument,       NULL, 'V'                 },
    { "profile",           required_argument, NULL, OPT_PROFILE         },
    { "preset",            required_argument, NULL, OPT_PRESET          },
    { "tune",              required_argument, NULL, OPT_TUNE            },
    { "fast-firstpass",    no_argument,       NULL, OPT_FASTFIRSTPASS   },
    { "slow-firstpass",    no_argument,       NULL, OPT_SLOWFIRSTPASS   },
    { "bitrate",           required_argument, NULL, 'B'                 },
    { "bframes",           required_argument, NULL, 'b'                 },
    { "b-adapt",           required_argument, NULL, 0                   },
    { "no-b-adapt",        no_argument,       NULL, 0                   },
    { "b-bias",            required_argument, NULL, 0                   },
    { "b-pyramid",         required_argument, NULL, 0                   },
    { "open-gop",          no_argument,       NULL, 0                   },
    { "bluray-compat",     no_argument,       NULL, 0                   },
    { "avcintra-class",    required_argument, NULL, 0                   },
    { "min-keyint",        required_argument, NULL, 'i'                 },
    { "keyint",            required_argument, NULL, 'I'                 },
    { "intra-refresh",     no_argument,       NULL, 0                   },
    { "scenecut",          required_argument, NULL, 0                   },
    { "no-scenecut",       no_argument,       NULL, 0                   },
    { "nf",                no_argument,       NULL, 0                   },
    { "no-deblock",        no_argument,       NULL, 0                   },
    { "filter",            required_argument, NULL, 0                   },
    { "deblock",           required_argument, NULL, 'f'                 },
    { "interlaced",        no_argument,       NULL, 0                   },
    { "no-interlaced",     no_argument,       NULL, 0                   },
    { "tff",               no_argument,       NULL, 0                   },
    { "bff",               no_argument,       NULL, 0                   },
    { "constrained-intra", no_argument,       NULL, 0                   },
    { "cabac",             no_argument,       NULL, 0                   },
    { "no-cabac",          no_argument,       NULL, 0                   },
    { "qp",                required_argument, NULL, 'q'                 },
    { "qpmin",             required_argument, NULL, 0                   },
    { "qpmax",             required_argument, NULL, 0                   },
    { "qpstep",            required_argument, NULL, 0                   },
    { "crf",               required_argument, NULL, 0                   },
    { "rc-lookahead",      required_argument, NULL, 0                   },
    { "ref",               required_argument, NULL, 'r'                 },
    { "asm",               required_argument, NULL, 0                   },
    { "no-asm",            no_argument,       NULL, 0                   },
    { "sar",               required_argument, NULL, 0                   },
    { "fps",               required_argument, NULL, 0                   },
    { "frames",            required_argument, NULL, OPT_FRAMES          },
    { "seek",              required_argument, NULL, OPT_SEEK            },
    { "output",            required_argument, NULL, 'o'                 },
    { "muxer",             required_argument, NULL, OPT_MUXER           },
    { "demuxer",           required_argument, NULL, OPT_DEMUXER         },
    { "stdout",            required_argument, NULL, OPT_MUXER           },
    { "stdin",             required_argument, NULL, OPT_DEMUXER         },
    { "index",             required_argument, NULL, OPT_INDEX           },
    { "analyse",           required_argument, NULL, 0                   },
    { "partitions",        required_argument, NULL, 'A'                 },
    { "direct",            required_argument, NULL, 0                   },
    { "weightb",           no_argument,       NULL, 'w'                 },
    { "no-weightb",        no_argument,       NULL, 0                   },
    { "weightp",           required_argument, NULL, 0                   },
    { "me",                required_argument, NULL, 0                   },
    { "merange",           required_argument, NULL, 0                   },
    { "mvrange",           required_argument, NULL, 0                   },
    { "mvrange-thread",    required_argument, NULL, 0                   },
    { "subme",             required_argument, NULL, 'm'                 },
    { "psy-rd",            required_argument, NULL, 0                   },
    { "psy",               no_argument,       NULL, 0                   },
    { "no-psy",            no_argument,       NULL, 0                   },
    { "mixed-refs",        no_argument,       NULL, 0                   },
    { "no-mixed-refs",     no_argument,       NULL, 0                   },
    { "chroma-me",         no_argument,       NULL, 0                   },
    { "no-chroma-me",      no_argument,       NULL, 0                   },
    { "8x8dct",            no_argument,       NULL, '8'                 },
    { "no-8x8dct",         no_argument,       NULL, 0                   },
    { "trellis",           required_argument, NULL, 't'                 },
    { "fast-pskip",        no_argument,       NULL, 0                   },
    { "no-fast-pskip",     no_argument,       NULL, 0                   },
    { "dct-decimate",      no_argument,       NULL, 0                   },
    { "no-dct-decimate",   no_argument,       NULL, 0                   },
    { "aq-strength",       required_argument, NULL, 0                   },
    { "aq-mode",           required_argument, NULL, 0                   },
    { "deadzone-inter",    required_argument, NULL, 0                   },
    { "deadzone-intra",    required_argument, NULL, 0                   },
    { "level",             required_argument, NULL, 0                   },
    { "ratetol",           required_argument, NULL, 0                   },
    { "vbv-maxrate",       required_argument, NULL, 0                   },
    { "vbv-bufsize",       required_argument, NULL, 0                   },
    { "vbv-init",          required_argument, NULL, 0                   },
    { "crf-max",           required_argument, NULL, 0                   },
    { "ipratio",           required_argument, NULL, 0                   },
    { "pbratio",           required_argument, NULL, 0                   },
    { "chroma-qp-offset",  required_argument, NULL, 0                   },
    { "pass",              required_argument, NULL, 'p'                 },
    { "stats",             required_argument, NULL, 0                   },
    { "qcomp",             required_argument, NULL, 0                   },
    { "mbtree",            no_argument,       NULL, 0                   },
    { "no-mbtree",         no_argument,       NULL, 0                   },
    { "qblur",             required_argument, NULL, 0                   },
    { "cplxblur",          required_argument, NULL, 0                   },
    { "zones",             required_argument, NULL, 0                   },
    { "qpfile",            required_argument, NULL, OPT_QPFILE          },
    { "threads",           required_argument, NULL, 0                   },
    { "lookahead-threads", required_argument, NULL, 0                   },
    { "sliced-threads",    no_argument,       NULL, 0                   },
    { "no-sliced-threads", no_argument,       NULL, 0                   },
    { "slice-max-size",    required_argument, NULL, 0                   },
    { "slice-max-mbs",     required_argument, NULL, 0                   },
    { "slice-min-mbs",     required_argument, NULL, 0                   },
    { "slices",            required_argument, NULL, 0                   },
    { "slices-max",        required_argument, NULL, 0                   },
    { "thread-input",      no_argument,       NULL, OPT_THREAD_INPUT    },
    { "sync-lookahead",    required_argument, NULL, 0                   },
    { "deterministic",     no_argument,       NULL, 0                   },
    { "non-deterministic", no_argument,       NULL, 0                   },
    { "cpu-independent",   no_argument,       NULL, 0                   },
    { "psnr",              no_argument,       NULL, 0                   },
    { "no-psnr",           no_argument,       NULL, 0                   },
    { "ssim",              no_argument,       NULL, 0                   },
    { "no-ssim",           no_argument,       NULL, 0                   },
    { "quiet",             no_argument,       NULL, OPT_QUIET           },
    { "verbose",           no_argument,       NULL, 'v'                 },
    { "log-level",         required_argument, NULL, OPT_LOG_LEVEL       },
    { "progress",          no_argument,       NULL, OPT_NOPROGRESS      },
    { "no-progress",       no_argument,       NULL, OPT_NOPROGRESS      },
    { "dump-yuv",          required_argument, NULL, 0                   },
    { "sps-id",            required_argument, NULL, 0                   },
    { "aud",               no_argument,       NULL, 0                   },
    { "no-aud",            no_argument,       NULL, 0                   },
    { "nr",                required_argument, NULL, 0                   },
    { "cqm",               required_argument, NULL, 0                   },
    { "cqmfile",           required_argument, NULL, 0                   },
    { "cqm4",              required_argument, NULL, 0                   },
    { "cqm4i",             required_argument, NULL, 0                   },
    { "cqm4iy",            required_argument, NULL, 0                   },
    { "cqm4ic",            required_argument, NULL, 0                   },
    { "cqm4p",             required_argument, NULL, 0                   },
    { "cqm4py",            required_argument, NULL, 0                   },
    { "cqm4pc",            required_argument, NULL, 0                   },
    { "cqm8",              required_argument, NULL, 0                   },
    { "cqm8i",             required_argument, NULL, 0                   },
    { "cqm8p",             required_argument, NULL, 0                   },
    { "overscan",          required_argument, NULL, 0                   },
    { "videoformat",       required_argument, NULL, 0                   },
    { "range",             required_argument, NULL, OPT_RANGE           },
    { "colorprim",         required_argument, NULL, 0                   },
    { "transfer",          required_argument, NULL, 0                   },
    { "colormatrix",       required_argument, NULL, 0                   },
    { "chromaloc",         required_argument, NULL, 0                   },
    { "force-cfr",         no_argument,       NULL, 0                   },
    { "tcfile-in",         required_argument, NULL, OPT_TCFILE_IN       },
    { "tcfile-out",        required_argument, NULL, OPT_TCFILE_OUT      },
    { "timebase",          required_argument, NULL, OPT_TIMEBASE        },
    { "pic-struct",        no_argument,       NULL, 0                   },
    { "crop-rect",         required_argument, NULL, 0                   },
    { "nal-hrd",           required_argument, NULL, 0                   },
    { "pulldown",          required_argument, NULL, OPT_PULLDOWN        },
    { "fake-interlaced",   no_argument,       NULL, 0                   },
    { "frame-packing",     required_argument, NULL, 0                   },
    { "dts-compress",      no_argument,       NULL, OPT_DTS_COMPRESSION },
    { "output-csp",        required_argument, NULL, OPT_OUTPUT_CSP      },
    { "stitchable",        no_argument,       NULL, 0                   },
    { "filler",            no_argument,       NULL, 0                   },
#if X264VFW_USE_VIRTUALDUB_HACK
    { "vd-hack",           no_argument,       NULL, OPT_VD_HACK         },
#endif
    { "no-output",         no_argument,       NULL, OPT_NO_OUTPUT       },
    { NULL,                0,                 NULL, 0                   }
};

#define MAX_ARG_NUM (MAX_CMDLINE / 2 + 1)

/* Split command line (for quote in parameter it must be tripled) */
static int split_cmdline(const char *cmdline, char **argv, char *arg_mem)
{
    int  argc = 1;
    int  s = 0;
    char *p;
    const char *q;

    memset(argv, 0, sizeof(char *) * MAX_ARG_NUM);
    argv[0] = (char*)"x264vfw";
    p = arg_mem;
    q = cmdline;
    while (*q != 0)
    {
        switch (s)
        {
            case 0:
                switch (*q)
                {
                    case '\t':
                    case '\r':
                    case '\n':
                    case ' ':
                        break;

                    case '"':
                        s = 2;
                        argv[argc] = p;
                        argc++;
                        break;

                    default:
                        s = 1;
                        argv[argc] = p;
                        argc++;
                        *p = *q;
                        p++;
                        break;
                }
                break;

            case 1:
                switch (*q)
                {
                    case '\t':
                    case '\r':
                    case '\n':
                    case ' ':
                        s = 0;
                        *p = 0;
                        p++;
                        break;

                    case '"':
                        s = 2;
                        break;

                    default:
                        *p = *q;
                        p++;
                        break;
                }
                break;

            case 2:
                switch (*q)
                {
                    case '"':
                        s = 3;
                        break;

                    default:
                        *p = *q;
                        p++;
                        break;
                }
                break;

            case 3:
                switch (*q)
                {
                    case '\t':
                    case '\r':
                    case '\n':
                    case ' ':
                        s = 0;
                        *p = 0;
                        p++;
                        break;

                    default:
                        s = 1;
                        *p = *q;
                        p++;
                        break;
                }
                break;

            default:
                assert(0);
                break;
        }
        q++;
    }
    *p = 0;
    return argc;
}

static int select_output(const char *muxer, const char *filename, x264_param_t *param, CODEC *codec)
{
    const char *ext = get_filename_extension(filename);

    if (!strcmp(filename, "-"))
        return 0;

    if (_stricmp(muxer, "auto"))
        ext = muxer;

    if (!_stricmp(ext, "mp4"))
    {
        codec->cli_output = mp4_output;
        param->b_annexb = 0;
        param->b_repeat_headers = 0;
        if (param->i_nal_hrd == X264_NAL_HRD_CBR)
        {
            x264vfw_log(codec, X264_LOG_WARNING, "cbr nal-hrd is not compatible with mp4\n");
            param->i_nal_hrd = X264_NAL_HRD_VBR;
        }
    }
    else if (!_stricmp(ext, "mkv"))
    {
        codec->cli_output = mkv_output;
        param->b_annexb = 0;
        param->b_repeat_headers = 0;
    }
    else if (!_stricmp(ext, "flv"))
    {
        codec->cli_output = flv_output;
        param->b_annexb = 0;
        param->b_repeat_headers = 0;
    }
    else if (!_stricmp(ext, "avi"))
    {
        x264vfw_log(codec, X264_LOG_ERROR, "not compiled with AVI output support\n");
        return -1;
    }
    else
        codec->cli_output = raw_output;
    codec->b_cli_output = TRUE;
    return 0;
}

/* Parse command line for preset/tune options */
static int parse_preset_tune(int argc, char **argv, x264_param_t *param, CODEC *codec)
{
    EnterCriticalSection(&x264vfw_CS);

    opterr = 0; /* Suppress error messages printing in getopt */
    optind = 0; /* Initialize getopt */

    for (;;)
    {
        int checked_optind = optind > 0 ? optind : 1;
        int c = getopt_long(argc, argv, short_options, long_options, NULL);
        if (c == -1)
            break;
        if (c == OPT_PRESET)
            codec->preset = optarg;
        else if (c == OPT_TUNE)
            codec->tune = optarg;
        else if (c == '?')
        {
            x264vfw_log(codec, X264_LOG_ERROR, "unknown option or absent argument: '%s'\n", argv[checked_optind]);
            goto fail;
        }
    }

    LeaveCriticalSection(&x264vfw_CS);
    return 0;
fail:
    LeaveCriticalSection(&x264vfw_CS);
    return -1;
}

static int parse_enum_name(const char *arg, const char * const *names, const char **dst)
{
    int i;
    for (i = 0; names[i]; i++)
        if (!_stricmp(arg, names[i]))
        {
            *dst = names[i];
            return 0;
        }
    return -1;
}

static int parse_enum_value(const char *arg, const char * const *names, int *dst)
{
    int i;
    for(i = 0; names[i]; i++)
        if (!_stricmp(arg, names[i]))
        {
            *dst = i;
            return 0;
        }
    return -1;
}

/* Parse command line for all other options */
static int parse_cmdline(int argc, char **argv, x264_param_t *param, CODEC *codec)
{
    EnterCriticalSection(&x264vfw_CS);

    opterr = 0; /* Suppress error messages printing in getopt */
    optind = 0; /* Initialize getopt */

    for (;;)
    {
        int b_error = 0;
        int long_options_index = -1;
        int checked_optind = optind > 0 ? optind : 1;
        int c = getopt_long(argc, argv, short_options, long_options, &long_options_index);

        if (c == -1)
            break;

        switch (c)
        {
            case 'h':
            case OPT_LONGHELP:
            case OPT_FULLHELP:
            case 'V':
            case OPT_FRAMES:
            case OPT_SEEK:
            case OPT_DEMUXER:
            case OPT_INDEX:
            case OPT_QPFILE:
            case OPT_THREAD_INPUT:
            case OPT_NOPROGRESS:
            case OPT_TCFILE_IN:
            case OPT_TCFILE_OUT:
            case OPT_TIMEBASE:
            case OPT_PULLDOWN:
            case OPT_OUTPUT_CSP:
                x264vfw_log(codec, X264_LOG_WARNING, "not supported option: '%s'\n", argv[checked_optind]);
                break;

            case 'o':
                codec->cli_output_file = optarg;
                break;

            case OPT_MUXER:
                if (parse_enum_name(optarg, x264vfw_muxer_names, &codec->cli_output_muxer) < 0)
                {
                    x264vfw_log(codec, X264_LOG_ERROR, "unknown muxer '%s'\n", optarg);
                    goto fail;
                }
                break;

            case OPT_QUIET:
                param->i_log_level = X264_LOG_NONE;
                break;

            case 'v':
                param->i_log_level = X264_LOG_DEBUG;
                break;

            case OPT_LOG_LEVEL:
                if (!parse_enum_value(optarg, x264vfw_log_level_names, &param->i_log_level))
                    param->i_log_level += X264_LOG_NONE;
                else
                    param->i_log_level = atoi(optarg);
                break;

            case OPT_TUNE:
            case OPT_PRESET:
                break;

            case OPT_PROFILE:
                codec->profile = optarg;
                break;

            case OPT_FASTFIRSTPASS:
                codec->b_fast1pass = TRUE;
                break;

            case OPT_SLOWFIRSTPASS:
                codec->b_fast1pass = FALSE;
                break;

            case 'r':
                codec->b_user_ref = TRUE;
                goto generic_option;

            case OPT_DTS_COMPRESSION:
                codec->cli_output_opt.use_dts_compress = 1;
                break;

#if X264VFW_USE_VIRTUALDUB_HACK
            case OPT_VD_HACK:
                codec->b_use_vd_hack = TRUE;
                break;
#endif

            case OPT_NO_OUTPUT:
                codec->b_no_output = TRUE;
                break;

            case OPT_RANGE:
                if (parse_enum_value(optarg, x264vfw_range_names, &param->vui.b_fullrange) < 0)
                {
                    x264vfw_log(codec, X264_LOG_ERROR, "unknown range '%s'\n", optarg);
                    goto fail;
                }
                param->vui.b_fullrange += RANGE_AUTO;
                break;

            default:
generic_option:
                if (long_options_index < 0)
                {
                    int i;

                    for (i = 0; long_options[i].name; i++)
                        if (long_options[i].val == c)
                        {
                            long_options_index = i;
                            break;
                        }
                    if (long_options_index < 0)
                    {
                        x264vfw_log(codec, X264_LOG_ERROR, "unknown option or absent argument: '%s'\n", argv[checked_optind]);
                        goto fail;
                    }
                }
                b_error = x264_param_parse(param, long_options[long_options_index].name, optarg);
                break;
        }

        if (b_error)
        {
            switch (b_error)
            {
                case X264_PARAM_BAD_NAME:
                    x264vfw_log(codec, X264_LOG_ERROR, "unknown option: '%s'\n", argv[checked_optind]);
                    break;

                case X264_PARAM_BAD_VALUE:
                    x264vfw_log(codec, X264_LOG_ERROR, "invalid argument: '%s' = '%s'\n", argv[checked_optind], optarg);
                    break;

                default:
                    x264vfw_log(codec, X264_LOG_ERROR, "unknown error with option: '%s'\n", argv[checked_optind]);
                    break;
            }
            goto fail;
        }
    }

    LeaveCriticalSection(&x264vfw_CS);
    return 0;
fail:
    LeaveCriticalSection(&x264vfw_CS);
    return -1;
}

LRESULT x264vfw_stream_control(CODEC *codec, VDXStreamControl *sc)
{
    codec->b_global_header = sc->global_header;
    return 0;
}

LRESULT x264vfw_get_stream_info(CODEC *codec, VDXStreamInfo *si)
{
    x264_param_t param;
    x264_encoder_parameters(codec->h, &param);
    si->sar_width = param.vui.i_sar_width;
    si->sar_height = param.vui.i_sar_height;
    si->video_delay = param.i_bframe;
    si->color_range = param.vui.b_fullrange ? 2:1; // AVCOL_RANGE_JPEG / AVCOL_RANGE_MPEG
    si->color_space = param.vui.i_colmatrix;
    si->color_primaries = param.vui.i_colorprim;
    si->color_trc = param.vui.i_transfer;

    switch (param.i_csp & X264_CSP_MASK)
    {
        case X264_CSP_I420:
        case X264_CSP_YV12:
        case X264_CSP_I400:
            // AV_PIX_FMT_YUV420P16LE or AV_PIX_FMT_YUV420P
            si->format = (param.i_csp & X264_CSP_HIGH_DEPTH) ? 45 : 0;
            break;

        case X264_CSP_YV16:
            // AV_PIX_FMT_YUV422P16LE or AV_PIX_FMT_YUV422P
            si->format = (param.i_csp & X264_CSP_HIGH_DEPTH) ? 47 : 4;
            break;

        case X264_CSP_YV24:
            // AV_PIX_FMT_YUV444P16LE
            si->format = (param.i_csp & X264_CSP_HIGH_DEPTH) ? 49 : 5;
            break;

        case X264_CSP_BGRA: // TODO
            si->format = 2; // AV_PIX_FMT_RGB24
            break;
    }

    return 0;
}

/* Prepare to compress data */
LRESULT x264vfw_compress_begin(CODEC *codec, BITMAPINFO *lpbiInput, BITMAPINFO *lpbiOutput, VDXPixmapLayout* layout)
{
    CONFIG *config = &codec->config;
    char tune_buf[64];
    x264_param_t param;
    char stats[MAX_PATH * 2];
    char output_file[MAX_PATH * 2];
    char extra_cmdline[MAX_CMDLINE * 2];
    char *argv[MAX_ARG_NUM];
    char arg_mem[MAX_CMDLINE * 2];
    int argc;
    int result = ICERR_ERROR;

    /* Destroy previous handle */
    x264vfw_compress_end(codec);
    /* Create log window (or clear it) */
    x264vfw_log_create(codec);

    if (x264vfw_compress_query(codec, lpbiInput, lpbiOutput, layout) != ICERR_OK)
    {
        x264vfw_log(codec, X264_LOG_ERROR, "incompatible input/output frame format (encode)\n");
        codec->b_encoder_error = TRUE;
        return ICERR_BADFORMAT;
    }

    /* Default internal codec params */
#if X264VFW_USE_BUGGY_APPS_HACK
    codec->b_check_size = lpbiOutput->bmiHeader.biSizeImage != 0;
#endif
#if X264VFW_USE_VIRTUALDUB_HACK
    codec->b_use_vd_hack = true;
    codec->save_fourcc = lpbiOutput->bmiHeader.biCompression;
#endif
    codec->b_no_output = FALSE;
    codec->b_fast1pass = FALSE;
    codec->b_user_ref = FALSE;
    codec->i_frame_remain = codec->i_frame_total ? codec->i_frame_total : -1;

    /* Preset/Tuning/Profile */
    codec->preset = config->i_preset >= 0 && config->i_preset < std::size(x264vfw_preset_table)
                    ? x264vfw_preset_table[config->i_preset].value
                    : NULL;
    if (codec->preset && !codec->preset[0])
        codec->preset = NULL;
    codec->profile = config->i_profile >= 0 && config->i_profile < std::size(x264vfw_profile_table)
                     ? x264vfw_profile_table[config->i_profile].value
                     : NULL;
    if (codec->profile && !codec->profile[0])
        codec->profile = NULL;
    if (config->i_tuning >= 0 && config->i_tuning < std::size(x264vfw_tune_table)) {
        strcpy_s(tune_buf, x264vfw_tune_table[config->i_tuning].value);
    } else {
        tune_buf[0] = 0;
    }
    if (config->b_fastdecode)
    {
        if (tune_buf[0])
            strcat_s(tune_buf, ",");
        strcat_s(tune_buf, "fastdecode");
    }
    if (config->b_zerolatency)
    {
        if (tune_buf[0])
            strcat_s(tune_buf, ",");
        strcat_s(tune_buf, "zerolatency");
    }
    codec->tune = tune_buf[0] ? tune_buf : NULL;

    if (!WideCharToMultiByte(CP_UTF8, 0, config->stats, -1, stats, sizeof(stats), NULL, NULL) ||
        !WideCharToMultiByte(CP_UTF8, 0, config->output_file, -1, output_file, sizeof(output_file), NULL, NULL) ||
        !WideCharToMultiByte(CP_UTF8, 0, config->extra_cmdline, -1, extra_cmdline, sizeof(extra_cmdline), NULL, NULL))
    {
        x264vfw_log(codec, X264_LOG_ERROR, "strings conversion to utf-8 failed\n");
        goto fail;
    }

    /* Split extra command line on separate args for getopt processing */
    argc = split_cmdline(extra_cmdline, argv, arg_mem);

    /* Presets are applied before all other options. */
    if (parse_preset_tune(argc, argv, &param, codec) < 0)
    { 
        result = ICERR_BADPARAM; 
        goto fail;
    }

    /* Get default x264 params */
    if (x264_param_default_preset(&param, codec->preset, codec->tune) < 0)
    {
        x264vfw_log(codec, X264_LOG_ERROR, "x264_param_default_preset failed\n");
        result = ICERR_BADPARAM;
        goto fail;
    }

    /* Video Properties */
    if (layout) {
      param.i_width  = layout->w;
      param.i_height = layout->h;
      param.i_csp    = get_output_csp(get_csp(layout));
    } else {
      param.i_width  = lpbiInput->bmiHeader.biWidth;
      param.i_height = abs(lpbiInput->bmiHeader.biHeight);
      param.i_csp    = choose_output_csp(get_csp(&lpbiInput->bmiHeader), true);
    }

    param.i_bitdepth = (param.i_csp & X264_CSP_HIGH_DEPTH) ? 10 : 8;

    /* ICM_COMPRESS_FRAMES_INFO params */
    param.i_frame_total = codec->i_frame_total;
    if (codec->i_fps_num > 0 && codec->i_fps_den > 0)
    {
        param.i_fps_num = codec->i_fps_num;
        param.i_fps_den = codec->i_fps_den;
    }

    if(codec->keyint) param.i_keyint_max = codec->keyint;
    param.vui.i_colmatrix = codec->i_colormatrix;
    param.vui.b_fullrange = codec->b_fullrange;

    /* Basic */
    param.i_level_idc = config->i_level >= 0 && config->i_level < std::size(x264vfw_level_table)
                        ? x264vfw_level_table[config->i_level].value
                        : -1;

    /* Rate control */
    param.rc.b_stat_write = 0;
    param.rc.b_stat_read = 0;
    switch (config->i_encoding_type)
    {
        case 0: /* 1 PASS LOSSLESS */
            param.rc.i_rc_method = X264_RC_CQP;
            param.rc.i_qp_constant = 0;
            param.rc.b_stat_write = config->b_createstats;
            break;

        case 1: /* 1 PASS CQP */
            param.rc.i_rc_method = X264_RC_CQP;
            param.rc.i_qp_constant = config->i_qp;
            param.rc.b_stat_write = config->b_createstats;
            break;

        case 2: /* 1 PASS VBR */
            param.rc.i_rc_method = X264_RC_CRF;
            param.rc.f_rf_constant = (float)config->i_rf_constant * 0.1f;
            param.rc.b_stat_write = config->b_createstats;
            break;

        case 3: /* 1 PASS ABR */
            param.rc.i_rc_method = X264_RC_ABR;
            param.rc.i_bitrate = config->i_passbitrate;
            param.rc.b_stat_write = config->b_createstats;
            break;

        case 4: /* 2 PASS */
            param.rc.i_rc_method = X264_RC_ABR;
            param.rc.i_bitrate = config->i_passbitrate;
            if (config->i_pass <= 1)
            {
                codec->b_no_output = TRUE;
                codec->b_fast1pass = config->b_fast1pass;
                param.rc.b_stat_write = 1;
            }
            else
            {
                param.rc.b_stat_write = config->b_updatestats;
                param.rc.b_stat_read = 1;
            }
            break;

        default:
            assert(0);
            break;
    }

    if (param.rc.b_stat_write || param.rc.b_stat_read)
    {
        param.rc.psz_stat_out = stats;
        param.rc.psz_stat_in = stats;
    }

    /* Output */
    codec->b_cli_output = FALSE;
    codec->cli_output_file = config->i_output_mode == 1 ? output_file : "-";
    codec->cli_output_muxer = x264vfw_muxer_names[0];
    memset(&codec->cli_output_opt, 0, sizeof(cli_output_opt_t));
    codec->cli_output_opt.p_private = codec;

    /* Sample Aspect Ratio */
    param.vui.i_sar_width = config->i_sar_width;
    param.vui.i_sar_height = config->i_sar_height;

    /* Debug */
    param.pf_log = x264vfw_log_callback;
    param.p_log_private = codec;
    param.i_log_level = config->i_log_level - 1;
    param.analyse.b_psnr = config->i_encoding_type > 0 && config->i_log_level >= X264VFW_LOG_INFO && config->b_psnr;
    param.analyse.b_ssim = config->i_encoding_type > 0 && config->i_log_level >= X264VFW_LOG_INFO && config->b_ssim;
    param.cpu = config->b_no_asm ? 0 : param.cpu;

    /* Parse extra command line options */
    if (parse_cmdline(argc, argv, &param, codec) < 0)
    {
        result = ICERR_BADPARAM;
        goto fail;
    }

    /* VFW supports only CFR */
    param.b_vfr_input = 0;
    param.i_timebase_num = param.i_fps_den;
    param.i_timebase_den = param.i_fps_num;
    /* Explicitly change auto values for x264vfw_csp_init */
    if (param.vui.b_fullrange < 0 && (param.i_csp & X264_CSP_MASK) >= X264_CSP_BGR)
        param.vui.b_fullrange = RANGE_PC;
    param.vui.b_fullrange = param.vui.b_fullrange == RANGE_PC;
    if (param.vui.i_colmatrix < 0 && (param.i_csp & X264_CSP_MASK) >= X264_CSP_BGR)
        param.vui.i_colmatrix = 0; /* GBR */
    if (param.vui.i_colmatrix < 0)
        param.vui.i_colmatrix = 2; /* undef */

    /* If "1st pass (fast)" mode or --fast-firstpass is used, apply faster settings. */
    if (codec->b_fast1pass)
        x264_param_apply_fastfirstpass(&param);

    /* Apply profile restrictions. */
    if (x264_param_apply_profile(&param, codec->profile) < 0)
    {
        x264vfw_log(codec, X264_LOG_ERROR, "x264_param_apply_profile failed\n");
        result = ICERR_BADPARAM;
        goto fail;
    }

    /* Automatically reduce reference frame count to match the user's target level
     * if the user didn't explicitly set a reference frame count. */
    if (!codec->b_user_ref)
    {
        int i;
        int mbs = (((param.i_width)+15)>>4) * (((param.i_height)+15)>>4);
        for (i = 0; x264_levels[i].level_idc != 0; i++)
            if (param.i_level_idc == x264_levels[i].level_idc)
            {
                while (mbs * param.i_frame_reference > x264_levels[i].dpb &&
                       param.i_frame_reference > 1)
                {
                    param.i_frame_reference--;
                }
                break;
            }
    }

    /* Configure CLI output */
    //if (select_output(codec->cli_output_muxer, codec->cli_output_file, &param, codec) < 0)
    //    goto fail;
    if (!codec->b_cli_output)
    {
        if (codec->b_global_header) {
            param.b_annexb = 1; //! otherwise fails
            param.b_repeat_headers = 0;
        } else {
            param.b_annexb = 1;
            param.b_repeat_headers = 1; /* VFW needs SPS/PPS before each keyframe */
        }
    }
    if (!codec->b_no_output && codec->b_cli_output && codec->cli_output.open_file(codec->cli_output_file, &codec->cli_hout, &codec->cli_output_opt) < 0)
    {
        x264vfw_log(codec, X264_LOG_ERROR, "could not open output file: '%s'\n", codec->cli_output_file);
        goto fail;
    }

    /* Open the encoder */
    codec->h = x264_encoder_open(&param);
    if (!codec->h)
    {
        x264vfw_log(codec, X264_LOG_ERROR, "x264_encoder_open failed\n");
        goto fail;
    }

    x264_encoder_parameters(codec->h, &param);

    if (codec->b_cli_output)
    {
#if X264VFW_USE_VIRTUALDUB_HACK
        codec->b_use_vd_hack = FALSE;
#endif
        if (!codec->b_no_output)
        {
            if (codec->cli_output.set_param(codec->cli_hout, &param) < 0)
            {
                x264vfw_log(codec, X264_LOG_ERROR, "can't set outfile param\n");
                goto fail;
            }
            if (!param.b_repeat_headers)
            {
                /* Write SPS/PPS/SEI */
                x264_nal_t *headers;
                int i_nal;

                if (x264_encoder_headers(codec->h, &headers, &i_nal) < 0)
                {
                    x264vfw_log(codec, X264_LOG_ERROR, "x264_encoder_headers failed\n");
                    goto fail;
                }
                if (codec->cli_output.write_headers(codec->cli_hout, headers) < 0)
                {
                    x264vfw_log(codec, X264_LOG_ERROR, "can't write SPS/PPS/SEI to outfile\n");
                    goto fail;
                }
            }
        }
    } else {
        if (!param.b_repeat_headers)
        {
            /* do same shit as libavcodec\libx264 */
            x264_nal_t *nal;
            int nnal;

            int s = x264_encoder_headers(codec->h, &nal, &nnal);
            if (s < 0)
            {
                x264vfw_log(codec, X264_LOG_ERROR, "x264_encoder_headers failed\n");
                goto fail;
            }
            codec->extradata_size = 0;
            codec->extradata = (char*)malloc(s);
            char* p = codec->extradata;

            for (int i = 0; i < nnal; i++) {
                int size = nal[i].i_payload;
                /* Don't put the SEI in extradata. */
                if (nal[i].i_type == NAL_SEI) {
                    codec->sei_size = size;
                    codec->sei_data = (char*)malloc(size);
                    memcpy(codec->sei_data, nal[i].p_payload, size);
                    continue;
                }
                memcpy(p, nal[i].p_payload, size);
                p += size;
                codec->extradata_size += size;
            }
        }
    }

#if X264VFW_USE_VIRTUALDUB_HACK
    codec->b_warn_frame_loss = !(codec->b_use_vd_hack || codec->b_cli_output);
#else
    codec->b_warn_frame_loss = !codec->b_cli_output;
#endif
    codec->b_flush_delayed = codec->b_cli_output || param.rc.b_stat_write;

    /* Colorspace conversion */
    x264vfw_csp_init(&codec->csp, param.i_csp, param.vui.i_colmatrix, param.vui.b_fullrange);
    if (x264_picture_alloc(&codec->conv_pic, param.i_csp, param.i_width, param.i_height) < 0)
    {
        x264vfw_log(codec, X264_LOG_ERROR, "x264_picture_alloc failed\n");
        result = ICERR_MEMORY;
        goto fail;
    }

    return ICERR_OK;
fail:
    codec->b_encoder_error = TRUE;
    x264vfw_compress_end(codec);
    return result;
}

static int encode_frame(CODEC *codec, x264_picture_t *pic, x264_picture_t *pic_out, uint8_t *buf, DWORD buf_size, int *got_picture)
{
    x264_nal_t *nal;
    int        i_nal;
    int        i_frame_size;

    *got_picture = 0;
    i_frame_size = x264_encoder_encode(codec->h, &nal, &i_nal, pic, pic_out);
    int total_size = i_frame_size;
    if (i_frame_size < 0)
    {
        x264vfw_log(codec, X264_LOG_ERROR, "x264_encoder_encode failed\n");
        return -1;
    }
    if (i_frame_size)
    {
        *got_picture = 1;
        if (!codec->b_no_output && codec->b_cli_output)
            if (codec->cli_output.write_frame(codec->cli_hout, nal[0].p_payload, i_frame_size, pic_out) < 0)
            {
                x264vfw_log(codec, X264_LOG_ERROR, "can't write frame to outfile\n");
                return -1;
            }
        if (!(codec->b_no_output || codec->b_cli_output) && buf)
        {
            total_size += codec->sei_size;
#if X264VFW_USE_BUGGY_APPS_HACK
            if (total_size > (int)buf_size && codec->b_check_size)
#else
            if (total_size > (int)buf_size)
#endif
            {
                x264vfw_log(codec, X264_LOG_ERROR, "output frame buffer too small (size %d / needed %d)\n", (int)buf_size, total_size);
                return -1;
            }
            /* Write the SEI as part of the first frame. */
            if (codec->sei_size) {
                x264vfw_log(codec, X264_LOG_DEBUG, "writing sei (size %d)\n", (int)codec->sei_size);
                memcpy(buf, codec->sei_data, codec->sei_size);
                buf += codec->sei_size;
                free(codec->sei_data);
                codec->sei_size = 0;
                codec->sei_data = 0;
            }
            memcpy(buf, nal[0].p_payload, i_frame_size);
        }
        else
            total_size = 0;
    }
    return total_size;
}

/* Compress a frame of data */
LRESULT x264vfw_compress(CODEC *codec, ICCOMPRESS *icc, VDXPictureCompress* pc)
{
    BITMAPINFOHEADER *outhdr = icc->lpbiOutput;
    const VDXPixmapLayout* layout = pc ? pc->px : 0;

    x264_picture_t pic;
    x264_picture_t pic_out;

    int        i_out;
    int        got_picture;

    int        i_csp_flags;
    int        i_csp;
    int        iWidth;
    int        iHeight;

    if (layout) {
      iWidth  = layout->w;
      iHeight = layout->h;
      i_csp_flags = get_csp(layout);
    } else {
      BITMAPINFOHEADER *inhdr = icc->lpbiInput;
      iWidth  = inhdr->biWidth;
      iHeight = abs(inhdr->biHeight);
      i_csp_flags = get_csp(inhdr);
    }

#if X264VFW_USE_BUGGY_APPS_HACK
    /* Workaround for the bug in some weird applications
       Because Microsoft's documentation is incomplete many applications are buggy in my opinion
       lpbiOutput->biSizeImage is used to return value so the applications should update lpbiOutput->biSizeImage on every call
       But some applications don't update it, thus lpbiOutput->biSizeImage become smaller and smaller
       The size of the buffer isn't likely to change during encoding */
    if (codec->prev_lpbiOutput == outhdr)
        outhdr->biSizeImage = std::max(outhdr->biSizeImage, codec->prev_output_biSizeImage);
    codec->prev_lpbiOutput = outhdr;
    codec->prev_output_biSizeImage = outhdr->biSizeImage;
#endif

    if (codec->i_frame_remain)
    {
        if (codec->i_frame_remain != -1)
            codec->i_frame_remain--;

        /* Init the picture */
        memset(&pic, 0, sizeof(x264_picture_t));
        pic.img.i_csp = i_csp_flags;
        i_csp   = pic.img.i_csp & X264_CSP_MASK;

        if (x264vfw_img_fill(&pic.img, (uint8_t *)icc->lpInput, i_csp, iWidth, iHeight, layout) < 0)
        {
            x264vfw_log(codec, X264_LOG_ERROR, "unknown input frame colorspace\n");
            codec->b_encoder_error = TRUE;
            return ICERR_BADFORMAT;
        }

        if (codec->csp.convert[i_csp](&codec->conv_pic.img, &pic.img, iWidth, iHeight) < 0)
        {
            x264vfw_log(codec, X264_LOG_ERROR, "colorspace conversion failed\n");
            codec->b_encoder_error = TRUE;
            return ICERR_ERROR;
        }

        /* Support keyframe forcing */
        /* Disabled because VirtualDub incorrectly force them with "VirtualDub Hack" option */
        //codec->conv_pic.i_type = icc->dwFlags & ICCOMPRESS_KEYFRAME ? X264_TYPE_IDR : X264_TYPE_AUTO;

        /* Encode it */
        i_out = encode_frame(codec, &codec->conv_pic, &pic_out, (uint8_t*)icc->lpOutput, outhdr->biSizeImage, &got_picture);
        codec->conv_pic.i_pts++;
    }
    else
        i_out = encode_frame(codec, NULL, &pic_out, (uint8_t*)icc->lpOutput, outhdr->biSizeImage, &got_picture);

    if (i_out < 0)
    {
        codec->b_encoder_error = TRUE;
        return ICERR_ERROR;
    }

    if (!got_picture && codec->b_warn_frame_loss)
    {
        codec->b_warn_frame_loss = FALSE;
        x264vfw_log(codec, X264_LOG_WARNING, "Few frames probably would be lost. Ways to fix this:\n");
#if X264VFW_USE_VIRTUALDUB_HACK
        x264vfw_log(codec, X264_LOG_WARNING, " - if you use VirtualDub or its fork than you can enable 'VirtualDub Hack' option\n");
#endif
        x264vfw_log(codec, X264_LOG_WARNING, " - you can enable 'File' output mode\n");
        x264vfw_log(codec, X264_LOG_WARNING, " - you can enable 'Zero Latency' option\n");
    }

#if X264VFW_USE_VIRTUALDUB_HACK
#if X264VFW_USE_BUGGY_APPS_HACK
    if (codec->b_use_vd_hack && !got_picture && (outhdr->biSizeImage > 0 || !codec->b_check_size))
#else
    if (codec->b_use_vd_hack && !got_picture && outhdr->biSizeImage > 0)
#endif
    {
        *icc->lpdwFlags = 0;
        ((uint8_t *)icc->lpOutput)[0] = 0x7f;
        outhdr->biSizeImage = 1;
        outhdr->biCompression = mmioFOURCC('X','V','I','D');
    }
    else
    {
#endif
        if (pc) {
          pc->pts = pic_out.i_pts;
          pc->dts = pic_out.i_dts;
        }
        
        if (pic_out.b_keyframe)
            *icc->lpdwFlags = AVIIF_KEYFRAME;
        else
            *icc->lpdwFlags = 0;
        outhdr->biSizeImage = i_out;
#if X264VFW_USE_VIRTUALDUB_HACK
        outhdr->biCompression = codec->save_fourcc;
    }
#endif

    return ICERR_OK;
}

/* End compression and free resources allocated for compression */
LRESULT x264vfw_compress_end(CODEC *codec)
{
    if (codec->h)
    {
        if (!codec->b_encoder_error && codec->b_flush_delayed)
        {
            x264_picture_t pic_out;
            int got_picture;

            /* Flush delayed frames */
            if (x264_encoder_delayed_frames(codec->h))
            {
                x264vfw_log(codec, X264_LOG_DEBUG, "flush delayed frames\n");
                do {
                    if (encode_frame(codec, NULL, &pic_out, NULL, 0, &got_picture) < 0)
                        break;
                } while (x264_encoder_delayed_frames(codec->h));
            }
        }
        x264_encoder_close(codec->h);
        codec->h = NULL;
    }
    if (codec->b_cli_output)
    {
        if (codec->cli_hout)
        {
            int64_t largest_pts = codec->conv_pic.i_pts - 1;
            int64_t second_largest_pts = largest_pts - 1;
            codec->cli_output.close_file(codec->cli_hout, largest_pts, second_largest_pts);
            codec->cli_hout = NULL;
        }
        memset(&codec->cli_output, 0, sizeof(cli_output_t));
        codec->b_cli_output = FALSE;
    }
    x264_picture_clean(&codec->conv_pic);
    memset(&codec->conv_pic, 0, sizeof(x264_picture_t));
    codec->b_encoder_error = FALSE;

    free(codec->extradata);
    free(codec->sei_data);
    codec->extradata = 0;
    codec->extradata_size = 0;
    codec->sei_data = 0;
    codec->sei_size = 0;

    return ICERR_OK;
}

/* Set the parameters for the pending compression */
LRESULT x264vfw_compress_frames_info(CODEC *codec, ICCOMPRESSFRAMES *icf)
{
    codec->i_frame_total = icf->lFrameCount;
    codec->i_fps_num = icf->dwRate;
    codec->i_fps_den = icf->dwScale;
    codec->keyint = icf->lKeyRate;
    return ICERR_OK;
}

/* Set the parameters for the pending compression (default values for buggy applications which don't send ICM_COMPRESS_FRAMES_INFO) */
void x264vfw_default_compress_frames_info(CODEC *codec)
{
    /* Zero values are correct (they will be checked in x264vfw_compress_begin) */
    codec->i_frame_total = 0;
    codec->i_fps_num = 0;
    codec->i_fps_den = 0;
    codec->keyint = 0;
    codec->i_colormatrix = -1;
    codec->b_fullrange = -1;

    codec->b_global_header = false;
}
