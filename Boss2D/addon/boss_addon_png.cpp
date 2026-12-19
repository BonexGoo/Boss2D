#include <boss.h>

#if defined(BOSS_NEED_ADDON_PNG) && (BOSS_NEED_ADDON_PNG != 0 && BOSS_NEED_ADDON_PNG != 1)
    #error BOSS_NEED_ADDON_PNG macro is invalid use
#endif

bool __LINK_ADDON_PNG__() {return true;}

#if BOSS_NEED_ADDON_PNG

#include "boss_addon_png.hpp"
#include <format/boss_bmp.hpp>

// 등록과정
namespace BOSS
{
    BOSS_DECLARE_ADDON_FUNCTION(Png, Create, id_png, id_bitmap_read, sint32)
    BOSS_DECLARE_ADDON_FUNCTION(Png, Release, void, id_png)
    BOSS_DECLARE_ADDON_FUNCTION(Png, GetLength, sint32, id_png)
    BOSS_DECLARE_ADDON_FUNCTION(Png, GetBits, bytes, id_png)
    BOSS_DECLARE_ADDON_FUNCTION(Png, ToBmp, id_bitmap, bytes, sint32, bool, bool)

    static autorun Bind_AddOn_Png()
    {
        Core_AddOn_Png_Create() = Customized_AddOn_Png_Create;
        Core_AddOn_Png_Release() = Customized_AddOn_Png_Release;
        Core_AddOn_Png_GetLength() = Customized_AddOn_Png_GetLength;
        Core_AddOn_Png_GetBits() = Customized_AddOn_Png_GetBits;
        Core_AddOn_Png_ToBmp() = Customized_AddOn_Png_ToBmp;
        return true;
    }
    static autorun _ = Bind_AddOn_Png();
}

// 구현부
namespace BOSS
{
    // 32비트 BMP 기준 픽셀 버퍼를 최대 256 MiB로 제한
    static const uint32 MaxPngSide = 32768;
    static const uint32 MaxPngPixels = 64 * 1024 * 1024;

    static bool ValidPngSize(uint32 width, uint32 height)
    {
        return 0 < width && width <= MaxPngSide && 0 < height && height <= MaxPngSide
            && width <= MaxPngPixels / height;
    }

    static void PNGCBAPI PngError(png_structp png, png_const_charp)
    {
        png_longjmp(png, 1);
    }

    static void PNGCBAPI PngWarning(png_structp, png_const_charp) {}

    void PNGCBAPI PngReader::Read(png_structp png, png_bytep dst, png_size_t size)
    {
        PngReader* Self = (PngReader*) png_get_io_ptr(png);
        if(size > (png_size_t) Self->mRemaining)
            png_error(png, "Incomplete PNG");
        Memory::Copy(dst, Self->mNext, (sint32) size);
        Self->mNext += size;
        Self->mRemaining -= (sint32) size;
    }

    bool PngReader::Decode(png_structp png, png_infop info, bool mustbetruecolor, bool allowmissingend)
    {
        if(setjmp(png_jmpbuf(png))) return false;
        png_set_read_fn(png, this, Read);
        png_set_user_limits(png, MaxPngSide, MaxPngSide);
        png_set_crc_action(png, PNG_CRC_ERROR_QUIT, PNG_CRC_ERROR_QUIT);
        #ifdef PNG_BENIGN_ERRORS_SUPPORTED
            png_set_benign_errors(png, 0);
        #endif
        png_read_info(png, info);

        png_uint_32 Width, Height;
        int Depth, Type;
        if(!png_get_IHDR(png, info, &Width, &Height, &Depth, &Type, nullptr, nullptr, nullptr)
            || !ValidPngSize(Width, Height)) return false;

        // 알파값은 색상에 곱하지 않고 그대로 유지
        const bool HasTRNS = png_get_valid(png, info, PNG_INFO_tRNS) != 0;
        const bool HasAlpha = HasTRNS || (Type & PNG_COLOR_MASK_ALPHA) != 0;
        const sint32 Channels = (mustbetruecolor || HasAlpha)? 4 : 3;
        if(Depth == 16) png_set_strip_16(png);
        if(Type == PNG_COLOR_TYPE_PALETTE) png_set_palette_to_rgb(png);
        if(Type == PNG_COLOR_TYPE_GRAY && Depth < 8) png_set_expand_gray_1_2_4_to_8(png);
        if(HasTRNS) png_set_tRNS_to_alpha(png);
        if(Type == PNG_COLOR_TYPE_GRAY || Type == PNG_COLOR_TYPE_GRAY_ALPHA)
            png_set_gray_to_rgb(png);
        if(Channels == 4 && !HasAlpha) png_set_add_alpha(png, 0xFF, PNG_FILLER_AFTER);
        png_set_bgr(png);
        const int Passes = png_set_interlace_handling(png);
        png_read_update_info(png, info);
        if(png_get_bit_depth(png, info) != 8 || png_get_channels(png, info) != Channels
            || png_get_rowbytes(png, info) != Width * Channels) return false;

        // BMP는 아래 행부터 저장하며 각 행은 4바이트 단위로 정렬
        const sint32 Stride = ((sint32) Width * Channels + 3) & ~3;
        mBitmap = Bmp::Create(Channels, (sint32) Width, (sint32) Height);
        if(!mBitmap) return false;
        uint08* Bits = Bmp::GetBits(mBitmap);
        if(Passes > 1 || Stride != (sint32) Width * Channels)
            Memory::Set(Bits, 0, Stride * (sint32) Height);
        for(int p = 0; p < Passes; ++p)
        for(sint32 y = (sint32) Height - 1; 0 <= y; --y)
            png_read_row(png, Bits + y * Stride, nullptr);

        // 최종 행과 IDAT CRC를 libpng가 모두 읽은 뒤, 잘린 IEND만 메모리에서 보완
        // 원본 데이터와 나머지 청크는 손대지 않음
        static const uint08 IEND[] = {0, 0, 0, 0, 'I', 'E', 'N', 'D', 0xAE, 0x42, 0x60, 0x82};
        if(allowmissingend && mRemaining < (sint32) sizeof(IEND)
            && (!mRemaining || !Memory::Compare(mNext, IEND, mRemaining)))
        {
            mNext = IEND;
            mRemaining = sizeof(IEND);
        }
        png_read_end(png, info);
        return true;
    }

    id_bitmap Customized_AddOn_Png_ToBmp(bytes png, sint32 length, bool mustbetruecolor, bool allowmissingend)
    {
        if(!png || length < 8 || png_sig_cmp(png, 0, 8)) return nullptr;
        png_structp Png = png_create_read_struct(PNG_LIBPNG_VER_STRING, nullptr, PngError, PngWarning);
        if(!Png) return nullptr;
        png_infop Info = png_create_info_struct(Png);
        PngReader Reader = {png, length, nullptr};
        const bool Ok = Info && Reader.Decode(Png, Info, mustbetruecolor, allowmissingend);
        png_destroy_read_struct(&Png, &Info, nullptr);
        if(Ok) return Reader.mBitmap;
        if(Reader.mBitmap) Bmp::Remove(Reader.mBitmap);
        return nullptr;
    }

    void PNGCBAPI PngWriter::Write(png_structp png, png_bytep src, png_size_t size)
    {
        PngWriter* Self = (PngWriter*) png_get_io_ptr(png);
        const sint32 MaxEncoded = 512 * 1024 * 1024;
        if(size > (png_size_t) (MaxEncoded - Self->mLength))
            png_error(png, "PNG too large");
        const sint32 Needed = Self->mLength + (sint32) size;
        if(!Self->mData) Self->mData = Buffer::Alloc(BOSS_DBG 8192);
        sint32 Capacity = Buffer::CountOf(Self->mData);
        if(Capacity < Needed)
        {
            while(Capacity < Needed) Capacity *= 2;
            Self->mData = Buffer::Realloc(BOSS_DBG Self->mData, Capacity);
        }
        Memory::Copy(((uint08*) Self->mData) + Self->mLength, src, (sint32) size);
        Self->mLength = Needed;
    }

    bool PngWriter::Encode(png_structp png, png_infop info, id_bitmap_read bmp, sint32 compression)
    {
        if(setjmp(png_jmpbuf(png))) return false;
        const sint32 Width = Bmp::GetWidth(bmp);
        const sint32 Height = Bmp::GetHeight(bmp);
        const sint32 Channels = Bmp::GetBitCount(bmp) / 8;
        const sint32 Stride = (Width * Channels + 3) & ~3;
        if(Bmp::GetImageSize(bmp) < (uint32) (Stride * Height)) return false;

        png_set_write_fn(png, this, Write, nullptr);
        png_set_compression_level(png, compression);
        png_set_IHDR(png, info, Width, Height, 8,
            (Channels == 4)? PNG_COLOR_TYPE_RGB_ALPHA : PNG_COLOR_TYPE_RGB,
            PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_BASE, PNG_FILTER_TYPE_BASE);
        png_write_info(png, info);
        png_set_bgr(png);
        bytes Bits = Bmp::GetBits(bmp);
        for(sint32 y = Height - 1; 0 <= y; --y)
            png_write_row(png, Bits + y * Stride);
        png_write_end(png, info);
        return 0 < mLength;
    }

    id_png Customized_AddOn_Png_Create(id_bitmap_read bmp, sint32 compression)
    {
        if(!bmp || compression < 0 || 9 < compression) return nullptr;
        if(Bmp::GetBitCount(bmp) != 24 && Bmp::GetBitCount(bmp) != 32) return nullptr;
        if(!ValidPngSize(Bmp::GetWidth(bmp), Bmp::GetHeight(bmp))) return nullptr;

        png_structp Png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, PngError, PngWarning);
        if(!Png) return nullptr;
        png_infop Info = png_create_info_struct(Png);
        PngWriter Writer = {nullptr, 0};
        const bool Ok = Info && Writer.Encode(Png, Info, bmp, compression);
        png_destroy_write_struct(&Png, &Info);
        if(Ok) return (id_png) Buffer::Realloc(BOSS_DBG Writer.mData, Writer.mLength);
        Buffer::Free(Writer.mData);
        return nullptr;
    }

    void Customized_AddOn_Png_Release(id_png png)
    {
        Buffer::Free((buffer) png);
    }

    sint32 Customized_AddOn_Png_GetLength(id_png png)
    {
        return (png)? Buffer::CountOf((buffer) png) : 0;
    }

    bytes Customized_AddOn_Png_GetBits(id_png png)
    {
        return (bytes) png;
    }
}

#endif
