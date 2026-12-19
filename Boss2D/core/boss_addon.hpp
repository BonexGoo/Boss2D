#pragma once
#include <boss_view.hpp>

namespace BOSS
{
    BOSS_DECLARE_ID(id_acc);
    BOSS_DECLARE_ID(id_abc);
    BOSS_DECLARE_ID(id_alpr);
    BOSS_DECLARE_ID(id_curl);
    BOSS_DECLARE_ID(id_dlib);
    BOSS_DECLARE_ID(id_freetype);
    BOSS_DECLARE_ID(id_git);
    BOSS_DECLARE_ID(id_h264);
    BOSS_DECLARE_ID(id_jpg);
    BOSS_DECLARE_ID(id_md5);
    BOSS_DECLARE_ID(id_opencv);
    BOSS_DECLARE_ID(id_png);
    BOSS_DECLARE_ID(id_psd);
    BOSS_DECLARE_ID(id_tesseract);
    BOSS_DECLARE_ID(id_tif);
    BOSS_DECLARE_ID(id_webrtc);
    BOSS_DECLARE_ID(id_websocket);
    BOSS_DECLARE_ID(id_zip);
    BOSS_DECLARE_ID(id_zipa);

    /// @brief 애드온지원
    class AddOn
    {
    public:
        /// @brief AAC연동
        class Aac
        {
        public:
            static id_acc Create(sint32 bitrate, sint32 channel, sint32 samplerate);
            static void Release(id_acc acc);
            static void EncodeTo(id_acc acc, bytes pcm, sint32 length, id_flash flash, uint64 timems);
            static void SilenceTo(id_acc acc, id_flash flash, uint64 timems);
        };

        /// @brief ABC연동
        class Abc
        {
        public:
            enum ButtonState {BS_InHovering, BS_OutHovering, BS_Pressed, BS_Dragging, BS_InReleased, BS_OutReleased};
            typedef void (*ButtonCB)(payload data, chars name, sint32 x, sint32 y, sint32 r, ButtonState state);

        public:
            static id_abc Create(chars abcpath);
            static void Release(id_abc abc);
            static void SetColor(id_abc abc, chars child, double r, double g, double b);
            static void SetHidden(id_abc abc, chars child, bool hidden);
            static void SetMatrix(id_abc abc, chars child, const double* m16);
            static void Render(id_abc abc, sint32 x, sint32 y, sint32 w, sint32 h,
                ButtonCB cb = nullptr, payload data = nullptr);
        };

        /// @brief ALPR연동
        class Alpr
        {
        public:
            static id_alpr Create(chars country = "", h_view listener = h_view::null());
            static void Release(id_alpr alpr);
            static chars Recognize(id_alpr alpr, id_bitmap_read bitmap);
            static chars Summary(chars recognizedtext);
        };

        /// @brief CURL연동
        class Curl
        {
        public:
            typedef boss_size_t (*CurlReadCB)(void* ptr, boss_size_t size, boss_size_t nitems, payload data);
            typedef void (*SearchCB)(payload data, chars name, sint32 size, id_clock clock);
            enum SendType {ST_NoSend, ST_Put, ST_Post};

        public:
            static id_curl Create(sint32 timeout = -1);
            static id_curl CreateForUser(chars username, chars password, sint32 timeout = -1);
            static id_curl Clone(id_curl curl);
            static void Release(id_curl curl);
            static chars GetString(id_curl curl, chars url,
                chars headerdata = nullptr, SendType sendtype = ST_NoSend, chars senddata = nullptr, sint32 datalen = -1);
            static bytes GetBytes(id_curl curl, chars url, sint32* getsize, Strings* getresponse = nullptr,
                chars headerdata = nullptr, SendType sendtype = ST_NoSend, chars senddata = nullptr, sint32 datalen = -1);
            static chars GetRedirectUrl(id_curl curl, chars url, sint32 successcode,
                chars headerdata = nullptr, SendType sendtype = ST_NoSend, chars senddata = nullptr, sint32 datalen = -1);
            static void SendStream(id_curl curl, chars url, CurlReadCB cb, payload data);
            static bool SendMail(id_curl curl, chars url, CurlReadCB cb, payload data, chars from, chars to, chars cc);
            static bool FtpUpload(id_curl curl, chars url, chars filename, buffer data);
            static buffer FtpDownload(id_curl curl, chars url, chars filename);
            static bool FtpDelete(id_curl curl, chars url, chars filename);
            static bool FtpCreateFolder(id_curl curl, chars url, chars dirname);
            static bool FtpDeleteFolder(id_curl curl, chars url, chars dirname);
            static sint32 FtpSearch(id_curl curl, chars url, chars dirname, SearchCB cb, payload data);
        };

        /// @brief DLIB연동
        class Dlib
        {
        public:
            enum FaceLandmark68Type {FLT_All_68_Dots,
                FLT_Jaw_17_Dots,
                FLT_LeftEyeBrow_5_Dots, FLT_RightEyeBrow_5_Dots,
                FLT_Nose_9_Dots,
                FLT_LeftEye_6_Dots, FLT_RightEye_6_Dots,
                FLT_Mouth_20_Dots};

        public:
            static id_dlib Create(chars trainpath); // shape_predictor_68_face_landmarks.dat
            static void Release(id_dlib dlib);
            static sint32 Update(id_dlib dlib, id_bitmap_read bmp24);
            static const point64* GetFaceLandmark(id_dlib dlib, sint32 index, FaceLandmark68Type type);
        };

        /// @brief FREETYPE연동
        class FreeType
        {
        public:
            static id_freetype Create(buffer ttf, chars nickname);
            static id_freetype_read Get(chars nickname);
            static void Release(id_freetype freetype);
            static id_bitmap ToBmp(id_freetype_read freetype, sint32 height, uint32 code);
            static void GetInfo(id_freetype_read freetype, sint32 height, uint32 code, sint32* width = nullptr, sint32* ascent = nullptr, sint32* descent = nullptr);
        };

        /// @brief GIT연동
        class Git
        {
        public:
            enum GitProgressType {GPT_DownloadPack, GPT_DownloadTip, GPT_InflateFile};
            typedef void (*ProgressCB)(payload, GitProgressType, chars);

        public:
            static id_git Create(chars rootpath, chars sshname, chars id, chars password);
            static void Release(id_git git);
            static void Update(id_git git, ProgressCB cb = nullptr, payload data = nullptr);
        };

        /// @brief H264연동
        class H264
        {
        public:
            static id_h264 CreateEncoder(sint32 width, sint32 height, bool fastmode);
            static id_h264 CreateDecoder(void);
            static void Release(id_h264 h264);
            static void EncodeOnce(id_h264 h264, const uint32* rgba, id_flash flash, uint64 timems);
            static id_bitmap DecodeBitmapOnce(id_h264 h264, id_flash flash, uint64 settimems = 0, uint64* gettimems = nullptr);
            static id_texture DecodeTextureOnce(id_h264 h264, id_flash flash, uint64 settimems = 0, uint64* gettimems = nullptr);
            static void DecodeSeek(id_h264 h264, id_flash flash, uint64 timems);
        };

        /// @brief JPG연동
        class Jpg
        {
        public:
            static id_jpg Create(id_bitmap_read bmp, sint32 quality = 100);
            static void Release(id_jpg jpg);
            static sint32 GetLength(id_jpg jpg);
            static bytes GetBits(id_jpg jpg);
            static id_bitmap ToBmp(bytes jpg, sint32 length);
        };

        /// @brief OGG연동
        class Ogg
        {
        public:
            typedef void (*PcmCreateCB)(sint32 channel, sint32 sample_rate, sint32 sample_size, payload data);
            typedef sint32 (*PcmWriteCB)(void* ptr, boss_size_t size, payload data);

        public:
            static void ToPcmStream(id_file_read oggfile, PcmCreateCB ccb, PcmWriteCB wcb, payload data);
        };

        /// @brief OpenCV연동
        class OpenCV
        {
        public:
            typedef void (*FindContoursCB)(sint32 count, const point64* dots, payload data);
            typedef void (*HoughLinesCB)(const point64f dot1, const point64f dot2, payload data);
            typedef void (*HoughCirclesCB)(const point64f dot, const float radius, payload data);

        public:
            static id_opencv Create(void);
            static void Release(id_opencv opencv);
            static void SetMOG2(id_opencv opencv, bool enable, sint32 history = 500, double threshold = 16, bool shadows = true);
            static void SetCanny(id_opencv opencv, bool enable, double low = 125, double high = 125 * 3, sint32 aperture = 3);
            static void Update(id_opencv opencv, id_bitmap_read bmp);
            static id_bitmap GetUpdatedImage(id_opencv opencv);
            static void GetFindContours(id_opencv opencv, FindContoursCB cb, payload data = nullptr);
            static void GetHoughLines(id_opencv opencv, HoughLinesCB cb, payload data = nullptr);
            static void GetHoughCircles(id_opencv opencv, HoughCirclesCB cb, payload data = nullptr);
        };

        /// @brief PNG연동
        class Png
        {
        public:
            // 압축 단계 0~9. GetBits의 반환값은 Release 전까지 유효
            static id_png Create(id_bitmap_read bmp, sint32 compression = 6);
            static void Release(id_png png);
            static sint32 GetLength(id_png png);
            static bytes GetBits(id_png png);
            // 입력은 파일 전체와 바이트 수. 성공 시 Bmp::Remove로 해제, 실패 시 nullptr
            // allowmissingend는 정상 픽셀과 IDAT CRC 뒤에 IEND만 잘린 파일을 허용
            static id_bitmap ToBmp(bytes png, sint32 length, bool mustbetruecolor = true, bool allowmissingend = false);
        };

        /// @brief Psd연동
        class Psd
        {
        public:
            static id_psd Create(uint32 width, uint32 height);
            static void Release(id_psd psd);
            static void Insert(id_psd psd, chars layername, id_bitmap_read bmp, sint32 x, sint32 y);
            static buffer Build(id_psd psd);
        };

        /// @brief SSL연동
        class Ssl
        {
        public:
            static id_md5 CreateMD5(void);
            static chars ReleaseMD5(id_md5 md5);
            static void UpdateMD5(id_md5 md5, bytes binary, sint32 length);
            static chars ToMD5(bytes binary, sint32 length);
            static chars ToSHA256(bytes binary, sint32 length, bool base64);
            static chars ToBASE64(bytes binary, sint32 length);
            static buffer FromBASE64(chars base64);
            // buffer 결과는 실패 시 nullptr. 크기는 Buffer::CountOf, 해제는 SecureFree 사용
            // AES-128-CBC 호환용. key와 iv는 각각 16바이트, base64가 false이면 16진수
            static chars ToAES128(bytes binary, sint32 length, bool base64, chars key, chars iv);
            static buffer FromAES128(chars cipher, bool base64, chars key, chars iv);
            // AES-256-GCM. 32바이트 키, 결과는 nonce(12) + 암호문 + tag(16). nonce는 자동 생성
            static buffer ToAES256GCM(bytes binary, sint32 length, bytes key, sint32 keylength,
                bytes aad = nullptr, sint32 aadlength = 0);
            // 동일한 키와 추가 인증 데이터(AAD) 사용. 인증 실패 시 nullptr
            static buffer FromAES256GCM(bytes packet, sint32 length, bytes key, sint32 keylength,
                bytes aad = nullptr, sint32 aadlength = 0);
            // 암호용 난수. length는 1 이상
            static buffer GenRandom(sint32 length);
            // HMAC-SHA256 원시 바이트 32개
            static buffer ToHMACSHA256(bytes binary, sint32 length, bytes key, sint32 keylength);
            // PBKDF2-HMAC-SHA256. 반복 횟수와 파생 키의 바이트 수는 1 이상
            static buffer PBKDF2SHA256(bytes password, sint32 passlength, bytes salt, sint32 saltlength,
                sint32 iterations, sint32 length = 32);
            // SSL에서 받은 바이트 버퍼를 지우고 해제. nullptr 허용
            static void SecureFree(buffer data);
            static chars GenUUID();
        };

        /// @brief TESSERACT연동
        class Tesseract
        {
        public:
            static id_tesseract Create(chars tifpath, chars otherpath, chars filepath);
            static void Release(id_tesseract tesseract);
            static void Training(id_tesseract tesseract, chars workname);
        };

        /// @brief TIF연동
        class Tif
        {
        public:
            static id_tif Create(id_bitmap_read bmp);
            static void Release(id_tif tif);
            static id_bitmap ToBmp(bytes tif, sint32 length);
        };

        /// @brief WEBRTC연동
        class WebRtc
        {
        public:
            static id_webrtc OpenForOffer(bool video, bool audio, bool data);
            static id_webrtc OpenForAnswer(chars offer_sdp);
            static bool BindWithAnswer(id_webrtc offer_webrtc, chars answer_sdp);
            static void Close(id_webrtc webrtc);
            static void SetMute(id_webrtc answer_webrtc, bool on);
            static void SendData(id_webrtc webrtc, bytes data, sint32 len);
        };

        /// @brief WEBSOCKET연동
        class WebSocket
        {
        public:
            static id_websocket Create(chars url);
            static void Release(id_websocket websocket);
            static bool IsConnected(id_websocket websocket);
            static void SendString(id_websocket websocket, chars text);
            static void SendBinary(id_websocket websocket, bytes data, sint32 len);
            static sint32 GetRecvCount(id_websocket websocket);
            static chars RecvStringOnce(id_websocket websocket);
        };

        /// @brief ZIP연동
        class Zip
        {
        public:
            static id_zip OpenForBuffer(bytes buf, uint64 length, sint32* filecount = nullptr, chars password = nullptr);
            static id_zip OpenForFD(sint32 fd, sint32* filecount = nullptr, chars password = nullptr);
            static void Close(id_zip zip);
            static buffer ToBuffer(id_zip zip, sint32 fileindex);
            static chars GetFileInfo(id_zip zip, sint32 fileindex, uint64* filesize = nullptr,
                bool* isdir = nullptr, uint64* ctime = nullptr, uint64* mtime = nullptr, uint64* atime = nullptr,
                bool* archive = nullptr, bool* hidden = nullptr, bool* readonly = nullptr, bool* system = nullptr);
        };

        /// @brief ZIPA연동
        class Zipa
        {
        public:
            // 단일 ZIP파일인 경우엔 L"*.zip"을 zippath로 전달
            // 분할 ZIP파일인 경우엔 L"*.zip.001"에서 L"*.zip.010"까지 존재하는 경우 L"*.zip.010"을 zippath로 전달
            static id_zipa Open(wchars zippath, sint32* filecount = nullptr, chars extension = ".zip");
            static void Close(id_zipa zipa);
            static bool ExtractFile(id_zipa zipa, sint32 fileindex, wchars newzippath = nullptr);
            static buffer ToBuffer(id_zipa zipa, sint32 fileindex);
            static chars GetFileInfo(id_zipa zipa, sint32 fileindex, uint64* filesize = nullptr,
                bool* isdir = nullptr, uint64* ctime = nullptr, uint64* mtime = nullptr, uint64* atime = nullptr,
                bool* archive = nullptr, bool* hidden = nullptr, bool* readonly = nullptr, bool* system = nullptr);
            static buffer Deflate(bytes binary, sint32 length);
            static buffer Inflate(bytes binary, sint32 length, sint32 hint = 0);
        };
    };
}
