#include <boss.h>
#if BOSS_NEED_ADDON_PNG

#if BOSS_WINDOWS && !BOSS_NEED_FORCED_FAKEWIN
    #define ZLIB_WINAPI
#endif
#define BOSS_LIBPNG_BUILD
#include "boss_integration_opencv-3.1.0_3rdparty_libpng.h"

#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/png.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngerror.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngget.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngmem.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngread.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngrio.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngrtran.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngrutil.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngset.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngtrans.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngwio.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngwrite.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngwtran.c>
#include <addon/opencv-3.1.0_for_boss/3rdparty/libpng/pngwutil.c>

#endif
