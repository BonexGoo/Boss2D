#include <boss.h>

#if !defined(BOSS_NEED_ADDON_SSL) || (BOSS_NEED_ADDON_SSL != 0 && BOSS_NEED_ADDON_SSL != 1)
    #error BOSS_NEED_ADDON_SSL macro is invalid use
#endif
bool __LINK_ADDON_SSL__() {return true;} // 링크옵션 /OPT:NOREF가 안되서 임시코드

#if BOSS_NEED_ADDON_SSL

#include <mutex>
#include "boss_addon_ssl.hpp"

extern "C"
{
    #include <addon/openssl-1.1.1a_for_boss/include/openssl/crypto.h>
    #include <addon/openssl-1.1.1a_for_boss/include/openssl/aes.h>
    #include <addon/openssl-1.1.1a_for_boss/include/openssl/evp.h>
    #include <addon/openssl-1.1.1a_for_boss/include/openssl/sha.h>
    #include <addon/openssl-1.1.1a_for_boss/include/openssl/hmac.h>
    #include <addon/openssl-1.1.1a_for_boss/include/openssl/rand.h>
}

#include <boss.hpp>

// 등록과정
namespace BOSS
{
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, CreateMD5, id_md5, void)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, ReleaseMD5, chars, id_md5)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, UpdateMD5, void, id_md5, bytes, sint32)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, ToMD5, chars, bytes, sint32)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, ToSHA256, chars, bytes, sint32, bool)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, ToBASE64, chars, bytes, sint32)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, FromBASE64, buffer, chars)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, ToAES128, chars, bytes, sint32, bool, chars, chars)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, FromAES128, buffer, chars, bool, chars, chars)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, ToAES256GCM, buffer, bytes, sint32, bytes, sint32, bytes, sint32)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, FromAES256GCM, buffer, bytes, sint32, bytes, sint32, bytes, sint32)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, GenRandom, buffer, sint32)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, ToHMACSHA256, buffer, bytes, sint32, bytes, sint32)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, PBKDF2SHA256, buffer, bytes, sint32, bytes, sint32, sint32, sint32)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, SecureFree, void, buffer)
    BOSS_DECLARE_ADDON_FUNCTION(Ssl, GenUUID, chars, void)

    static autorun Bind_AddOn_Ssl()
    {
        Core_AddOn_Ssl_CreateMD5() = Customized_AddOn_Ssl_CreateMD5;
        Core_AddOn_Ssl_ReleaseMD5() = Customized_AddOn_Ssl_ReleaseMD5;
        Core_AddOn_Ssl_UpdateMD5() = Customized_AddOn_Ssl_UpdateMD5;
        Core_AddOn_Ssl_ToMD5() = Customized_AddOn_Ssl_ToMD5;
        Core_AddOn_Ssl_ToSHA256() = Customized_AddOn_Ssl_ToSHA256;
        Core_AddOn_Ssl_ToBASE64() = Customized_AddOn_Ssl_ToBASE64;
        Core_AddOn_Ssl_FromBASE64() = Customized_AddOn_Ssl_FromBASE64;
        Core_AddOn_Ssl_ToAES128() = Customized_AddOn_Ssl_ToAES128;
        Core_AddOn_Ssl_FromAES128() = Customized_AddOn_Ssl_FromAES128;
        Core_AddOn_Ssl_ToAES256GCM() = Customized_AddOn_Ssl_ToAES256GCM;
        Core_AddOn_Ssl_FromAES256GCM() = Customized_AddOn_Ssl_FromAES256GCM;
        Core_AddOn_Ssl_GenRandom() = Customized_AddOn_Ssl_GenRandom;
        Core_AddOn_Ssl_ToHMACSHA256() = Customized_AddOn_Ssl_ToHMACSHA256;
        Core_AddOn_Ssl_PBKDF2SHA256() = Customized_AddOn_Ssl_PBKDF2SHA256;
        Core_AddOn_Ssl_SecureFree() = Customized_AddOn_Ssl_SecureFree;
        Core_AddOn_Ssl_GenUUID() = Customized_AddOn_Ssl_GenUUID;
        return true;
    }
    static autorun _ = Bind_AddOn_Ssl();
}

// 구현부
namespace BOSS
{
    namespace
    {
        // Buffer 헤더와 EVP 여유 공간, String 내부의 2배 확장을 고려
        const sint32 MaxBufferSize = 0x7FFFFF00;
        const sint32 MaxTextSize = 0x3FFFFFFF;
        const sint32 NonceSize = 12;
        const sint32 TagSize = 16;
        const sint32 PacketOverhead = NonceSize + TagSize;

        bool ValidInput(bytes data, sint32 length)
        {
            return 0 <= length && length <= MaxBufferSize && (data || !length);
        }

        // 동봉 OpenSSL은 OPENSSL_THREADS 없이도 빌드되므로 공용 상태 접근을 직렬화
        std::mutex& CryptoMutex()
        {
            static std::mutex Instance;
            return Instance;
        }

        bool FillRandom(uint08* dst, sint32 length)
        {
            std::lock_guard<std::mutex> Lock(CryptoMutex());
            return RAND_bytes(dst, length) == 1;
        }

        sint32 HexDigit(char c)
        {
            if('0' <= c && c <= '9') return c - '0';
            if('a' <= c && c <= 'f') return c - 'a' + 10;
            if('A' <= c && c <= 'F') return c - 'A' + 10;
            return -1;
        }

        buffer HexDecode(chars text)
        {
            const size_t Length = boss_strlen(text);
            if(!Length || Length > MaxTextSize || Length % 2) return nullptr;
            buffer Result = Buffer::Alloc(BOSS_DBG (sint32) Length / 2);
            for(size_t i = 0; i < Length; i += 2)
            {
                const sint32 Hi = HexDigit(text[i]);
                const sint32 Lo = HexDigit(text[i + 1]);
                if(Hi < 0 || Lo < 0)
                {
                    Buffer::Free(Result);
                    return nullptr;
                }
                ((uint08*) Result)[i / 2] = (uint08) (Hi * 16 + Lo);
            }
            return Result;
        }

        String HexEncode(bytes data, sint32 length)
        {
            if(length > MaxTextSize / 2) return String();
            static const char Digits[] = "0123456789abcdef";
            chararray Text;
            char* Dst = Text.AtDumping(0, 2 * length + 1);
            for(sint32 i = 0; i < length; ++i)
            {
                Dst[2 * i] = Digits[data[i] >> 4];
                Dst[2 * i + 1] = Digits[data[i] & 15];
            }
            Dst[2 * length] = '\0';
            return String(Text);
        }
    }

    size_t BASE64Class::CalcedDecodeLength(const char* b64input)
    {
        if(!b64input) return 0;
        const size_t Length = boss_strlen(b64input);
        if(!Length || Length > MaxTextSize || Length % 4) return 0;
        size_t Padding = 0;
        if(b64input[Length - 1] == '=')
            Padding = (b64input[Length - 2] == '=')? 2 : 1;
        for(size_t i = 0; i < Length - Padding; ++i)
        {
            const char C = b64input[i];
            if(!('A' <= C && C <= 'Z') && !('a' <= C && C <= 'z')
                && !('0' <= C && C <= '9') && C != '+' && C != '/') return 0;
        }
        return Length / 4 * 3 - Padding;
    }

    buffer BASE64Class::Base64Decode(chars b64message)
    {
        if(!b64message) return nullptr;
        if(!*b64message) return Buffer::Alloc(BOSS_DBG 0);
        const sint32 Size = (sint32) CalcedDecodeLength(b64message);
        if(!Size) return nullptr;
        // EVP_DecodeBlock은 '=' 패딩까지 포함해 4글자마다 3바이트를 기록
        const sint32 Groups = (Size + 2) / 3;
        buffer Result = Buffer::Alloc(BOSS_DBG Groups * 3);
        uint08* Dst = (uint08*) Result;
        if(EVP_DecodeBlock(Dst, (bytes) b64message, Groups * 4) != Groups * 3
            || (Size < Groups * 3 && Dst[Size] != 0)
            || (Size + 1 < Groups * 3 && Dst[Size + 1] != 0))
        {
            Customized_AddOn_Ssl_SecureFree(Result);
            return nullptr;
        }
        return Buffer::Realloc(BOSS_DBG Result, Size);
    }

    String BASE64Class::Base64Encode(bytes data, size_t length)
    {
        if(!data || !length || length > (MaxTextSize / 4) * 3) return String();
        const sint32 Size = ((sint32) length + 2) / 3 * 4;
        chararray Text;
        uint08* Dst = (uint08*) Text.AtDumping(0, Size + 1);
        if(EVP_EncodeBlock(Dst, data, (sint32) length) != Size) return String();
        return String(Text);
    }

    id_md5 Customized_AddOn_Ssl_CreateMD5(void)
    {
        MD5Class* NewMD5 = new MD5Class();

        if(!MD5_Init(&NewMD5->mCTX))
        {
            delete NewMD5;
            return nullptr;
        }

        return (id_md5) NewMD5;
    }

    chars Customized_AddOn_Ssl_ReleaseMD5(id_md5 md5)
    {
        MD5Class* OldMD5 = (MD5Class*) md5;
        if(!OldMD5) return "";

        MD5_Final(OldMD5->mDigest, &OldMD5->mCTX);
        OPENSSL_cleanse(&OldMD5->mCTX, sizeof(OldMD5->mCTX));

        static thread_local char Result[2 * MD5_DIGEST_LENGTH + 1];
        for(sint32 i = 0; i < MD5_DIGEST_LENGTH; ++i)
            boss_snprintf(&Result[2 * i], 3, "%02x", (uint32) OldMD5->mDigest[i]);
        delete OldMD5;
        return Result;
    }

    void Customized_AddOn_Ssl_UpdateMD5(id_md5 md5, bytes binary, sint32 length)
    {
        MD5Class* CurMD5 = (MD5Class*) md5;
        if(!CurMD5 || !ValidInput(binary, length)) return;

        MD5_Update(&CurMD5->mCTX, binary, length);
    }

    chars Customized_AddOn_Ssl_ToMD5(bytes binary, sint32 length)
    {
        unsigned char Digest[MD5_DIGEST_LENGTH];
        if(!ValidInput(binary, length)) return "";
        MD5(binary, length, Digest);

        static thread_local char Result[2 * MD5_DIGEST_LENGTH + 1];
        for(sint32 i = 0; i < MD5_DIGEST_LENGTH; ++i)
            boss_snprintf(&Result[2 * i], 3, "%02x", (uint32) Digest[i]);
        return Result;
    }

    chars Customized_AddOn_Ssl_ToSHA256(bytes binary, sint32 length, bool base64)
    {
        unsigned char Digest[SHA256_DIGEST_LENGTH];
        if(!ValidInput(binary, length)) return "";
        SHA256(binary, length, Digest);

        if(base64)
        {
            String& Result = *BOSS_STORAGE_SYS(String);
            Result = BASE64Class::Base64Encode(Digest, SHA256_DIGEST_LENGTH);
            return Result;
        }

        static thread_local char Result[2 * SHA256_DIGEST_LENGTH + 1];
        for(sint32 i = 0; i < SHA256_DIGEST_LENGTH; ++i)
            boss_snprintf(&Result[2 * i], 3, "%02x", (uint32) Digest[i]);
        return Result;
    }

    chars Customized_AddOn_Ssl_ToBASE64(bytes binary, sint32 length)
    {
        String& Result = *BOSS_STORAGE_SYS(String);
        if(!ValidInput(binary, length)) return "";
        Result = BASE64Class::Base64Encode(binary, length);
        return Result;
    }

    buffer Customized_AddOn_Ssl_FromBASE64(chars base64)
    {
        return BASE64Class::Base64Decode(base64);
    }

    void Customized_AddOn_Ssl_SecureFree(buffer data)
    {
        if(!data) return;
        OPENSSL_cleanse(data, (size_t) Buffer::CountOf(data));
        Buffer::Free(data);
    }

    buffer Customized_AddOn_Ssl_GenRandom(sint32 length)
    {
        if(length <= 0 || MaxBufferSize < length) return nullptr;
        buffer Result = Buffer::Alloc(BOSS_DBG length);
        if(FillRandom((uint08*) Result, length)) return Result;
        Customized_AddOn_Ssl_SecureFree(Result);
        return nullptr;
    }

    buffer Customized_AddOn_Ssl_ToHMACSHA256(bytes binary, sint32 length, bytes key, sint32 keylength)
    {
        if(!ValidInput(binary, length) || !ValidInput(key, keylength) || !keylength) return nullptr;
        std::lock_guard<std::mutex> Lock(CryptoMutex());
        buffer Result = Buffer::Alloc(BOSS_DBG SHA256_DIGEST_LENGTH);
        unsigned int Size = 0;
        if(HMAC(EVP_sha256(), key, keylength, binary, length, (uint08*) Result, &Size)
            && Size == SHA256_DIGEST_LENGTH) return Result;
        Customized_AddOn_Ssl_SecureFree(Result);
        return nullptr;
    }

    buffer Customized_AddOn_Ssl_PBKDF2SHA256(bytes password, sint32 passlength, bytes salt, sint32 saltlength,
        sint32 iterations, sint32 length)
    {
        if(!ValidInput(password, passlength) || !ValidInput(salt, saltlength) || !saltlength
            || iterations <= 0 || length <= 0 || MaxBufferSize < length) return nullptr;
        std::lock_guard<std::mutex> Lock(CryptoMutex());
        buffer Result = Buffer::Alloc(BOSS_DBG length);
        if(PKCS5_PBKDF2_HMAC((chars) password, passlength, salt, saltlength, iterations,
            EVP_sha256(), length, (uint08*) Result) == 1) return Result;
        Customized_AddOn_Ssl_SecureFree(Result);
        return nullptr;
    }

    static buffer AES128CBC(bool encrypt, bytes binary, sint32 length, chars key, chars iv)
    {
        if(!key || !iv || !ValidInput(binary, length)) return nullptr;
        if(!encrypt && (!length || length % AES_BLOCK_SIZE)) return nullptr;

        std::lock_guard<std::mutex> Lock(CryptoMutex());
        EVP_CIPHER_CTX* Ctx = EVP_CIPHER_CTX_new();
        if(!Ctx) return nullptr;
        buffer Result = Buffer::Alloc(BOSS_DBG length + EVP_MAX_BLOCK_LENGTH);
        uint08* Dst = (uint08*) Result;
        int Size = 0, Tail = 0;
        const bool Ok = EVP_CipherInit_ex(Ctx, EVP_aes_128_cbc(), nullptr, (bytes) key, (bytes) iv, encrypt) == 1
            && (!length || EVP_CipherUpdate(Ctx, Dst, &Size, binary, length) == 1)
            && EVP_CipherFinal_ex(Ctx, Dst + Size, &Tail) == 1;
        EVP_CIPHER_CTX_free(Ctx);
        if(Ok) return Buffer::Realloc(BOSS_DBG Result, Size + Tail);
        Customized_AddOn_Ssl_SecureFree(Result);
        return nullptr;
    }

    chars Customized_AddOn_Ssl_ToAES128(bytes binary, sint32 length, bool base64, chars key, chars iv)
    {
        const sint32 MaxSize = (base64)? MaxTextSize / 4 * 3 : MaxTextSize / 2;
        if(length > MaxSize - AES_BLOCK_SIZE) return "";
        buffer Cipher = AES128CBC(true, binary, length, key, iv);
        if(!Cipher) return "";
        // 기존 두 문자열 형식의 반환 버퍼 수명을 각각 유지
        String& Result = (base64)? *BOSS_STORAGE_SYS(String) : *BOSS_STORAGE_SYS(String);
        const sint32 Size = Buffer::CountOf(Cipher);
        Result = (base64)? BASE64Class::Base64Encode((bytes) Cipher, Size) : HexEncode((bytes) Cipher, Size);
        Buffer::Free(Cipher);
        return Result;
    }

    buffer Customized_AddOn_Ssl_FromAES128(chars cipher, bool base64, chars key, chars iv)
    {
        if(!cipher || !key || !iv) return nullptr;
        buffer Cipher = (base64)? BASE64Class::Base64Decode(cipher) : HexDecode(cipher);
        if(!Cipher) return nullptr;
        buffer Plain = AES128CBC(false, (bytes) Cipher, Buffer::CountOf(Cipher), key, iv);
        Buffer::Free(Cipher);
        return Plain;
    }

    // 패킷은 nonce(12) + 암호문 + tag(16). AAD는 패킷에 저장하지 않음
    static buffer AES256GCM(bool encrypt, bytes data, sint32 length, bytes key, sint32 keylength,
        bytes aad, sint32 aadlength)
    {
        if(!key || keylength != 32 || !ValidInput(data, length) || !ValidInput(aad, aadlength))
            return nullptr;
        if(!encrypt && length < PacketOverhead) return nullptr;

        const sint32 PayloadSize = (encrypt)? length : length - PacketOverhead;
        const sint32 ResultSize = (encrypt)? length + PacketOverhead : PayloadSize;
        buffer Result = Buffer::Alloc(BOSS_DBG ResultSize + EVP_MAX_BLOCK_LENGTH);
        uint08* Out = (uint08*) Result;
        const bytes Nonce = (encrypt)? Out : data;
        const bytes Src = (encrypt)? data : data + NonceSize;
        uint08* Dst = (encrypt)? Out + NonceSize : Out;

        std::lock_guard<std::mutex> Lock(CryptoMutex());
        EVP_CIPHER_CTX* Ctx = EVP_CIPHER_CTX_new();
        int Ignored = 0, Size = 0, Tail = 0;
        const bool Ok = Ctx
            && (!encrypt || RAND_bytes(Out, NonceSize) == 1)
            && EVP_CipherInit_ex(Ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr, encrypt) == 1
            && EVP_CIPHER_CTX_ctrl(Ctx, EVP_CTRL_GCM_SET_IVLEN, NonceSize, nullptr) == 1
            && EVP_CipherInit_ex(Ctx, nullptr, nullptr, key, Nonce, encrypt) == 1
            && (!aadlength || EVP_CipherUpdate(Ctx, nullptr, &Ignored, aad, aadlength) == 1)
            && (!PayloadSize || EVP_CipherUpdate(Ctx, Dst, &Size, Src, PayloadSize) == 1)
            && (encrypt || EVP_CIPHER_CTX_ctrl(Ctx, EVP_CTRL_GCM_SET_TAG, TagSize,
                const_cast<uint08*>(Src + PayloadSize)) == 1)
            && EVP_CipherFinal_ex(Ctx, Dst + Size, &Tail) == 1
            && Size + Tail == PayloadSize
            && (!encrypt || EVP_CIPHER_CTX_ctrl(Ctx, EVP_CTRL_GCM_GET_TAG, TagSize, Dst + PayloadSize) == 1);
        EVP_CIPHER_CTX_free(Ctx);
        if(Ok) return Buffer::Realloc(BOSS_DBG Result, ResultSize);
        // Final의 인증이 끝나기 전에는 평문을 반환하지 않음
        Customized_AddOn_Ssl_SecureFree(Result);
        return nullptr;
    }

    buffer Customized_AddOn_Ssl_ToAES256GCM(bytes binary, sint32 length, bytes key, sint32 keylength,
        bytes aad, sint32 aadlength)
    {
        return AES256GCM(true, binary, length, key, keylength, aad, aadlength);
    }

    buffer Customized_AddOn_Ssl_FromAES256GCM(bytes packet, sint32 length, bytes key, sint32 keylength,
        bytes aad, sint32 aadlength)
    {
        return AES256GCM(false, packet, length, key, keylength, aad, aadlength);
    }

    chars Customized_AddOn_Ssl_GenUUID(void)
    {
        String& Result = *BOSS_STORAGE_SYS(String);
        union
        {
            struct
            {
                uint32_t mTimeLow;
                uint16_t mTimeMid;
                uint16_t mTimeHighAndVersion;
                uint8_t mClkSeqHighRes;
                uint8_t mClkSeqLow;
                uint8_t mNode[6];
            };
            uint8_t mRnd[16];
        } NewUuid;

        if(FillRandom(NewUuid.mRnd, sizeof(NewUuid)))
        {
            // Refer Section 4.2 of RFC-4122
            // https://tools.ietf.org/html/rfc4122#section-4.2
            NewUuid.mClkSeqHighRes = (uint8_t) ((NewUuid.mClkSeqHighRes & 0x3F) | 0x80);
            NewUuid.mTimeHighAndVersion = (uint16_t) ((NewUuid.mTimeHighAndVersion & 0x0FFF) | 0x4000);
            Result = String::Format("%08x-%04x-%04x-%02x%02x-%02x%02x%02x%02x%02x%02x",
                NewUuid.mTimeLow, NewUuid.mTimeMid, NewUuid.mTimeHighAndVersion,
                NewUuid.mClkSeqHighRes, NewUuid.mClkSeqLow,
                NewUuid.mNode[0], NewUuid.mNode[1], NewUuid.mNode[2],
                NewUuid.mNode[3], NewUuid.mNode[4], NewUuid.mNode[5]);
        }
        else Result.Empty();
        return Result;
    }
}

#endif
