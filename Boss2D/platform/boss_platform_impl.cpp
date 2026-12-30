#include <boss.hpp>
#include "boss_platform_impl.hpp"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <limits>

#if BOSS_WINDOWS
    #include <algorithm>
    #include <shlobj.h>
    #pragma comment(lib, "uuid.lib")
    #pragma comment(lib, "user32.lib")
    #pragma comment(lib, "gdi32.lib")
    #pragma comment(lib, "comdlg32.lib")
    #pragma comment(lib, "ole32.lib")
    #pragma comment(lib, "shell32.lib")
    #pragma comment(lib, "advapi32.lib")
    #include <mmsystem.h>
    #include <pdh.h>
    #pragma comment(lib, "pdh.lib")
    #include <psapi.h>
    #pragma comment(lib, "psapi.lib")
    #include <ctime>
    #include <cstdio>
    #include <cstring>
    #include <string>
#elif BOSS_LINUX
    #ifndef BOSS_SILENT_NIGHT_IS_ENABLED
        #include <gtk/gtk.h>
    #endif
    #include <arpa/inet.h>
    #include <sys/ioctl.h>
    #include <net/if.h>
    #include <ctime>
    #include <cstdio>
    #include <cstring>
    #include <string>
    #include <linux/rtc.h>
    #include <sys/stat.h>
    #include <fcntl.h>
    #include <unistd.h>
    #include <cerrno>
    #include <cstdlib>
#elif BOSS_IPHONE
    #include "ios/src/BossWebView.h"
#elif BOSS_ANDROID
    #include <sys/sysinfo.h>
    #include <jni.h>
#endif

#if BOSS_IPHONE
    extern void* GetIOSApplicationUIView();
#elif BOSS_ANDROID
    extern JNIEnv* GetAndroidJNIEnv();
    extern jobject GetAndroidApplicationActivity();
#endif

#if BOSS_WASM
    #include <emscripten.h>
    #include <stdio.h>
    #include <string>
    #include <uuid/uuid.h>
    extern void WaitForWasmReady();
    extern void WaitForWasmFlush();
#endif

namespace BOSS
{
    namespace PlatformImpl
    {
        // One opaque depth and the last layer of a sparse translucent ring for each pixel.
        // Zero means empty in both fields, so the dense buffers can be cleared together.
        struct DepthScene::Visibility
        {
            uint32 opaqueKey, topLayer;
        };

        struct DepthScene::Layer
        {
            uint32 key, color, next;
        };

        namespace
        {
            // Scale two pairs of 8-bit channels with round-to-nearest division by 255.
            uint32 ScaleDepthColor(uint32 color, uint32 factor)
            {
                const uint32 mask = 0x00FF00FFu;
                const uint32 rb = (color & mask) * factor + 0x00800080u;
                const uint32 ag = ((color >> 8) & mask) * factor + 0x00800080u;
                return (((rb + ((rb >> 8) & mask)) >> 8) & mask)
                    | ((ag + ((ag >> 8) & mask)) & 0xFF00FF00u);
            }

            uint32 OpaqueDepthColor(uint32 color, uint32 alpha)
            {
                if(alpha == 255) return color;
                const uint32 red = (((color >> 16) & 255) * 255 + alpha / 2) / alpha;
                const uint32 green = (((color >> 8) & 255) * 255 + alpha / 2) / alpha;
                const uint32 blue = ((color & 255) * 255 + alpha / 2) / alpha;
                return 0xFF000000u | (red << 16) | (green << 8) | blue;
            }

            uint32 DepthColorOver(uint32 front, uint32 back)
            {
                return front + ScaleDepthColor(back, 255 - (front >> 24));
            }
        }

        DepthScene::~DepthScene()
        {
            std::free(mPixels);
            std::free(mVisibility);
            std::free(mLayers);
        }

        bool DepthScene::Reset(const rect128& viewportPx)
        {
            const sint64 width = sint64(viewportPx.r) - viewportPx.l;
            const sint64 height = sint64(viewportPx.b) - viewportPx.t;
            const sint32 intMax = (std::numeric_limits<sint32>::max)();
            if(width <= 0 || height <= 0 || width > intMax / sint32(sizeof(uint32)) || height > intMax)
                return false;
            const uint64 count = uint64(width) * uint64(height);
            const uint64 maxBytes = (std::numeric_limits<std::ptrdiff_t>::max)();
            if(count > maxBytes / sizeof(Visibility))
                return false;
            if(count == uint64(mWidth) * mHeight)
            {
                std::memset(mPixels, 0, size_t(count) * sizeof(*mPixels));
                std::memset(mVisibility, 0, size_t(count) * sizeof(*mVisibility));
            }
            else
            {
                uint32* pixels = static_cast<uint32*>(std::calloc(size_t(count), sizeof(*mPixels)));
                if(!pixels) return false;
                Visibility* visibility = static_cast<Visibility*>(std::calloc(size_t(count), sizeof(*mVisibility)));
                if(!visibility)
                {
                    std::free(pixels);
                    return false;
                }
                std::free(mPixels);
                std::free(mVisibility);
                mPixels = pixels;
                mVisibility = visibility;
            }
            mViewport = viewportPx;
            mWidth = sint32(width);
            mHeight = sint32(height);
            mLastOrder = -1;
            mLayerCount = 0;
            return true;
        }

        bool DepthScene::ContainsRaster(sint32 x, sint32 y, sint32 width, sint32 height, sint32 stride) const
        {
            if(x < 0 || y < 0 || width <= 0 || height <= 0 || stride < width
                || x > mWidth - width || y > mHeight - height)
                return false;
            const uint64 extent = uint64(height - 1) * stride + width;
            return extent <= uint64((std::numeric_limits<std::ptrdiff_t>::max)()) / sizeof(uint32);
        }

        bool DepthScene::ReserveLayers(uint64 additional)
        {
            const uint64 required = uint64(mLayerCount) + additional;
            if(required <= mLayerCapacity) return true;
            // Handles are one-based uint32 indices. Check byte-size limits on 32-bit WASM too.
            const uint64 maxBytes = (std::numeric_limits<std::ptrdiff_t>::max)();
            const uint64 maxIndices = (std::numeric_limits<uint32>::max)();
            const uint64 limit = (maxBytes / sizeof(Layer) < maxIndices) ? maxBytes / sizeof(Layer) : maxIndices;
            if(required > limit) return false;
            uint64 capacity = uint64(mLayerCapacity) + mLayerCapacity / 2 + 64;
            if(capacity < required) capacity = required;
            if(capacity > limit) capacity = limit;
            Layer* layers = static_cast<Layer*>(std::realloc(mLayers, size_t(capacity) * sizeof(Layer)));
            if(!layers) return false;
            mLayers = layers;
            mLayerCapacity = uint32(capacity);
            return true;
        }

        bool DepthScene::Add(sint32 order, sint32 x, sint32 y, sint32 width, sint32 height,
            const uint32* pixels, sint32 stride)
        {
            if(!mPixels || order < 0 || order < mLastOrder) return false;
            // A clipped draw still participates in the caller's static submission order.
            if(width == 0 && height == 0 && !pixels)
            {
                mLastOrder = order;
                return true;
            }
            if(!pixels || !ContainsRaster(x, y, width, height, stride)) return false;

            // Reserve before changing any pixel. An opaque floor needs no layer storage.
            if(uint64(width) * height > mLayerCapacity - mLayerCount)
            {
                uint64 partial = 0;
                for(sint32 row = 0; row < height; ++row)
                {
                    const uint32* src = pixels + size_t(row) * stride;
                    for(sint32 col = 0; col < width; ++col)
                    {
                        const uint32 alpha = src[col] >> 24;
                        if(alpha && alpha < 255) ++partial;
                    }
                }
                if(!ReserveLayers(partial)) return false;
            }

            const uint32 key = uint32(order) + 1;
            for(sint32 row = 0; row < height; ++row)
            {
                const size_t offset = size_t(y + row) * mWidth + x;
                const uint32* src = pixels + size_t(row) * stride;
                uint32* dst = mPixels + offset;
                Visibility* visibility = mVisibility + offset;
                for(sint32 col = 0; col < width; ++col)
                {
                    const uint32 color = src[col];
                    const uint32 alpha = color >> 24;
                    if(alpha == 255)
                    {
                        dst[col] = color;
                        visibility[col] = {key, 0};
                    }
                    else if(alpha)
                    {
                        dst[col] = DepthColorOver(color, dst[col]);
                        const uint32 tail = visibility[col].topLayer;
                        const uint32 index = ++mLayerCount;
                        const uint32 first = tail ? mLayers[tail - 1].next : index;
                        mLayers[index - 1] = {key, color, first};
                        if(tail) mLayers[tail - 1].next = index;
                        visibility[col].topLayer = index;
                    }
                }
            }
            mLastOrder = order;
            return true;
        }

        void DepthScene::Filter(sint32 afterStatic, sint32 x, sint32 y, sint32 width, sint32 height,
            uint32* pixels, sint32 stride) const
        {
            if(!pixels || !ContainsRaster(x, y, width, height, stride)) return;
            if(afterStatic >= mLastOrder) return;
            const uint32 key = afterStatic < 0 ? 0 : uint32(afterStatic) + 1;
            for(sint32 row = 0; row < height; ++row)
            {
                const Visibility* visibility = mVisibility + size_t(y + row) * mWidth + x;
                uint32* dst = pixels + size_t(row) * stride;
                for(sint32 col = 0; col < width; ++col)
                {
                    const uint32 sprite = dst[col];
                    if(!sprite) continue;
                    const Visibility& v = visibility[col];
                    if(v.opaqueKey > key)
                    {
                        dst[col] = 0;
                        continue;
                    }
                    const uint32 tail = v.topLayer;
                    if(!tail || mLayers[tail - 1].key <= key) continue;
                    const Layer& front = mLayers[tail - 1];
                    uint32 index = front.next;
                    while(mLayers[index - 1].key <= key) index = mLayers[index - 1].next;
                    const uint32 alpha = sprite >> 24;
                    if(index == tail)
                    {
                        // Preserve the sprite's coverage. Transparent gaps already contain the glass.
                        dst[col] = ScaleDepthColor(front.color, alpha)
                            + ScaleDepthColor(sprite, 255 - (front.color >> 24));
                    }
                    else
                    {
                        // Replay each layer once in its original painter order. Premultiply only
                        // at the end so a soft sprite edge isn't quantized once per window.
                        uint32 color = OpaqueDepthColor(sprite, alpha);
                        while(index != tail)
                        {
                            const Layer& layer = mLayers[index - 1];
                            color = DepthColorOver(layer.color, color);
                            index = layer.next;
                        }
                        dst[col] = ScaleDepthColor(DepthColorOver(front.color, color), alpha);
                    }
                }
            }
        }

        ////////////////////////////////////////////////////////////////////////////////
        // 일반함수와 전역인스턴스
        ////////////////////////////////////////////////////////////////////////////////
        namespace Core
        {
            class ProcedureClass
            {
            public:
                ProcedureClass() {mID = -1; mCb = nullptr; mData = nullptr; mMsec = 1; mFrame = 0;}
                ~ProcedureClass() {}
                ProcedureClass(const ProcedureClass& rhs) {operator=(rhs);}
                ProcedureClass& operator=(const ProcedureClass& rhs)
                {
                    mID = rhs.mID;
                    mCb = rhs.mCb;
                    mData = rhs.mData;
                    mMsec = rhs.mMsec;
                    mFrame = rhs.mFrame;
                    return *this;
                }
            public:
                static sint32 NextID() {static sint32 _ = -1; return ++_;}
            public:
                sint32 mID;
                ProcedureCB mCb;
                payload mData;
                sint32 mMsec;
                uint64 mFrame;
            };
            Map<ProcedureClass> g_AllProcedures;
            sint32 g_NextProcedureOrder = 0;
            Queue<ProcedureClass> g_NewProcedures;
            Queue<sint32> g_DeleteProcedureIDs;

            void FlushProcedure()
            {
                // 추가큐
                while(0 < g_NewProcedures.Count())
                {
                    auto CurProcedure = g_NewProcedures.Dequeue();
                    auto& DestProcedure = g_AllProcedures[CurProcedure.mID];
                    DestProcedure = CurProcedure;
                }
                // 삭제큐
                while(0 < g_DeleteProcedureIDs.Count())
                {
                    auto CurProcedureID = g_DeleteProcedureIDs.Dequeue();
                    g_AllProcedures.Remove(CurProcedureID);
                }
            }

            bool CallProcedures(sint32 msec)
            {
                bool Retry = false;
                sint32 NextOrder = g_NextProcedureOrder;
                const uint64 LimitMsec = Platform::Utility::CurrentTimeMsec() + msec;
                for(sint32 i = 0, iend = g_AllProcedures.Count(); i < iend; ++i)
                {
                    const sint32 CurOrder = (g_NextProcedureOrder + i) % iend;
                    if(auto CurProcedure = g_AllProcedures.AccessByOrder(CurOrder))
                    if(CurProcedure->mCb)
                    {
                        const uint64 CurMsec = Platform::Utility::CurrentTimeMsec();
                        if(CurMsec < LimitMsec)
                        {
                            const uint64 CurFrame = CurMsec / CurProcedure->mMsec;
                            if(CurProcedure->mFrame < CurFrame)
                            {
                                CurProcedure->mFrame = CurFrame;
                                CurProcedure->mCb(CurProcedure->mData);
                                NextOrder = CurOrder + 1;
                                // 실행결과로 프로시저삭제가 발생했다면 즉시 루프탈출
                                if(0 < g_DeleteProcedureIDs.Count())
                                {
                                    Retry = true; // 재시도
                                    break;
                                }
                            }
                        }
                        else break; // 작업시간초과
                    }
                }
                g_NextProcedureOrder = NextOrder;
                return Retry;
            }

            String NormalPath(chars itemname, bool QCodeTest)
            {
                chars NormalName = boss_normalpath(itemname, nullptr);
                if(QCodeTest && NormalName[0] == 'Q' && NormalName[1] == ':')
                    NormalName += 2;
                return String(NormalName);
            }

            WString NormalPathW(wchars itemname, bool QCodeTest)
            {
                String ItemName = String::FromWChars(itemname);
                chars NormalName = boss_normalpath(ItemName, nullptr);
                if(QCodeTest && NormalName[0] == 'Q' && NormalName[1] == ':')
                    NormalName += 2;
                return WString::FromChars(NormalName);
            }

            class RootClass
            {
            public:
                RootClass() {mMutex = Mutex::Open();}
                ~RootClass() {Mutex::Close(mMutex);}
            public:
                id_mutex mMutex;
                String mPath[3];
            };
            RootClass g_root;

            void SetRoot(sint32 i, chars dirname)
            {
                Mutex::Lock(g_root.mMutex);
                g_root.mPath[i] = dirname;
                Mutex::Unlock(g_root.mMutex);
            }

            String GetCopiedRoot(sint32 i)
            {
                Mutex::Lock(g_root.mMutex);
                String Result;
                Result = (chars) g_root.mPath[i];
                Mutex::Unlock(g_root.mMutex);
                return Result;
            }

            View::CreatorCB g_Creator = View::Creator;
        }

        ////////////////////////////////////////////////////////////////////////////////
        // 래핑함수
        ////////////////////////////////////////////////////////////////////////////////
        namespace Wrap
        {
            sint32 AddProcedure(ProcedureCB cb, payload data, sint32 msec)
            {
                if(auto NewProcedure = Core::g_NewProcedures.Create())
                {
                    NewProcedure->mID = Core::ProcedureClass::NextID();
                    NewProcedure->mCb = cb;
                    NewProcedure->mData = data;
                    NewProcedure->mMsec = msec;
                    return NewProcedure->mID;
                }
                return -1;
            }

            void SubProcedure(sint32 id)
            {
                if(id != -1)
                    Core::g_DeleteProcedureIDs.Enqueue(id);
            }

            class UserEventClass
            {
            public:
                UserEventCB mCB {nullptr};
                payload mData {nullptr};
            };
            Map<UserEventClass> g_UserEvents;

            void SetUserEventListener(chars event, UserEventCB cb, payload data)
            {
                auto& CurUserEvent = g_UserEvents(event);
                CurUserEvent.mCB = cb;
                CurUserEvent.mData = data;
            }

            void ClearUserEventListener(chars event)
            {
                g_UserEvents.Remove(event);
            }

            void SendUserEvent(chars event, chars args)
            {
                if(auto OneUserEvent = g_UserEvents.Access(event))
                    OneUserEvent->mCB(OneUserEvent->mData, args);
            }

#if BOSS_WINDOWS
            static std::wstring ShortcutPath(chars path)
            {
                std::wstring result = (wchars) WString::FromChars(path);
                for(auto& c : result) if(c == L'/') c = L'\\';
                return result;
            }

            static std::wstring ShortcutArg(const std::wstring& value)
            {
                if(!value.empty() && value.find_first_of(L" \t\"") == std::wstring::npos) return value;
                std::wstring result(1, L'"');
                size_t slashes = 0;
                for(wchar_t c : value)
                {
                    if(c == L'\\') { ++slashes; continue; }
                    result.append(c == L'"'? slashes * 2 + 1 : slashes, L'\\');
                    result.push_back(c);
                    slashes = 0;
                }
                result.append(slashes * 2, L'\\');
                return result + L'"';
            }

            // The ICO directory points directly at the lossless PNG, including its alpha channel.
            static bool SaveShortcutIcon(bytes png, sint32 size, std::wstring& cached)
            {
                if(!png || size < 33 || memcmp(png, "\x89PNG\r\n\x1a\n", 8) || memcmp(png + 12, "IHDR", 4)) return false;
                auto dimension = [](bytes v)->uint32 {
                    return (uint32(v[0]) << 24) | (uint32(v[1]) << 16) | (uint32(v[2]) << 8) | v[3];
                };
                const uint32 w = dimension(png + 16), h = dimension(png + 20);
                if(!w || !h || w > 256 || h > 256) return false;
                uint64 hash = 14695981039346656037ULL;
                for(sint32 i = 0; i < size; ++i) hash = (hash ^ png[i]) * 1099511628211ULL;
                const String folder = Platform::File::RootForData() + "shortcut-icons";
                if(!Platform::File::ExistForDir(folder) && !Platform::File::CreateDir(WString::FromChars(folder), true)
                    && !Platform::File::ExistForDir(folder)) return false;
                cached = ShortcutPath(folder + String::Format("/%016llx.ico", (unsigned long long) hash));
                unsigned char hdr[22] = {0,0,1,0,1,0, (unsigned char) w,(unsigned char) h,0,0,1,0,32,0,
                    (unsigned char) size,(unsigned char) (size >> 8),(unsigned char) (size >> 16),(unsigned char) (size >> 24),22,0,0,0};
                const auto Ready = [&]()->bool
                {
                    WIN32_FILE_ATTRIBUTE_DATA info = {};
                    return GetFileAttributesExW(cached.c_str(), GetFileExInfoStandard, &info)
                        && !(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !info.nFileSizeHigh
                        && info.nFileSizeLow == sizeof(hdr) + (DWORD) size;
                };
                if(Ready()) return true;
                GUID guid;
                wchar_t tag[40];
                if(FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid, tag, 40)) return false;
                const std::wstring staged = cached + tag;
                HANDLE file = CreateFileW(staged.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
                if(file == INVALID_HANDLE_VALUE) return false;
                DWORD written = 0;
                const bool ok = WriteFile(file, hdr, sizeof(hdr), &written, nullptr) && written == sizeof(hdr)
                    && WriteFile(file, png, size, &written, nullptr) && written == (DWORD) size;
                CloseHandle(file);
                if(ok && MoveFileExW(staged.c_str(), cached.c_str(), MOVEFILE_REPLACE_EXISTING))
                {
                    // 삭제된 ICO를 복구한 경우 기존 바로가기도 같은 경로를 계속 참조한다.
                    SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATHW, cached.c_str(), nullptr);
                    return true;
                }
                DeleteFileW(staged.c_str());
                return Ready();
            }

            static bool SaveDesktopLink(chars title, chars key, chars value, chars iconpath, chars extrakey, chars extravalue)
            {
                std::wstring name = (wchars) WString::FromChars(title);
                for(auto& c : name)
                    if(c < 32 || wcschr(L"<>:\"/\\|?*", c)) c = L'_';
                while(!name.empty() && (name.back() == L'.' || name.back() == L' ')) name.pop_back();
                if(name.empty()) return false;
                GUID guid;
                wchar_t tag[40];
                if(FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid, tag, 40)) return false;
                const std::wstring icon = ShortcutPath(iconpath);
                if(GetFileAttributesW(icon.c_str()) == INVALID_FILE_ATTRIBUTES) return false;

                const std::wstring exe = ShortcutPath(Platform::Utility::GetProgramPath());
                const std::wstring dir = ShortcutPath(Platform::Utility::GetProgramPath(true));
                std::wstring args = ShortcutArg((wchars) WString::FromChars(String("-") + key)) + L" "
                    + ShortcutArg((wchars) WString::FromChars(value));
                if(extrakey && *extrakey)
                    args += L" " + ShortcutArg((wchars) WString::FromChars(String("-") + extrakey)) + L" "
                        + ShortcutArg((wchars) WString::FromChars(extravalue));
                const std::wstring desktop = ShortcutPath(Platform::File::RootForDesktop());
                if(exe.empty() || desktop.empty()) return false;
                std::wstring file = desktop + name + L".lnk";
                const std::wstring staged = desktop + tag + L".lnk";
                bool existing = GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES;

                IShellLinkW* link = nullptr;
                HRESULT hr = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link));
                if(FAILED(hr)) return false;
                IPersistFile* persist = nullptr;
                hr = link->QueryInterface(IID_PPV_ARGS(&persist));
                const auto CheckExisting = [&]()->HRESULT
                {
                    wchar_t oldExe[32768] = {}, oldArgs[32768] = {};
                    HRESULT result = persist->Load(file.c_str(), STGM_READ);
                    if(SUCCEEDED(result)) result = link->GetPath(oldExe, 32768, nullptr, SLGP_RAWPATH);
                    if(SUCCEEDED(result)) result = link->GetArguments(oldArgs, 32768);
                    if(SUCCEEDED(result) && (_wcsicmp(oldExe, exe.c_str()) || oldArgs != args)) return E_ACCESSDENIED;
                    return result;
                };
                if(SUCCEEDED(hr) && existing)
                {
                    hr = CheckExisting();
                    if(FAILED(hr) && extrakey && *extrakey)
                    {
                        // Keep the readable title unless another launch target already owns it.
                        uint64 hash = 14695981039346656037ULL;
                        for(wchar_t c : exe + L"\n" + args) hash = (hash ^ uint64(c)) * 1099511628211ULL;
                        file = desktop + name + (wchars) WString::FromChars(
                            String::Format(" (%016llx).lnk", (unsigned long long) hash));
                        existing = GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES;
                        hr = existing? CheckExisting() : S_OK;
                    }
                }
                if(SUCCEEDED(hr)) hr = link->SetPath(exe.c_str());
                if(SUCCEEDED(hr)) hr = link->SetWorkingDirectory(dir.c_str());
                if(SUCCEEDED(hr)) hr = link->SetArguments(args.c_str());
                if(SUCCEEDED(hr)) hr = link->SetIconLocation(icon.c_str(), 0);
                if(SUCCEEDED(hr)) hr = persist->Save(staged.c_str(), TRUE);
                if(persist) persist->Release();
                link->Release();
                if(SUCCEEDED(hr) && MoveFileExW(staged.c_str(), file.c_str(), existing? MOVEFILE_REPLACE_EXISTING : 0))
                {
                    SHChangeNotify(existing? SHCNE_UPDATEITEM : SHCNE_CREATE, SHCNF_PATHW, file.c_str(), nullptr);
                    return true;
                }
                DeleteFileW(staged.c_str());
                return false;
            }
#endif

            String Utility_GetThisWebPageUrl()
            {
                #if BOSS_WASM
                    const int size = MAIN_THREAD_EM_ASM_INT({
                        if(typeof window === 'undefined') return 0;
                        return lengthBytesUTF8(window.location.href) + 1;
                    });
                    if(size <= 1) return String();
                    std::string address(size, '\0');
                    MAIN_THREAD_EM_ASM({
                        const url = new URL(window.location.href);
                        url.search = '';
                        url.hash = '';
                        stringToUTF8(url.href, $0, $1);
                    }, &address[0], size);
                    return String(address.c_str());
                #else
                    return String();
                #endif
            }

            bool Utility_OpenWebPage(chars url, chars target)
            {
                if(!url || !*url) return false;
                #if BOSS_WASM
                    if(!target) return false;
                    return MAIN_THREAD_EM_ASM_INT({
                        try {
                            const url = new URL(UTF8ToString($0));
                            if(url.protocol === 'javascript:' || url.protocol === 'data:') return 0;
                            const mode = UTF8ToString($1);
                            if(mode === 'self') {
                                window.location.assign(url.href);
                                return 1;
                            }
                            if(mode !== 'tab' && mode !== 'window') return 0;
                            const child = window.open('about:blank', '_blank', mode === 'window' ? 'popup' : '');
                            if(!child) return 0;
                            try {
                                child.opener = null;
                                child.location.replace(url.href);
                            } catch(e) {
                                child.close();
                                return 0;
                            }
                            return 1;
                        } catch(e) {
                            return 0;
                        }
                    }, url, target) != 0;
                #elif BOSS_WINDOWS
                    const char* letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
                    const size_t scheme = std::strspn(url, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+.-");
                    if(!std::strchr(letters, url[0]) || url[scheme] != ':') return false;
                    if(scheme == 1 && (url[2] == '/' || url[2] == '\\')) return false;
                    return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open",
                        (wchars) WString::FromChars(url), nullptr, nullptr, SW_SHOWNORMAL)) > 32;
                #else
                    return false;
                #endif
            }

            String Utility_PrepareShortcutIcon(bytes png, sint32 pngsize)
            {
                #if BOSS_WINDOWS
                    std::wstring icon;
                    if(SaveShortcutIcon(png, pngsize, icon))
                        return String::FromWChars(icon.c_str());
                #endif
                return String();
            }

            bool Utility_CreateDesktopShortcut(chars title, chars key, chars value, chars iconpath, chars extrakey, chars extravalue)
            {
                #if BOSS_WINDOWS
                    if(!title || !*title || !key || !*key || !value || !*value || !iconpath || !*iconpath) return false;
                    const bool extra = extrakey && *extrakey;
                    if(extra? (!extravalue || !std::strcmp(key, extrakey)) : extravalue != nullptr) return false;
                    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
                    if(FAILED(init) && init != RPC_E_CHANGED_MODE) return false;
                    const bool saved = SaveDesktopLink(title, key, value, iconpath, extrakey, extravalue);
                    if(SUCCEEDED(init)) CoUninitialize();
                    return saved;
                #else
                    return false;
                #endif
            }

            chars Utility_GetOSName()
            {
                #if BOSS_WASM
                    return "WASM";
                #elif BOSS_WINDOWS
                    return "WINDOWS";
                #elif BOSS_LINUX
                    return "UBUNTU";
                #elif BOSS_MAC_OSX
                    return "OSX";
                #elif BOSS_IPHONE
                    return "IOS";
                #elif BOSS_ANDROID
                    return "ANDROID";
                #else
                    return "UNKNOWN";
                #endif
            }

            #if BOSS_WINDOWS
            namespace
            {
                template<typename PROC> PROC ProgramProc(chars name, wchars dll = L"user32.dll")
                {
                    const auto module = GetModuleHandleW(dll);
                    const auto address = module ? GetProcAddress(module, name) : nullptr;
                    PROC proc;
                    std::memcpy(&proc, &address, sizeof(proc));
                    return proc;
                }

                // 다른 DPI 설정의 창도 캡처와 좌표 검사는 물리 픽셀로 통일
                struct ProgramDpi
                {
                    using SetDpi = HANDLE (WINAPI*)(HANDLE);
                    SetDpi set = ProgramProc<SetDpi>("SetThreadDpiAwarenessContext");
                    HANDLE old = set ? set((HANDLE) (INT_PTR) -4) : nullptr;
                    ~ProgramDpi() {if(old) set(old);}
                };

                bool ProgramRect(HWND h, RECT& r)
                {
                    POINT p = {};
                    return !(GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_LAYOUTRTL)
                        && GetClientRect(h, &r) && !IsRectEmpty(&r) && ClientToScreen(h, &p) && OffsetRect(&r, p.x, p.y);
                }

                //bx261222 외곽선은 소유 창의 픽셀과 입력 영역을 바꾸지 않는 별도 표시 레이어에 그린다.
                struct OutlineLayer
                {
                    HWND owner, window;
                    bool isEllipse;
                    static LONG_PTR PointerTag() {static int tag; return (LONG_PTR) &tag;}
                    static LONG_PTR Tag(bool ellipse) {static int tags[2]; return (LONG_PTR) &tags[ellipse ? 1 : 0];}
                    static constexpr DWORD Style = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
                    static constexpr DWORD Exclude = 0x11; // WDA_EXCLUDEFROMCAPTURE

                    static bool SupportsExclusion()
                    {
                        // 구버전은 0x11을 검은 영역으로 대체하므로 실제 빌드와 DWM 합성을 먼저 확인한다.
                        static const bool supported = []()
                        {
                            auto version = ProgramProc<LONG (WINAPI*)(OSVERSIONINFOW*)>("RtlGetVersion", L"ntdll.dll");
                            OSVERSIONINFOW os = {};
                            os.dwOSVersionInfoSize = sizeof(os);
                            return version && version(&os) == 0 && os.dwBuildNumber >= 19041;
                        }();
                        if(!supported) return false;
                        auto composing = ProgramProc<HRESULT (WINAPI*)(BOOL*)>("DwmIsCompositionEnabled", L"dwmapi.dll");
                        BOOL enabled = FALSE;
                        return composing && SUCCEEDED(composing(&enabled)) && enabled;
                    }

                    static bool Excluded(HWND h)
                    {
                        DWORD affinity = 0;
                        return h && SupportsExclusion() && GetWindowDisplayAffinity(h, &affinity) && affinity == Exclude;
                    }

                    static bool Matches(HWND h, HWND host, DWORD tid)
                    {
                        DWORD pid = 0;
                        if(!host || !tid || GetWindowThreadProcessId(h, &pid) != tid || pid != GetCurrentProcessId()
                            || GetWindow(h, GW_OWNER) != host || GetAncestor(h, GA_ROOT) != h || IsWindowEnabled(h)) return false;
                        const auto tag = GetWindowLongPtrW(h, GWLP_USERDATA);
                        return (tag == Tag(false) || tag == Tag(true) || tag == PointerTag())
                            && (GetWindowLongPtrW(h, GWL_EXSTYLE) & Style) == Style
                            && (GetWindowLongPtrW(h, GWL_STYLE) & (WS_POPUP | WS_DISABLED)) == (WS_POPUP | WS_DISABLED);
                    }

                    static BOOL CALLBACK Find(HWND h, LPARAM data)
                    {
                        auto& layer = *(OutlineLayer*) data;
                        if(GetWindow(h, GW_OWNER) == layer.owner && GetWindowLongPtrW(h, GWLP_USERDATA) == Tag(layer.isEllipse))
                            layer.window = h;
                        return TRUE;
                    }

                    bool Clear()
                    {
                        // 최소화 중 숨겨진 창도 복원 시 다시 나타나지 않게 제거한다.
                        if(!window) return true;
                        if(!DestroyWindow(window))
                        {
                            if(IsWindow(window)) ShowWindow(window, SW_HIDE);
                            return false;
                        }
                        window = nullptr;
                        auto flush = ProgramProc<HRESULT (WINAPI*)()>("DwmFlush", L"dwmapi.dll");
                        if(flush) flush();
                        return true;
                    }

                    //bx261223 소유 관계만으로는 두 창 사이에 다른 앱이 끼는 것을 막지 못한다.
                    // 바로 아래 창의 직전 위치만 사용한다. 위쪽 창이 최상위 그룹이면
                    // 그 HWND를 기준으로 삽입하지 않고 일반 창 그룹의 선두까지만 옮긴다.
                    bool Place(HWND below) const
                    {
                        if(!window) return true;
                        const auto band = [](HWND h) {return GetWindowLongPtrW(h, GWL_EXSTYLE) & WS_EX_TOPMOST;};
                        if(band(window) != band(owner)) return false;
                        const HWND previous = GetWindow(below, GW_HWNDPREV);
                        const bool adjacent = previous == window;
                        if(adjacent && IsWindowVisible(window)) return true;
                        const HWND after = (previous && band(previous) == band(owner)) ? previous : HWND_TOP;
                        UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW;
                        if(adjacent) flags |= SWP_NOZORDER;
                        return SetWindowPos(window, adjacent ? HWND_TOP : after, 0, 0, 0, 0, flags) != FALSE
                            && IsWindowVisible(window) && band(window) == band(owner) && GetWindow(below, GW_HWNDPREV) == window;
                    }

                    static BOOL CALLBACK FindPair(HWND h, LPARAM data)
                    {
                        auto layers = (OutlineLayer*) data;
                        if(GetWindow(h, GW_OWNER) != layers[0].owner) return TRUE;
                        const auto tag = GetWindowLongPtrW(h, GWLP_USERDATA);
                        if(tag == Tag(false)) layers[0].window = h;
                        else if(tag == Tag(true)) layers[1].window = h;
                        return TRUE;
                    }

                    static bool Sync(HWND host)
                    {
                        OutlineLayer layers[] = {{host, nullptr, false}, {host, nullptr, true}};
                        if(!EnumThreadWindows(GetCurrentThreadId(), FindPair, (LPARAM) layers)) return false;
                        auto& boxes = layers[0];
                        auto& ring = layers[1];
                        if(!boxes.window && !ring.window) return true;
                        // 아래부터 창틀 → 사각형 → 클릭 고리 순으로 맞춘다. 창틀 자체는 이동하지 않는다.
                        if(IsWindowVisible(host) && !IsIconic(host) && boxes.Place(host)
                            && ring.Place(boxes.window ? boxes.window : host)
                            && (!boxes.window || GetWindow(host, GW_HWNDPREV) == boxes.window)) return true;
                        // 순서를 검증할 수 없으면 다른 앱 위에 표시만 남기지 않는다.
                        ring.Clear();
                        boxes.Clear();
                        return false;
                    }

                    static void Paint(uint32* pixels, const RECT& area, const rect128& r, uint32 argb, sint32 width, bool ellipse)
                    {
                        const uint32 alpha = argb >> 24;
                        if(!alpha || r.l >= r.r || r.t >= r.b) return;
                        const auto premultiply = [argb](uint32 a)
                        {
                            const auto channel = [a](uint32 c) {return ((c & 255) * a + 127) / 255;};
                            return (a << 24) | (channel(argb >> 16) << 16) | (channel(argb >> 8) << 8) | channel(argb);
                        };
                        if(ellipse)
                        {
                            // 타원의 중심은 원본 영역을 기준으로 유지하고 잘린 부분만 계산한다.
                            RECT clip;
                            const RECT box = {r.l, r.t, r.r, r.b};
                            if(!IntersectRect(&clip, &area, &box)) return;
                            const double rx = (double(r.r) - r.l) * 0.5, ry = (double(r.b) - r.t) * 0.5;
                            const double cx = r.l + rx, cy = r.t + ry;
                            const double ix = rx - width, iy = ry - width;
                            const double ox2 = 1 / (rx * rx), oy2 = 1 / (ry * ry);
                            const bool hollow = ix > 0 && iy > 0;
                            const double ix2 = hollow ? 1 / (ix * ix) : 0, iy2 = hollow ? 1 / (iy * iy) : 0;
                            for(auto y = clip.top; y < clip.bottom; ++y)
                            {
                                auto row = pixels + (y - area.top) * (area.right - area.left);
                                for(auto x = clip.left; x < clip.right; ++x)
                                {
                                    // 한 픽셀 안의 4×4 표본으로 외곽과 안쪽의 경계를 부드럽게 한다.
                                    uint32 hits = 0;
                                    for(int sy = 0; sy < 4; ++sy)
                                    {
                                        const double dy = (y - cy) + (sy + 0.5) * 0.25;
                                        for(int sx = 0; sx < 4; ++sx)
                                        {
                                            const double dx = (x - cx) + (sx + 0.5) * 0.25;
                                            if(dx * dx * ox2 + dy * dy * oy2 <= 1 &&
                                                (!hollow || dx * dx * ix2 + dy * dy * iy2 >= 1)) ++hits;
                                        }
                                    }
                                    const uint32 a = (alpha * hits + 8) / 16;
                                    if(a) row[x - area.left] = premultiply(a);
                                }
                            }
                            return;
                        }
                        const uint32 color = premultiply(alpha);
                        // 각 변을 따로 잘라야 일부가 창 밖에 있어도 경계에 가짜 선이 그려지지 않는다.
                        const auto band = [&](sint64 l, sint64 t, sint64 right, sint64 bottom)
                        {
                            if(l < area.left) l = area.left;
                            if(t < area.top) t = area.top;
                            if(right > area.right) right = area.right;
                            if(bottom > area.bottom) bottom = area.bottom;
                            if(l >= right || t >= bottom) return;
                            for(auto y = t; y < bottom; ++y)
                            {
                                auto line = pixels + (y - area.top) * (area.right - area.left) + (l - area.left);
                                std::fill_n(line, right - l, color);
                            }
                        };
                        const sint64 dx = (std::min)(sint64(width), sint64(r.r) - r.l);
                        const sint64 dy = (std::min)(sint64(width), sint64(r.b) - r.t);
                        band(r.l, r.t, r.r, r.t + dy);
                        band(r.l, r.b - dy, r.r, r.b);
                        band(r.l, r.t + dy, r.l + dx, r.b - dy);
                        band(r.r - dx, r.t + dy, r.r, r.b - dy);
                    }

                    bool Draw(const RECT& bounds, const rect128* rects, const uint32* colors, sint32 count, sint32 thickness, bool ellipse)
                    {
                        const RECT client = {0, 0, bounds.right - bounds.left, bounds.bottom - bounds.top};
                        RECT area = {};
                        for(sint32 i = 0; i < count; ++i)
                        {
                            const auto& r = rects[i];
                            const RECT box = {r.l, r.t, r.r, r.b};
                            RECT visible;
                            if((colors[i] >> 24) && IntersectRect(&visible, &box, &client))
                                UnionRect(&area, &area, &visible);
                        }
                        if(IsRectEmpty(&area)) return Clear();
                        SIZE size = {area.right - area.left, area.bottom - area.top};
                        if(size.cx > 16384 || size.cy > 16384 || size.cx * size.cy > 25000000) return false;
                        const bool creating = !window;
                        if(creating)
                        {
                            window = CreateWindowExW(Style, L"STATIC", L"", WS_POPUP | WS_DISABLED,
                                0, 0, 0, 0, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
                            if(!window) return false;
                            SetWindowLongPtrW(window, GWLP_USERDATA, Tag(isEllipse));
                            if(GetWindowLongPtrW(window, GWLP_USERDATA) != Tag(isEllipse)) return false;
                        }
                        BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), size.cx, -size.cy, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {}};
                        HDC dc = CreateCompatibleDC(nullptr);
                        if(!dc) return false;
                        void* bits = nullptr;
                        HBITMAP dib = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
                        HGDIOBJ old = (dib && bits) ? SelectObject(dc, dib) : nullptr;
                        bool ok = false;
                        if(old && old != HGDI_ERROR)
                        {
                            std::memset(bits, 0, sizeof(uint32) * size.cx * size.cy);
                            for(sint32 i = 0; i < count; ++i)
                                Paint((uint32*) bits, area, rects[i], colors[i], thickness, ellipse);
                            POINT dst = {bounds.left + area.left, bounds.top + area.top}, src = {};
                            BLENDFUNCTION blend = {AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
                            ok = UpdateLayeredWindow(window, nullptr, &dst, &size, dc, &src, 0, &blend, ULW_ALPHA) != FALSE;
                            SelectObject(dc, old);
                        }
                        if(dib) DeleteObject(dib);
                        DeleteDC(dc);
                        if(ok && !Sync(owner))
                        {
                            // 열거 도중 실패해 창이 남았으면 호출부의 Clear에서 정리한다.
                            if(!IsWindow(window)) window = nullptr;
                            return false;
                        }
                        if(ok && creating && SupportsExclusion() && SetWindowDisplayAffinity(window, Exclude) && !Excluded(window))
                            SetWindowDisplayAffinity(window, WDA_NONE);
                        return ok && IsWindowVisible(window);
                    }
                };

                // UI-thread sprite only. It cannot take focus or receive a hit.
                struct ProgramPointer
                {
                    static BOOL CALLBACK Find(HWND h, LPARAM arg)
                    {
                        auto& layer = *(OutlineLayer*) arg;
                        if(GetWindow(h, GW_OWNER) == layer.owner && GetWindowLongPtrW(h, GWLP_USERDATA) == OutlineLayer::PointerTag())
                            layer.window = h;
                        return TRUE;
                    }

                    // The cursor tip is at (4, 4) on a 36 x 36 logical canvas.
                    // Sample edges at 4x4, returning premultiplied BGRA for ULW_ALPHA.
                    static uint32 Sample(float x, float y, bool down)
                    {
                        static const float points[][2] = {
                            {4,4},{25,19},{16,20},{21,30},{15,33},{10,22},{4,28}};
                        bool inside = false;
                        float nearest = 2048;
                        for(int i=0,j=6; i<7; j=i++)
                        {
                            const float ax=points[j][0], ay=points[j][1];
                            const float vx=points[i][0]-ax, vy=points[i][1]-ay;
                            if((ay>y)!=(points[i][1]>y) && x<ax+(y-ay)*vx/vy) inside=!inside;
                            const float u=(std::min)(1.f,(std::max)(0.f,((x-ax)*vx+(y-ay)*vy)/(vx*vx+vy*vy)));
                            const float dx=x-ax-u*vx, dy=y-ay-u*vy;
                            nearest=(std::min)(nearest,dx*dx+dy*dy);
                        }
                        const float dot=(x-25)*(x-25)+(y-9)*(y-9);
                        if(dot<12) return down ? 0xFFFFF4DCu : 0xFF63E4C4u;
                        if(dot<24) return 0xFF212B38u;
                        if(inside) return down ? 0xFF18A58Cu : 0xFF263141u;
                        if(nearest<3.6f) return 0xFFFFF4DCu;
                        return nearest<7.8f ? 0xB010141Au : 0;
                    }

                    static void Raster(uint32* dst, int n, bool down)
                    {
                        const float scale=36.f/n;
                        for(int y=0; y<n; ++y) for(int x=0; x<n; ++x)
                        {
                            unsigned a=0,r=0,g=0,b=0;
                            for(int j=0;j<4;++j) for(int i=0;i<4;++i)
                            {
                                const uint32 p=Sample((x+(i+.5f)/4)*scale,(y+(j+.5f)/4)*scale,down);
                                a+=p>>24; r+=(p>>16)&255; g+=(p>>8)&255; b+=p&255;
                            }
                            *dst++=((a+8)/16<<24)|((r+8)/16<<16)|((g+8)/16<<8)|((b+8)/16);
                        }
                    }

                    static bool Draw(OutlineLayer& layer, sint32 x, sint32 y, sint32 height, bool pressed)
                    {
                        const bool fresh=!layer.window;
                        if(fresh)
                        {
                            layer.window=CreateWindowExW(OutlineLayer::Style|WS_EX_TOPMOST,L"STATIC",L"",
                                WS_POPUP|WS_DISABLED,0,0,0,0,layer.owner,nullptr,GetModuleHandleW(nullptr),nullptr);
                            if(!layer.window) return false;
                            SetWindowLongPtrW(layer.window,GWLP_USERDATA,OutlineLayer::PointerTag());
                            if(GetWindowLongPtrW(layer.window,GWLP_USERDATA)!=OutlineLayer::PointerTag()) return false;
                        }
                        const int tip=(height+4)/9;
                        HDC dc=CreateCompatibleDC(nullptr);
                        if(!dc) return false;
                        BITMAPINFO info={{sizeof(BITMAPINFOHEADER),height,-height,1,32,BI_RGB,0,0,0,0,0},{}};
                        void* bits=nullptr;
                        HBITMAP dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,nullptr,0);
                        HGDIOBJ old=(dib && bits)? SelectObject(dc,dib) : nullptr;
                        bool ok=false;
                        if(old && old!=HGDI_ERROR)
                        {
                            Raster((uint32*)bits,height,pressed);
                            POINT dst={x-tip,y-tip},src={};
                            SIZE size={height,height};
                            BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
                            ok=UpdateLayeredWindow(layer.window,nullptr,&dst,&size,dc,&src,0,&blend,ULW_ALPHA)!=FALSE;
                            SelectObject(dc,old);
                        }
                        if(dib) DeleteObject(dib);
                        DeleteDC(dc);
                        if(!ok) return false;
                        if(fresh && OutlineLayer::SupportsExclusion())
                            SetWindowDisplayAffinity(layer.window,OutlineLayer::Exclude);
                        return SetWindowPos(layer.window,HWND_TOPMOST,0,0,0,0,SWP_SHOWWINDOW|SWP_NOACTIVATE|
                            SWP_NOOWNERZORDER|SWP_NOMOVE|SWP_NOSIZE)!=FALSE;
                    }
                };

                //bx261228 레이어드 본창의 투명 픽셀 뒤로 다른 프로그램이 노출되지 않게 한다.
                // 별도 스레드의 창으로 메시지를 보내거나 선택한 창의 속성/활성 상태를 변경하지 않는다.
                struct CaptureBackdrop
                {
                    HWND pane = nullptr;
                    HMODULE dwm = nullptr;
                    ~CaptureBackdrop()
                    {
                        if(pane && !DestroyWindow(pane)) ShowWindow(pane, SW_HIDE);
                        if(dwm) FreeLibrary(dwm);
                    }

                    static bool Opaque(HWND h)
                    {
                        const auto style = GetWindowLongPtrW(h, GWL_EXSTYLE);
                        if(style & WS_EX_TRANSPARENT) return false;
                        if(style & WS_EX_LAYERED)
                        {
                            COLORREF key = 0;
                            BYTE alpha = 0;
                            DWORD flags = 0;
                            if(!GetLayeredWindowAttributes(h, &key, &alpha, &flags)
                                || flags != LWA_ALPHA || alpha != 255) return false;
                        }
                        HRGN region = CreateRectRgn(0, 0, 0, 0);
                        if(!region) return false;
                        const bool plain = GetWindowRgn(h, region) == ERROR;
                        DeleteObject(region);
                        return plain;
                    }

                    bool Place(HWND target, const RECT& area)
                    {
                        dwm = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
                        if(!dwm) return false;
                        auto flush = ProgramProc<HRESULT (WINAPI*)()>("DwmFlush", L"dwmapi.dll");
                        auto set = ProgramProc<HRESULT (WINAPI*)(HWND, DWORD, LPCVOID, DWORD)>("DwmSetWindowAttribute", L"dwmapi.dll");
                        if(!flush || !set) return false;
                        const int width = area.right - area.left, height = area.bottom - area.top;
                        pane = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"STATIC", L"",
                            WS_POPUP | WS_DISABLED | SS_BLACKRECT, area.left, area.top, width, height,
                            nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
                        const BOOL disable = TRUE;
                        // DWMWA_TRANSITIONS_FORCEDISABLED. 페이드나 둥근 모서리 틈이 남지 않게 한다.
                        if(!pane || FAILED(set(pane, 3, &disable, sizeof(disable)))) return false;
                        HRGN rect = CreateRectRgn(0, 0, width, height);
                        if(!rect) return false;
                        if(!SetWindowRgn(pane, rect, FALSE)) {DeleteObject(rect); return false;}
                        // 선택 창의 바로 아래, 마스킹을 제외한 영역만 한 프레임 동안 받친다.
                        return SetWindowPos(pane, target, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE |
                                SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW)
                            && RedrawWindow(pane, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW)
                            && SUCCEEDED(flush());
                    }

                    bool Matches(HWND target, const RECT& area) const
                    {
                        RECT now;
                        DWORD cloaked = 0;
                        auto query = ProgramProc<HRESULT (WINAPI*)(HWND, DWORD, PVOID, DWORD)>("DwmGetWindowAttribute", L"dwmapi.dll");
                        return pane && GetWindow(target, GW_HWNDNEXT) == pane
                            && IsWindowVisible(pane) && !IsIconic(pane) && !IsWindowEnabled(pane)
                            && !(GetWindowLongPtrW(pane, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT))
                            && GetWindowRect(pane, &now) && EqualRect(&now, &area)
                            && query && SUCCEEDED(query(pane, 14, &cloaked, sizeof(cloaked))) && !cloaked;
                    }
                };

                struct ProgramWindow
                {
                    HWND root;
                    DWORD pid, tid;
                    HANDLE process;
                    RECT box;
                    sint32 masked;
                    bool armed;
                    HWND overlay;
                    DWORD overlayTid;
                    RECT overlayBox;
                    ~ProgramWindow() {if(process) CloseHandle(process);}

                    //bx261222 기준 창은 고정하고, 마지막으로 확인한 입력 창과 좌표계만 교체한다.
                    bool followOwner = false, openedZoomed = false, virtualMouse = false;
                    HWND surface = nullptr;
                    DWORD surfaceTid = 0;
                    RECT client = {};

                    //bx261222 열 때 선택한 HWND와 실행 파일을 보관한다. 소유 팝업이 닫혀도 기준 창을 계속 확인한다.
                    HWND selection = nullptr;
                    String imagePath = String();
                    //bx261228 각 접근 핸들의 마지막 캡처 시도만 기록한다. 입력 권한과 별도이다.
                    HWND captureSurface = nullptr, lastInput = nullptr;
                    chars captureRoute = "none";
                    //bx261228 클릭 완료 후 한 번만 허용하는 키보드 입력. 핸들에는 텍스트를 보관하지 않는다.
                    struct TextClick {DWORD tid; ULONGLONG when; RECT box; POINT point;} forText = {};

                    bool VerifyImage(HWND selected, chars identity)
                    {
                        wchar_t path[MAX_PATH];
                        const DWORD size = process ? GetProcessImageFileNameW(process, path, MAX_PATH) : 0;
                        if(!size || size >= MAX_PATH) return false;
                        imagePath = String::FromWChars(path, size);
                        imagePath.Replace("\\", "/");
                        selection = selected;
                        return imagePath == identity;
                    }

                    bool InProcess(HWND h) const
                    {
                        DWORD id = 0;
                        return h && GetWindowThreadProcessId(h, &id) && id == pid
                            && WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
                    }

                    // 팝업 전환, 가림, 최소화, 응답 지연은 기준 창의 소멸로 보지 않는다.
                    bool RootClosed() const
                    {
                        if(process && WaitForSingleObject(process, 0) == WAIT_OBJECT_0) return true;
                        if(!root || !pid || !tid) return false;
                        DWORD id = 0;
                        const DWORD thread = GetWindowThreadProcessId(root, &id);
                        if(thread && id) return thread != tid || id != pid;
                        return !IsWindow(root);
                    }

                    // 최소화는 추적 중인 기준 창 자체에서만 확인한다. 창 위치나 가림 상태로 추정하지 않는다.
                    bool RootMinimized() const
                    {
                        DWORD id = 0;
                        return root && process && pid && tid && IsIconic(root) && IsWindowVisible(root)
                            && GetAncestor(root, GA_ROOT) == root && GetWindowThreadProcessId(root, &id) == tid
                            && id == pid && WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
                    }

                    //bx261223 처음 연 기준 창에서만 새로 발생한 최대화와 사용자 정의 전체 화면을 판정한다.
                    bool RootMaximized() const
                    {
                        if(!root || !process || !pid || !tid || surface != root || !InProcess(root)
                            || GetWindowThreadProcessId(root, nullptr) != tid || GetAncestor(root, GA_ROOT) != root
                            || GetWindow(root, GW_OWNER) || !IsWindowVisible(root) || IsIconic(root)
                            || !IsWindowEnabled(root)) return false;
                        if(!openedZoomed && IsZoomed(root)) return true;

                        // 테두리 없는 창은 IsZoomed가 그대로일 수 있다. 위치 이동이나 작은 크기 변화는 제외한다.
                        RECT now;
                        if(!ProgramRect(root, now)) return false;
                        const sint64 width = sint64(now.right) - now.left, height = sint64(now.bottom) - now.top;
                        const sint64 oldWidth = box.right - box.left, oldHeight = box.bottom - box.top;
                        if(width <= 0 || height <= 0 || width > 65536 || height > 65536
                            || width * height <= oldWidth * oldHeight) return false;
                        MONITORINFO mon = {};
                        mon.cbSize = sizeof(mon);
                        if(GetMonitorInfoW(MonitorFromRect(&now, MONITOR_DEFAULTTONULL), &mon))
                        {
                            const auto fills = [&](const RECT& area) {
                                return now.left <= area.left + 2 && now.top <= area.top + 2
                                    && now.right >= area.right - 2 && now.bottom >= area.bottom - 2;
                            };
                            if(fills(mon.rcMonitor) || fills(mon.rcWork)) return true;
                        }
                        // 본창의 실제 크기가 덮개 창보다 커진 경우에만 확대 동작으로 판단한다.
                        return overlay && width >= oldWidth && height >= oldHeight &&
                            ((width >= oldWidth + 32 && width > overlayBox.right - overlayBox.left)
                            || (height >= oldHeight + 32 && height > overlayBox.bottom - overlayBox.top));
                    }

                    bool Related(HWND h, sint32* depth = nullptr) const
                    {
                        for(int i = 0; i < 32 && InProcess(h); ++i)
                        {
                            if(h == root)
                            {
                                if(depth) *depth = i;
                                return true;
                            }
                            h = GetWindow(h, GW_OWNER);
                        }
                        return false;
                    }

                    HWND Front() const
                    {
                        if(!followOwner) return IsWindowEnabled(root) ? root : nullptr;
                        // 모달 창은 부모를 비활성화한다. 제목이나 같은 PID만으로 다른 창을 선택하지 않는다.
                        HWND front = IsWindowEnabled(root) ? root : nullptr;
                        int count = 0;
                        for(HWND h = root; (h = GetWindow(h, GW_HWNDPREV)) != nullptr;)
                        {
                            if(++count > 1024) return nullptr;
                            if(!IsWindowVisible(h) || IsIconic(h) || !IsWindowEnabled(h) || !Related(h)) continue;
                            if(GetWindowLongPtrW(h, GWL_EXSTYLE) & (WS_EX_NOACTIVATE | WS_EX_TRANSPARENT)) continue;
                            front = h;
                        }
                        return front;
                    }

                    bool ReadFrame(RECT& target, RECT& layer, chars* reason = nullptr) const
                    {
                        const auto fail = [reason](chars code) {if(reason) *reason = code; return false;};
                        DWORD affinity = 0;
                        if(!InProcess(root) || GetAncestor(root, GA_ROOT) != root || !IsWindowVisible(root)
                            || (!followOwner && !IsWindowEnabled(root)) || GetWindowThreadProcessId(root, nullptr) != tid || IsIconic(root) || IsHungAppWindow(root)
                            || !ProgramRect(root, target)) return fail("target");
                        if(GetWindowDisplayAffinity(root, &affinity) && affinity != WDA_NONE) return fail("protected");
                        if(overlay && (!ValidOverlay() || !ProgramRect(overlay, layer))) return fail("target");
                        return true;
                    }

                    static bool OnMonitor(const RECT& area)
                    {
                        MONITORINFO mon = {};
                        mon.cbSize = sizeof(mon);
                        RECT visible;
                        return GetMonitorInfoW(MonitorFromRect(&area, MONITOR_DEFAULTTONULL), &mon)
                            && IntersectRect(&visible, &area, &mon.rcMonitor) && EqualRect(&area, &visible);
                    }

                    //bx261224 캡처 전 영역 조회에서만 같은 크기의 창 이동을 반영한다.
                    // 팝업이 바뀌거나 위치가 달라졌다면 다시 캡처해야 입력할 수 있다.
                    bool Select()
                    {
                        RECT target = {}, layer = {};
                        const auto sameSize = [](const RECT& a, const RECT& b) {
                            return sint64(a.right) - a.left == sint64(b.right) - b.left
                                && sint64(a.bottom) - a.top == sint64(b.bottom) - b.top;
                        };
                        if(!ReadFrame(target, layer) || !sameSize(box, target)
                            || (overlay && !sameSize(overlayBox, layer))
                            || (!EqualRect(&box, &target) && !OnMonitor(target))) return false;
                        surface = Front();
                        if(!surface || IsHungAppWindow(surface) || !ProgramRect(surface, client)) return false;
                        const auto w = client.right - client.left, h = client.bottom - client.top;
                        if(w <= 0 || h <= 0 || w > 16384 || h > 16384 || w*h > 25000000) return false;
                        if(surface != root && !OnMonitor(client)) return false;
                        surfaceTid = GetWindowThreadProcessId(surface, nullptr);
                        if(!surfaceTid || (surface == root && !EqualRect(&target, &client))) return false;
                        box = target;
                        overlayBox = layer;
                        return true;
                    }

                    //bx261229 현재 창의 비클라이언트 여백을 실측해 사용자 지정 테두리와 DPI 배율을 반영한다.
                    bool ResizeClient(sint32 width, sint32 height)
                    {
                        ProgramDpi dpi;
                        if(!dpi.old || root != selection || IsZoomed(root) || !Select() || surface != root) return false;
                        const sint64 dx = width - (sint64(box.right) - box.left);
                        const sint64 dy = height - (sint64(box.bottom) - box.top);
                        if(!dx && !dy) return true;

                        const sint64 limit = (std::numeric_limits<sint32>::max)();
                        if(sint64(box.left) + width > limit || sint64(box.top) + height > limit) return false;
                        const RECT desired = {box.left, box.top, box.left + width, box.top + height};
                        RECT outer = {};
                        if(!OnMonitor(desired) || !GetWindowRect(root, &outer)) return false;
                        const sint64 w = sint64(outer.right) - outer.left + dx;
                        const sint64 h = sint64(outer.bottom) - outer.top + dy;
                        if(w < width || h < height || w > limit || h > limit) return false;

                        // 외부 창의 응답을 기다리지 않는다. 적용 여부는 이후 새 클라이언트 영역으로 확인한다.
                        if(!Check(false) || Front() != root || IsZoomed(root)) return false;
                        return SetWindowPos(root, nullptr, 0, 0, sint32(w), sint32(h), SWP_NOMOVE | SWP_NOACTIVATE |
                            SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_ASYNCWINDOWPOS) != FALSE;
                    }

                    bool Owns(HWND h) const
                    {
                        return InProcess(h) && GetAncestor(h, GA_ROOT) == surface && IsWindowVisible(h) && IsWindowEnabled(h);
                    }

                    // Resolve the target's *own* child tree. WindowFromPoint
                    // would instead select the user's unrelated foreground app.
                    HWND VirtualHit(POINT point) const
                    {
                        HWND h = surface;
                        for(int level = 0; level < 32; ++level)
                        {
                            RECT childBox;
                            if(!Owns(h) || !ProgramRect(h, childBox) || !PtInRect(&childBox, point)) return nullptr;
                            const POINT local = {point.x - childBox.left, point.y - childBox.top};
                            HWND child = ChildWindowFromPointEx(h, local, CWP_SKIPINVISIBLE | CWP_SKIPTRANSPARENT);
                            if(child == h) return h;
                            if(!child || !IsChild(h, child)) return nullptr;
                            h = child;
                        }
                        return nullptr;
                    }

                    // Our probes are per-monitor physical pixels. The recipient's
                    // queued messages use signed client pixels in its DPI space.
                    static bool VirtualPoint(HWND h, const RECT& childBox, POINT p, LPARAM& packed)
                    {
                        POINT origin = {childBox.left, childBox.top};
                        using Convert = BOOL (WINAPI*)(HWND, POINT*);
                        const auto convert = ProgramProc<Convert>("PhysicalToLogicalPointForPerMonitorDPI");
                        if(!convert || !convert(h, &origin) || !convert(h, &p)) return false;
                        const auto x = p.x - origin.x, y = p.y - origin.y;
                        if(x < 0 || x > 32767 || y < 0 || y > 32767) return false;
                        packed = MAKELPARAM(x, y);
                        return true;
                    }

                    bool VirtualGesture(sint32 kind, sint32 x, sint32 y, sint32 x2, sint32 y2,
                        bool (*stop)(payload), payload data, bool* beforeDown,
                        void (*pointer)(payload, sint32, sint32, bool))
                    {
                        if(captureSurface != surface) return false;
                        const auto stopped = [&]() {return Utility_IsProgramBreak() || (stop && stop(data));};
                        const auto settle = [&](int ms) {
                            for(int i = 0; i < ms; i += 4) {
                                if(stopped()) return false;
                                ::Sleep(4);
                            }
                            return !stopped();
                        };
                        const int steps = kind ? 12 : 0;
                        POINT path[13];
                        LPARAM packed[13];
                        for(int i = 0; i <= steps; ++i)
                            path[i] = {client.left + x + (kind ? (x2 - x) * i / steps : 0),
                                       client.top + y + (kind ? (y2 - y) * i / steps : 0)};
                        const HWND hit = VirtualHit(path[0]);
                        const DWORD thread = hit ? GetWindowThreadProcessId(hit, nullptr) : 0;
                        RECT childBox;
                        if(!thread || !ProgramRect(hit, childBox)) return false;
                        for(int i = 0; i <= steps; ++i)
                            if(VirtualHit(path[i]) != hit || !VirtualPoint(hit, childBox, path[i], packed[i])) return false;
                        const auto ready = [&](int i, bool dragging) {
                            RECT now;
                            GUITHREADINFO gui = {};
                            gui.cbSize = sizeof(gui);
                            return !stopped() && Check(true, nullptr, dragging ? Stage::AfterDown : Stage::BeforeDown)
                                && GetGUIThreadInfo(thread, &gui) && !gui.hwndMenuOwner && !gui.hwndMoveSize
                                && (!gui.hwndCapture || (dragging && gui.hwndCapture == hit))
                                && VirtualHit(path[i]) == hit && GetWindowThreadProcessId(hit, nullptr) == thread
                                && ProgramRect(hit, now) && EqualRect(&childBox, &now);
                        };
                        if(!ready(0, false)) return false;
                        if(pointer) pointer(data, path[0].x, path[0].y, false);
                        if(!settle(100) || !ready(0, false)
                            || !PostMessageW(hit, WM_MOUSEMOVE, 0, packed[0])
                            || !settle(24) || !ready(0, false)) return false;

                        // Route release only to the original child, even if a
                        // button opens a modal or the worker is cancelled mid-drag.
                        struct Press
                        {
                            ProgramWindow* view;
                            HWND hit;
                            DWORD thread;
                            POINT point;
                            LPARAM packed;
                            void (*pointer)(payload, sint32, sint32, bool);
                            payload data;
                            bool down;
                            bool Release()
                            {
                                if(!down) return true;
                                down = false;
                                bool posted = false;
                                // A busy queue can refuse a post. Retry only an
                                // unqueued release, revalidating the same child.
                                for(int attempt = 0; attempt < 2; ++attempt)
                                {
                                    if(!IsWindow(hit)) {posted = true; break;}
                                    if(!view->InProcess(hit) || GetWindowThreadProcessId(hit, nullptr) != thread
                                        || GetAncestor(hit, GA_ROOT) != view->surface) break;
                                    if(PostMessageW(hit, WM_LBUTTONUP, 0, packed)) {posted = true; break;}
                                    if(!attempt) ::Sleep(4);
                                }
                                if(pointer) pointer(data, point.x, point.y, false);
                                return posted;
                            }
                            ~Press() {Release();}
                        };
                        if(beforeDown) *beforeDown = false;
                        if(!PostMessageW(hit, WM_LBUTTONDOWN, MK_LBUTTON, packed[0])) return false;
                        Press press = {this, hit, thread, path[0], packed[0], pointer, data, true};
                        lastInput = hit;
                        if(pointer) pointer(data, path[0].x, path[0].y, true);
                        if(!settle(kind ? 16 : 40)) return false;
                        for(int i = 1; i <= steps; ++i)
                        {
                            if(!ready(i, true) || !PostMessageW(hit, WM_MOUSEMOVE, MK_LBUTTON, packed[i])) return false;
                            press.point = path[i];
                            press.packed = packed[i];
                            if(pointer) pointer(data, path[i].x, path[i].y, true);
                            if(!settle(12)) return false;
                        }
                        const bool same = ready(steps, true);
                        if(!press.Release() || stopped()) return false;
                        if(!same) return !kind && (RootClosed() || RootMinimized() ||
                            (followOwner && (Front() != surface || !IsWindow(hit))));
                        if(!kind) forText = {thread, GetTickCount64(), childBox, path[0]};
                        return true;
                    }

                    // 가상 텍스트 입력 전용. 포커스를 요청할 두 HWND는 접근 핸들을 열 때
                    // 확인한 창과 마지막 캡처의 입력 창으로 고정한다.
                    bool ValidOverlay() const
                    {
                        DWORD owner = 0;
                        return overlay && overlayTid && GetWindowThreadProcessId(overlay, &owner) == overlayTid
                            && owner == GetCurrentProcessId() && GetAncestor(overlay, GA_ROOT) == overlay
                            && IsWindowVisible(overlay) && !IsIconic(overlay) && IsWindowEnabled(overlay)
                            && (GetWindowLongPtrW(overlay, GWL_EXSTYLE) & WS_EX_LAYERED);
                    }

                    static int DecodeText(chars text, wchar_t (&units)[128])
                    {
                        if(!text) return 0;
                        int size = 0;
                        while(size <= 128 && text[size]) ++size;
                        if(!size || size > 128) return 0;
                        const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, size, units, 128);
                        for(int i = 0; i < count; ++i)
                        {
                            const auto c = units[i];
                            if(c < 0x20 || (0x7f <= c && c <= 0x9f) || c == 0x2028 || c == 0x2029) return 0;
                        }
                        return count;
                    }

                    // 수락 여부와 실제 전경 전환 완료는 별도로 확인한다. 전환 도중 다른
                    // 앱을 선택하면 그 앱에서 포커스를 빼앗거나 강제 전환하지 않는다.
                    bool SwitchFocus(bool toTarget) const
                    {
                        const HWND from = toTarget ? overlay : surface;
                        const HWND to = toTarget ? surface : overlay;
                        const DWORD thread = toTarget ? surfaceTid : overlayTid;
                        const HWND front = GetForegroundWindow();
                        if(!ValidOverlay() || (front != from && front != to)) return false;
                        if(front != to)
                        {
                            if(!InProcess(surface) || GetWindowThreadProcessId(surface, nullptr) != surfaceTid
                                || (toTarget && (!Owns(surface) || IsIconic(surface)))) return false;
                            GUITHREADINFO gui = {};
                            gui.cbSize = sizeof(gui);
                            if(!GetGUIThreadInfo(0, &gui) || gui.hwndActive != front || gui.hwndMenuOwner
                                || gui.hwndMoveSize || gui.hwndCapture || MouseHeld()
                                || GetForegroundWindow() != front || !SetForegroundWindow(to)) return false;
                        }
                        // 이미 요청한 활성화가 늦게 완료될 수 있으므로 취소 시에도 이 구간을
                        // 짧게 마친 뒤, 실제로 넘겨준 포커스만 복귀시킨다.
                        for(int probe = 0; probe < 80; ++probe)
                        {
                            const HWND now = GetForegroundWindow();
                            if(now && now != from && now != to) return false;
                            if(now == to)
                            {
                                GUITHREADINFO gui = {};
                                gui.cbSize = sizeof(gui);
                                if(GetWindowThreadProcessId(to, nullptr) != thread) return false;
                                if(GetGUIThreadInfo(thread, &gui) && gui.hwndActive == to
                                    && (toTarget || (gui.hwndFocus && GetAncestor(gui.hwndFocus, GA_ROOT) == to))
                                    && GetForegroundWindow() == to) return true;
                            }
                            ::Sleep(5);
                        }
                        return false;
                    }

                    static bool MouseHeld()
                    {
                        return ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)
                            | GetAsyncKeyState(VK_MBUTTON) | GetAsyncKeyState(VK_XBUTTON1)
                            | GetAsyncKeyState(VK_XBUTTON2)) & 0x8000) != 0;
                    }

                    // 일반 가상 클릭은 계속 비동기로 보낸다. 한 칸에 한해서만 수신 창이
                    // 클릭과 문자를 순서대로 처리한 후 복귀한다. 시간 초과도 재전송하지 않는다.
                    static bool SendFieldMessage(HWND dest, UINT msg, WPARAM value, LPARAM pos)
                    {
                        DWORD_PTR result = 0;
                        return SendMessageTimeoutW(dest, msg, value, pos,
                            SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 200, &result) != 0;
                    }

                    bool FocusedText(sint32 x, sint32 y, const wchar_t* units, int count,
                        bool (*stop)(payload), payload data, void (*pointer)(payload, sint32, sint32, bool))
                    {
                        const auto stopped = [&]() {return Utility_IsProgramBreak() || (stop && stop(data));};
                        if(!virtualMouse || !overlay || !surface || captureSurface != surface || stopped()
                            || !Check(true, nullptr, Stage::BeforeDown) || MouseHeld()
                            || x < 0 || x >= client.right - client.left || y < masked || y >= client.bottom - client.top)
                            return false;
                        const POINT point = {client.left + x, client.top + y};
                        const HWND hit = VirtualHit(point);
                        const DWORD thread = hit ? GetWindowThreadProcessId(hit, nullptr) : 0;
                        RECT boxBefore;
                        LPARAM packed;
                        if(!thread || !ProgramRect(hit, boxBefore) || !VirtualPoint(hit, boxBefore, point, packed))
                            return false;
                        if(pointer) pointer(data, point.x, point.y, false);
                        if(stopped() || !Check(true, nullptr, Stage::BeforeDown)) return false;

                        struct Restore
                        {
                            ProgramWindow& window;
                            bool done = false;
                            bool Finish() {done = true; return window.SwitchFocus(false);}
                            ~Restore() {if(!done) Finish();}
                        } restore{*this};
                        if(!SwitchFocus(true)) return false;
                        const auto active = [&]() {
                            return !stopped() && !MouseHeld() && GetForegroundWindow() == surface;
                        };
                        const auto settle = [&](int ms) {
                            for(int i = 0; i < ms; i += 4)
                            {
                                if(!active()) return false;
                                ::Sleep(4);
                            }
                            return active();
                        };
                        const auto ready = [&](GUITHREADINFO& gui) {
                            RECT now;
                            gui.cbSize = sizeof(gui);
                            return active() && Check(true, nullptr, Stage::BeforeDown) && VirtualHit(point) == hit
                                && GetWindowThreadProcessId(hit, nullptr) == thread
                                && ProgramRect(hit, now) && EqualRect(&now, &boxBefore)
                                && GetGUIThreadInfo(thread, &gui) && gui.hwndActive == surface
                                && !gui.hwndMenuOwner && !gui.hwndMoveSize && !gui.hwndCapture && active();
                        };
                        GUITHREADINFO gui = {};
                        if(!ready(gui) || !SendFieldMessage(hit, WM_MOUSEMOVE, 0, packed)
                            || !settle(24) || !ready(gui)) return false;

                        // 취소 및 예외 경로에서도 처음 누른 자식 창에만 한 번 해제를 보낸다.
                        struct Press
                        {
                            ProgramWindow& window;
                            HWND child;
                            DWORD thread;
                            POINT point;
                            LPARAM packed;
                            void (*pointer)(payload, sint32, sint32, bool);
                            payload data;
                            bool down;
                            bool Release()
                            {
                                down = false;
                                const bool sent = window.InProcess(child) && GetWindowThreadProcessId(child, nullptr) == thread
                                    && GetAncestor(child, GA_ROOT) == window.surface
                                    && SendFieldMessage(child, WM_LBUTTONUP, 0, packed);
                                if(pointer) pointer(data, point.x, point.y, false);
                                return sent;
                            }
                            ~Press() {if(down) Release();}
                        };
                        Press press{*this, hit, thread, point, packed, pointer, data, false};
                        SetLastError(ERROR_SUCCESS);
                        if(!SendFieldMessage(hit, WM_LBUTTONDOWN, MK_LBUTTON, packed))
                        {
                            // 눌림 처리 도중 시간 초과가 발생했다면 같은 자식 창의 해제만 시도한다.
                            press.down = (GetLastError() == ERROR_TIMEOUT);
                            return false;
                        }
                        press.down = true;
                        lastInput = hit;
                        if(pointer) pointer(data, point.x, point.y, true);
                        if(!settle(40) || !press.Release() || !settle(48) || !ready(gui)) return false;

                        const HWND recipient = gui.hwndFocus;
                        if(!recipient || !IsWindowUnicode(recipient)
                            || (recipient != hit && !IsChild(recipient, hit))) return false;
                        const auto began = GetTickCount64();
                        for(int i = 0; i < count; ++i)
                        {
                            if(GetTickCount64() - began >= 1000 || !ready(gui) || gui.hwndFocus != recipient
                                || !Owns(recipient) || GetWindowThreadProcessId(recipient, nullptr) != thread
                                || !active() || !SendFieldMessage(recipient, WM_CHAR, (WPARAM) units[i], 1))
                                return false;
                        }
                        if(!settle(32) || !ready(gui) || gui.hwndFocus != recipient) return false;
                        return restore.Finish() && !stopped();
                    }

                    // Never use the system keyboard, clipboard or a foreground
                    // fallback. A target that ignores WM_CHAR must be handled by
                    // the caller's visible-response check, not by retyping.
                    bool VirtualText(const TextClick& click, HWND hit, const wchar_t* units, int count,
                        bool (*stop)(payload), payload data)
                    {
                        HWND recipient = nullptr;
                        for(int i = 0; i < count; ++i)
                        {
                            if(!i) ::Sleep(48);
                            RECT now;
                            GUITHREADINFO gui = {};
                            gui.cbSize = sizeof(gui);
                            if((stop && stop(data)) || GetTickCount64() - click.when > 1000
                                || !Check(true, nullptr, Stage::BeforeDown) || VirtualHit(click.point) != hit
                                || GetWindowThreadProcessId(hit, nullptr) != click.tid
                                || !ProgramRect(hit, now) || !EqualRect(&now, &click.box)
                                || !GetGUIThreadInfo(click.tid, &gui) || gui.hwndCapture
                                || gui.hwndMenuOwner || gui.hwndMoveSize) return false;
                            const HWND dest = gui.hwndFocus ? gui.hwndFocus : hit;
                            if((recipient && recipient != dest) || (dest != hit && !IsChild(dest, hit))
                                || !Owns(dest) || !IsWindowUnicode(dest)
                                || GetWindowThreadProcessId(dest, nullptr) != click.tid
                                || !PostMessageW(dest, WM_CHAR, (WPARAM) units[i], 1)) return false;
                            recipient = dest;
                        }
                        return true;
                    }

                    // 투명 창의 픽셀 알파는 GetWindowRgn에 반영되지 않는다.
                    // 9개 표본과 실제 입력 좌표에서 모두 대상 창이 직접 입력을 받아야 한다.
                    bool PassesThrough(chars* reason = nullptr) const
                    {
                        const LONG dx = (client.right - client.left) / 6, dy = (client.bottom - client.top) / 6;
                        const LONG l = client.left + dx, r = client.right - dx - 1;
                        const LONG t = client.top + dy, b = client.bottom - dy - 1;
                        const LONG x = l + (r-l)/2, y = t + (b-t)/2;
                        const POINT points[] = {{l, t}, {x, t}, {r, t}, {l, y}, {x, y}, {r, y}, {l, b}, {x, b}, {r, b}};
                        int hits = 0;
                        for(const auto& p : points)
                        {
                            HWND hit = WindowFromPoint(p);
                            HWND top = hit ? GetAncestor(hit, GA_ROOT) : nullptr;
                            if(top == surface) continue;
                            if(!top || top != overlay)
                            {
                                if(reason) *reason = top ? "covered" : "visibility";
                                return false;
                            }
                            ++hits;
                        }
                        if(hits == 0) return true;
                        if(reason)
                        {
                            static const chars counts[] = {
                                "overlay:1/9", "overlay:2/9", "overlay:3/9", "overlay:4/9", "overlay:5/9",
                                "overlay:6/9", "overlay:7/9", "overlay:8/9", "overlay:9/9"};
                            *reason = counts[hits - 1];
                        }
                        return false;
                    }

                    // 레이어드 팝업의 투명 모서리 뒤에도 선택한 앱만 있어야 한다.
                    bool CanComposite(chars* reason) const
                    {
                        const auto fail = [&]() {if(reason) *reason = "covered"; return false;};
                        if(surface == root || client.left < box.left || client.top < box.top
                            || client.right > box.right || client.bottom > box.bottom
                            || (GetWindowLongPtrW(root, GWL_EXSTYLE) & (WS_EX_LAYERED | WS_EX_TRANSPARENT))) return fail();
                        HRGN shape = CreateRectRgn(0, 0, 0, 0);
                        if(!shape) return fail();
                        const bool shaped = GetWindowRgn(root, shape) != ERROR;
                        DeleteObject(shape);
                        if(shaped) return fail();
                        HWND h = surface;
                        for(int count = 0; count < 1024; ++count)
                        {
                            h = GetWindow(h, GW_HWNDNEXT);
                            if(h == root) return PassesThrough(reason);
                            if(!h) return fail();
                            if(!IsWindowVisible(h) || IsIconic(h)) continue;
                            RECT outer, overlap;
                            if(!GetWindowRect(h, &outer)) return fail();
                            if(!IntersectRect(&overlap, &client, &outer)) continue;
                            DWORD affinity = 0;
                            if(!Related(h) || (GetWindowDisplayAffinity(h, &affinity) && affinity != WDA_NONE)) return fail();
                        }
                        return fail();
                    }

                    enum class Stage {Capture, PrivateCapture, BeforeDown, AfterDown};
                    bool Check(bool visible, chars* reason = nullptr, Stage stage = Stage::Capture) const
                    {
                        const auto fail = [reason](chars code) {if(reason) *reason = code; return false;};
                        DWORD affinity = 0;
                        RECT now;
                        RECT layer = {};
                        if(!ReadFrame(now, layer, reason)) return false;
                        if(!EqualRect(&box, &now) || (overlay && !EqualRect(&overlayBox, &layer))) return fail("target");
                        if(overlay && visible && (box.left < layer.left || box.top < layer.top
                            || box.right > layer.right || box.bottom > layer.bottom)) return fail("target");
                        if(!visible) return true;
                        if(Utility_IsProgramBreak()) return fail("stopped");
                        if(!surface || Front() != surface || !Owns(surface) || !Related(surface)
                            || GetWindowThreadProcessId(surface, nullptr) != surfaceTid || IsHungAppWindow(surface)
                            || !ProgramRect(surface, now) || !EqualRect(&client, &now)) return fail("switch");
                        if(overlay && (client.left < overlayBox.left || client.top < overlayBox.top ||
                            client.right > overlayBox.right || client.bottom > overlayBox.bottom)) return fail("target");
                        if(surface != root && GetWindowDisplayAffinity(surface, &affinity) && affinity != WDA_NONE)
                            return fail("protected");
                        // 활성 팝업의 위쪽부터 가림 검사를 수행한다. 비활성 본창에는 입력하지 않는다.
                        using DwmQuery = HRESULT (WINAPI*)(HWND, DWORD, PVOID, DWORD);
                        auto query = ProgramProc<DwmQuery>("DwmGetWindowAttribute", L"dwmapi.dll");
                        DWORD cloaked = 0;
                        if(query && SUCCEEDED(query(root, 14, &cloaked, sizeof(cloaked))) && cloaked) return fail("hidden"); // DWMWA_CLOAKED
                        if(surface != root && query && SUCCEEDED(query(surface, 14, &cloaked, sizeof(cloaked))) && cloaked)
                            return fail("hidden");
                        // A direct message / private render only addresses
                        // the selected surface. Desktop copies still require
                        // the full pass-through, coverage and outline checks.
                        if(virtualMouse && stage != Stage::Capture) return true;
                        int count = 0;
                        bool layerAbove = !overlay;
                        for(HWND h = surface; (h = GetWindow(h, GW_HWNDPREV)) != nullptr;)
                        {
                            RECT outer, overlap;
                            if(++count > 1024) return fail("visibility");
                            if(!IsWindowVisible(h) || IsIconic(h)) continue;
                            if(!GetWindowRect(h, &outer)) return fail("visibility");
                            if(!IntersectRect(&overlap, &client, &outer)) continue;
                            if(query && SUCCEEDED(query(h, 14, &cloaked, sizeof(cloaked))) && cloaked) continue;
                            if(h == overlay)
                            {
                                layerAbove = true;
                                if(!PassesThrough(reason)) return false;
                                continue;
                            }
                            // 입력은 투명 레이어를 통과한다. 캡처는 해당 레이어가 실제로 제외될 때만 허용한다.
                            if(OutlineLayer::Matches(h, overlay, overlayTid))
                            {
                                if(stage == Stage::Capture && !OutlineLayer::Excluded(h)) return fail("covered");
                                continue;
                            }
                            OffsetRect(&overlap, -outer.left, -outer.top);
                            HRGN region = CreateRectRgn(0, 0, 0, 0);
                            if(!region) return fail("visibility");
                            bool covered = GetWindowRgn(h, region) == ERROR || RectInRegion(region, &overlap);
                            DeleteObject(region);
                            if(covered) return fail("covered");
                        }
                        //bx261223 대상이 덮개보다 앞에 있어도 실제로 가려지지 않고 입력을 직접 받으면 허용한다.
                        if(!layerAbove && stage != Stage::AfterDown && !PassesThrough(reason)) return false;
                        return true;
                    }
                };
            }
            #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
            namespace
            {
                // Resolve once from the host activity. A native worker's FindClass cannot see app classes.
                struct ProgramClass
                {
                    JavaVM* vm = nullptr;
                    jclass type = nullptr;

                    ProgramClass()
                    {
                        JNIEnv* env = GetAndroidJNIEnv();
                        if(!env || env->GetJavaVM(&vm) != JNI_OK) return;
                        jobject activity = GetAndroidApplicationActivity();
                        if(activity && env->PushLocalFrame(8) == JNI_OK)
                        {
                            auto owner = env->GetObjectClass(activity);
                            auto get = owner ? env->GetMethodID(owner, "getClassLoader", "()Ljava/lang/ClassLoader;") : nullptr;
                            auto loader = get ? env->CallObjectMethod(activity, get) : nullptr;
                            auto cls = !env->ExceptionCheck() && loader ? env->GetObjectClass(loader) : nullptr;
                            auto load = cls ? env->GetMethodID(cls, "loadClass", "(Ljava/lang/String;)Ljava/lang/Class;") : nullptr;
                            auto name = load ? env->NewStringUTF("org.boss2d.platform.WindowAccess") : nullptr;
                            auto local = name ? (jclass) env->CallObjectMethod(loader, load, name) : nullptr;
                            auto init = !env->ExceptionCheck() && local ? env->GetStaticMethodID(local, "initialize", "(Landroid/app/Activity;)V") : nullptr;
                            if(init) env->CallStaticVoidMethod(local, init, activity);
                            if(!env->ExceptionCheck() && init) type = (jclass) env->NewGlobalRef(local);
                            env->PopLocalFrame(nullptr);
                        }
                        if(activity) env->DeleteGlobalRef(activity);
                        if(env->ExceptionCheck()) env->ExceptionClear();
                    }
                };

                struct ProgramCall
                {
                    JNIEnv* env = nullptr;
                    jclass type = nullptr;
                    jmethodID method = nullptr;
                    JavaVM* joined = nullptr;
                    bool frame = false;

                    // Android NDK and the desktop JDK use different environment pointer types.
                    template<typename T>
                    void Attach(JavaVM* vm, jint (JNICALL *attach)(JavaVM*, T*, void*))
                    {
                        T local = nullptr;
                        if(attach(vm, &local, nullptr) == JNI_OK) {env = (JNIEnv*) local; joined = vm;}
                    }
                    ProgramCall(chars name, chars signature)
                    {
                        static const ProgramClass bridge;
                        if(!bridge.type) return;
                        type = bridge.type;
                        if(bridge.vm->GetEnv((void**) &env, JNI_VERSION_1_6) == JNI_EDETACHED)
                            Attach(bridge.vm, bridge.vm->functions->AttachCurrentThread);
                        if(!env || env->PushLocalFrame(8) != JNI_OK) return;
                        frame = true;
                        method = env->GetStaticMethodID(type, name, signature);
                    }
                    ~ProgramCall()
                    {
                        if(env && env->ExceptionCheck()) env->ExceptionClear();
                        if(frame) env->PopLocalFrame(nullptr);
                        if(joined) joined->DetachCurrentThread();
                    }
                    bool Ok() const {return method && !env->ExceptionCheck();}
                    jbyteArray Bytes(chars text) const
                    {
                        if(!Ok() || !text || std::strlen(text) > 16384) return nullptr;
                        const jsize n = (jsize) std::strlen(text);
                        auto data = env->NewByteArray(n);
                        if(data && n) env->SetByteArrayRegion(data, 0, n, (const jbyte*) text);
                        return data;
                    }
                    String Text(jobject value) const
                    {
                        auto data = (jbyteArray) value;
                        if(!Ok() || !data) return String();
                        const jsize n = env->GetArrayLength(data);
                        if(n <= 0 || n > 1024 * 1024) return String();
                        auto p = env->GetByteArrayElements(data, nullptr);
                        if(!p) return String();
                        String result((chars) p, n);
                        env->ReleaseByteArrayElements(data, p, JNI_ABORT);
                        return result;
                    }
                };
            }
            #endif

            sint32 Utility_GetProgramElevation()
            {
                #if BOSS_WINDOWS
                    HANDLE token = nullptr;
                    if(!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return -1;
                    TOKEN_ELEVATION elevation = {};
                    DWORD size = 0;
                    const BOOL ok = GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size);
                    CloseHandle(token);
                    if(!ok || size != sizeof(elevation)) return -1;
                    return elevation.TokenIsElevated ? 1 : 0;
                #else
                    return -1;
                #endif
            }

            sint32 Utility_RelaunchProgramAsAdmin(sint64 host, chars args)
            {
                #if BOSS_WINDOWS
                    if(Utility_GetProgramElevation() != 0) return -1;
                    const HWND owner = (HWND) (ublock) host;
                    DWORD pid = 0;
                    if(owner && (!GetWindowThreadProcessId(owner, &pid) || pid != GetCurrentProcessId())) return -1;

                    // Always launch this binary, regardless of the program name in argv[0].
                    std::wstring exe(32768, L'\0'), dir(32768, L'\0');
                    const DWORD pathLength = GetModuleFileNameW(nullptr, &exe[0], DWORD(exe.size()));
                    const DWORD dirLength = GetCurrentDirectoryW(DWORD(dir.size()), &dir[0]);
                    if(!pathLength || pathLength >= exe.size() || !dirLength || dirLength >= dir.size()) return -1;

                    // Skip only argv[0]. Leave quotes, spaces and backslashes in the raw argument tail intact.
                    const WString replacement = WString::FromChars(args ? args : "");
                    wchars params = replacement;
                    if(!args)
                    {
                        params = GetCommandLineW();
                        if(!params) return -1;
                        bool quoted = false;
                        while(*params)
                        {
                            if(*params == L'"') quoted = !quoted;
                            else if(!quoted && (*params == L' ' || *params == L'\t')) break;
                            ++params;
                        }
                        while(*params == L' ' || *params == L'\t') ++params;
                    }

                    SHELLEXECUTEINFOW info = {};
                    info.cbSize = sizeof(info);
                    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
                    info.hwnd = owner;
                    info.lpVerb = L"runas";
                    info.lpFile = exe.c_str();
                    info.lpParameters = *params ? params : nullptr;
                    info.lpDirectory = dir.c_str();
                    info.nShow = SW_SHOWNORMAL;

                    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
                    if(FAILED(init) && init != RPC_E_CHANGED_MODE) return -1;
                    const BOOL started = ShellExecuteExW(&info);
                    const DWORD error = started ? ERROR_SUCCESS : GetLastError();
                    const bool running = started && info.hProcess && WaitForSingleObject(info.hProcess, 0) == WAIT_TIMEOUT;
                    if(info.hProcess) CloseHandle(info.hProcess);
                    if(SUCCEEDED(init)) CoUninitialize();
                    if(!started && error == ERROR_CANCELLED) return 0;
                    return running ? 1 : -1;
                #else
                    (void) host; (void) args;
                    return -1;
                #endif
            }

            bool Utility_WaitForPreviousProgram(sint64 pid)
            {
                #if BOSS_WINDOWS
                    if(pid <= 0 || pid > 0xFFFFFFFFLL || DWORD(pid) == GetCurrentProcessId()) return false;
                    const HANDLE previous = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, DWORD(pid));
                    if(!previous) return GetLastError() == ERROR_INVALID_PARAMETER;
                    struct ScopedProcess
                    {
                        HANDLE handle;
                        ~ScopedProcess() {CloseHandle(handle);}
                    } closePrevious {previous};

                    // A process handle stays bound to its original process even if the PID is reused.
                    const DWORD state = WaitForSingleObject(previous, 0);
                    if(state != WAIT_TIMEOUT) return state == WAIT_OBJECT_0;
                    FILETIME priorStart = {}, selfStart = {}, exitTime = {}, kernel = {}, user = {};
                    const HANDLE self = GetCurrentProcess();
                    if(!GetProcessTimes(previous, &priorStart, &exitTime, &kernel, &user)
                        || !GetProcessTimes(self, &selfStart, &exitTime, &kernel, &user))
                        return WaitForSingleObject(previous, 0) == WAIT_OBJECT_0;
                    if(CompareFileTime(&priorStart, &selfStart) > 0) return true;

                    std::wstring priorPath(32768, L'\0'), selfPath(32768, L'\0');
                    const DWORD priorSize = GetProcessImageFileNameW(previous, &priorPath[0], DWORD(priorPath.size()));
                    const DWORD selfSize = GetProcessImageFileNameW(self, &selfPath[0], DWORD(selfPath.size()));
                    if(!priorSize || priorSize >= priorPath.size() || !selfSize || selfSize >= selfPath.size())
                        return WaitForSingleObject(previous, 0) == WAIT_OBJECT_0;
                    const int match = CompareStringOrdinal(priorPath.c_str(), int(priorSize), selfPath.c_str(), int(selfSize), TRUE);
                    if(!match) return false;
                    if(match != CSTR_EQUAL) return true;

                    // PlatformQuit finishes the old instance's settings writes before this handle is signaled.
                    return WaitForSingleObject(previous, 30000) == WAIT_OBJECT_0;
                #else
                    (void) pid;
                    return false;
                #endif
            }

            sint32 Utility_EnumPrograms(Context& programs, bool visible_only)
            {
                #if BOSS_WINDOWS && (!BOSS_WINDOWS_MINGW || BOSS_X64)
                    struct Payload
                    {
                        Context* mPrograms;
                        const bool mVisibleOnly;
                    } OnePayload {&programs, visible_only};
                    auto EnumWindowsProc = [](HWND hwnd, LPARAM lparam)->BOOL
                    {
                        Payload CurPayload = *((Payload*) lparam);
                        if(!CurPayload.mVisibleOnly || IsWindowVisible(hwnd))
                        {
                            Context& Programs = *CurPayload.mPrograms;
                            auto& NewProgram = Programs.AtAdding();
                            NewProgram.At("windowhandle").Set(String::FromInteger((sint64) (ublock) hwnd));
                            // 윈도우타이틀
                            wchar_t WindowTextW[MAX_PATH];
                            const sint32 WindowTextLength = GetWindowTextW(hwnd, WindowTextW, MAX_PATH);
                            const String WindowText = String::FromWChars(WindowTextW, WindowTextLength);
                            NewProgram.At("windowtext").Set(WindowText);
                            // 윈도우영역
                            RECT WindowRect = {};
                            GetWindowRect(hwnd, &WindowRect);
                            NewProgram.At("windowrect").At("left").Set(String::FromInteger((sint32) WindowRect.left));
                            NewProgram.At("windowrect").At("top").Set(String::FromInteger((sint32) WindowRect.top));
                            NewProgram.At("windowrect").At("right").Set(String::FromInteger((sint32) WindowRect.right));
                            NewProgram.At("windowrect").At("bottom").Set(String::FromInteger((sint32) WindowRect.bottom));
                            // 프로세스ID
                            DWORD ProcessID = 0;
                            GetWindowThreadProcessId(hwnd, &ProcessID); 
                            NewProgram.At("processid").Set(String::FromInteger((sint64) ProcessID));
                            const HWND Owner = GetWindow(hwnd, GW_OWNER);
                            NewProgram.At("owned").Set(Owner ? "1" : "0");
                            DWORD OwnerPID = 0;
                            if(Owner && Owner != hwnd && ProcessID && IsWindowVisible(Owner) && !IsIconic(Owner)
                                && GetWindowThreadProcessId(Owner, &OwnerPID) && OwnerPID == ProcessID)
                                NewProgram.At("ownerhandle").Set(String::FromInteger((sint64) (ublock) Owner));
                            // 파일패스
                            wchar_t FilePathW[MAX_PATH] = {};
                            HANDLE ProcHandle = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, ProcessID);
                            DWORD FilePathSize = ProcHandle ? GetProcessImageFileNameW(ProcHandle, FilePathW, MAX_PATH) : 0;
                            if(ProcHandle) CloseHandle(ProcHandle);
                            String FilePath = String::FromWChars(FilePathW, FilePathSize);
                            FilePath.Replace("\\", "/");
                            NewProgram.At("filepath").Set(FilePath);
                        }
                        return true;
                    };
                    EnumWindows(EnumWindowsProc, (LPARAM) &OnePayload);
                    return programs.LengthOfIndexable();
                #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    ProgramCall j("targetName", "()[B");
                    const String Name = j.Ok() ? j.Text(j.env->CallStaticObjectMethod(j.type, j.method)) : String();
                    if(!Name.Length()) return 0;
                    auto& Entry = programs.AtAdding();
                    Entry.At("windowtext").Set(Name);
                    Entry.At("filepath").Set(Name);
                    Entry.At("windowhandle").Set("1");
                    return programs.LengthOfIndexable();
                #else
                    return 0;
                #endif
            }

            void RaiseWindowNoActivate(sint64 hwnd)
            {
                #if BOSS_WINDOWS
                    const HWND host = (HWND) (ublock) hwnd;
                    DWORD pid = 0;
                    if(host && GetWindowThreadProcessId(host, &pid) == GetCurrentThreadId() && pid == GetCurrentProcessId()
                        && GetAncestor(host, GA_ROOT) == host && IsWindowVisible(host) && !IsIconic(host))
                        SetWindowPos(host, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER);
                #else
                    (void) hwnd;
                #endif
            }

            bool Utility_SyncWindowOutlines(sint64 host)
            {
                #if BOSS_WINDOWS
                    const HWND frame = (HWND) (ublock) host;
                    DWORD pid = 0;
                    return frame && GetWindowThreadProcessId(frame, &pid) == GetCurrentThreadId()
                        && pid == GetCurrentProcessId() && GetAncestor(frame, GA_ROOT) == frame
                        && OutlineLayer::Sync(frame);
                #else
                    (void) host;
                    return false;
                #endif
            }

            #if BOSS_WINDOWS
            template<typename Related>
            static bool QueryProgramAbove(HWND layer, HWND root, const Related& related, bool& above)
            {
                // 포커스와 실제 창 순서는 다를 수 있다. 관계없는 창과 클릭을 받지 않는 보조 창은 건너뛴다.
                above = false;
                using DwmQuery = HRESULT (WINAPI*)(HWND, DWORD, PVOID, DWORD);
                auto query = ProgramProc<DwmQuery>("DwmGetWindowAttribute", L"dwmapi.dll");
                int count = 0;
                for(HWND top = layer; (top = GetWindow(top, GW_HWNDPREV)) != nullptr;)
                {
                    if(++count > 1024) return false;
                    if(!IsWindowVisible(top) || IsIconic(top)) continue;
                    if(top != root && (!IsWindowEnabled(top) || !related(top)
                        || (GetWindowLongPtrW(top, GWL_EXSTYLE) & (WS_EX_NOACTIVATE | WS_EX_TRANSPARENT)))) continue;
                    DWORD cloaked = 0;
                    if(query && SUCCEEDED(query(top, 14, &cloaked, sizeof(cloaked))) && cloaked) continue;
                    above = true;
                    break;
                }
                return true;
            }
            #endif

            bool Utility_UpdateProgramFrameOrder(sint64 host, sint64 targetPid, bool raise, bool& attempted, sint64 target)
            {
                attempted = false;
                #if BOSS_WINDOWS
                    const HWND frame = (HWND) (ublock) host;
                    DWORD pid = 0;
                    if(!raise || targetPid <= 0 || targetPid > 0xFFFFFFFFLL || targetPid == GetCurrentProcessId() || !frame
                        || GetWindowThreadProcessId(frame, &pid) != GetCurrentThreadId()
                        || pid != GetCurrentProcessId() || GetAncestor(frame, GA_ROOT) != frame
                        || !IsWindowVisible(frame) || !IsWindowEnabled(frame) || IsIconic(frame)) return false;
                    const HWND root = (HWND) (ublock) target;
                    const auto related = [&](HWND h)
                    {
                        for(int i = 0; h && i < 32; ++i)
                        {
                            DWORD current = 0;
                            if(!GetWindowThreadProcessId(h, &current) || current != targetPid) return false;
                            if(!root || h == root) return true;
                            h = GetWindow(h, GW_OWNER);
                        }
                        return false;
                    };
                    if(root && (!related(root) || GetAncestor(root, GA_ROOT) != root
                        || !IsWindowVisible(root) || IsIconic(root))) return false;
                    const HWND front = GetForegroundWindow();
                    if(!front || (front != frame && !related(front))) return false;

                    // 클릭과 드래그가 끝나기 전에 포커스를 바꾸면 대상이 마우스 캡처를 잃는다.
                    GUITHREADINFO gui = {};
                    gui.cbSize = sizeof(gui);
                    if(!GetGUIThreadInfo(0, &gui) || gui.hwndCapture
                        || ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)
                            | GetAsyncKeyState(VK_MBUTTON)) & 0x8000)) return false;

                    // 작업 스레드의 요청이 도착하는 사이 순서가 바뀌거나 다른 앱으로 전환될 수 있다.
                    bool above = false;
                    if(!QueryProgramAbove(frame, root, related, above) || !above
                        || front != GetForegroundWindow()) return false;
                    attempted = true;
                    return SetForegroundWindow(frame) != FALSE;
                #else
                    (void) host; (void) targetPid; (void) raise; (void) target;
                    return false;
                #endif
            }

            bool Utility_PrepareProgramWindow(sint64 hwnd, sint64 pid, chars identity, sint64 host, bool restore, bool* minimized, bool* above, ublock window)
            {
                if(minimized) *minimized = false;
                if(above) *above = false;
                #if BOSS_WINDOWS
                    HWND h = (HWND) (ublock) hwnd, layer = (HWND) (ublock) host;
                    DWORD owner = 0;
                    if(!h || !identity || !*identity || pid <= 0 || pid == GetCurrentProcessId()
                        || h == GetDesktopWindow() || h == GetShellWindow() || h == HWND_BROADCAST) return false;
                    if(host && (!layer || !GetWindowThreadProcessId(layer, &owner) || owner != GetCurrentProcessId()
                        || GetAncestor(layer, GA_ROOT) != layer || !IsWindowVisible(layer) || IsIconic(layer))) return false;

                    // 재생 전에는 아직 접근 핸들이 없다. 첫 복원 전에 같은 실행 파일의 실제 창인지 검증한다.
                    ProgramWindow probe = {};
                    auto w = (ProgramWindow*) window;
                    if(!w)
                    {
                        w = &probe;
                        w->root = h;
                        w->tid = GetWindowThreadProcessId(h, &w->pid);
                        if(!w->tid || w->pid != pid) return false;
                        w->process = OpenProcess(PROCESS_QUERY_INFORMATION | SYNCHRONIZE, FALSE, w->pid);
                        if(!w->VerifyImage(h, identity)) return false;
                    }
                    else if(w->selection != h || w->pid != pid || !(w->imagePath == identity)) return false;
                    if(!w->InProcess(w->root) || GetWindowThreadProcessId(w->root, nullptr) != w->tid
                        || GetAncestor(w->root, GA_ROOT) != w->root || !IsWindowVisible(w->root)) return false;
                    if(w->RootMinimized())
                    {
                        if(minimized) *minimized = true;
                        if(!restore || w->virtualMouse) return true;
                        WINDOWPLACEMENT place = {};
                        place.length = sizeof(place);
                        const int command = GetWindowPlacement(w->root, &place) && (place.flags & WPF_RESTORETOMAXIMIZED)
                            ? SW_SHOWMAXIMIZED : SW_RESTORE;
                        return !Utility_IsProgramBreak() && w->RootMinimized() && ShowWindowAsync(w->root, command) != FALSE;
                    }
                    if(w->virtualMouse || !layer || !above) return true;
                    return QueryProgramAbove(layer, w->root, [&](HWND top) {return w->Related(top);}, *above);
                #else
                    (void) hwnd; (void) pid; (void) identity; (void) host; (void) restore; (void) window;
                    return false;
                #endif
            }

            bool Utility_ResizeProgramWindow(sint64 hwnd, sint64 pid, chars identity, sint32 width, sint32 height)
            {
                #if BOSS_WINDOWS
                    if(!hwnd || width < 64 || height < 64 || width > 16384 || height > 16384
                        || sint64(width) * height > 25000000) return false;
                    const ublock token = Utility_OpenProgramWindow(hwnd, pid, identity, 0, true, false);
                    if(!token) return false;
                    const bool accepted = ((ProgramWindow*) token)->ResizeClient(width, height);
                    Utility_CloseProgramWindow(token);
                    return accepted;
                #else
                    (void) hwnd; (void) pid; (void) identity; (void) width; (void) height;
                    return false;
                #endif
            }

            ublock Utility_OpenProgramWindow(sint64 hwnd, sint64 pid, chars identity, sint64 overlay, bool followOwner, bool virtualMouse)
            {
                #if !BOSS_WINDOWS
                    if(virtualMouse) return 0;
                #endif
                #if BOSS_WINDOWS
                    ProgramDpi dpi;
                    HWND h = (HWND) (ublock) hwnd;
                    DWORD owner = 0, tid = GetWindowThreadProcessId(h, &owner);
                    if(!dpi.old || !tid || pid != owner || owner == GetCurrentProcessId() || !identity || !*identity
                        || h == GetDesktopWindow() || h == GetShellWindow() || h == HWND_BROADCAST) return 0;
                    // 목록에서 먼저 팝업을 선택해도 닫힌 뒤 같은 소유 창으로 돌아갈 수 있게 한다.
                    if(followOwner)
                    {
                        for(int depth = 0; depth < 32; ++depth)
                        {
                            HWND parent = GetWindow(h, GW_OWNER);
                            DWORD parentPid = 0;
                            if(!parent || !IsWindowVisible(parent) || IsIconic(parent)) break;
                            const DWORD thread = GetWindowThreadProcessId(parent, &parentPid);
                            if(!thread || parentPid != owner) break;
                            h = parent;
                            tid = thread;
                        }
                    }
                    HWND layer = (HWND) (ublock) overlay;
                    RECT bounds = {};
                    if(overlay && (!layer || !ProgramRect(layer, bounds))) return 0;
                    auto w = new ProgramWindow{h, owner, tid, OpenProcess(PROCESS_QUERY_INFORMATION | SYNCHRONIZE, FALSE, owner),
                        {}, 0, false, layer, layer ? GetWindowThreadProcessId(layer, nullptr) : 0, bounds};
                    w->followOwner = followOwner;
                    w->virtualMouse = virtualMouse;
                    w->openedZoomed = IsZoomed(h) != FALSE;
                    RECT& r = w->box;
                    RECT visible;
                    MONITORINFO monitor = {};
                    monitor.cbSize = sizeof(monitor);
                    if(w->VerifyImage((HWND) (ublock) hwnd, identity) && ProgramRect(h, r) && r.right - r.left <= 16384 && r.bottom - r.top <= 16384
                        && (r.right - r.left) * (r.bottom - r.top) <= 25000000
                        && GetMonitorInfoW(MonitorFromRect(&r, MONITOR_DEFAULTTONULL), &monitor)
                        && IntersectRect(&visible, &r, &monitor.rcMonitor) && EqualRect(&r, &visible) && w->Check(false))
                    {
                        w->surface = w->root;
                        w->surfaceTid = w->tid;
                        w->client = w->box;
                        return (ublock) w;
                    }
                    delete w;
                    return 0;
                #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    (void) overlay; (void) followOwner;
                    ProgramCall j("begin", "([B)I");
                    auto package = j.Bytes(identity);
                    if(!package || !j.Ok()) return 0;
                    const jint token = j.env->CallStaticIntMethod(j.type, j.method, package);
                    return j.Ok() && token > 0 ? (ublock) token : 0;
                #else
                    return 0;
                #endif
            }

            void Utility_CloseProgramWindow(ublock window)
            {
                #if BOSS_WINDOWS
                    delete (ProgramWindow*) window;
                #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    ProgramCall j("end", "(I)V");
                    if(window && window <= 0x7fffffff && j.Ok()) j.env->CallStaticVoidMethod(j.type, j.method, (jint) window);
                #endif
            }

            bool Utility_GetProgramBounds(ublock window, rect128& rect, rect128* overlay, rect128* popup, bool* closed, sint32* popupDepth, bool* minimized, bool* maximized)
            {
                if(closed) *closed = false;
                if(popupDepth) *popupDepth = 0;
                if(maximized) *maximized = false;
                if(minimized) *minimized = false;
                if(popup) *popup = {};
                if(overlay) *overlay = {};
                #if BOSS_WINDOWS
                    ProgramDpi dpi;
                    auto w = (ProgramWindow*) window;
                    if(!w) return false;
                    w->forText = {};
                    if(w->followOwner) w->armed = false;
                    if(maximized && dpi.old) *maximized = w->RootMaximized();
                    if(!dpi.old || !(w->followOwner ? w->Select() : w->Check(false))
                        || (popupDepth && w->surface != w->root && !w->Related(w->surface, popupDepth)))
                    {
                        if(closed) *closed = w->RootClosed();
                        if(minimized && (!closed || !*closed)) *minimized = w->RootMinimized();
                        return false;
                    }
                    if(popup && w->surface != w->root)
                        *popup = {w->client.left, w->client.top, w->client.right, w->client.bottom};
                    rect = {w->box.left, w->box.top, w->box.right, w->box.bottom};
                    if(overlay && w->overlay)
                        *overlay = {w->overlayBox.left, w->overlayBox.top, w->overlayBox.right, w->overlayBox.bottom};
                    return true;
                #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    ProgramCall j("bounds", "(I)[I");
                    if(!window || window > 0x7fffffff || !j.Ok()) return false;
                    auto data = (jintArray) j.env->CallStaticObjectMethod(j.type, j.method, (jint) window);
                    if(!j.Ok() || !data || j.env->GetArrayLength(data) != 4) return false;
                    jint r[4];
                    j.env->GetIntArrayRegion(data, 0, 4, r);
                    if(!j.Ok()) return false;
                    rect = {r[0], r[1], r[2], r[3]};
                    return true;
                #else
                    return false;
                #endif
            }

            bool Utility_SetVirtualPointer(sint64 host, sint32 x, sint32 y, sint32 height, bool pressed, bool* captureExcluded)
            {
                if(captureExcluded) *captureExcluded=false;
                #if BOSS_WINDOWS
                    HWND frame=(HWND)(ublock)host;
                    // A destroyed frame also destroys its owned pointer.
                    if(!height && (!frame || !IsWindow(frame))) return true;
                    DWORD pid=0;
                    if(!frame || GetWindowThreadProcessId(frame,&pid)!=GetCurrentThreadId() ||
                        pid!=GetCurrentProcessId() || GetAncestor(frame,GA_ROOT)!=frame) return false;
                    OutlineLayer layer={frame,nullptr,false};
                    if(!EnumThreadWindows(GetCurrentThreadId(),ProgramPointer::Find,(LPARAM)&layer)) return false;
                    if(!height) return layer.Clear();
                    ProgramDpi dpi;
                    RECT bounds;
                    if(dpi.old && height>=20 && height<=96 && IsWindowVisible(frame) && !IsIconic(frame) &&
                        ProgramRect(frame,bounds) && x>=bounds.left && x<bounds.right && y>=bounds.top && y<bounds.bottom &&
                        ProgramPointer::Draw(layer,x,y,height,pressed))
                    {
                        if(captureExcluded) *captureExcluded=OutlineLayer::Excluded(layer.window);
                        return true;
                    }
                    layer.Clear();
                    return false;
                #else
                    (void) host; (void) x; (void) y; (void) height; (void) pressed;
                    return false;
                #endif
            }

            bool Utility_SetWindowOutlines(sint64 hwnd, const rect128* rects, const uint32* colors, sint32 count, sint32 thickness, bool ellipse, bool* captureExcluded)
            {
                if(captureExcluded) *captureExcluded = false;
                #if BOSS_WINDOWS
                    const HWND owner = (HWND) (ublock) hwnd;
                    DWORD pid = 0;
                    if(!owner || GetWindowThreadProcessId(owner, &pid) != GetCurrentThreadId()
                        || pid != GetCurrentProcessId() || GetAncestor(owner, GA_ROOT) != owner) return false;
                    OutlineLayer layer = {owner, nullptr, ellipse};
                    if(!EnumThreadWindows(GetCurrentThreadId(), OutlineLayer::Find, (LPARAM) &layer)) return false;
                    if(count == 0) return layer.Clear();
                    ProgramDpi dpi;
                    RECT bounds;
                    if(dpi.old && rects && colors && count > 0 && thickness > 0
                        && IsWindowVisible(owner) && !IsIconic(owner) && ProgramRect(owner, bounds)
                        && layer.Draw(bounds, rects, colors, count, thickness, ellipse))
                    {
                        if(captureExcluded) *captureExcluded = OutlineLayer::Excluded(layer.window);
                        return true;
                    }
                    layer.Clear();
                    return false;
                #else
                    (void) hwnd; (void) rects; (void) colors; (void) count; (void) thickness; (void) ellipse;
                    return false;
                #endif
            }

            chars Utility_GetProgramCaptureInfo(ublock window, sint64& hwnd, sint64* lastInput)
            {
                hwnd = 0;
                if(lastInput) *lastInput = 0;
                #if BOSS_WINDOWS
                    const auto w = (const ProgramWindow*) window;
                    if(!w) return "none";
                    const auto asHandle = [](HWND h) -> sint64
                    {
                        const auto value = (ublock) h;
                        return value <= (ublock) (std::numeric_limits<sint64>::max)() ? (sint64) value : 0;
                    };
                    hwnd = asHandle(w->captureSurface);
                    if(lastInput) *lastInput = asHandle(w->lastInput);
                    return w->captureRoute;
                #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    return window ? "android" : "none";
                #else
                    (void) window;
                    return "unavailable";
                #endif
            }

            bool Utility_CaptureProgramWindow(ublock window, uint08s& rgb, sint32& width, sint32& height, sint32 mask, chars* reason)
            {
                if(reason) *reason = "unavailable";
                #if BOSS_WINDOWS
                    ProgramDpi dpi;
                    auto w = (ProgramWindow*) window;
                    rgb.Clear();
                    width = height = 0;
                    if(w)
                    {
                        w->armed = false;
                        w->forText = {};
                        w->captureSurface = w->lastInput = nullptr;
                        w->captureRoute = "none";
                    }
                    if(!dpi.old || !w || mask < 0 || mask > 50)
                    {
                        if(reason) *reason = "invalid";
                        return false;
                    }
                    const int cx = w->client.right - w->client.left, cy = w->client.bottom - w->client.top;
                    w->masked = cy * mask / 100;
                    const int rows = cy - w->masked;
                    BITMAPINFO info = {{sizeof(BITMAPINFOHEADER), cx, -rows, 1, 32, BI_RGB, 0, 0, 0, 0, 0}, {}};
                    //bx261228 창 DC → 일반 화면 복사 → 레이어 합성 복사 순으로, 단색/복사 실패일 때만 재시도한다.
                    // 레이어드 창은 일반 화면 복사에서 창 뒤 화면이 나올 수 있으므로 그 단계를 건너뛴다.
                    const auto layered = [&]() {return (GetWindowLongPtrW(w->surface, GWL_EXSTYLE) & WS_EX_LAYERED) != 0;};
                    const bool isLayered = layered();
                    const bool popup = w->surface != w->root;
                    RECT area = w->client;
                    area.top += w->masked;
                    const auto fail = [reason](chars code) {if(reason) *reason = code; return false;};
                    // Never copy an occluding application. If a normal
                    // visibility check fails, allow only the target window's
                    // client render into a fresh DIB, with no desktop fallback.
                    const bool privateOnly = w->virtualMouse && !w->Check(true, reason);
                    const auto stage = privateOnly ? ProgramWindow::Stage::PrivateCapture : ProgramWindow::Stage::Capture;
                    const int firstPass = privateOnly ? -1 : (isLayered && popup ? 2 : 0);
                    for(int pass = firstPass; pass < (privateOnly ? 0 : 3); ++pass)
                    {
                        if(pass == 1 && isLayered) continue;
                        const bool screen = pass > 0;
                        const bool composite = pass == 2;
                        if(!w->Check(true, reason, stage)) return false;
                        if(layered() != isLayered) return fail("switch");
                        w->captureSurface = w->surface;
                        w->captureRoute = privateOnly ? "window-print" : !screen ? "window" : !composite ? "desktop" :
                            (isLayered && popup ? "layered-popup" : "layered");
                        CaptureBackdrop backdrop;
                        const bool useOwner = isLayered && popup && CaptureBackdrop::Opaque(w->root)
                            && !(GetWindowLongPtrW(w->root, GWL_EXSTYLE) & WS_EX_LAYERED);
                        if(screen)
                        {
                            if(GetWindowLongPtrW(w->surface, GWL_EXSTYLE) & WS_EX_TRANSPARENT) return fail("visibility");
                            if(!w->PassesThrough(reason)) return false;
                            if(!useOwner && !CaptureBackdrop::Opaque(w->surface))
                            {
                                if(!composite) continue;
                                if(!backdrop.Place(w->surface, area)) return fail("visibility");
                            }
                        }
                        const auto readable = [&]()
                        {
                            if(!w->Check(true, reason, stage)) return false;
                            if(layered() != isLayered) return fail("switch");
                            if(!screen) return true;
                            if(useOwner) return w->CanComposite(reason);
                            if(!w->PassesThrough(reason)) return false;
                            if(backdrop.pane ? !backdrop.Matches(w->surface, area) : !CaptureBackdrop::Opaque(w->surface))
                                return fail("visibility");
                            return true;
                        };
                        if(screen && !readable()) return false;
                        HWND source = screen ? nullptr : w->surface;
                        const int x = screen ? area.left : 0;
                        const int y = screen ? area.top : w->masked;
                        HDC src = GetDC(source), dst = src ? CreateCompatibleDC(src) : nullptr;
                        void* pixels = nullptr;
                        HBITMAP dib = dst ? CreateDIBSection(src, &info, DIB_RGB_COLORS, &pixels, nullptr, 0) : nullptr;
                        HGDIOBJ old = (dib && pixels) ? SelectObject(dst, dib) : nullptr;
                        const bool selected = old && old != HGDI_ERROR;
                        bool ok = false;
                        if(selected && privateOnly)
                        {
                            // PW_CLIENTONLY | PW_RENDERFULLCONTENT. An app may
                            // refuse or return a uniform frame. Neither arms input.
                            std::memset(pixels, 0, 4 * cx * rows);
                            const auto print = ProgramProc<BOOL (WINAPI*)(HWND, HDC, UINT)>("PrintWindow");
                            ok = print && SetViewportOrgEx(dst, 0, -w->masked, nullptr)
                                && print(w->surface, dst, 0x00000003) && GdiFlush();
                        }
                        else if(selected)
                            ok = BitBlt(dst, 0, 0, cx, rows, src, x, y, composite ? (SRCCOPY | CAPTUREBLT) : SRCCOPY) && GdiFlush();
                        if(selected) SelectObject(dst, old);
                        if(dst) DeleteDC(dst);
                        if(src) ReleaseDC(source, src);
                        if(!ok)
                        {
                            if(dib) DeleteObject(dib);
                            if(privateOnly) return fail("virtual-copy");
                            if(reason) *reason = "copy";
                            continue;
                        }
                        if(!readable())
                        {
                            DeleteObject(dib);
                            return false;
                        }
                        bytes in = (bytes) pixels;
                        // 엔진과 같은 RGB 임계값을 사용한다. 알파나 1~2단계 잡음은 화면 변화가 아니다.
                        bool uniform = true;
                        for(int i = 1; i < cx * rows; ++i)
                        {
                            const auto pixel = in + 4 * i;
                            if(std::abs(pixel[0] - in[0]) >= 3 || std::abs(pixel[1] - in[1]) >= 3
                                || std::abs(pixel[2] - in[2]) >= 3) {uniform = false; break;}
                        }
                        if(uniform && !composite)
                        {
                            DeleteObject(dib);
                            if(privateOnly) return fail("virtual-copy");
                            continue;
                        }
                        uint08* out = rgb.AtDumping(0, 3 * cx * cy);
                        std::memset(out, 0, 3 * cx * w->masked);
                        out += 3 * cx * w->masked;
                        for(int n = 0; n < cx * rows; ++n, in += 4, out += 3)
                        {
                            out[0] = in[2]; out[1] = in[1]; out[2] = in[0];
                        }
                        DeleteObject(dib);
                        width = cx;
                        height = cy;
                        // 최종 단색 화면은 가린 진단 이미지로만 반환한다. 입력을 허용하지 않는다.
                        if(uniform) return fail("uniform");
                        w->armed = true;
                        if(reason) *reason = nullptr;
                        return true;
                    }
                    return false;
                #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    width = height = 0;
                    rgb.Clear();
                    ProgramCall j("capture", "(II)[B");
                    if(!window || window > 0x7fffffff || !j.Ok()) return false;
                    auto data = (jbyteArray) j.env->CallStaticObjectMethod(j.type, j.method, (jint) window, mask);
                    if(!j.Ok() || !data) return false;
                    const jint n = j.env->GetArrayLength(data) - 8;
                    if(n <= 0 || n > 3 * 8000000) return false;
                    jint size[2];
                    j.env->GetByteArrayRegion(data, 0, 8, (jbyte*) size);
                    if(!j.Ok() || size[0] <= 0 || size[1] <= 0 || (sint64) size[0] * size[1] != n / 3 || n % 3) return false;
                    j.env->GetByteArrayRegion(data, 8, n, (jbyte*) rgb.AtDumping(0, n));
                    if(!j.Ok()) {rgb.Clear(); return false;}
                    if(reason) *reason = nullptr;
                    width = size[0];
                    height = size[1];
                    return true;
                #else
                    rgb.Clear();
                    width = height = 0;
                    return false;
                #endif
            }

            bool Utility_SendProgramGesture(ublock window, sint32 kind, sint32 x, sint32 y, sint32 x2, sint32 y2, bool (*stop)(payload), payload data, bool* beforeDown, void (*pointer)(payload, sint32, sint32, bool))
            {
                (void) pointer;
                if(beforeDown) *beforeDown = false;
                #if BOSS_WINDOWS
                    ProgramDpi dpi;
                    auto w = (ProgramWindow*) window;
                    if(!w) return false;
                    w->forText = {};
                    if(!w->armed) return false;
                    w->armed = false;
                    const auto interrupted = [&]() {return Utility_IsProgramBreak() || (stop && stop(data));};
                    if(!dpi.old || (kind != 0 && kind != 1) || interrupted()) return false;
                    if(beforeDown) *beforeDown = true;
                    if(!w->Check(true, nullptr, ProgramWindow::Stage::BeforeDown)) return false;
                    const RECT& r = w->client;
                    const auto valid = [&](int u, int v) {
                        return 0 <= u && u < r.right-r.left && w->masked <= v && v < r.bottom-r.top;
                    };
                    if(!valid(x, y) || (kind && !valid(x2, y2))) return false;
                    if(w->virtualMouse) return w->VirtualGesture(kind, x, y, x2, y2, stop, data, beforeDown, pointer);

                    //bx261222 실제 포인터는 모니터 원점이 음수인 경우도 화면 물리 픽셀로 이동한다.
                    const int steps = kind ? 12 : 0;
                    POINT path[13];
                    HWND h = nullptr;
                    for(int i = 0; i <= steps; ++i)
                    {
                        const POINT p = {r.left+x+(kind ? (x2-x)*i/steps : 0), r.top+y+(kind ? (y2-y)*i/steps : 0)};
                        if(!i) h = WindowFromPoint(p);
                        if(!w->Owns(h) || WindowFromPoint(p) != h) return false;
                        path[i] = p;
                    }
                    const DWORD tid = GetWindowThreadProcessId(h, nullptr);
                    RECT child;
                    if(!tid || !ProgramRect(h, child)) return false;
                    const auto held = [](int key) {return (GetAsyncKeyState(key) & 0x8000) != 0;};
                    const auto ready = [&](POINT p, bool dragging)
                    {
                        RECT now;
                        GUITHREADINFO gui = {};
                        gui.cbSize = sizeof(gui);
                        const auto stage = dragging ? ProgramWindow::Stage::AfterDown : ProgramWindow::Stage::BeforeDown;
                        if(interrupted() || !w->Check(true, nullptr, stage) || !w->Owns(h) || GetWindowThreadProcessId(h, nullptr) != tid
                            || !ProgramRect(h, now) || !EqualRect(&now, &child) || !PtInRect(&child, p)
                            || WindowFromPoint(p) != h || !GetGUIThreadInfo(0, &gui)
                            || (gui.hwndCapture && (!dragging || !w->Owns(gui.hwndCapture)))) return false;
                        // 기존 누름이나 조합키를 자동화가 이어받지 않도록 한다.
                        return !held(VK_CONTROL) && !held(VK_MENU) && !held(VK_SHIFT) && !held(VK_LWIN) && !held(VK_RWIN)
                            && !held(VK_MBUTTON) && !held(VK_XBUTTON1) && !held(VK_XBUTTON2)
                            && !held(VK_RBUTTON) && (dragging || !held(VK_LBUTTON));
                    };
                    const auto at = [](POINT p) {
                        POINT actual;
                        return GetCursorPos(&actual) && actual.x == p.x && actual.y == p.y;
                    };
                    const auto settle = [&](int ms) {
                        for(int i = 0; i < ms; i += 4) {
                            if(interrupted()) return false;
                            ::Sleep(4);
                        }
                        return !interrupted();
                    };
                    if(!ready(path[0], false) || interrupted() || !SetCursorPos(path[0].x, path[0].y)
                        || !settle(32) || !ready(path[0], false) || !at(path[0]) || interrupted()) return false;

                    // 정상 종료, 중단, 대상 변경 중 어느 경우에도 직접 누른 버튼만 해제한다.
                    struct Press
                    {
                        bool down;
                        static bool Send(DWORD flag)
                        {
                            INPUT input = {};
                            input.type = INPUT_MOUSE;
                            input.mi.dwFlags = flag;
                            return SendInput(1, &input, sizeof(input)) == 1;
                        }
                        bool Release()
                        {
                            if(down && Send(MOUSEEVENTF_LEFTUP)) down = false;
                            return !down;
                        }
                        ~Press() {if(down) Release();}
                    };
                    if(beforeDown) *beforeDown = false;
                    Press press = {Press::Send(MOUSEEVENTF_LEFTDOWN)};
                    if(!press.down) return false;
                    // 직전 ready에서 WindowFromPoint로 확인한 실제 자식 창. 누름을 전송했을 때만 남긴다.
                    w->lastInput = h;
                    // WPF가 실제 왼쪽 버튼의 눌림 상태를 처리할 시간을 둔다.
                    if(!settle(kind ? 16 : 40)) return false;
                    for(int i = 1; i <= steps; ++i)
                    {
                        const POINT p = path[i];
                        if(!ready(p, true) || !at(path[i-1]) || interrupted() || !SetCursorPos(p.x, p.y)
                            || !settle(12)) return false;
                    }
                    //bx261222 누르는 순간 팝업을 여닫는 컨트롤은 같은 소유 창 내의 전환만 인정한다.
                    // 새 창에 다시 누르지 않고, 이미 누른 버튼만 해제한 뒤 다음 캡처에서 좌표를 갱신한다.
                    if(!kind && w->followOwner && !interrupted() && at(path[0]) && w->Check(false))
                    {
                        const HWND next = w->Front();
                        //bx261224 이전 팝업이 닫히고 부모가 다시 활성화되기 전에는 Front가 잠시 비어 있다.
                        // 이미 전달한 누름은 해제만 하고 새 좌표에 재전송하지 않는다.
                        const bool switching = !next && !IsWindowEnabled(w->root)
                            && (!IsWindowVisible(w->surface) || !IsWindowEnabled(w->surface));
                        if(((next && next != w->surface) || switching) && !interrupted()) return press.Release();
                    }
                    // 클릭을 이미 전달한 뒤 기준 창이 닫히거나 최소화되었다면 해제만 전송하고 클릭 결과를 보존한다.
                    const bool same = ready(path[steps], true);
                    if(!same && (kind || (!w->RootClosed() && !w->RootMinimized()))) return false;
                    if(!at(path[steps]) || interrupted() || !press.Release()) return false;
                    if(same && !kind && w->surface == w->captureSurface)
                        w->forText = {tid, GetTickCount64(), child, path[0]};
                    return true;
                #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    if(stop && stop(data)) return false;
                    ProgramCall j("perform", "(IIIIII)V");
                    if(!window || window > 0x7fffffff || !j.Ok()) return false;
                    j.env->CallStaticVoidMethod(j.type, j.method, (jint) window, kind, x, y, x2, y2);
                    return j.Ok();
                #else
                    return false;
                #endif
            }

            //bx261229 가상 입력 한 칸에서만 활성 창을 전환하고 원래 덮개 창으로 복귀한다.
            bool Utility_SendProgramFocusedText(ublock window, sint32 x, sint32 y, chars text, bool (*stop)(payload), payload data, void (*pointer)(payload, sint32, sint32, bool))
            {
                #if BOSS_WINDOWS
                    auto w = (ProgramWindow*) window;
                    if(!w) return false;
                    w->forText = {};
                    if(!w->armed) return false;
                    w->armed = false;
                    ProgramDpi dpi;
                    if(!dpi.old) return false;
                    struct Field
                    {
                        wchar_t units[128];
                        ~Field() {SecureZeroMemory(this, sizeof(*this));}
                    } field = {};
                    const int count = ProgramWindow::DecodeText(text, field.units);
                    return count > 0 && w->FocusedText(x, y, field.units, count, stop, data, pointer);
                #else
                    (void) window; (void) x; (void) y; (void) text; (void) stop; (void) data; (void) pointer;
                    return false;
                #endif
            }

            //bx261228 사용자 지정 입력칸을 직접 클릭한 직후에만 허용한다. 포커스 이동 및 재전송 금지.
            bool Utility_SendProgramText(ublock window, chars text, bool (*stop)(payload), payload data)
            {
                #if BOSS_WINDOWS
                    auto w = (ProgramWindow*) window;
                    if(!w) return false;
                    const auto click = w->forText;
                    w->forText = {};
                    const HWND hit = w->lastInput;
                    if(!click.tid || !hit || !text || !*text || w->armed || w->captureSurface != w->surface) return false;
                    ProgramDpi dpi;
                    const auto interrupted = [&]() {
                        return Utility_IsProgramBreak() || (stop && stop(data)) || GetTickCount64() - click.when > 1000;
                    };
                    if(!dpi.old || interrupted()) return false;

                    // 전체를 먼저 검사한다. 줄바꿈, 탭, 제어 문자 및 잘못된 UTF-8은 한 글자도 보내지 않는다.
                    struct Keyboard
                    {
                        wchar_t units[128];
                        INPUT keys[256];
                        ~Keyboard() {SecureZeroMemory(this, sizeof(*this));}
                    } buffer = {};
                    const int count = ProgramWindow::DecodeText(text, buffer.units);
                    if(count <= 0) return false;
                    for(int i = 0; i < count; ++i)
                    {
                        const auto& c = buffer.units[i];
                        auto& down = buffer.keys[i * 2];
                        down.type = INPUT_KEYBOARD;
                        // 에뮬레이터가 숫자 키를 인식하도록 0부터 9까지는 일반 키 이벤트를 사용한다.
                        if(L'0' <= c && c <= L'9') down.ki.wVk = (WORD) c;
                        else
                        {
                            down.ki.wScan = (WORD) c;
                            down.ki.dwFlags = KEYEVENTF_UNICODE;
                        }
                        auto& up = buffer.keys[i * 2 + 1];
                        up = down;
                        up.ki.dwFlags |= KEYEVENTF_KEYUP;
                    }

                    if(w->virtualMouse) return w->VirtualText(click, hit, buffer.units, count, stop, data);

                    // 마우스 해제 처리를 기다린다. 포커스가 다른 창으로 이동하면 복구를 시도하지 않는다.
                    HWND focus = nullptr;
                    const auto ready = [&]() {
                        GUITHREADINFO gui = {};
                        gui.cbSize = sizeof(gui);
                        if(!GetGUIThreadInfo(0, &gui) || gui.hwndActive != w->surface
                            || gui.hwndCapture || gui.hwndMenuOwner || gui.hwndMoveSize
                            || !w->Owns(gui.hwndFocus) || (focus && focus != gui.hwndFocus)) return false;
                        // 렌더링 전용 자식 창을 쓰는 앱은 그 창의 부모가 키보드를 받을 수 있다.
                        focus = gui.hwndFocus;
                        if(focus != hit && !IsChild(focus, hit)) return false;
                        const int keys[] = {VK_CONTROL, VK_MENU, VK_SHIFT, VK_LWIN, VK_RWIN, VK_RETURN, VK_TAB,
                            VK_LBUTTON, VK_MBUTTON, VK_RBUTTON, VK_XBUTTON1, VK_XBUTTON2};
                        for(int key : keys) if(GetAsyncKeyState(key) & 0x8000) return false;
                        return GetForegroundWindow() == w->surface;
                    };
                    for(int step = 0; step < 8; ++step)
                    {
                        ::Sleep(16);
                        if(interrupted() || GetForegroundWindow() != w->surface) return false;
                        if(step == 0) continue;
                        RECT now;
                        POINT cursor;
                        if(!w->Check(true, nullptr, ProgramWindow::Stage::BeforeDown) || !w->Owns(hit)
                            || GetWindowThreadProcessId(hit, nullptr) != click.tid
                            || !ProgramRect(hit, now) || !EqualRect(&now, &click.box)
                            || !GetCursorPos(&cursor) || cursor.x != click.point.x || cursor.y != click.point.y
                            || WindowFromPoint(cursor) != hit || !ready()) return false;
                    }
                    if(interrupted() || !ready()) return false;
                    // 한 묶음으로만 전송한다. 부분 성공 시 이미 누른 키만 해제한다.
                    const UINT length = (UINT) count * 2;
                    const UINT sent = SendInput(length, buffer.keys, sizeof(INPUT));
                    if(sent < length && (sent & 1)) SendInput(1, &buffer.keys[sent], sizeof(INPUT));
                    return sent == length;
                #else
                    (void) window; (void) text; (void) stop; (void) data;
                    return false;
                #endif
            }

            #if BOSS_WINDOWS
            namespace
            {
                // 전용 작업 스레드의 Esc 메시지만 소비한다.
                const int ProgramBreakId = 0x53A7;
                thread_local bool ProgramBreakMonitoring = false;
                thread_local bool ProgramBreakRegistered = false;
                thread_local bool ProgramBreakLatched = false;

                bool TakeProgramBreak()
                {
                    MSG msg = {};
                    const HWND threadOnly = (HWND) (INT_PTR) -1;
                    return PeekMessageW(&msg, threadOnly, WM_HOTKEY, WM_HOTKEY, PM_NOREMOVE)
                        && msg.wParam == ProgramBreakId
                        && PeekMessageW(&msg, threadOnly, WM_HOTKEY, WM_HOTKEY, PM_REMOVE);
                }
            }
            #endif

            bool Utility_SetProgramBreakMonitor(bool enable)
            {
                #if BOSS_WINDOWS
                    if(enable)
                    {
                        if(ProgramBreakMonitoring) return ProgramBreakRegistered;
                        ProgramBreakMonitoring = true;
                        ProgramBreakLatched = false;
                        // MOD_NOREPEAT. 단축키가 이미 사용 중이면 눌림 상태를 직접 확인한다.
                        ProgramBreakRegistered = RegisterHotKey(nullptr, ProgramBreakId, 0x4000, VK_ESCAPE) != FALSE;
                        return ProgramBreakRegistered;
                    }
                    if(ProgramBreakRegistered)
                    {
                        if(!UnregisterHotKey(nullptr, ProgramBreakId)) return false;
                        while(TakeProgramBreak()) {}
                    }
                    ProgramBreakMonitoring = ProgramBreakRegistered = ProgramBreakLatched = false;
                    return true;
                #else
                    (void) enable;
                    return false;
                #endif
            }

            bool Utility_IsProgramBreak()
            {
                #if BOSS_WINDOWS
                    const bool held = ((GetAsyncKeyState(VK_ESCAPE) | GetAsyncKeyState(VK_PAUSE) |
                        GetAsyncKeyState(VK_CANCEL)) & 0x8000) != 0;
                    if(!ProgramBreakMonitoring) return held;
                    if(held || (ProgramBreakRegistered && TakeProgramBreak())) ProgramBreakLatched = true;
                    return ProgramBreakLatched;
                #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    ProgramCall j("stopped", "()Z");
                    if(!j.Ok()) return true;
                    const jboolean stopped = j.env->CallStaticBooleanMethod(j.type, j.method);
                    return !j.Ok() || stopped;
                #else
                    return false;
                #endif
            }

            String Utility_GetProgramControls(ublock window)
            {
                #if BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    ProgramCall j("nodeData", "(I)[B");
                    if(!window || window > 0x7fffffff || !j.Ok()) return String();
                    return j.Text(j.env->CallStaticObjectMethod(j.type, j.method, (jint) window));
                #else
                    return "[]";
                #endif
            }

            chars Utility_GetDeviceID()
            {
                static String DeviceID;
                if(DeviceID.Length())
                    return DeviceID;

                // 하드웨어정보
                sint32 OSCode16 = 0x1F; // 32가지
                Map<String> StringCollector;
                #if BOSS_WINDOWS
                    OSCode16 &= 0x01;
                    wchar_t UserName[256 + 1];
                    DWORD UserNameLen = 256 + 1;
                    if(GetUserNameW(UserName, &UserNameLen))
                        StringCollector("UserName") = String::FromWChars(UserName);
                    DWORD VolSerial = 0;
                    if(GetVolumeInformationA("C:/", NULL, 0, &VolSerial, NULL, NULL, NULL, 0))
                        StringCollector("VolSerial") = String::Format("%X", VolSerial);
                #elif BOSS_LINUX
                    OSCode16 &= 0x02;
                    const int Sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
                    if(Sock != -1)
                    {
                        struct ifreq Ifr;
                        struct ifconf Ifc;
                        char Buf[1024];
                        Ifc.ifc_len = sizeof(Buf);
                        Ifc.ifc_buf = Buf;
                        if(ioctl(Sock, SIOCGIFCONF, &Ifc) == -1) {}
                        struct ifreq* It = Ifc.ifc_req;
                        const struct ifreq* const End = It + (Ifc.ifc_len / sizeof(struct ifreq));
                        while(It != End)
                        {
                            strcpy(Ifr.ifr_name, It->ifr_name);
                            if(ioctl(Sock, SIOCGIFFLAGS, &Ifr) == 0)
                            if(!(Ifr.ifr_flags & IFF_LOOPBACK))
                            if(ioctl(Sock, SIOCGIFHWADDR, &Ifr) == 0)
                            {
                                String Ip6Text;
                                bytes Ip6Code = (bytes) Ifr.ifr_hwaddr.sa_data;
                                for(sint32 i = 0; i < 6; ++i)
                                {
                                    if(0 < i) Ip6Text += '.';
                                    Ip6Text += String::FromInteger(Ip6Code[i] & 0xFF);
                                }
                                StringCollector("Ip6") = Ip6Text;
                                break;
                            }
                            It++;
                        }
                    }
                #elif BOSS_WASM
                    OSCode16 &= 0x03;
                    char UuidText[36 + 1] {0}; // 3fb17ebc-bc38-4939-bc8b-74f2443281d4
                    WaitForWasmReady();
                    if(FILE* UuidFile = fopen("/boss2d/uuid.txt", "r+t"))
                    {
                        fread(UuidText, 1, 36, UuidFile);
                        fclose(UuidFile);
                    }
                    else
                    {
                        uuid_t UuidHandle;
                        uuid_generate(UuidHandle);
                        uuid_unparse(UuidHandle, UuidText);
                        if(FILE* UuidFile = fopen("/boss2d/uuid.txt", "w+t"))
                        {
                            fwrite(UuidText, 1, 36, UuidFile);
                            fclose(UuidFile);
                            WaitForWasmFlush();
                        }
                    }
                    StringCollector("Uuid") = UuidText;
                #else
                    OSCode16 &= 0x00;
                    StringCollector("Unknown") = "null";
                #endif

                // 핑거프린트화
                String FingerPrint;
                for(sint32 i = 0, iend = StringCollector.Count(); i < iend; ++i)
                {
                    if(0 < i) FingerPrint += '_';
                    FingerPrint += *StringCollector.AccessByOrder(i);
                }

                // CRC64처리
                uint64 CrcTable[256];
                for(sint32 i = 0; i < 256; ++i)
                {
                    uint64 crc = i;
                    for(sint32 j = 0; j < 8; ++j)
                    {
                        if(crc & 1)
                            crc = (crc >> 1) ^ 0xC96C5795D7870F42;
                        else crc >>= 1;
                    }
                    CrcTable[i] = crc;
                }
                uint64 CrcCode = 0;
                chars CrcFocus = FingerPrint;
                while(*CrcFocus)
                    CrcCode = CrcTable[(CrcCode ^ *(CrcFocus++)) & 0xFF] ^ (CrcCode >> 8);

                // 6자리 장치식별코드
                sint32 DeviceCode[10];
                DeviceCode[0] = ((OSCode16 & 0x1F) << 1) | (CrcCode & 0x1);
                for(sint32 i = 0; i < 9; ++i)
                    DeviceCode[i + 1] = (CrcCode >> (1 + i * 7)) & 0x3F;

                // 장치식별ID화
                for(sint32 i = 0; i < 10; ++i)
                {
                    const sint32 CurCode = DeviceCode[i];
                    if(CurCode < 26)
                        DeviceID += 'A' + CurCode;
                    else if(CurCode < 26 + 26)
                        DeviceID += 'a' + (CurCode - 26);
                    else if(CurCode < 26 + 26 + 10)
                        DeviceID += '0' + (CurCode - 26 - 26);
                    // 어차피 CRC64과정에서 손실된 정보라 미관상 조금 더 손실시킴
                    else if(CurCode == 10 + 26 + 26)
                        DeviceID += 'x';
                    else DeviceID += 'X';
                }
                return DeviceID;
            }

            sint64 Utility_CurrentAvailableMemory(sint64* totalbytes)
            {
                #if BOSS_WINDOWS
                    MEMORYSTATUSEX MemoryStatus;
                    Memory::Set(&MemoryStatus, 0, sizeof(MemoryStatus));
                    MemoryStatus.dwLength = sizeof(MemoryStatus);
                    if(GlobalMemoryStatusEx(&MemoryStatus))
                    {
                        if(totalbytes) *totalbytes = (sint64) MemoryStatus.ullTotalPhys;
                        return (sint64) MemoryStatus.ullAvailPhys;
                    }
                #elif BOSS_ANDROID
                    struct sysinfo MemoryStatus;
                    if(!sysinfo(&MemoryStatus))
                    {
                        if(totalbytes) *totalbytes = (sint64) MemoryStatus.totalram;
                        return (sint64) MemoryStatus.freeram;
                    }
                #endif
                return -1;
            }

            double Utility_CurrentTrafficCPU()
            {
                #if BOSS_WINDOWS && !BOSS_WINDOWS_MINGW
                    static struct CPUStateClass
                    {
                        CPUStateClass()
                        {
                            PdhOpenQuery(NULL, NULL, &mCpuQuery);
                            PdhAddCounterW(mCpuQuery, L"\\Processor(_Total)\\% Processor Time", NULL, &mCpuTotal);
                            PdhCollectQueryData(mCpuQuery);
                        }
                        ~CPUStateClass() {}
                        PDH_HQUERY mCpuQuery;
                        PDH_HCOUNTER mCpuTotal;
                    } CPUState;

                    PDH_FMT_COUNTERVALUE CounterVal;
                    PdhCollectQueryData(CPUState.mCpuQuery);
                    PdhGetFormattedCounterValue(CPUState.mCpuTotal, PDH_FMT_DOUBLE, NULL, &CounterVal);
                    return CounterVal.doubleValue * 0.01;
                #endif
                return 0;
            }

            chars Utility_GetTimeRTC(chars devicepath, sint32* sec, sint32* min, sint32* hour, sint32* day, sint32* month, sint32* year, sint32* weekday)
            {
                static thread_local std::string s_status;
                #if BOSS_WINDOWS
                    (void) devicepath; // unused 경고 방지

                    // 1) UTC 시스템 시간 읽기
                    SYSTEMTIME st_utc{};
                    ::GetSystemTime(&st_utc);

                    // 2) UTC → Local 변환
                    TIME_ZONE_INFORMATION tzi{};
                    ::GetTimeZoneInformation(&tzi);
                    SYSTEMTIME st_local{};
                    if(!SystemTimeToTzSpecificLocalTime(&tzi, &st_utc, &st_local))
                    {
                        s_status = "error: SystemTimeToTzSpecificLocalTime failed";
                        return s_status.c_str();
                    }

                    // 3) 결과 채우기 (Local)
                    if(sec)   *sec   = static_cast<sint32>(st_local.wSecond);
                    if(min)   *min   = static_cast<sint32>(st_local.wMinute);
                    if(hour)  *hour  = static_cast<sint32>(st_local.wHour);
                    if(day)   *day   = static_cast<sint32>(st_local.wDay);
                    if(month) *month = static_cast<sint32>(st_local.wMonth);
                    if(year)  *year  = static_cast<sint32>(st_local.wYear);

                    // 요일: tm_wday 기준이 아니므로 tm으로 한번 변환해서 월(1)~일(7)로 변환
                    std::tm lt{};
                    lt.tm_year = st_local.wYear - 1900;
                    lt.tm_mon  = st_local.wMonth - 1;
                    lt.tm_mday = st_local.wDay;
                    lt.tm_hour = st_local.wHour;
                    lt.tm_min  = st_local.wMinute;
                    lt.tm_sec  = st_local.wSecond;
                    lt.tm_isdst = -1;
                    std::mktime(&lt); // 요일 계산
                    if(weekday)
                    {
                        // tm_wday: 0=Sun..6=Sat  → 요구사항: 1=Mon..7=Sun
                        int wd = (lt.tm_wday == 0) ? 7 : lt.tm_wday; // Sun(0) → 7
                        if(wd >= 1 && wd <= 6) wd = wd;              // Mon(1)..Sat(6)
                        if(weekday) *weekday = static_cast<sint32>(wd);
                    }

                    // Windows는 표준 API로 RTC 배터리 플래그 미제공
                    s_status = "unsupported";
                #elif BOSS_LINUX
                    // 1) /dev/rtcX 열기 (가능하면 R/W, 실패 시 R/O)
                    int fd = ::open(devicepath, O_RDWR | O_CLOEXEC);
                    if(fd < 0) fd = ::open(devicepath, O_RDONLY | O_CLOEXEC);
                    if(fd < 0)
                    {
                        s_status = std::string("error: open ") + devicepath + " failed: " + std::strerror(errno);
                        return s_status.c_str();
                    }

                    // 2) RTC 시간(UTC) 읽기
                    rtc_time rt{};
                    if(::ioctl(fd, RTC_RD_TIME, &rt) < 0)
                    {
                        s_status = std::string("error: RTC_RD_TIME failed: ") + std::strerror(errno);
                        ::close(fd);
                        return s_status.c_str();
                    }

                    // 3) rtc_time(UTC) → time_t(UTC) → local tm
                    std::tm tm_utc{};
                    tm_utc.tm_sec  = rt.tm_sec;
                    tm_utc.tm_min  = rt.tm_min;
                    tm_utc.tm_hour = rt.tm_hour;
                    tm_utc.tm_mday = rt.tm_mday;
                    tm_utc.tm_mon  = rt.tm_mon;   // 0~11
                    tm_utc.tm_year = rt.tm_year;  // 1900부터
                    tm_utc.tm_isdst = 0;

                    // glibc 환경: timegm 사용 가능
                    time_t t_utc;
                    #if defined(_GNU_SOURCE) || defined(__USE_MISC) || defined(__GLIBC__)
                        t_utc = ::timegm(&tm_utc);
                    #else
                        // fallback (거의 사용되지 않음)
                        char* oldtz = std::getenv("TZ");
                        if (oldtz) oldtz = ::strdup(oldtz);
                        ::setenv("TZ", "UTC", 1); ::tzset();
                        t_utc = std::mktime(&tm_utc);
                        if (oldtz) { ::setenv("TZ", oldtz, 1); ::free(oldtz); }
                        else ::unsetenv("TZ");
                        ::tzset();
                    #endif

                    if(t_utc == (time_t) -1)
                    {
                        s_status = "error: timegm failed";
                        ::close(fd);
                        return s_status.c_str();
                    }

                    std::tm tm_local{};
                    localtime_r(&t_utc, &tm_local);

                    // 4) 결과 채우기 (Local)
                    if(sec)   *sec   = static_cast<sint32>(tm_local.tm_sec);
                    if(min)   *min   = static_cast<sint32>(tm_local.tm_min);
                    if(hour)  *hour  = static_cast<sint32>(tm_local.tm_hour);
                    if(day)   *day   = static_cast<sint32>(tm_local.tm_mday);
                    if(month) *month = static_cast<sint32>(tm_local.tm_mon + 1);   // 1~12
                    if(year)  *year  = static_cast<sint32>(tm_local.tm_year + 1900);
                    if(weekday)
                    {
                        // tm_wday: 0=Sun..6=Sat → 1=Mon..7=Sun
                        int wd = (tm_local.tm_wday == 0) ? 7 : tm_local.tm_wday;
                        *weekday = static_cast<sint32>(wd);
                    }

                    // 5) 배터리/저전압 플래그 (드라이버가 지원할 때만)
                    std::string status;
                    bool any = false;
                    bool supported = false;
                    #ifdef RTC_VL_READ
                        {
                            int vl = 0;
                            if(::ioctl(fd, RTC_VL_READ, &vl) == 0)
                            {
                                supported = true;
                                #ifdef RTC_VL_DATA_INVALID
                                    if(vl & RTC_VL_DATA_INVALID) { if(any) status += ", "; status += "DATA_INVALID"; any = true; }
                                #endif
                                #ifdef RTC_VL_ACCURACY_LOW
                                    if(vl & RTC_VL_ACCURACY_LOW) { if(any) status += ", "; status += "ACCURACY_LOW"; any = true; }
                                #endif
                                #ifdef RTC_VL_BACKUP_LOW
                                    if(vl & RTC_VL_BACKUP_LOW)   { if(any) status += ", "; status += "BACKUP_LOW";   any = true; }
                                #endif
                                #ifdef RTC_VL_BACKUP_EMPTY
                                    if(vl & RTC_VL_BACKUP_EMPTY) { if(any) status += ", "; status += "BACKUP_EMPTY"; any = true; }
                                #endif
                            }
                        }
                    #endif
                    ::close(fd);

                    if(!supported)          s_status = "unsupported";
                    else if(!any)           s_status = "ok";
                    else                    s_status = status;
                #else
                    (void) devicepath; // unused 경고 방지
                    if(sec)   *sec   = 0;
                    if(min)   *min   = 0;
                    if(hour)  *hour  = 0;
                    if(day)   *day   = 1;
                    if(month) *month = 1;
                    if(year)  *year  = 1970;
                    if(weekday) *weekday = 4; // 1970-01-01 목요일(요구 스펙과 다를 수 있음)
                    s_status = "unsupported";
                #endif
                return s_status.c_str();
            }

            class StaticalMutexClass
            {
            public:
                StaticalMutexClass()
                {
                    // static 인스턴스끼리의 호출순서로 생성자보다 Lock()이 먼저 호출될 수 있기에
                    // 본 생성자에선 mMutex를 초기화하지 않는다. (static 인스턴스는 자동으로 nullptr초기화됨)
                }
                ~StaticalMutexClass()
                {
                    if(mMutex)
                    {
                        Mutex::Close(mMutex);
                        mMutex = nullptr;
                    }
                }
            public:
                inline void Lock()
                {
                    if(!mMutex) // static 인스턴스끼리의 호출로 Lock()이 생성자보다 먼저 호출될 수 있음.
                        mMutex = Mutex::Open();
                    Mutex::Lock(mMutex);
                }
                inline void Unlock()
                {
                    if(mMutex)
                        Mutex::Unlock(mMutex);
                }
            private:
                id_mutex mMutex;
            };

            static Map<bool> g_OptionFlagMap;
            static StaticalMutexClass g_OptionFlagMutex;
            void Option_SetOptionFlag(chars name, bool flag)
            {
                g_OptionFlagMutex.Lock();
                g_OptionFlagMap(name) = flag;
                g_OptionFlagMutex.Unlock();
            }

            bool Option_GetOptionFlag(chars name)
            {
                g_OptionFlagMutex.Lock();
                bool* Result = g_OptionFlagMap.Access(name);
                g_OptionFlagMutex.Unlock();
                return (Result)? *Result : false;
            }

            Strings Option_GetOptionFlagNames()
            {
                Strings Result;
                payload Param = (payload) &Result;
                g_OptionFlagMutex.Lock();
                g_OptionFlagMap.AccessByCallback(
                    [](const MapPath* path, bool* data, payload param)->void
                    {
                        Strings& Result = *((Strings*) param);
                        Result.AtAdding() = &path->GetPath()[0];
                    }, Param);
                g_OptionFlagMutex.Unlock();
                return Result;
            }

            static Map<String> g_OptionTextMap;
            static StaticalMutexClass g_OptionTextMutex;
            void Option_SetOptionText(chars name, chars text)
            {
                g_OptionTextMutex.Lock();
                g_OptionTextMap(name) = text;
                g_OptionTextMutex.Unlock();
            }

            chars Option_GetOptionText(chars name)
            {
                g_OptionTextMutex.Lock();
                String* Result = g_OptionTextMap.Access(name);
                g_OptionTextMutex.Unlock();
                return (Result)? (chars) *Result : "";
            }

            Strings Option_GetOptionTextNames()
            {
                Strings Result;
                payload Param = (payload) &Result;
                g_OptionTextMutex.Lock();
                g_OptionTextMap.AccessByCallback(
                    [](const MapPath* path, String* data, payload param)->void
                    {
                        Strings& Result = *((Strings*) param);
                        Result.AtAdding() = &path->GetPath()[0];
                    }, Param);
                g_OptionTextMutex.Unlock();
                return Result;
            }

            static Map<payload> g_OptionPayloadMap;
            static StaticalMutexClass g_OptionPayloadMutex;
            void Option_SetOptionPayload(chars name, payload data)
            {
                g_OptionPayloadMutex.Lock();
                g_OptionPayloadMap(name) = data;
                g_OptionPayloadMutex.Unlock();
            }

            payload Option_GetOptionPayload(chars name)
            {
                g_OptionPayloadMutex.Lock();
                payload* Result = g_OptionPayloadMap.Access(name);
                g_OptionPayloadMutex.Unlock();
                return (Result)? *Result : nullptr;
            }

            Strings Option_GetOptionPayloadNames()
            {
                Strings Result;
                payload Param = (payload) &Result;
                g_OptionPayloadMutex.Lock();
                g_OptionPayloadMap.AccessByCallback(
                    [](const MapPath* path, payload* data, payload param)->void
                    {
                        Strings& Result = *((Strings*) param);
                        Result.AtAdding() = &path->GetPath()[0];
                    }, Param);
                g_OptionPayloadMutex.Unlock();
                return Result;
            }

            #if BOSS_WINDOWS
                static int __stdcall _lpfn(HWND hwnd, UINT uMsg, LPARAM lParam, LPARAM lpData)
                {
                    switch(uMsg)
                    {
                    case BFFM_INITIALIZED:
                        if(lpData) SendMessageW(hwnd, BFFM_SETSELECTION, TRUE, lpData);
                        break;
                    }
                    return 0;
                }
            #endif

            bool Popup_FileDialog(DialogShellType type, String& path, String* shortpath, chars title, wchars filters, sint32* filterresult)
            {
                bool Result = false;
                #if BOSS_WINDOWS
                    CoInitialize(NULL);
                    wchar_t ResultPath[_MAX_PATH] = {L'\0'};
                    WString TitleName = WString::FromChars(title);
                    WString InitDir = Platform::File::GetDirName(WString::FromChars(path), L'/', L'\\');

                    if(type == DST_Dir)
                    {
                        BROWSEINFOW bi = {0};
                        bi.lpszTitle = (wchars) TitleName;
                        bi.lParam = (LPARAM)(wchars) InitDir;
                        bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
                        bi.lpfn = _lpfn;

                        LPITEMIDLIST pidlFolder = SHBrowseForFolderW(&bi);
                        if(pidlFolder && SHGetPathFromIDListW(pidlFolder, ResultPath))
                        {
                            CoTaskMemFree(pidlFolder);
                            Result = true;
                        }
                    }
                    else
                    {
                        OPENFILENAMEW ofn = {0};
                        ofn.lStructSize = sizeof(OPENFILENAMEW);
                        ofn.lpstrTitle = (wchars) TitleName;
                        ofn.lpstrInitialDir = (wchars) InitDir;
                        ofn.lpstrFilter = filters;
                        ofn.lpstrFile = ResultPath;
                        ofn.nMaxFile = _MAX_PATH - 4;

                        if(type == DST_FileSave)
                        {
                            if(GetSaveFileNameW(&ofn))
                            {
                                if(filterresult)
                                    *filterresult = sint32(ofn.nFilterIndex) - 1;
                                Result = true;
                            }
                        }
                        else if(GetOpenFileNameW(&ofn))
                        {
                            if(filterresult)
                                *filterresult = sint32(ofn.nFilterIndex) - 1;
                            Result = true;
                        }
                    }

                    if(Result)
                    {
                        path = String::FromWChars(ResultPath);
                        if(shortpath) *shortpath = String::FromWChars(Platform::File::GetShortName(ResultPath));
                    }
                    CoUninitialize();
                #elif BOSS_LINUX & !defined(BOSS_SILENT_NIGHT_IS_ENABLED)
                    auto NewDialog = gtk_file_chooser_dialog_new(title, nullptr,
                        (type == DST_Dir)? GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER :
                        ((type == DST_FileSave)? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN),
                        "_Cancel", GTK_RESPONSE_CANCEL, "_OK", GTK_RESPONSE_ACCEPT, nullptr);
                    if(gtk_dialog_run(GTK_DIALOG(NewDialog)) == GTK_RESPONSE_ACCEPT)
                        Result = true;

                    if(Result)
                    {
                        auto CurChooser = GTK_FILE_CHOOSER(NewDialog);
                        auto NewFilename = gtk_file_chooser_get_filename(CurChooser);
                        if(NewFilename[0] == '/') path = String("Q:") + NewFilename;
                        else path = NewFilename;
                        if(shortpath) *shortpath = String::FromWChars(
                            Platform::File::GetShortName(WString::FromChars(NewFilename)));
                        g_free(NewFilename);
                    }
                    gtk_widget_destroy(NewDialog);
                #endif
                return Result;
            }

            sint32 Popup_MessageDialog(chars title, chars text, DialogButtonType type)
            {
                #if BOSS_WINDOWS & !defined(BOSS_SILENT_NIGHT_IS_ENABLED)
                    UINT DialogType = MB_ICONINFORMATION | MB_OK;
                    switch(type)
                    {
                    case DBT_YesNo:
                        DialogType = MB_ICONQUESTION | MB_YESNO;
                        break;
                    case DBT_OKCancel:
                        DialogType = MB_ICONINFORMATION | MB_OKCANCEL;
                        break;
                    case DBT_OkCancelIgnore:
                        DialogType = MB_ICONWARNING | MB_ABORTRETRYIGNORE;
                        break;
                    }

                    WString Caption = WString::FromChars(title);
                    WString Text = WString::FromChars(text);
                    int Result = MessageBoxW(NULL, Text, Caption, DialogType);
                    switch(type)
                    {
                    case DBT_YesNo:
                        switch(Result)
                        {
                        case IDYES:
                            return 0;
                        case IDNO:
                            return 1;
                        }
                        break;
                    case DBT_Ok:
                    case DBT_OKCancel:
                        switch(Result)
                        {
                        case IDOK:
                            return 0;
                        case IDCANCEL:
                            return 1;
                        }
                        break;
                    case DBT_OkCancelIgnore:
                        switch(Result)
                        {
                        case IDOK:
                            return 0;
                        case IDCANCEL:
                            return 1;
                        case IDIGNORE:
                            return 2;
                        }
                        break;
                    }
                #elif BOSS_LINUX & !defined(BOSS_SILENT_NIGHT_IS_ENABLED)
                    GtkMessageType MessageType = GTK_MESSAGE_INFO; // DBT_Ok
                    GtkButtonsType ButtonsType = GTK_BUTTONS_OK;
                    switch(type)
                    {
                    case DBT_YesNo:
                        MessageType = GTK_MESSAGE_QUESTION;
                        ButtonsType = GTK_BUTTONS_YES_NO;
                        break;
                    case DBT_OKCancel:
                        MessageType = GTK_MESSAGE_INFO;
                        ButtonsType = GTK_BUTTONS_OK_CANCEL;
                        break;
                    case DBT_OkCancelIgnore:
                        MessageType = GTK_MESSAGE_WARNING;
                        ButtonsType = GTK_BUTTONS_OK_CANCEL;
                        break;
                    }

                    auto NewDialog = gtk_message_dialog_new(nullptr,
                        GTK_DIALOG_DESTROY_WITH_PARENT, MessageType, ButtonsType, text);
                    gtk_window_set_title(GTK_WINDOW(NewDialog), title);
                    gint Result = gtk_dialog_run(GTK_DIALOG(NewDialog));
                    gtk_widget_destroy(GTK_WIDGET(NewDialog));
                    switch(type)
                    {
                    case DBT_YesNo:
                        switch(Result)
                        {
                        case GTK_RESPONSE_YES:
                            return 0;
                        case GTK_RESPONSE_NO:
                            return 1;
                        }
                        break;
                    case DBT_Ok:
                    case DBT_OKCancel:
                        switch(Result)
                        {
                        case GTK_RESPONSE_OK:
                            return 0;
                        case GTK_RESPONSE_CANCEL:
                            return 1;
                        }
                        break;
                    case DBT_OkCancelIgnore:
                        switch(Result)
                        {
                        case GTK_RESPONSE_OK:
                            return 0;
                        case GTK_RESPONSE_CANCEL:
                            return 1;
                        case GTK_RESPONSE_DELETE_EVENT:
                            return 2;
                        }
                        break;
                    }
                #endif
                return -1;
            }

            bool Popup_OpenLocalDocument(chars path)
            {
                #if BOSS_WINDOWS
                    if(!path || String(path).Right(5) != ".html") return false;
                    Popup_ProgramDialog(path, nullptr, false, false, nullptr);
                    return true;
                #elif BOSS_ANDROID && defined(BOSS_ENABLE_WINDOW_AUTOMATION)
                    ProgramCall j("openLocalHtml", "([B)V");
                    auto name = j.Bytes(path);
                    if(!name || !j.Ok()) return false;
                    j.env->CallStaticVoidMethod(j.type, j.method, name);
                    return j.Ok();
                #else
                    return false;
                #endif
            }

            void Popup_ProgramDialog(chars exepath, chars args, bool admin, bool hide, chars dirpath, ublock* getpid)
            {
                #if BOSS_WINDOWS
                    WString ExePathW = WString::FromChars(exepath);
                    WString ArgsW = WString::FromChars(args);
                    WString DirPathW = WString::FromChars(dirpath);

                    SHELLEXECUTEINFOW ExecuteInfo;
                    Memory::Set(&ExecuteInfo, 0, sizeof(ExecuteInfo));
                    ExecuteInfo.cbSize = sizeof(ExecuteInfo);
                    ExecuteInfo.fMask = (getpid)? SEE_MASK_NOCLOSEPROCESS : 0;
                    ExecuteInfo.hwnd = NULL;
                    ExecuteInfo.lpVerb = (!admin)? NULL : L"runas";
                    ExecuteInfo.lpFile = (wchars) ExePathW;
                    ExecuteInfo.lpParameters = (wchars) ArgsW;
                    ExecuteInfo.lpDirectory = (dirpath)? (wchars) DirPathW : NULL;
                    ExecuteInfo.nShow = (hide)? SW_HIDE : SW_SHOWNORMAL;
                    ShellExecuteExW(&ExecuteInfo);

                    if(getpid)
                        *getpid = (ublock) ExecuteInfo.hProcess;
                #elif BOSS_LINUX
                    pid_t pid = fork();
                    if(pid == 0)
                    {
                        setsid();
                        if(dirpath && dirpath[0])
                            chdir(dirpath);

                        int fd = open("/dev/null", O_RDWR);
                        if(0 <= fd)
                        {
                            dup2(fd, STDIN_FILENO);
                            if(hide)
                            {
                                dup2(fd, STDOUT_FILENO);
                                dup2(fd, STDERR_FILENO);
                            }
                            if(2 < fd)
                                close(fd);
                        }

                        String Command;
                        if(args && args[0])
                            Command = String::Format("\"%s\" %s", exepath, args);
                        else Command = String::Format("\"%s\"", exepath);

                        execl("/bin/sh", "sh", "-c", (chars) Command, (chars) nullptr);
                        _exit(127);
                    }
                    else if(pid > 0)
                    {
                        if(getpid)
                            *getpid = (ublock) pid;
                    }
                #endif
            }

            void Popup_KillProgramDialog(ublock pid)
            {
                #if BOSS_WINDOWS
                    if(pid) {TerminateProcess((HANDLE) pid, 1); CloseHandle((HANDLE) pid);}
                #endif
            }

            sint64 Popup_FindWindowHandle(chars titlename)
            {
                #if BOSS_WINDOWS & !BOSS_WINDOWS_MINGW
                    // 윈도우핸들 찾기
                    struct Payload
                    {
                        chars mTitleName;
                        HWND mWindowHandle;
                    } OnePayload {titlename, NULL};
                    auto EnumWindowsProc = [](HWND hwnd, LPARAM lparam)->BOOL
                    {
                        Payload& CurPayload = *((Payload*) lparam);
                        wchar_t CurWindowText[80];
                        const sint32 CurWindowTextLength = GetWindowTextW(hwnd, CurWindowText, 80);
                        const String CurWindowName = String::FromWChars(CurWindowText, CurWindowTextLength);
                        if(!CurWindowName.Compare(CurPayload.mTitleName))
                        {
                            CurPayload.mWindowHandle = hwnd;
                            return false;
                        }
                        return true;
                    };
                    EnumWindows((WNDENUMPROC) EnumWindowsProc, (LPARAM) &OnePayload);
                    return (OnePayload.mWindowHandle)? (sint64) OnePayload.mWindowHandle : -1;
                #else
                    return -1;
                #endif
            }

            bool Popup_MoveWindow(sint64 hwnd, sint32 left, sint32 top, sint32 right, sint32 bottom, bool repaint)
            {
                #if BOSS_WINDOWS
                    if(hwnd != -1)
                        return MoveWindow((HWND) hwnd, left, top, right - left, bottom - top, repaint);
                    return FALSE;
                #else
                    return false;
                #endif
            }

            bool Popup_MoveWindowGroup(sint64s windowparams)
            {
                #if BOSS_WINDOWS
                    const sint32 WindowCount = windowparams.Count() / 5;
                    if(0 < WindowCount)
                    {
                        HDWP DeferHandle = BeginDeferWindowPos(WindowCount);
                        HWND OldHandle = HWND_TOP;
                        for(sint32 i = 0; i < WindowCount; ++i)
                        {
                            HWND CurHandle = (HWND) windowparams[5 * i + 0];
                            const sint32 Left = (sint32) windowparams[5 * i + 1];
                            const sint32 Top = (sint32) windowparams[5 * i + 2];
                            const sint32 Right = (sint32) windowparams[5 * i + 3];
                            const sint32 Bottom = (sint32) windowparams[5 * i + 4];
                            DeferWindowPos(DeferHandle, CurHandle, OldHandle,
                                Left, Top, Right - Left, Bottom - Top, SWP_SHOWWINDOW | SWP_NOACTIVATE);
                            OldHandle = CurHandle;
                        }
                        EndDeferWindowPos(DeferHandle);
                        return TRUE;
                    }
                    return FALSE;
                #else
                    return false;
                #endif
            }

            bool Popup_MoveWindowGroupCaptured(sint64s windowparams, bool release)
            {
                #if BOSS_WINDOWS
                    const sint32 WindowCount = windowparams.Count() / 5;
                    if(0 < WindowCount)
                    {
                        // TOPMOST옵션으로 순서정렬후
                        HDWP DeferHandle = BeginDeferWindowPos(WindowCount);
                        for(sint32 i = 0; i < WindowCount; ++i)
                        {
                            HWND CurHandle = (HWND) windowparams[5 * i + 0];
                            const sint32 Left = (sint32) windowparams[5 * i + 1];
                            const sint32 Top = (sint32) windowparams[5 * i + 2];
                            const sint32 Right = (sint32) windowparams[5 * i + 3];
                            const sint32 Bottom = (sint32) windowparams[5 * i + 4];
                            DeferWindowPos(DeferHandle, CurHandle, HWND_TOPMOST, Left, Top, Right - Left, Bottom - Top, SWP_SHOWWINDOW);
                        }
                        EndDeferWindowPos(DeferHandle);

                        // TOPMOST옵션 제거
                        if(release)
                        {
                            DeferHandle = BeginDeferWindowPos(WindowCount);
                            for(sint32 i = 0; i < WindowCount; ++i)
                            {
                                HWND CurHandle = (HWND)windowparams[5 * i + 0];
                                DeferWindowPos(DeferHandle, CurHandle, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOREDRAW);
                            }
                            EndDeferWindowPos(DeferHandle);
                        }
                        return TRUE;
                    }
                    return FALSE;
                #else
                    return false;
                #endif
            }

            void Graphics_RemoveDepthScene(id_depthscene scene)
            {
                delete reinterpret_cast<DepthSceneDevice*>(scene);
            }

            bool Graphics_ResetDepthScene(id_depthscene scene, const rect128& viewportPx)
            {
                auto* Device = reinterpret_cast<DepthSceneDevice*>(scene);
                return Device && Device->Reset(viewportPx);
            }

            bool Graphics_AddDepthSceneImage(id_depthscene scene, sint32 staticOrder, id_image_read image,
                const rect128f& src, const rect128f& dst, float opacity)
            {
                auto* Device = reinterpret_cast<DepthSceneDevice*>(scene);
                return Device && image && Device->AddImage(staticOrder, image, src, dst, opacity);
            }

            void Graphics_DrawDepthScene(id_depthscene_read scene)
            {
                auto* Device = reinterpret_cast<const DepthSceneDevice*>(scene);
                if(Device) Device->Draw();
            }

            void Graphics_DrawDepthSceneSprite(id_depthscene_read scene, sint32 afterStatic, id_image_read image,
                const rect128f& src, const rect128f& dst, float opacity)
            {
                auto* Device = reinterpret_cast<const DepthSceneDevice*>(scene);
                if(Device && image) Device->DrawSprite(afterStatic, image, src, dst, opacity);
            }

            void File_SetAttributeHidden(wchars itemname)
            {
                #if BOSS_WINDOWS
                    SetFileAttributesW(itemname, FILE_ATTRIBUTE_HIDDEN);
                #endif
            }

            WString File_GetDirName(wchars itemname, wchar_t badslash, wchar_t goodslash)
            {
                if(itemname && itemname[0] != L'\0')
                {
                    String ItemnameUTF8 = String::FromWChars(itemname);
                    ItemnameUTF8.Replace(badslash, goodslash);
                    if(ItemnameUTF8[-2] == goodslash)
                        ItemnameUTF8.SubTail(1);

                    if(Platform::File::ExistForDir(ItemnameUTF8))
                        return WString::FromChars(ItemnameUTF8);

                    for(sint32 i = ItemnameUTF8.Length() - 1; 0 <= i; --i)
                        if(ItemnameUTF8[i] == goodslash)
                            return WString::FromChars(ItemnameUTF8, i);
                }
                return L"";
            }

            WString File_GetShortName(wchars itemname)
            {
                if(itemname && itemname[0] != L'\0')
                {
                    String ItemnameUTF8 = String::FromWChars(itemname);
                    if(ItemnameUTF8[-2] == L'/' || ItemnameUTF8[-2] == L'\\')
                        ItemnameUTF8.SubTail(1);

                    for(sint32 i = ItemnameUTF8.Length() - 1; 0 <= i; --i)
                        if(ItemnameUTF8[i] == L'/' || ItemnameUTF8[i] == L'\\')
                            return WString::FromChars(((chars) ItemnameUTF8) + i + 1);
                }
                return L"";
            }

            WString File_ExtensionName(wchars itemname)
            {
                if(itemname && itemname[0] != L'\0')
                {
                    String ItemnameUTF8 = String::FromWChars(itemname);
                    for(sint32 i = ItemnameUTF8.Length() - 1; 0 <= i; --i)
                    {
                        if(ItemnameUTF8[i] == L'/' || ItemnameUTF8[i] == L'\\')
                            break;
                        else if(ItemnameUTF8[i] == L'.')
                            return WString::FromChars(((chars) ItemnameUTF8) + i);
                    }
                }
                return L"";
            }

            sint32 File_GetDriveCode()
            {
                static const sint32 DriveCode = Platform::File::GetFullPath((wchars) L"")[0] - L'A' + 1;
                return DriveCode;
            }

            bool File_Tempname(char* format, sint32 length)
            {
                static const char TempChars[36] = {
                    '0', '1', '2', '3', '4', '5', '6', '7', '8', '9',
                    'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j',
                    'k', 'l', 'm', 'n', 'o', 'p', 'q', 'r', 's', 't',
                    'u', 'v', 'w', 'x', 'y', 'z'};

                String NewName;
                do
                {
                    NewName.Empty();
                    for(sint32 i = 0; i < length; ++i)
                    {
                        if(format[i] == 'X')
                            NewName += TempChars[Platform::Utility::Random() % 36];
                        else NewName += format[i];
                    }
                }
                while(Platform::File::CanAccess(WString::FromChars(NewName)));

                Memory::Copy(format, (chars) NewName, length);
                return true;
            }

            bool Sound_PlayWave(bytes data, sint32 size)
            {
                #if BOSS_WINDOWS
                    //bx261222 PlaySoundW에는 버퍼 길이 인자가 없으므로 기본 PCM 헤더와 데이터 범위를 먼저 확인한다.
                    if(!data || size <= 44 || std::memcmp(data, "RIFF", 4)
                        || std::memcmp(data + 8, "WAVEfmt ", 8) || std::memcmp(data + 36, "data", 4)) return false;
                    const auto word = [&](int i) {return uint32(data[i]) | (uint32(data[i + 1]) << 8);};
                    const auto dword = [&](int i) {return word(i) | (word(i + 2) << 16);};
                    const uint32 channels = word(22), rate = dword(24), bits = word(34);
                    const uint32 frame = channels * (bits / 8);
                    if(dword(4) != uint32(size - 8) || dword(16) != 16 || word(20) != 1
                        || (channels != 1 && channels != 2) || (bits != 8 && bits != 16)
                        || !rate || dword(28) != uint64(rate) * frame || word(32) != frame
                        || dword(40) != uint32(size - 44) || dword(40) % frame) return false;

                    const auto dll = LoadLibraryExW(L"winmm.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
                    if(!dll) return false;
                    const auto address = GetProcAddress(dll, "PlaySoundW");
                    decltype(&::PlaySoundW) play = nullptr;
                    std::memcpy(&play, &address, sizeof(play));
                    const bool ok = play && play((LPCWSTR) data, nullptr, SND_MEMORY | SND_NODEFAULT | SND_SYNC);
                    FreeLibrary(dll);
                    return ok;
                #else
                    (void) data; (void) size;
                    return false;
                #endif
            }

            class WebNativePrivate
            {
            public:
                WebNativePrivate(sint32 id = -1) {mID = id;}
                ~WebNativePrivate()
                {
                    if(mID != -1)
                    {
                        #if BOSS_IPHONE
                            BossWebView::Release(mID);
                        #elif BOSS_ANDROID
                            JNIEnv* env = GetAndroidJNIEnv();
                            jclass BossWebViewClass = env->FindClass("com/boss2d/BossWebView");
                            jmethodID ReleaseMethodID = env->GetStaticMethodID(BossWebViewClass, "Release", "(I)V");
                            env->CallStaticVoidMethod(BossWebViewClass, ReleaseMethodID, mID);
                            env->DeleteLocalRef(BossWebViewClass);
                        #endif
                    }
                }
            public:
                void Reload(chars url)
                {
                }
            private:
                sint32 mID;
            };

            #if BOSS_ANDROID
                class WebPayloadForAndroid
                {
                public:
                    WebPayloadForAndroid() {mCB = nullptr; mData = nullptr;}
                    ~WebPayloadForAndroid() {}
                public:
                    static WebPayloadForAndroid& ST(sint32 id)
                    {static Map<WebPayloadForAndroid> _; return _[id];}
                public:
                    Platform::Web::EventCB mCB;
                    payload mData;
                public:
                    static void OnEvent(JNIEnv* env, jobject obj, jint id, jstring type, jstring text)
                    {
                        chars PrmType = (chars) ((JNIEnv*) env)->GetStringUTFChars(type, nullptr);
                        chars PrmText = (chars) ((JNIEnv*) env)->GetStringUTFChars(text, nullptr);
                        auto& CurPayload = ST(id);
                        CurPayload.mCB(CurPayload.mData, PrmType, PrmText);
                        ((JNIEnv*) env)->ReleaseStringUTFChars(type, PrmType);
                        ((JNIEnv*) env)->ReleaseStringUTFChars(text, PrmText);
                    }
                };
            #endif

            h_web_native Web_CreateNative(chars url, bool clearcookies, Platform::Web::EventCB cb, payload data)
            {
                sint32 ID = -1;
                #if BOSS_WINDOWS
                    Platform::Utility::OpenWebPageWithQuery(url);
                #elif BOSS_IPHONE
                    ID = BossWebView::Create(GetIOSApplicationUIView(), url, clearcookies, cb, data);
                #elif BOSS_ANDROID
                    JNIEnv* env = GetAndroidJNIEnv();
                    jclass BossWebViewClass = env->FindClass("com/boss2d/BossWebView");
                    static bool JustOnce = true;
                    if(JustOnce)
                    {
                        JustOnce = false;
                        JNINativeMethod methods[] {
                            {"OnEvent", "(ILjava/lang/String;Ljava/lang/String;)V", reinterpret_cast<void*>(WebPayloadForAndroid::OnEvent)}};
                        env->RegisterNatives(BossWebViewClass, methods, sizeof(methods) / sizeof(methods[0]));
                    }

                    jmethodID CreateMethodID = env->GetStaticMethodID(BossWebViewClass,
                        "Create", "(Landroid/app/Activity;Ljava/lang/String;Z)I");
                    jobject activity = GetAndroidApplicationActivity();
                    jstring string = env->NewStringUTF(url);
                    ID = env->CallStaticIntMethod(BossWebViewClass, CreateMethodID, activity, string, (jboolean) clearcookies);
                    env->DeleteLocalRef(BossWebViewClass);

                    auto& NewPayload = WebPayloadForAndroid::ST(ID);
                    NewPayload.mCB = cb;
                    NewPayload.mData = data;
                #endif

                auto NewWeb = (WebNativePrivate*) Buffer::AllocNoConstructorOnce<WebNativePrivate>(BOSS_DBG 1);
                BOSS_CONSTRUCTOR(NewWeb, 0, WebNativePrivate, ID);
                auto NewWebHandle = h_web_native::create_by_buf(BOSS_DBG (buffer) NewWeb);
                return NewWebHandle;
            }

            void Web_ReleaseNative(h_web_native web_native)
            {
                web_native.set_buf(nullptr);
            }

            void Web_ReloadNative(h_web_native web_native, chars url)
            {
                if(auto CurWeb = (WebNativePrivate*) web_native.get())
                    CurWeb->Reload(url);
            }
        }
    }

    sint32 Calc::XAlignCode(UIAlign align)
    {
        sint32 XAlignCode = 0;
        switch(align)
        {
        case UIA_LeftTop:    XAlignCode = 0; break; case UIA_CenterTop:    XAlignCode = 1; break; case UIA_RightTop:    XAlignCode = 2; break;
        case UIA_LeftMiddle: XAlignCode = 0; break; case UIA_CenterMiddle: XAlignCode = 1; break; case UIA_RightMiddle: XAlignCode = 2; break;
        case UIA_LeftBottom: XAlignCode = 0; break; case UIA_CenterBottom: XAlignCode = 1; break; case UIA_RightBottom: XAlignCode = 2; break;
        }
        return XAlignCode;
    }

    sint32 Calc::YAlignCode(UIAlign align)
    {
        sint32 YAlignCode = 0;
        switch(align)
        {
        case UIA_LeftTop:    YAlignCode = 0; break; case UIA_CenterTop:    YAlignCode = 0; break; case UIA_RightTop:    YAlignCode = 0; break;
        case UIA_LeftMiddle: YAlignCode = 1; break; case UIA_CenterMiddle: YAlignCode = 1; break; case UIA_RightMiddle: YAlignCode = 1; break;
        case UIA_LeftBottom: YAlignCode = 2; break; case UIA_CenterBottom: YAlignCode = 2; break; case UIA_RightBottom: YAlignCode = 2; break;
        }
        return YAlignCode;
    }

    Point Calc::AlignedPoint(UIAlign align, float w, float h, float dx, float dy)
    {
        const sint32 XCode = XAlignCode(align);
        const sint32 YCode = YAlignCode(align);
        const float X = ((XCode == 0)? dx : ((XCode == 1)? dx + w / 2 - w : dx - w));
        const float Y = ((YCode == 0)? dy : ((YCode == 1)? dy + h / 2 - h : dy - h));
        return Point(X, Y);
    }

    Rect Calc::AlignedRect(UIAlign align, float w, float h, float dw, float dh)
    {
        const sint32 XCode = XAlignCode(align);
        const sint32 YCode = YAlignCode(align);
        const float X = ((XCode == 0)? 0 : ((XCode == 1)? (dw - w) / 2 : dw - w));
        const float Y = ((YCode == 0)? 0 : ((YCode == 1)? (dh - h) / 2 : dh - h));
        return Rect(X, Y, X + w, Y + h);
    }
}
