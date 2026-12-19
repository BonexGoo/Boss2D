#pragma once
#include <boss.h>
#include <addon/boss_integration_opencv-3.1.0_3rdparty_libpng.h>
#include <boss.hpp>

namespace BOSS
{
    // setjmp를 호출하는 함수 바깥에 입출력 상태와 해제할 자원을 보관
    struct PngReader
    {
        bytes mNext;
        sint32 mRemaining;
        id_bitmap mBitmap;

        static void PNGCBAPI Read(png_structp png, png_bytep dst, png_size_t size);
        bool Decode(png_structp png, png_infop info, bool mustbetruecolor, bool allowmissingend);
    };

    struct PngWriter
    {
        buffer mData;
        sint32 mLength;

        static void PNGCBAPI Write(png_structp png, png_bytep src, png_size_t size);
        bool Encode(png_structp png, png_infop info, id_bitmap_read bmp, sint32 compression);
    };
}
