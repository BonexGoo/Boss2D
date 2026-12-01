#include <boss.hpp>
#include "boss_platform_impl.hpp"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <limits>

#if BOSS_WINDOWS
    #include <shlobj.h>
    #pragma comment(lib, "uuid.lib")
    #pragma comment(lib, "user32.lib")
    #pragma comment(lib, "comdlg32.lib")
    #pragma comment(lib, "ole32.lib")
    #pragma comment(lib, "shell32.lib")
    #pragma comment(lib, "advapi32.lib")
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
            static bool SaveShortcutIcon(bytes png, sint32 size, const std::wstring& temp, std::wstring& cached)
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
                if(GetFileAttributesW(cached.c_str()) != INVALID_FILE_ATTRIBUTES) return true;
                unsigned char hdr[22] = {0,0,1,0,1,0, (unsigned char) w,(unsigned char) h,0,0,1,0,32,0,
                    (unsigned char) size,(unsigned char) (size >> 8),(unsigned char) (size >> 16),(unsigned char) (size >> 24),22,0,0,0};
                const std::wstring staged = cached + temp;
                HANDLE file = CreateFileW(staged.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
                if(file == INVALID_HANDLE_VALUE) return false;
                DWORD written = 0;
                const bool ok = WriteFile(file, hdr, sizeof(hdr), &written, nullptr) && written == sizeof(hdr)
                    && WriteFile(file, png, size, &written, nullptr) && written == (DWORD) size;
                CloseHandle(file);
                if(ok && MoveFileW(staged.c_str(), cached.c_str())) return true;
                DeleteFileW(staged.c_str());
                return GetFileAttributesW(cached.c_str()) != INVALID_FILE_ATTRIBUTES;
            }

            static bool SaveDesktopLink(chars title, chars key, chars value, bytes png, sint32 pngsize, chars extrakey, chars extravalue)
            {
                std::wstring name = (wchars) WString::FromChars(title);
                for(auto& c : name)
                    if(c < 32 || wcschr(L"<>:\"/\\|?*", c)) c = L'_';
                while(!name.empty() && (name.back() == L'.' || name.back() == L' ')) name.pop_back();
                if(name.empty()) return false;
                GUID guid;
                wchar_t tag[40];
                if(FAILED(CoCreateGuid(&guid)) || !StringFromGUID2(guid, tag, 40)) return false;
                std::wstring icon;
                if(!SaveShortcutIcon(png, pngsize, tag, icon)) return false;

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

            bool Utility_CreateDesktopShortcut(chars title, chars key, chars value, bytes png, sint32 pngsize, chars extrakey, chars extravalue)
            {
                #if BOSS_WINDOWS
                    if(!title || !*title || !key || !*key || !value || !*value) return false;
                    const bool extra = extrakey && *extrakey;
                    if(extra? (!extravalue || !std::strcmp(key, extrakey)) : extravalue != nullptr) return false;
                    const HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
                    if(FAILED(init) && init != RPC_E_CHANGED_MODE) return false;
                    const bool saved = SaveDesktopLink(title, key, value, png, pngsize, extrakey, extravalue);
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

            sint32 Utility_EnumPrograms(Context& programs, bool visible_only)
            {
                #if BOSS_WINDOWS & !BOSS_WINDOWS_MINGW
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
                            IsWindowVisible(hwnd);
                            auto& NewProgram = Programs.AtAdding();
                            // 윈도우타이틀
                            wchar_t WindowTextW[MAX_PATH];
                            const sint32 WindowTextLength = GetWindowTextW(hwnd, WindowTextW, MAX_PATH);
                            const String WindowText = String::FromWChars(WindowTextW, WindowTextLength);
                            NewProgram.At("windowtext").Set(WindowText);
                            // 윈도우영역
                            RECT WindowRect;
                            GetWindowRect(hwnd, &WindowRect);
                            NewProgram.At("windowrect").At("left").Set(String::FromInteger((sint32) WindowRect.left));
                            NewProgram.At("windowrect").At("top").Set(String::FromInteger((sint32) WindowRect.top));
                            NewProgram.At("windowrect").At("right").Set(String::FromInteger((sint32) WindowRect.right));
                            NewProgram.At("windowrect").At("bottom").Set(String::FromInteger((sint32) WindowRect.bottom));
                            // 프로세스ID
                            DWORD ProcessID = 0;
                            GetWindowThreadProcessId(hwnd, &ProcessID); 
                            NewProgram.At("processid").Set(String::FromInteger((sint64) ProcessID));
                            // 파일패스
                            wchar_t FilePathW[MAX_PATH];
                            HANDLE ProcHandle = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, ProcessID);
                            DWORD FilePathSize = GetProcessImageFileNameW(ProcHandle, FilePathW, MAX_PATH);
                            CloseHandle(ProcHandle);
                            String FilePath = String::FromWChars(FilePathW, FilePathSize);
                            FilePath.Replace("\\", "/");
                            NewProgram.At("filepath").Set(FilePath);
                        }
                        return true;
                    };
                    EnumWindows((WNDENUMPROC) EnumWindowsProc, (LPARAM) &OnePayload);
                    return programs.LengthOfIndexable();
                #else
                    return 0;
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
                    TerminateProcess((HANDLE) pid, 1);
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
