#include <boss.h>
#if BOSS_NEED_ADDON_ZIPA | BOSS_NEED_ADDON_PNG

// ZIPA와 libpng에서 사용하는 공통 zlib. Win32 호출 규약만 맞춥니다.
#if BOSS_WINDOWS && !BOSS_NEED_FORCED_FAKEWIN
    #define ZLIB_WINAPI
#endif
#define _ZIP_ZIP64

#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/adler32.c>
#undef DO1
#undef DO8
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/compress.c>
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/crc32.c>
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/deflate.c>
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/infback.c>
#undef PULLBYTE
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/inffast.c>
#define fixedtables fixedtables_inflate_BOSS
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/inflate.c>
#undef fixedtables
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/inftrees.c>
// zlib 1.2.11은 압축 단계 0에서 빈 블록의 원본 포인터로 NULL을 전달할 수 있습니다.
#ifdef HAVE_MEMCPY
    #undef zmemcpy
    #define zmemcpy(dst, src, len) do { if((len) != 0) memcpy((dst), (src), (len)); } while(0)
#endif
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/trees.c>
#undef zmemcpy
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/uncompr.c>
#include <addon/ziparchive-4.6.7_for_boss/ZipArchive/zlib/zutil.c>

#endif
