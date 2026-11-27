
inline constexpr const named_str_t x264vfw_preset_table[] =
{
    { "Ultrafast", "ultrafast" },
    { "Superfast", "superfast" },
    { "Veryfast",  "veryfast"  },
    { "Faster",    "faster"    },
    { "Fast",      "fast"      },
    { "Medium",    "medium"    },
    { "Slow",      "slow"      },
    { "Slower",    "slower"    },
    { "Veryslow",  "veryslow"  },
    { "Placebo",   "placebo"   }
};

inline constexpr const named_str_t x264vfw_tune_table[] =
{
    { "None",        ""           },
    { "Film",        "film"       },
    { "Animation",   "animation"  },
    { "Grain",       "grain"      },
    { "Still image", "stillimage" },
    { "PSNR",        "psnr"       },
    { "SSIM",        "ssim"       }
};

inline constexpr const named_str_t x264vfw_profile_table[] =
{
    { "Auto",       ""         },
    { "Baseline",   "baseline" },
    { "Main",       "main"     },
    { "High",       "high"     },
    { "High 10",    "high10"   },
    { "High 4:2:2", "high422"  },
    { "High 4:4:4", "high444"  }
};

inline constexpr const named_int_t x264vfw_level_table[] =
{
    { "Auto", -1 },
    { "1.0",  10 },
    { "1b",    9 },
    { "1.1",  11 },
    { "1.2",  12 },
    { "1.3",  13 },
    { "2.0",  20 },
    { "2.1",  21 },
    { "2.2",  22 },
    { "3.0",  30 },
    { "3.1",  31 },
    { "3.2",  32 },
    { "4.0",  40 },
    { "4.1",  41 },
    { "4.2",  42 },
    { "5.0",  50 },
    { "5.1",  51 },
    { "5.2",  52 },
    { "6.0",  60 },
    { "6.1",  61 },
    { "6.2",  62 }
};

inline constexpr const named_int_t x264vfw_colorspace_table[] =
{
    { "YUV 4:2:0", CSP_KEEP_I420 },
    { "YUV 4:2:2", CSP_KEEP_I422 },
    { "YUV 4:4:4", CSP_KEEP_I444 },
    { "RGB",       CSP_KEEP_RGB  },
    { "Gray",      CSP_KEEP_GRAY },
};

inline constexpr const named_fourcc_t x264vfw_fourcc_table[] =
{
    { "H264", mmioFOURCC('H','2','6','4') },
    { "h264", mmioFOURCC('h','2','6','4') },
    { "X264", mmioFOURCC('X','2','6','4') },
    { "x264", mmioFOURCC('x','2','6','4') },
    { "AVC1", mmioFOURCC('A','V','C','1') },
    { "avc1", mmioFOURCC('a','v','c','1') },
    { "VSSH", mmioFOURCC('V','S','S','H') }
};

inline constexpr const char* const x264vfw_muxer_names[] =
{
    "auto",
    "raw",
    "mkv",
    "flv",
    "mp4",
    "avi",
    nullptr
};

inline constexpr const char* const x264vfw_log_level_names[] =
{
    "none",
    "error",
    "warning",
    "info",
    "debug",
    nullptr
};

inline constexpr const char* const x264vfw_range_names[] =
{
    "auto",
    "tv",
    "pc",
    nullptr
};
