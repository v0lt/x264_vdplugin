#include "vd2\plugin\vdplugin.h"
#include "x264vfw.h"

extern VDLogProc g_logProc;

extern LRESULT WINAPI attribute_align_arg VDDriverProc(DWORD_PTR dwDriverId, HDRVR hDriver, UINT uMsg, LPARAM lParam1, LPARAM lParam2)
{
	CODEC* codec = (CODEC*)dwDriverId;

	switch (uMsg) {
	case VDICM_COMPRESS_INPUT_FORMAT:
	{
		const int i_csp_keep = codec->config.i_colorspace;
		const int bitdepth = codec->config.b_bitdepth10 ? 10 : 8;

		if (bitdepth == 8) {
			switch (i_csp_keep) {
			case CSP_KEEP_I420:
				return nsVDXPixmap::kPixFormat_YUV420_Planar;
			case CSP_KEEP_I422:
				return nsVDXPixmap::kPixFormat_YUV422_Planar;
			case CSP_KEEP_I444:
				return nsVDXPixmap::kPixFormat_YUV444_Planar;
			case CSP_KEEP_RGB:
				return nsVDXPixmap::kPixFormat_XRGB8888;
			case CSP_KEEP_GRAY:
				return nsVDXPixmap::kPixFormat_Y8;
			default:
				return nsVDXPixmap::kPixFormat_Null;
			}
		}
		else {
			int max_value = (1 << bitdepth) - 1;
			FilterModPixmapInfo* info = (FilterModPixmapInfo*)lParam1;
			switch (i_csp_keep) {
			case CSP_KEEP_I420:
				info->ref_r = max_value;
				return nsVDXPixmap::kPixFormat_YUV420_Planar16;
			case CSP_KEEP_I422:
				info->ref_r = max_value;
				return nsVDXPixmap::kPixFormat_YUV422_Planar16;
			case CSP_KEEP_I444:
				info->ref_r = max_value;
				return nsVDXPixmap::kPixFormat_YUV444_Planar16;
			case CSP_KEEP_RGB:
				info->ref_r = max_value;
				info->ref_g = max_value;
				info->ref_b = max_value;
				return nsVDXPixmap::kPixFormat_XRGB64;
			case CSP_KEEP_GRAY:
				info->ref_r = max_value;
				return nsVDXPixmap::kPixFormat_Y16;
			default:
				return nsVDXPixmap::kPixFormat_Null;
			}
		}
	}

	case VDICM_COMPRESS_INPUT_INFO:
	{
		VDXPixmapLayout* px = (VDXPixmapLayout*)lParam1;
		switch (px->format) {
		case nsVDXPixmap::kPixFormat_YUV420_Planar:
		case nsVDXPixmap::kPixFormat_YUV422_Planar:
		case nsVDXPixmap::kPixFormat_YUV444_Planar:
		case nsVDXPixmap::kPixFormat_XRGB8888:
		case nsVDXPixmap::kPixFormat_Y8:
		case nsVDXPixmap::kPixFormat_YUV420_Planar16:
		case nsVDXPixmap::kPixFormat_YUV422_Planar16:
		case nsVDXPixmap::kPixFormat_YUV444_Planar16:
		case nsVDXPixmap::kPixFormat_XRGB64:
		case nsVDXPixmap::kPixFormat_Y16:
			return 1;
		}
		return 0;
	}

	case VDICM_COMPRESS_QUERY:
		return x264vfw_compress_query(codec, 0, (BITMAPINFO*)lParam2, (VDXPixmapLayout*)lParam1);

	case VDICM_COMPRESS_GET_FORMAT:
		return x264vfw_compress_get_format(codec, 0, (BITMAPINFO*)lParam2, (VDXPixmapLayout*)lParam1);

	case VDICM_COMPRESS_GET_SIZE:
		return x264vfw_compress_get_size(codec, 0, (BITMAPINFO*)lParam2);

	case VDICM_COMPRESS_BEGIN:
		return x264vfw_compress_begin(codec, 0, (BITMAPINFO*)lParam2, (VDXPixmapLayout*)lParam1);

	case VDICM_STREAMCONTROL:
		return x264vfw_stream_control(codec, (VDXStreamControl*)lParam1);

	case VDICM_GETSTREAMINFO:
		return x264vfw_get_stream_info(codec, (VDXStreamInfo*)lParam1);

	case VDICM_COMPRESS:
	{
		VDXPictureCompress pc;
		pc.px = (VDXPixmapLayout*)lParam2;
		return x264vfw_compress(codec, (ICCOMPRESS*)lParam1, &pc);
	}

	case VDICM_COMPRESS2:
		return x264vfw_compress(codec, (ICCOMPRESS*)lParam1, (VDXPictureCompress*)lParam2);

	case VDICM_COMPRESS_TRUNCATE:
		codec->i_frame_remain = 0;
		return 0;

	case VDICM_LOGPROC:
		g_logProc = (VDLogProc)lParam1;
		return 0;

	case VDICM_COMPRESS_MATRIX_INFO:
	{
		int colorSpaceMode = (int)lParam1;
		int colorRangeMode = (int)lParam2;

		switch (colorSpaceMode) {
		case nsVDXPixmap::kColorSpaceMode_601:
			codec->i_colormatrix = 5;
			break;
		case nsVDXPixmap::kColorSpaceMode_709:
			codec->i_colormatrix = 1;
			break;
		default:
			codec->i_colormatrix = -1;
		}

		switch (colorRangeMode) {
		case nsVDXPixmap::kColorRangeMode_Limited:
			codec->b_fullrange = 0;
			break;
		case nsVDXPixmap::kColorRangeMode_Full:
			codec->b_fullrange = 1;
			break;
		default:
			codec->b_fullrange = -1;
		}

		return ICERR_OK;
	}
	}

	return ICERR_UNSUPPORTED;
}
