#include <boss.hpp>
#include "boss_platform_qt6.hpp"

#ifdef BOSS_PLATFORM_QT6

    #include <QIcon>
    #include <QImageReader>
    #include <QVariant>

    #if !BOSS_WASM && QT_CONFIG(ssl)
        #include <QSslError>
    #endif

    #if !BOSS_WASM && !BOSS_WINDOWS
        #include <QDesktopServices>
    #endif

    #if BOSS_WINDOWS
        #include <windows.h>
        #include <shellapi.h>
        #include <shlobj.h>
        #include <propsys.h>
        #include <propkey.h>
        #include <uiautomation.h>
        #include <wrl/client.h>
        #include <QDeadlineTimer>
        #include <QRegularExpression>
        #include <QScopeGuard>
        #include <QSemaphore>
        #include <QThreadPool>
        #include <QUrl>
        #include <QCache>
        #include <QPlatformSurfaceEvent>
        #include <QPointer>
        #include <QWindow>
        #ifdef _MSC_VER
            #pragma comment(lib, "shell32.lib")
            #pragma comment(lib, "ole32.lib")
            #pragma comment(lib, "oleaut32.lib")
            #pragma comment(lib, "uuid.lib")
        #endif
    #elif BOSS_WASM
        #include <emscripten.h>
    #else
        #if !BOSS_LINUX && _POSIX_C_SOURCE >= 199309L
            #include <time.h>
        #endif
        #include <unistd.h>
    #endif
    #include <new>
    #include <cstring>
    #include <format/boss_bmp.hpp>

    #if BOSS_ANDROID
        #include <QCoreApplication>
        #include <QJniEnvironment>
        #include <QJniObject>

        static JavaVM* g_jvm = nullptr;
        jint JNI_OnLoad(JavaVM* vm, void*)
        {
            g_jvm = vm;
            BOSS_TRACE("g_jvm=0x%08X", g_jvm);
            return JNI_VERSION_1_6;
        }

        JNIEnv* GetAndroidJNIEnv()
        {
            return QJniEnvironment::getJniEnv();
        }
        jobject GetAndroidApplicationActivity()
        {
            if(!QNativeInterface::QAndroidApplication::isActivityContext())
                return nullptr;
            QJniObject Activity = QNativeInterface::QAndroidApplication::context();
            JNIEnv* Env = GetAndroidJNIEnv();
            return (Env && Activity.isValid())? Env->NewGlobalRef(Activity.object()) : nullptr;
        }
        void SetAndroidApplicationActivity(jobject activity)
        {
        }
        jobject GetAndroidApplicationContext()
        {
            QJniObject Context = QNativeInterface::QAndroidApplication::context();
            JNIEnv* Env = GetAndroidJNIEnv();
            return (Env && Context.isValid())? Env->NewGlobalRef(Context.object()) : nullptr;
        }
        void SetAndroidApplicationContext(jobject context)
        {
        }
    #elif BOSS_IPHONE
        void* GetIOSApplicationUIView()
        {
            return QGuiApplication::platformNativeInterface()->nativeResourceForWindow("uiview", QGuiApplication::focusWindow());
        }
    #elif BOSS_WASM
        // Ready
        static bool g_WasmReady = false;
        extern "C" void EMSCRIPTEN_KEEPALIVE OnWasmReady()
        {
            g_WasmReady = true;
        }
        void WaitForWasmReady()
        {
            //while(!g_WasmReady)
            //    emscripten_sleep(10);
        }
        // Flush
        static bool g_WasmFlush = false;
        extern "C" void EMSCRIPTEN_KEEPALIVE OnWasmFlush()
        {
            g_WasmFlush = true;
        }
        void WaitForWasmFlush()
        {
            g_WasmFlush = false;
            EM_ASM
            (
                FS.syncfs(false, function(err)
                    {
                        if(!err)
                            Module._OnWasmFlush();
                    });
            );
            //while(!g_WasmFlush)
            //    emscripten_sleep(10);
        }
        #if BOSS_WASM
            EM_JS(int, BossWasmSound_Open, (const char* url, int loop), {
                if(!Module.BossWasmSounds)
                {
                    Module.BossWasmSounds = {};
                    Module.BossWasmSoundNext = 1;
                }

                const id = Module.BossWasmSoundNext++;
                const u = UTF8ToString(url || 0);
                const a = new Audio(u);
                a.preload = 'auto';
                a.loop = !!loop;
                a.volume = 1.0;

                a.addEventListener('error', function() {
                    const err = a.error ? (a.error.code + ':' + a.error.message) : 'unknown';
                    console.warn('BossWasmSound error', id, u, err);
                });

                Module.BossWasmSounds[id] = a;
                console.log('BossWasmSound_Open', id, u, 'loop=', !!loop);
                return id;
            });

            EM_JS(void, BossWasmSound_Close, (int id), {
                const S = Module.BossWasmSounds;
                const a = S && S[id];
                if(!a) return;

                try {
                    a.pause();
                    a.removeAttribute('src');
                    a.load();
                } catch(e) {
                    console.warn('BossWasmSound_Close ignored:', e);
                }
                delete S[id];
            });

            EM_JS(void, BossWasmSound_Play, (int id), {
                if(typeof window !== 'undefined' && window['__bossWebPaused'] === true) return;
                const S = Module.BossWasmSounds;
                const a = S && S[id];
                if(!a) return;

                try { a.currentTime = 0; }
                catch(e) {}

                const p = a.play();
                if(p && p.catch)
                    p.catch(function(e) {
                        console.warn('BossWasmSound_Play failed:', e);
                    });
            });

            EM_JS(void, BossWasmSound_Stop, (int id), {
                const S = Module.BossWasmSounds;
                const a = S && S[id];
                if(!a) return;
                a.bossResumeOnShow = false;

                try {
                    a.pause();
                    a.currentTime = 0;
                } catch(e) {
                    console.warn('BossWasmSound_Stop ignored:', e);
                }
            });

            EM_JS(void, BossWasmSound_SetVolume, (int id, double volume), {
                const S = Module.BossWasmSounds;
                const a = S && S[id];
                if(!a) return;

                if(volume < 0) volume = 0;
                else if(1 < volume) volume = 1;
                a.volume = volume;
            });

            EM_JS(int, BossWasmSound_IsPlaying, (int id), {
                const S = Module.BossWasmSounds;
                const a = S && S[id];
                if(!a) return 0;
                return (!a.paused && !a.ended) ? 1 : 0;
            });
        #endif

        #ifndef QT_HAVE_SERIALPORT
            extern "C" EMSCRIPTEN_KEEPALIVE void OnWasmSerialDeviceChanged(const char* specjson)
            {
                SerialClass::OnWasmDeviceChanged(specjson ? specjson : "[]");
            }
            extern "C" EMSCRIPTEN_KEEPALIVE void OnWasmSerialAttached()
            {
                SerialClass::OnWasmAttached();
            }
            extern "C" EMSCRIPTEN_KEEPALIVE void OnWasmSerialConnected(void* self)
            {
                SerialClass::OnWasmConnected(self);
            }
            extern "C" EMSCRIPTEN_KEEPALIVE void OnWasmSerialDisconnected(void* self)
            {
                SerialClass::OnWasmDisconnected(self);
            }
            extern "C" EMSCRIPTEN_KEEPALIVE void OnWasmSerialError(void* self, const char* message)
            {
                SerialClass::OnWasmError(self, message ? message : "unknown");
            }
            extern "C" EMSCRIPTEN_KEEPALIVE void OnWasmSerialReceived(void* self, const uint08* data, sint32 size)
            {
                SerialClass::OnWasmReceived(self, data, size);
            }

            EM_JS(void, WasmSerial_Ensure, (),
            {
                if(Module.BossWasmSerial) return;

                const S = Module.BossWasmSerial = {
                    nextHandle: 1,
                    ports: {},
                    deviceSlots: [],
                    lastSpec: '[]',
                    installed: false,
                    supported: !!(navigator.serial),
                    notifyDevices: function()
                    {
                        const len = lengthBytesUTF8(S.lastSpec) + 1;
                        const ptr = _malloc(len);
                        stringToUTF8(S.lastSpec, ptr, len);
                        Module._OnWasmSerialDeviceChanged(ptr);
                        _free(ptr);
                    },
                    makeDeviceSpec: function(port, index)
                    {
                        const slot = S.deviceSlots[index] || null;
                        const info = port && port.getInfo ? port.getInfo() : {};
                        const name = (slot && slot.name) || ('WCOM' + (index + 1));
                        return {
                            name: name,
                            portname: name,
                            description: 'Browser authorized Web Serial port',
                            systemlocation: 'browser',
                            manufacturer: '',
                            serialnumber: '',
                            usbVendorId: info.usbVendorId || 0,
                            usbProductId: info.usbProductId || 0,
                            supported: true,
                            authorized: true
                        };
                    },
                    refreshDevices: async function()
                    {
                        // Keep only ports explicitly added by this running
                        // application via AttachOnce(). Do not call
                        // navigator.serial.getPorts(), because it returns every
                        // browser-authorized port and makes one [+] selection
                        // appear as multiple WCOMN items.
                        if(!S.supported)
                            S.lastSpec = JSON.stringify([]);
                        else
                            S.lastSpec = JSON.stringify(S.deviceSlots.map(function(slot, index)
                            {
                                return S.makeDeviceSpec(slot ? slot.port : null, index);
                            }));
                        S.notifyDevices();
                    },
                    pumpRead: async function(item)
                    {
                        try
                        {
                            while(item.port && item.port.readable)
                            {
                                const reader = item.port.readable.getReader();
                                item.reader = reader;
                                try
                                {
                                    for(;;)
                                    {
                                        const result = await reader.read();
                                        if(result.done) break;
                                        if(result.value && result.value.length)
                                        {
                                            // Close()/destructor may detach the C++ object while
                                            // the read pump is still unwinding asynchronously.
                                            if(!item.self || item.closed)
                                                break;
                                            const ptr = _malloc(result.value.length);
                                            HEAPU8.set(result.value, ptr);
                                            Module._OnWasmSerialReceived(item.self, ptr, result.value.length);
                                            _free(ptr);
                                        }
                                    }
                                }
                                finally
                                {
                                    reader.releaseLock();
                                    item.reader = null;
                                }
                            }
                        }
                        catch(e)
                        {
                            S.error(item, e);
                        }
                        S.disconnectNotice(item);
                    },
                    error: function(item, e)
                    {
                        const msg = String(e && e.message ? e.message : e);
                        if(item)
                        {
                            item.error = msg;
                            item.state = -1;
                        }

                        // A close/destructor can detach the C++ SerialClass before
                        // the asynchronous Web Serial operation finishes. In that
                        // case never call back into C++ with a stale self pointer.
                        const self = item ? item.self : 0;
                        if(self)
                        {
                            const len = lengthBytesUTF8(msg) + 1;
                            const ptr = _malloc(len);
                            stringToUTF8(msg, ptr, len);
                            Module._OnWasmSerialError(self, ptr);
                            _free(ptr);
                        }
                        else console.warn('WasmSerial detached error:', msg);
                    },
                    disconnectNotice: function(item)
                    {
                        if(item && item.connected)
                        {
                            item.connected = false;
                            item.state = 0;

                            // Programmatic Close() detaches self first. Do not report
                            // a device-removal/serial-disconnect callback to an object
                            // whose destructor is already running.
                            if(item.self)
                                Module._OnWasmSerialDisconnected(item.self);
                        }
                    }
                };

                if(S.supported && !S.installed)
                {
                    navigator.serial.addEventListener('connect', function(){S.refreshDevices();});
                    navigator.serial.addEventListener('disconnect', function(){S.refreshDevices();});
                    S.installed = true;
                }
                S.refreshDevices();
            });

            extern "C" int WasmSerial_GetNames(char* dst, int dstsize)
            {
                WasmSerial_Ensure();
                return EM_ASM_INT({
                    const S = Module.BossWasmSerial;
                    const text = S ? S.lastSpec : '[]';
                    const bytes = lengthBytesUTF8(text) + 1;
                    const size = Math.min(bytes, $1);
                    if(0 < size)
                        stringToUTF8(text, $0, size);
                    return bytes;
                }, dst, dstsize);
            }

            extern "C" void WasmSerial_AttachOnce()
            {
                WasmSerial_Ensure();
                EM_ASM({
                    const S = Module.BossWasmSerial;
                    if(!S || !S.supported)
                    {
                        console.warn('WasmSerial_AttachOnce: Web Serial API is not supported.');
                        return;
                    }

                    (async function()
                    {
                        try
                        {
                            console.log('WasmSerial_AttachOnce requestPort');

                            // This is the only place that intentionally opens
                            // Chrome's permission chooser. It must be called
                            // from a user gesture, such as the UI [+] button.
                            const port = await navigator.serial.requestPort();

                            // Add only the port selected by this requestPort().
                            // WCOM1 == deviceSlots[0], WCOM2 == deviceSlots[1], ...
                            // deviceSlots is the single source of truth.
                            let foundIndex = -1;
                            for(let i = 0; i < S.deviceSlots.length; ++i)
                            {
                                const slot = S.deviceSlots[i];
                                if(slot && slot.port === port)
                                {
                                    foundIndex = i;
                                    break;
                                }
                            }

                            if(foundIndex < 0)
                            {
                                const wcomName = 'WCOM' + (S.deviceSlots.length + 1);
                                S.deviceSlots.push({name:wcomName, port:port});
                                foundIndex = S.deviceSlots.length - 1;
                            }

                            await S.refreshDevices();

                            console.log('WasmSerial_AttachOnce attached, slot =', foundIndex, 'appDeviceCount =', S.deviceSlots.length);

                            // Permission was granted and EnumDevice() can now
                            // list the new WCOMN item. Notify the Qt-side
                            // USB watcher path to refresh the UI. This is not a
                            // serial connection; port.open() is still done by
                            // WasmSerial_Open().
                            Module._OnWasmSerialAttached();
                        }
                        catch(e)
                        {
                            // User cancel is not a serial error because there is
                            // no SerialClass instance yet. Keep it as a console
                            // diagnostic only.
                            console.warn('WasmSerial_AttachOnce cancelled or failed:', e);
                            await S.refreshDevices().catch(function(){});
                        }
                    })();
                });
            }

            extern "C" int WasmSerial_Open(void* self, const char* name, int baudrate)
            {
                WasmSerial_Ensure();
                return EM_ASM_INT({
                    const S = Module.BossWasmSerial;
                    const self = $0;
                    const rawName = UTF8ToString($1 || 0);
                    const baudRate = ($2 > 0) ? $2 : 115200;
                    const handle = S.nextHandle++;
                    const item = S.ports[handle] = ({self:self, port:null, reader:null, writer:null, connected:false, state:0, error:'', closed:false});

                    (async function()
                    {
                        try
                        {
                            if(!S.supported)
                                throw new Error('Web Serial API is not supported by this browser.');

                            let port = null;
                            let wcomName = '';
                            let index = -1;

                            // UI 문자열에는 "[ ] WCOM1", "WCOM2 at COM2", 개행, 공백 등이 섞일 수 있다.
                            // EM_ASM 안에서 JS 정규식의 \s/\d 이스케이프가 깨질 수 있으므로
                            // 정규식을 쓰지 않고 순수 문자열 스캔으로 WCOM 뒤 숫자만 추출한다.
                            const upperName = String(rawName || '').toUpperCase();
                            let pos = upperName.indexOf('WCOM');
                            if(0 <= pos)
                            {
                                pos += 4;
                                while(pos < upperName.length)
                                {
                                    const c = upperName.charCodeAt(pos);
                                    if(48 <= c && c <= 57) break;
                                    pos++;
                                }

                                let numText = '';
                                while(pos < upperName.length)
                                {
                                    const c = upperName.charCodeAt(pos);
                                    if(c < 48 || 57 < c) break;
                                    numText += upperName.charAt(pos);
                                    pos++;
                                }

                                if(0 < numText.length)
                                {
                                    const wcomNo = parseInt(numText, 10);
                                    if(0 < wcomNo)
                                    {
                                        index = wcomNo - 1;
                                        wcomName = 'WCOM' + wcomNo;
                                    }
                                }
                            }

                            // deviceSlots만 신뢰한다.
                            // WCOM1 == deviceSlots[0], WCOM2 == deviceSlots[1], ...
                            if(0 <= index && index < S.deviceSlots.length)
                            {
                                const slot = S.deviceSlots[index];
                                // 여기서는 !!slot.port 같은 truthy판정을 하지 않는다.
                                // 디버그 문자열에는 true로 보이는데도 Open에서 못 찾는 상황을 막기 위해
                                // slot객체가 있으면 slot.port를 그대로 후보로 잡고, 최종 null/undefined만 검사한다.
                                if(slot)
                                    port = slot.port;
                            }

                            if(port === null || port === undefined)
                            {
                                const slots = S.deviceSlots.map(function(slot, i)
                                {
                                    const hasPort = !!(slot && slot.port);
                                    return 'WCOM' + (i + 1) + ':' + hasPort;
                                }).join(',');
                                throw new Error('Authorized WCOM port not found. Use AttachOnce() first. index=' + index + ', slots=' + slots + ', raw=' + rawName);
                            }

                            console.log('WasmSerial_Open resolved', rawName, '=>', wcomName, 'index=', index, 'slotCount=', S.deviceSlots.length, 'port=', port);

                            item.port = port;
                            item.state = 2; // opening

                            if(!(port.readable || port.writable))
                                await port.open({baudRate: baudRate, dataBits: 8, stopBits: 1, parity: 'none', flowControl: 'none'});
                            else
                                console.log('WasmSerial_Open already opened');

                            console.log('WasmSerial_Open opened');
                            item.connected = true;
                            item.state = 1;
                            item.error = '';
                            Module._OnWasmSerialConnected(self);
                            S.refreshDevices();
                            S.pumpRead(item);
                        }
                        catch(e)
                        {
                            S.error(item, e);
                        }
                    })();
                    return handle;
                }, self, name, baudrate);
            }

            extern "C" int WasmSerial_GetState(int handle)
            {
                WasmSerial_Ensure();
                return EM_ASM_INT({
                    const S = Module.BossWasmSerial;
                    const item = S && S.ports[$0];
                    if(!item) return -2;
                    return item.state || 0;
                }, handle);
            }

            extern "C" int WasmSerial_GetError(int handle, char* dst, int dstsize)
            {
                WasmSerial_Ensure();
                return EM_ASM_INT({
                    const S = Module.BossWasmSerial;
                    const item = S && S.ports[$0];
                    const text = item && item.error ? item.error : '';
                    const bytes = lengthBytesUTF8(text) + 1;
                    const size = Math.min(bytes, $2);
                    if(0 < size)
                        stringToUTF8(text, $1, size);
                    return bytes;
                }, handle, dst, dstsize);
            }

            extern "C" void WasmSerial_Close(int handle)
            {
                WasmSerial_Ensure();
                EM_ASM({
                    const S = Module.BossWasmSerial;
                    const item = S && S.ports[$0];
                    if(!item) return;

                    // IMPORTANT:
                    // Platform::Serial::Close() is called while the UI is toggling the
                    // checked state. Therefore this function must return immediately.
                    // Browser WebSerial close is asynchronous and may wait for a pending
                    // reader.read() to unwind, so do it as a detached fire-and-forget job.
                    const handle = $0;
                    const port = item.port;
                    const reader = item.reader;
                    const writer = item.writer;

                    // Detach C++ first. From now on no JS callback may touch SerialClass.
                    item.closed = true;
                    item.self = 0;
                    item.connected = false;
                    item.state = 0;
                    item.port = null;
                    item.reader = null;
                    item.writer = null;
                    delete S.ports[handle];

                    // Keep EnumDevice stable. Closing a serial connection is not removing
                    // the authorized WCOM device from the browser/app list.
                    S.refreshDevices();

                    // Finish browser-side stream shutdown later. Do not await from the
                    // EM_ASM call path; otherwise a locked reader/writer can appear as a UI hang.
                    setTimeout(function()
                    {
                        (async function()
                        {
                            try
                            {
                                if(reader)
                                {
                                    try { await reader.cancel(); }
                                    catch(e) { console.warn('WasmSerial_Close reader.cancel ignored:', e); }
                                    try { reader.releaseLock(); }
                                    catch(e) { /* usually already released by pumpRead finally */ }
                                }

                                if(writer)
                                {
                                    try { writer.releaseLock(); }
                                    catch(e) { console.warn('WasmSerial_Close writer.releaseLock ignored:', e); }
                                }

                                // One turn gives pumpRead() a chance to run its finally block.
                                await new Promise(function(resolve) { setTimeout(resolve, 0); });

                                if(port)
                                {
                                    try
                                    {
                                        await Promise.race([
                                            port.close(),
                                            new Promise(function(resolve) { setTimeout(resolve, 1000); })
                                        ]);
                                        console.log('WasmSerial_Close closed/detached');
                                    }
                                    catch(e)
                                    {
                                        console.warn('WasmSerial_Close port.close ignored:', e);
                                    }
                                }
                            }
                            catch(e)
                            {
                                console.warn('WasmSerial_Close deferred failed:', e);
                            }
                        })();
                    }, 0);
                }, handle);
            }

            extern "C" void WasmSerial_Write(int handle, const uint08* data, sint32 size)
            {
                WasmSerial_Ensure();
                EM_ASM({
                    const S = Module.BossWasmSerial;
                    const item = S && S.ports[$0];
                    if(!item || !item.port || !item.port.writable || $2 <= 0) return;
                    const packet = new Uint8Array(HEAPU8.subarray($1, $1 + $2));
                    (async function()
                    {
                        try
                        {
                            const writer = item.port.writable.getWriter();
                            item.writer = writer;
                            await writer.write(packet);
                            writer.releaseLock();
                            item.writer = null;
                        }
                        catch(e)
                        {
                            if(item.writer)
                            {
                                try {item.writer.releaseLock();} catch(_) {}
                                item.writer = null;
                            }
                            S.error(item, e);
                        }
                    })();
                }, handle, data, size);
            }

            extern "C" void WasmSerial_Flush(int handle)
            {
                // Web Serial WritableStream.write() itself is the flush boundary.
                // Kept as a native API pair for Qt/desktop parity.
            }
        #endif
    #endif

    static RenderingType g_startupRenderingType = RT_CPU;
    h_view g_view;
    QPoint g_CursorPos;
    CursorState g_CursorState = CursorState::Unknown;
    MainWindow* g_window = nullptr;
    sint32 g_argc = 0;
    char** g_argv = nullptr;
    static bool g_canPopupAssert = false;

    #if BOSS_WASM
        extern "C" EMSCRIPTEN_KEEPALIVE void OnWasmViewPause(int paused)
        {
            MainView* View = (g_window)? g_window->View() : nullptr;
            if(View)
                QMetaObject::invokeMethod(View, [View, paused](){View->SetWasmPaused(paused != 0);});
        }

        // 웹페이지가 명시적으로 참여한 경우에만 연결한다. 로딩 전에 도착한 정지 요청도 반영한다.
        static void BindWasmViewPause()
        {
            const int Paused = MAIN_THREAD_EM_ASM_INT({
                if(typeof window === 'undefined' || typeof window['__bossWebPaused'] !== 'boolean')
                    return 0;
                const setSoundPaused = function(paused) {
                    const sounds = Module.BossWasmSounds;
                    if(!sounds) return;
                    for(const id of Object.keys(sounds)) {
                        const a = sounds[id];
                        if(paused) {
                            if(!a.paused && !a.ended) {
                                a.bossResumeOnShow = true;
                                a.pause();
                            }
                        } else if(a.bossResumeOnShow) {
                            a.bossResumeOnShow = false;
                            const p = a.play();
                            if(p && p.catch) p.catch(function(e) { console.warn('BossWasmSound resume:', e); });
                        }
                    }
                };
                Module.BossWasmViewPause = function(event) {
                    if(typeof event.detail !== 'boolean') return;
                    setSoundPaused(event.detail);
                    Module._OnWasmViewPause(event.detail ? 1 : 0);
                };
                window.addEventListener('boss-web-pause', Module.BossWasmViewPause);
                if(!window['__bossWebPaused']) return 0;
                setSoundPaused(true);
                return 1;
            });
            if(Paused) OnWasmViewPause(1);
        }
    #endif

	#if BOSS_NEED_MAIN
        extern bool PlatformInit();
        extern void PlatformQuit();
        extern void PlatformFree();

        int main(int argc, char* argv[])
        {
            #if BOSS_WINDOWS
                // Qt가 실행 옵션을 처리하기 전에 URL스키마 호출에 추가된 인수를 거부한다.
                if(1 < argc && QByteArray(argv[1]).startsWith("{urlschema:")
                    && (argc != 3 || argv[2][0] == '-')) return 1;
            #endif

            //#ifdef __EMSCRIPTEN__
            //    emscripten_set_main_loop(em_callback_func func, int fps, int simulate_infinite_loop);
            //#endif
            //#if BOSS_WASM
            //    EM_ASM
            //    (
            //        FS.mkdir('/boss2d');
            //        FS.mount(IDBFS, {}, '/boss2d');
            //        FS.syncfs(true, function(err)
            //            {
            //                if(!err)
            //                    Module._OnWasmReady();
            //            });
            //    );
            //#endif

            g_canPopupAssert = true;
            int result = 0;
            {
                QApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
                QApplication app(argc, argv);

                MainWindow mainWindow(&app);
                g_window = &mainWindow;
                g_argc = argc;
                g_argv = argv;

                if(PlatformInit())
                {
                    mainWindow.SetInitedPlatform();
                    #if BOSS_WASM
                        BindWasmViewPause();
                    #endif
                    if(mainWindow.FirstVisible())
                    {
                        #if BOSS_NEED_FULLSCREEN
                            mainWindow.showFullScreen();
                        #else
                            mainWindow.show();
                        #endif
                    }

                    #if BOSS_WASM
                        result = app.exec();
                        MAIN_THREAD_EM_ASM({
                            if(Module.BossWasmViewPause) {
                                window.removeEventListener('boss-web-pause', Module.BossWasmViewPause);
                                delete Module.BossWasmViewPause;
                            }
                        });
                    #else
                        try {result = app.exec();}
                        catch(QException& e)
                        {BOSS_ASSERT(String::Format("QException: %s", e.what()), false);}
                    #endif
                    PlatformQuit();
                }
                g_window = nullptr;
                Platform::Popup::HideSplash();
            }
            g_canPopupAssert = false;

            PlatformFree();
            // 스토리지(TLS) 영구제거
            Storage::ClearAll(SCL_SystemAndUser);
            return result;
        }
    #endif

    #if BOSS_ANDROID
        extern "C" int __android_log_print(int prio, const char *tag,  const char *fmt, ...);
    #endif

    extern "C" int boss_platform_assert(BOSS_DBG_PRM const char* name, const char* query)
    {
        char AssertInfo[4][1024];
        boss_snprintf(AssertInfo[0], 1024, "[QUERY] %s", query);
        boss_snprintf(AssertInfo[1], 1024, "[METHOD] %s()", BOSS_DBG_FUNC);
        boss_snprintf(AssertInfo[2], 1024, "[FILE/LINE] %s(%dLn)", BOSS_DBG_FILE, BOSS_DBG_LINE);
        boss_snprintf(AssertInfo[3], 1024, "[THREAD_ID] %u", QThread::currentThreadId());
        #if BOSS_ANDROID
            __android_log_print(7, "*******", "\n************************************************************");
            __android_log_print(7, "*******", name);
            __android_log_print(7, "*******", "------------------------------------------------------------");
            __android_log_print(7, "*******", AssertInfo[0]);
            __android_log_print(7, "*******", AssertInfo[1]);
            __android_log_print(7, "*******", AssertInfo[2]);
            __android_log_print(7, "*******", AssertInfo[3]);
            __android_log_print(7, "*******", "************************************************************");
        #else
            qDebug().noquote() << "\n************************************************************";
            qDebug().noquote() << name;
            qDebug().noquote() << "------------------------------------------------------------";
            qDebug().noquote() << AssertInfo[0];
            qDebug().noquote() << AssertInfo[1];
            qDebug().noquote() << AssertInfo[2];
            qDebug().noquote() << AssertInfo[3];
            qDebug().noquote() << "************************************************************";
        #endif

        static bool IsRunning = false;
        if(!IsRunning && g_canPopupAssert)
        {
            IsRunning = true;
            #if BOSS_WINDOWS
                WString AssertMessage = WString::Format(
                    L"%s\n\n%s\t\t\n%s\t\t\n%s\t\t\n%s\t\t\n"
                    L"(YES is Break, NO is Ignore)\t\t",
                    (wchars) WString::FromChars(name),
                    (wchars) WString::FromChars(AssertInfo[0]),
                    (wchars) WString::FromChars(AssertInfo[1]),
                    (wchars) WString::FromChars(AssertInfo[2]),
                    (wchars) WString::FromChars(AssertInfo[3]));
                switch(MessageBoxW(NULL, AssertMessage, L"ASSERT BREAK", MB_ICONWARNING | MB_ABORTRETRYIGNORE))
                {
                case IDABORT: IsRunning = false; return 0;
                case IDIGNORE: IsRunning = false; return 1;
                }
            #elif BOSS_LINUX
                String AssertMessage = String::Format(
                    "%s\n\n%s\t\t\n%s\t\t\n%s\t\t\n%s\t\t\n"
                    "(Ok: Break, Cancel: Ignore, ⓧ: Ignore all)\t\t", name,
                    (chars) AssertInfo[0],
                    (chars) AssertInfo[1],
                    (chars) AssertInfo[2],
                    (chars) AssertInfo[3]);
                switch(Platform::Popup::MessageDialog("ASSERT BREAK", AssertMessage, DBT_OkCancelIgnore))
                {
                case 0: IsRunning = false; return 0; // IDOK
                case 1: IsRunning = false; return 2; // IDCANCEL
                case 2: IsRunning = false; return 1; // IDIGNORE
                }
            #else
                char AssertMessage[4096];
                boss_snprintf(AssertMessage, 4096,
                    "%s\t\t\n%s\t\t\n%s\t\t\n%s\t\t\n"
                    "(YES is Break, NO is Ignore)\t\t",
                    AssertInfo[0], AssertInfo[1],
                    AssertInfo[2], AssertInfo[3]);
                QMessageBox AssertBox(QMessageBox::Warning, "ASSERT BREAK", QString::fromUtf8(name),
                                      QMessageBox::Yes | QMessageBox::No | QMessageBox::NoToAll);
                AssertBox.setInformativeText(AssertMessage);
                AssertBox.setDefaultButton(QMessageBox::Yes);
                const int Result = AssertBox.exec();
                switch(Result)
                {
                case QMessageBox::Yes: IsRunning = false; return 0;
                case QMessageBox::NoToAll: IsRunning = false; return 1;
                }
            #endif
            IsRunning = false;
        }
        return 2;
    }

    extern "C" void boss_platform_trace(const char* text, ...)
    {
        char TraceMessage[10240];
        va_list Args;
        va_start(Args, text);
        boss_vsnprintf(TraceMessage, 10240, text, Args);
        va_end(Args);

        #if BOSS_ANDROID
            __android_log_print(7, "#######", TraceMessage);
        #else
            qDebug().noquote() << TraceMessage;
        #endif
    }

    #if BOSS_HAVE_RLOTTIE && BOSS_LINUX && defined(__aarch64__) && !defined(__x86_64__)
        extern "C"
        {
            long int __isoc23_strtol(const char* nptr, char** endptr, int base)
            {
                return strtol(nptr, endptr, base);
            }
            unsigned long int __isoc23_strtoul(const char* nptr, char** endptr, int base)
            {
                return strtoul(nptr, endptr, base);
            }
            long long int __isoc23_strtoll(const char* nptr, char** endptr, int base)
            {
                return strtoll(nptr, endptr, base);
            }
            unsigned long long int __isoc23_strtoull(const char* nptr, char** endptr, int base)
            {
                return strtoull(nptr, endptr, base);
            }
        }
    #endif

    CanvasClass::CanvasClass() : mIsTypeSurface(true)
    {
        mIsSurfaceBinded = false;
        mSavedCanvas = nullptr;
        mSavedZoom.scale = 1;
        mSavedZoom.orientation = OR_Normal;
        mSavedMask = QPainter::CompositionMode_SourceOver;
        mPainterWidth = 0;
        mPainterHeight = 0;
        mShader = SR_Normal;
    }
    CanvasClass::CanvasClass(QPaintDevice* device) : mIsTypeSurface(false)
    {
        mIsSurfaceBinded = false;
        mSavedCanvas = nullptr;
        mSavedZoom.scale = 1;
        mSavedZoom.orientation = OR_Normal;
        mSavedMask = QPainter::CompositionMode_SourceOver;
        mPainterWidth = 0;
        mPainterHeight = 0;
        mShader = SR_Normal;
        BindCore(device);
    }
    CanvasClass::~CanvasClass()
    {
        if(!mIsTypeSurface)
            UnbindCore();
    }
    void CanvasClass::Bind(QPaintDevice* device)
    {
        BOSS_ASSERT("본 함수의 사용은 Surface타입에서만 허용합니다", mIsTypeSurface);
        if(!mIsSurfaceBinded)
        {
            mIsSurfaceBinded = true;
            BindCore(device);
        }
    }
    void CanvasClass::Unbind()
    {
        BOSS_ASSERT("본 함수의 사용은 Surface타입에서만 허용합니다", mIsTypeSurface);
        if(mIsSurfaceBinded)
        {
            mIsSurfaceBinded = false;
            UnbindCore();
        }
    }
    void CanvasClass::BindCore(QPaintDevice* device)
    {
        BOSS_ASSERT("mSavedCanvas는 nullptr이어야 합니다", !mSavedCanvas);
        if((mSavedCanvas = ST()) != ST_FIRST())
        {
            const bool M11Flag = (mSavedCanvas->mPainter.transform().m11() < 0);
            const bool M12Flag = (mSavedCanvas->mPainter.transform().m12() < 0);
            const bool M21Flag = (mSavedCanvas->mPainter.transform().m21() < 0);
            mSavedCanvas->mSavedZoom.scale = mSavedCanvas->mPainter.transform().m11() * ((M11Flag)? -1 : 1);
            if(M12Flag) mSavedCanvas->mSavedZoom.orientation = OR_CW270;
            else if(M11Flag) mSavedCanvas->mSavedZoom.orientation = OR_CW180;
            else if(M21Flag) mSavedCanvas->mSavedZoom.orientation = OR_CW90;
            else mSavedCanvas->mSavedZoom.orientation = OR_Normal;

            mSavedCanvas->mSavedFont = mSavedCanvas->mPainter.font();
            mSavedCanvas->mSavedMask = mSavedCanvas->mPainter.compositionMode();
            mSavedCanvas->mPainter.end();
            mSavedCanvas->mPainterWidth = mPainterWidth;
            mSavedCanvas->mPainterHeight = mPainterHeight;
        }
        mPainter.begin(device);
        mPainter.setRenderHint(QPainter::SmoothPixmapTransform, smooth());
        mPainterWidth = device->width();
        mPainterHeight = device->height();
        ST() = this;
    }
    void CanvasClass::UnbindCore()
    {
        BOSS_ASSERT("CanvasClass는 스택식으로 해제해야 합니다", ST() == this);
        mPainter.end();
        if((ST() = mSavedCanvas) != ST_FIRST())
        {
            mPainterWidth = mSavedCanvas->mPainterWidth;
            mPainterHeight = mSavedCanvas->mPainterHeight;
            mSavedCanvas->mPainter.begin(mSavedCanvas->mPainter.device());
            mSavedCanvas->mPainter.setRenderHint(QPainter::SmoothPixmapTransform, smooth());
            Platform::Graphics::SetZoom(mSavedCanvas->mSavedZoom.scale, mSavedCanvas->mSavedZoom.orientation);
            mSavedCanvas->mPainter.setFont(mSavedCanvas->mSavedFont);
            mSavedCanvas->mPainter.setClipRect(mSavedCanvas->mScissor);
            mSavedCanvas->mPainter.setCompositionMode(mSavedCanvas->mSavedMask);
            mSavedCanvas = nullptr;
        }
    }


    void MainView::ReleaseGpuTarget()
    {
        if(!mGpuContext) return;
        QPointer<QOpenGLContext> previous = QOpenGLContext::currentContext();
        auto previousSurface = previous? previous->surface() : nullptr;
        if(mGpuSurface && mGpuContext->makeCurrent(mGpuSurface.get()))
        {
            mGpuTarget.reset();
            mGpuContext->doneCurrent();
        }
        else mGpuTarget.reset();
        mGpuContext.reset();
        mGpuSurface.reset();
        if(previous && previousSurface) previous->makeCurrent(previousSurface);
    }

    void MainView::BeginFrame()
    {
        if(mFrameInProgress || CanvasClass::enabled())
        {
            update();
            return;
        }
        const QScopedValueRollback<bool> inFrame(mFrameInProgress, true);
        if(mRequestedType != RT_GPU || !RenderGpuFrame())
        {
            if(mRequestedType == RT_GPU)
            {
                qWarning("Boss2D: GPU frame unavailable, switching to CPU.");
                mRequestedType = RT_CPU;
            }
            ReleaseGpuTarget();
            if(!RenderFrame(this)) return;
        }
    }

    bool MainView::RenderFrame(QPaintDevice* device)
    {
        if(CanvasClass::enabled()) return false;
        CanvasClass canvas(device, size());
        auto& painter = canvas.painter();
        if(!painter.isActive()) return false;
        if(device != this && painter.paintEngine()->type() != QPaintEngine::OpenGL2)
            return false;
        if(mViewManager)
            mViewManager->OnRender(mWidth, mHeight, 0, 0, mWidth, mHeight);
        if(!mCapturing && 0 < mPaintCount)
            --mPaintCount;
        return true;
    }

    bool MainView::RenderGpuFrame()
    {
        const qreal ratio = devicePixelRatioF();
        const QSize pixels = size() * ratio;
        if(pixels.isEmpty()) return true;
        if(!mGpuContext)
        {
            mGpuContext.reset(new QOpenGLContext);
            mGpuContext->setScreen(screen());
            if(!mGpuContext->create()) return false;
            mGpuSurface.reset(new QOffscreenSurface(screen()));
            mGpuSurface->setFormat(mGpuContext->format());
            mGpuSurface->create();
        }
        QPointer<QOpenGLContext> previous = QOpenGLContext::currentContext();
        auto previousSurface = previous? previous->surface() : nullptr;
        if(!mGpuSurface->isValid() || !mGpuContext->makeCurrent(mGpuSurface.get()))
            return false;
        if(!mGpuTarget || mGpuTarget->size() != pixels)
            mGpuTarget.reset(new QOpenGLFramebufferObject(pixels, QOpenGLFramebufferObject::CombinedDepthStencil));
        QImage frame;
        if(mGpuTarget->isValid() && mGpuTarget->bind())
        {
            auto gl = mGpuContext->functions();
            gl->glViewport(0, 0, pixels.width(), pixels.height());
            gl->glDisable(GL_SCISSOR_TEST);
            gl->glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            gl->glStencilMask(0xff);
            gl->glClearColor(0, 0, 0, 0);
            gl->glClear(GL_COLOR_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
            QOpenGLPaintDevice target(pixels);
            target.setDevicePixelRatio(ratio);
            if(RenderFrame(&target)) frame = mGpuTarget->toImage();
            mGpuTarget->release();
        }
        mGpuContext->doneCurrent();
        if(previous && previousSurface) previous->makeCurrent(previousSurface);
        if(frame.isNull()) return false;
        frame.setDevicePixelRatio(ratio);
        QPainter output(this);
        if(!output.isActive()) return false;
        // 투명 창은 지운 픽셀의 알파까지 새 프레임으로 교체한다.
        if(window()->testAttribute(Qt::WA_TranslucentBackground))
            output.setCompositionMode(QPainter::CompositionMode_Source);
        output.drawImage(QPoint(0, 0), frame);
        return true;
    }

    QPixmap MainView::GrabContent(QWidget* top, const QRect& area)
    {
        const QScopedValueRollback<bool> capture(mCapturing, true);
        return top->grab(area);
    }

    namespace BOSS
    {
        ////////////////////////////////////////////////////////////////////////////////
        // PLATFORM
        ////////////////////////////////////////////////////////////////////////////////
        void Platform::InitForGL(bool frameless, bool topmost, chars bgweb)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::InitForMDI(bool frameless, bool topmost, void* bgwidget, chars bgweb)
        {
            g_window->InitForWidget(frameless, topmost, (QWidget*) bgwidget, bgweb);
            g_window->View()->RequestRenderingType(g_startupRenderingType);
        }

        void Platform::SetViewCreator(View::CreatorCB creator)
        {
            PlatformImpl::Core::g_Creator = creator;
        }

        void Platform::SetWindowName(chars name)
        {
            g_window->setWindowTitle(QString::fromUtf8(name, -1));
        }

        #if !BOSS_WASM
        static QImage ReadWindowIcon(chars path, QByteArray* shortcut = nullptr)
        {
            if(!path || !*path) return QImage();
            // 앱사이트별 캐시와 임베디드 어셋을 동일하게 처리한다.
            const auto file = Asset::OpenForRead(path);
            if(!file) return QImage();
            const sint32 size = Asset::Size(file);
            QByteArray data;
            if(0 < size && size <= 16 * 1024 * 1024)
            {
                data.resize(size);
                if(Asset::Read(file, (uint08*) data.data(), size) != size) data.clear();
            }
            Asset::Close(file);
            // 픽셀 데이터가 먼저 도착하더라도 PNG의 마지막 청크까지 기록되어야 완성본이다.
            if(!data.contains("IEND\xae\x42\x60\x82")) return QImage();

            QBuffer input(&data);
            if(!input.open(QIODevice::ReadOnly)) return QImage();
            QImageReader reader(&input, "PNG");
            reader.setAutoDetectImageFormat(false);
            const QSize dimensions = reader.size();
            if(dimensions.isEmpty() || dimensions.width() > 4096 || dimensions.height() > 4096)
                return QImage();
            if(!shortcut && (dimensions.width() > 512 || dimensions.height() > 512))
                reader.setScaledSize(dimensions.scaled(512, 512, Qt::KeepAspectRatio));
            QImage image = reader.read();
            if(!shortcut || image.isNull()) return image;

            // 기존 바로가기가 참조하는 파일명을 유지한다. 256px 이하는 PNG 원본 그대로 사용한다.
            if(image.width() <= 256 && image.height() <= 256)
                *shortcut = data;
            else
            {
                image = image.scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation);
                QBuffer output(shortcut);
                if(!output.open(QIODevice::WriteOnly) || !image.save(&output, "PNG")) return QImage();
            }
            return image;
        }
        #endif

        #if BOSS_ANDROID && QT_CONFIG(future)
        static QJniObject TaskBitmap(const QImage& image)
        {
            QByteArray png;
            QBuffer output(&png);
            if(image.isNull() || !output.open(QIODevice::WriteOnly) || !image.save(&output, "PNG"))
                return QJniObject();
            if(png.isEmpty()) return QJniObject();
            QJniEnvironment env;
            const jsize length = jsize(png.size());
            const jbyteArray raw = env->NewByteArray(length);
            if(env.checkAndClearExceptions() || !raw) return QJniObject();
            env->SetByteArrayRegion(raw, 0, length, (const jbyte*) png.constData());
            QJniObject result;
            if(!env.checkAndClearExceptions())
                result = QJniObject::callStaticObjectMethod("android/graphics/BitmapFactory",
                    "decodeByteArray", "([BII)Landroid/graphics/Bitmap;", raw, jint(0), jint(length));
            env->DeleteLocalRef(raw);
            return result;
        }

        static void SetTaskIdentity(QWidget* window, const QString& title, const QImage* replacement)
        {
            // 최근 앱의 제목만 바뀔 때는 기존 비트맵을 그대로 사용한다.
            if(replacement)
                window->setProperty("_bossTaskBitmap", QVariant::fromValue(TaskBitmap(*replacement)));
            const QJniObject bitmap = window->property("_bossTaskBitmap").value<QJniObject>();
            using Android = QNativeInterface::QAndroidApplication;
            Android::runOnAndroidMainThread([title, bitmap]()->QVariant
            {
                if(!Android::isActivityContext()) return QVariant();
                QJniObject activity = Android::context();
                if(!activity.isValid()) return QVariant();
                const auto label = QJniObject::fromString(title);
                activity.callMethod<void>("setTitle", "(Ljava/lang/CharSequence;)V", label.object<jstring>());
                // API 21+의 Bitmap 생성자는 패키지 리소스 ID가 없는 앱사이트 아이콘도 받는다.
                const QJniObject task("android/app/ActivityManager$TaskDescription",
                    "(Ljava/lang/String;Landroid/graphics/Bitmap;)V", label.object<jstring>(),
                    bitmap.isValid()? bitmap.object() : nullptr);
                if(task.isValid()) activity.callMethod<void>("setTaskDescription",
                    "(Landroid/app/ActivityManager$TaskDescription;)V", task.object());
                return QVariant();
            });
        }
        #endif

        #if BOSS_WINDOWS
        // 앱 아이콘을 적용하기 전에 메인 창의 원래 아이콘을 Qt 소유의 픽셀로 보존한다.
        static QIcon WindowsHomeIcon(QWidget* window)
        {
            QIcon icon = window->windowIcon();
            if(icon.isNull() && window->windowHandle())
                icon = window->windowHandle()->icon();
            if(!icon.isNull()) return icon;

            const auto addIcon = [&icon](HICON handle)
            {
                if(!handle) return;
                const QImage image = QImage::fromHICON(handle);
                if(!image.isNull()) icon.addPixmap(QPixmap::fromImage(image));
            };

            // EXE의 .rc 아이콘만 표시된 상태에서는 Qt의 windowIcon()이 비어 있을 수 있다.
            const QString path = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
            HICON largeIcon = nullptr, smallIcon = nullptr;
            if(!path.isEmpty())
                ::ExtractIconExW(reinterpret_cast<LPCWSTR>(path.utf16()), 0, &largeIcon, &smallIcon, 1);
            addIcon(largeIcon);
            addIcon(smallIcon);
            if(largeIcon) ::DestroyIcon(largeIcon);
            if(smallIcon && smallIcon != largeIcon) ::DestroyIcon(smallIcon);

            // EXE에 아이콘이 없을 때 기존 HWND 또는 클래스의 아이콘을 복사한다.
            // 조회한 핸들은 창이 소유한다. 단독 실행 중에는 HWND를 강제로 만들지 않는다.
            const HWND hwnd = reinterpret_cast<HWND>(window->internalWinId());
            if(icon.isNull() && hwnd)
            {
                addIcon(reinterpret_cast<HICON>(::SendMessageW(hwnd, WM_GETICON, ICON_BIG, 0)));
                addIcon(reinterpret_cast<HICON>(::SendMessageW(hwnd, WM_GETICON, ICON_SMALL, 0)));
                if(icon.isNull())
                {
                    addIcon(reinterpret_cast<HICON>(::GetClassLongPtrW(hwnd, GCLP_HICON)));
                    addIcon(reinterpret_cast<HICON>(::GetClassLongPtrW(hwnd, GCLP_HICONSM)));
                }
            }
            return icon;
        }

        static QImage CopyWindowIcon(id_bitmap_read bitmap);

        // 하나의 ICO를 바탕화면과 작업표시줄이 공유한다. 창에도 같은 PNG의 디코딩 결과를 사용한다.
        struct WindowsShortcutIcon
        {
            QImage image;
            QString path;
            qint64 size;
        };

        static const WindowsShortcutIcon* ShortcutIcon(chars asset, bool reload = false)
        {
            if(!asset || !*asset) return nullptr;
            static QCache<QByteArray, WindowsShortcutIcon> icons(8192); // 최대 8 MiB, 비용 단위 KiB
            const QByteArray key = QByteArray(Asset::GetWebCachePrefix()) + '\0' + asset;
            if(!reload)
            {
                if(const auto cached = icons.object(key))
                {
                    if(QFileInfo(cached->path).size() == cached->size) return cached;
                }
            }

            // R 캐시가 비워져 같은 사이트를 다시 열면 PNG 내용이 바뀌었을 수 있다.
            icons.remove(key);
            QByteArray png;
            const QImage image = ReadWindowIcon(asset, &png);
            if(image.isNull()) return nullptr;
            const String path = PlatformImpl::Wrap::Utility_PrepareShortcutIcon((bytes) png.constData(), png.size());
            if(!path.Length()) return nullptr;
            const auto icon = new WindowsShortcutIcon{image, QString::fromUtf8((chars) path), 22 + png.size()};
            return icons.insert(key, icon, int((image.sizeInBytes() + 1023) / 1024))? icon : nullptr;
        }

        // Qt가 갱신하는 창 아이콘과 별도로 Explorer는 작업표시줄 그룹의 아이콘을 보관한다.
        // 현재 메인 창에만 그룹 ID와 ICO를 지정하고 홈 또는 HWND 해제 시 원래 속성을 복구한다.
        class WindowsTaskbarIcon final : public QObject
        {
        public:
            explicit WindowsTaskbarIcon(QWidget* window)
                : QObject(window), mWindow(window), mHome(WindowsHomeIcon(window))
            {
                window->installEventFilter(this);
            }

            ~WindowsTaskbarIcon() override {restore();}

            void set(chars asset, id_bitmap_read bitmap)
            {
                // 제목만 바뀌면 이 함수에 들어오지 않는다.
                ++mRevision;
                mAsset = asset;
                mSite = Asset::GetWebCachePrefix();
                mId.clear();
                mResource.clear();
                if(!mAsset.isEmpty())
                {
                    if(const auto icon = ShortcutIcon(asset))
                    {
                        // Qt의 아이콘 변경 이벤트가 처리되기 전에 캐시에서 필요한 값만 복사한다.
                        const QImage image = icon->image;
                        mResource = icon->path + ",0";
                        showIcon(image);
                        return;
                    }
                    // 파일 저장 실패나 메모리 전용 이미지인 경우에도 창 아이콘은 표시한다.
                    const QImage supplied = CopyWindowIcon(bitmap);
                    if(!supplied.isNull())
                    {
                        restore();
                        mWindow->setWindowIcon(QIcon(QPixmap::fromImage(supplied)));
                        return;
                    }
                }

                mWindow->setWindowIcon(mHome);
                restore();
                if(!mAsset.isEmpty()) BOSS_TRACE("[WindowIcon] PNG unavailable: %s", mAsset.constData());
            }

        private:
            // WM_GETICON은 Qt가 소유한 핸들을 돌려준다. 직접 해제하지 않는다.
            static QPair<HICON, HICON> nativeIcons(HWND hwnd)
            {
                if(!hwnd) return {};
                return {reinterpret_cast<HICON>(::SendMessageW(hwnd, WM_GETICON, ICON_SMALL, 0)),
                    reinterpret_cast<HICON>(::SendMessageW(hwnd, WM_GETICON, ICON_BIG, 0))};
            }

            void showIcon(const QImage& image)
            {
                const QByteArray key = QCoreApplication::applicationFilePath().toUtf8()
                    + '\0' + mSite + '\0' + mAsset;
                mId = "Boss2D.App." + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex());
                const quint64 revision = mRevision;
                mWindow->setWindowIcon(QIcon(QPixmap::fromImage(image)));
                if(revision != mRevision) return;
                // 앱 선택 시점에 기존 그룹에서 새 그룹으로 바로 전환한다.
                if(mWindow->isVisible()) publish(true);
                else restore();
            }

            void publish(bool visibleSwitch)
            {
                const HWND hwnd = reinterpret_cast<HWND>(mWindow->internalWinId());
                if(!hwnd || mId.isEmpty() || mSite != Asset::GetWebCachePrefix()) return;
                const quint64 revision = mRevision;
                const auto published = mPublished.object(mId);
                const bool first = !published || *published != mResource;
                if(visibleSwitch && first)
                {
                    // 최초 전환은 Qt가 설정한 두 아이콘을 즉시 통지한 후 ICO 경로와 그룹 ID를 등록한다.
                    const auto icons = nativeIcons(hwnd);
                    if(icons.first)
                        ::SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(icons.first));
                    if(revision != mRevision || hwnd != reinterpret_cast<HWND>(mWindow->internalWinId())) return;
                    if(icons.second)
                        ::SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icons.second));
                    if(revision != mRevision || hwnd != reinterpret_cast<HWND>(mWindow->internalWinId())) return;
                }
                const bool ready = apply();
                if(revision != mRevision || hwnd != reinterpret_cast<HWND>(mWindow->internalWinId())) return;
                if(!ready) mPublished.remove(mId);
                else if(first) mPublished.insert(mId, new QString(mResource));
            }

            bool eventFilter(QObject* watched, QEvent* event) override
            {
                // 단독 실행의 초기 설정은 HWND가 생기기 전에 들어올 수 있다.
                if(watched == mWindow && event->type() == QEvent::WinIdChange)
                {
                    mPublished.clear();
                    restore();
                    if(mWindow->isVisible()) publish(true);
                }
                // 단독 실행은 창이 보이기 전에 한 번만 등록한다.
                else if(watched == mWindow && event->type() == QEvent::Show && !event->spontaneous() && !mStore)
                    publish(false);
                else if(event->type() == QEvent::PlatformSurface &&
                    static_cast<QPlatformSurfaceEvent*>(event)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceAboutToBeDestroyed)
                    restore();
                return false;
            }

            bool matches(const PROPERTYKEY& key, const QString& expected) const
            {
                PROPVARIANT value = {};
                const auto status = mStore->GetValue(key, &value);
                const bool same = SUCCEEDED(status) && value.vt == VT_LPWSTR && value.pwszVal
                    && expected == QString::fromUtf16(reinterpret_cast<const char16_t*>(value.pwszVal));
                ::PropVariantClear(&value);
                return same;
            }

            bool apply()
            {
                if(mId.isEmpty()) {restore(); return false;}
                const HWND hwnd = reinterpret_cast<HWND>(mWindow->internalWinId());
                if(!hwnd) return false;
                if(!mStore)
                {
                    if(mWindow->windowHandle()) mWindow->windowHandle()->installEventFilter(this);
                    auto result = ::SHGetPropertyStoreForWindow(hwnd, IID_PPV_ARGS(&mStore));
                    if(SUCCEEDED(result)) result = mStore->GetValue(PKEY_AppUserModel_ID, &mOriginalId);
                    if(SUCCEEDED(result)) result = mStore->GetValue(PKEY_AppUserModel_RelaunchIconResource, &mOriginalResource);
                    if(FAILED(result))
                    {
                        BOSS_TRACE("[WindowIcon] Read taskbar properties failed: 0x%08lX", (unsigned long) result);
                        if(mStore) release();
                        return false;
                    }
                }

                const auto put = [this](const PROPERTYKEY& key, QString& text)
                {
                    PROPVARIANT value = {};
                    if(!text.isEmpty())
                    {
                        value.vt = VT_LPWSTR;
                        value.pwszVal = reinterpret_cast<LPWSTR>(text.data());
                    }
                    return mStore->SetValue(key, value);
                };
                // Explorer는 ID가 바뀌면 해당 그룹을 다시 결정하므로 아이콘을 먼저 지정한다.
                auto result = put(PKEY_AppUserModel_RelaunchIconResource, mResource);
                if(SUCCEEDED(result)) result = put(PKEY_AppUserModel_ID, mId);
                if(FAILED(result))
                {
                    BOSS_TRACE("[WindowIcon] Set taskbar properties failed: 0x%08lX", (unsigned long) result);
                    restore();
                    return false;
                }

                // 실제 HWND의 큰/작은 아이콘과 속성 저장소의 기록을 각각 확인한다.
                const auto icons = nativeIcons(hwnd);
                const bool ico = matches(PKEY_AppUserModel_RelaunchIconResource, mResource);
                const bool group = matches(PKEY_AppUserModel_ID, mId);
                BOSS_TRACE("[WindowIcon] Publish %s: small=%p big=%p ico=%d group=%d",
                    mAsset.constData(), (void*) icons.first, (void*) icons.second, int(ico), int(group));
                return icons.first && icons.second && ico && group;
            }

            void restore()
            {
                if(!mStore) return;
                mStore->SetValue(PKEY_AppUserModel_RelaunchIconResource, mOriginalResource);
                mStore->SetValue(PKEY_AppUserModel_ID, mOriginalId);
                release();
            }

            void release()
            {
                ::PropVariantClear(&mOriginalResource);
                ::PropVariantClear(&mOriginalId);
                mStore->Release();
                mStore = nullptr;
            }

            QWidget* const mWindow;
            const QIcon mHome;
            QByteArray mAsset, mSite;
            QCache<QString, QString> mPublished; // 현재 HWND에 등록을 마친 앱 그룹별 ICO 경로
            quint64 mRevision = 0;
            QString mId, mResource;
            IPropertyStore* mStore = nullptr;
            PROPVARIANT mOriginalId = {}, mOriginalResource = {};
        };

        static QPointer<WindowsTaskbarIcon> g_taskbarIcon;
        #endif

        // BOSS의 BGRA 비트맵은 행이 아래에서 위로 저장된다. 반전하면서 Qt 소유로 복사한다.
        static QImage CopyWindowIcon(id_bitmap_read bitmap)
        {
            if(!bitmap || Bmp::GetBitCount(bitmap) != 32) return {};
            const int w = Bmp::GetWidth(bitmap), h = Bmp::GetHeight(bitmap);
            if(w <= 0 || h <= 0 || w > 4096 || h > 4096) return {};
            const QImage source(Bmp::GetBits(bitmap), w, h, w * 4, QImage::Format_ARGB32);
            QImage image = source.mirrored(false, true);
            if(w > 512 || h > 512)
                image = image.scaled(512, 512, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            return image;
        }

        #if BOSS_WASM
        static void SetWebWindowIcon(chars title, chars iconasset, const QImage& supplied);
        #endif

        void Platform::SetWindowIdentity(chars title, chars iconasset)
        {
            SetWindowIdentity(title, iconasset, nullptr);
        }

        void Platform::SetWindowIdentity(chars title, chars iconasset, id_bitmap_read iconbitmap)
        {
            QWidget* window = g_window;
            if(!window || !title) return;
            const QString name = QString::fromUtf8(title);
            #if BOSS_WINDOWS
                if(iconasset)
                {
                    if(!g_taskbarIcon && *iconasset) g_taskbarIcon = new WindowsTaskbarIcon(window);
                    if(g_taskbarIcon) g_taskbarIcon->set(iconasset, iconbitmap);
                }
            #else
                const QImage supplied = (iconasset && *iconasset)? CopyWindowIcon(iconbitmap) : QImage();
            #endif
            // Windows에서는 이전 앱의 아이콘과 그룹을 정리한 뒤 새 제목을 표시한다.
            window->setWindowTitle(name);
            #if BOSS_WASM
                SetWebWindowIcon(title, iconasset, supplied);
            #elif !BOSS_WINDOWS
                const QImage image = supplied.isNull()? ReadWindowIcon(iconasset) : supplied;
                #if BOSS_ANDROID && QT_CONFIG(future)
                    SetTaskIdentity(window, name, iconasset? &image : nullptr);
                #endif
                if(!iconasset) return;

                // 상속받은 아이콘도 빈 QIcon으로 바꾸면 사라질 수 있어 처음 표시된 아이콘을 보관한다.
                const char* key = "_bossHomeWindowIcon";
                const QVariant home = window->property(key);
                if(image.isNull())
                {
                    if(!home.isValid()) return;
                    #if BOSS_MAC_OSX
                        QGuiApplication::setWindowIcon(window->property("_bossHomeDockIcon").value<QIcon>());
                        window->setProperty("_bossHomeDockIcon", QVariant());
                    #endif
                    window->setWindowIcon(home.value<QIcon>());
                    window->setProperty(key, QVariant());
                    return;
                }
                if(!home.isValid())
                {
                    window->setProperty(key, QVariant::fromValue(window->windowIcon()));
                    #if BOSS_MAC_OSX
                        window->setProperty("_bossHomeDockIcon", QVariant::fromValue(QGuiApplication::windowIcon()));
                    #endif
                }
                const QIcon icon(QPixmap::fromImage(image));
                #if BOSS_MAC_OSX
                    QGuiApplication::setWindowIcon(icon);
                #endif
                window->setWindowIcon(icon);
            #endif
        }

        h_view Platform::SetWindowView(chars viewclass)
        {
            auto NewViewManager = PlatformImpl::Core::g_Creator(viewclass);
            return g_window->View()->ChangeViewManager(NewViewManager);
        }

        void Platform::SetWindowPos(sint32 x, sint32 y)
        {
            const QRect LastGeometry = g_window->GetWindowRect();
            g_window->SetWindowRect(x, y, LastGeometry.width(), LastGeometry.height());
        }

        void Platform::SetWindowSize(sint32 width, sint32 height)
        {
            const QRect LastGeometry = g_window->GetWindowRect();
            g_window->SetWindowRect(LastGeometry.x(), LastGeometry.y(), width, height);
        }

        void Platform::SetWindowRect(sint32 x, sint32 y, sint32 width, sint32 height)
        {
            g_window->SetWindowRect(x, y, width, height);
        }

        rect128 Platform::GetWindowRect(bool normally)
        {
            const QRect LastGeometry = g_window->GetWindowRect();
            return {LastGeometry.x(), LastGeometry.y(),
                (LastGeometry.x() + LastGeometry.width()),
                (LastGeometry.y() + LastGeometry.height())};
        }

        void Platform::SetWindowVisible(bool visible)
        {
            if(!g_window->InitedPlatform())
                g_window->SetFirstVisible(visible);
            else if(visible)
                g_window->show();
            else g_window->hide();
        }

        void Platform::SetWindowRaise(bool noActivate)
        {
            #if BOSS_WINDOWS
                if(noActivate)
                    return PlatformImpl::Wrap::RaiseWindowNoActivate(GetWindowHandle());
            #else
                (void) noActivate;
            #endif
            g_window->SetGroupGeometry(false, false);
        }

        void Platform::SetWindowTopMost(bool enable)
        {
            g_window->setWindowFlag(Qt::WindowStaysOnTopHint, enable);
            g_window->show();
        }

        sint64 Platform::GetWindowHandle()
        {
            return (sint64) g_window->winId();
        }

        void Platform::SetWindowWebUrl(chars url)
        {
            g_window->SetWindowWebUrl(url);
        }

        void Platform::ReloadWindowWeb()
        {
            g_window->ReloadWindowWeb();
        }

        void Platform::SendWindowWebTouchEvent(TouchType type, sint32 x, sint32 y)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::SendWindowWebKeyEvent(sint32 code, chars text, bool pressed)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::SendWindowWebPythonStart(chars pid, chars filename, chars args)
        {
            g_window->SendWindowWebPythonStart(pid, filename, args);
        }

        void Platform::SendWindowWebPythonStop(chars pid)
        {
            g_window->SendWindowWebPythonStop(pid);
        }

        void Platform::SendWindowWebPythonStopAll()
        {
            g_window->SendWindowWebPythonStopAll();
        }

        void Platform::SendWindowWebPythonCall(chars pid, chars func, chars args)
        {
            g_window->SendWindowWebPythonCall(pid, func, args);
        }

        void Platform::CallWindowWebJSFunction(chars script, sint32 matchid)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::SetWindowFlash(bool once)
        {
            (void) once;
            #if BOSS_WINDOWS
                if(once)
                {
                    ::FlashWindow((HWND) g_window->winId(), TRUE);
                    return;
                }
                FLASHWINFO FlashInfo;
                FlashInfo.cbSize = sizeof(FlashInfo);
                FlashInfo.hwnd = (HWND) g_window->winId();
                FlashInfo.dwFlags = FLASHW_TRAY | FLASHW_TIMERNOFG;
                FlashInfo.uCount = 20;
                FlashInfo.dwTimeout = 400;
                FlashWindowEx(&FlashInfo);
            #endif
        }

        bool Platform::SetWindowMask(id_image_read image)
        {
            bool IsFramelessStyle = !!(g_window->windowFlags() & Qt::FramelessWindowHint);
            BOSS_ASSERT("SetWindowMask는 Frameless스타일에서만 동작합니다", IsFramelessStyle);
            if(IsFramelessStyle)
            {
                if(image) // 윈도우가 보여지기 전에 setMask를 호출하면 그 이후에 계속 프레임이
                    g_window->setMask(((QPixmap*) image)->mask()); // 현저히 떨어지는(33f/s → 10f/s) 이유를 알아낼 것
                else g_window->clearMask();
            }
            return IsFramelessStyle;
        }

        void Platform::SetWindowOpacity(float value)
        {
            g_window->setWindowOpacity(value);
        }

        sint32 Platform::AddProcedure(ProcedureEvent event, ProcedureCB cb, payload data)
        {
            switch(event)
            {
            case PE_1SEC: return PlatformImpl::Wrap::AddProcedure(cb, data, 1000);
            case PE_100MSEC: return PlatformImpl::Wrap::AddProcedure(cb, data, 100);
            case PE_FRAME: return PlatformImpl::Wrap::AddProcedure(cb, data, 1000 / USER_FRAMECOUNT);
            }
            BOSS_ASSERT("알 수 없는 ProcedureEvent입니다", false);
            return -1;
        }

        void Platform::SubProcedure(sint32 id)
        {
            PlatformImpl::Wrap::SubProcedure(id);
        }

        void Platform::SetUserEventListener(chars event, UserEventCB cb, payload data)
        {
            PlatformImpl::Wrap::SetUserEventListener(event, cb, data);
        }

        void Platform::ClearUserEventListener(chars event)
        {
            PlatformImpl::Wrap::ClearUserEventListener(event);
        }

        void Platform::SendUserEvent(chars event, chars args)
        {
            PlatformImpl::Wrap::SendUserEvent(event, args);
        }

        void Platform::SetStatusText(chars text, UIStack stack)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        h_icon Platform::CreateIcon(chars filepath)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return h_icon::null();
        }

        h_action Platform::CreateAction(chars name, chars tip, h_view view, h_icon icon)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return h_action::null();
        }

        h_policy Platform::CreatePolicy(sint32 minwidth, sint32 minheight, sint32 maxwidth, sint32 maxheight)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return h_policy::null();
        }

        h_view Platform::CreateView(chars name, sint32 width, sint32 height, h_policy policy, chars viewclass, bool gl)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return h_view::null();
        }

        void* Platform::SetNextViewClass(h_view view, chars viewclass)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        bool Platform::SetNextViewManager(h_view view, View* viewmanager)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        h_dock Platform::CreateDock(h_view view, UIDirection direction, UIDirection directionbase)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return h_dock::null();
        }

        void Platform::AddAction(chars group, h_action action, UIRole role)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::AddSeparator(chars group, UIRole role)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::AddToggle(chars group, h_dock dock, UIRole role)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        h_window Platform::OpenChildWindow(h_view view, h_icon icon)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return h_window::null();
        }

        h_window Platform::OpenPopupWindow(h_view view, h_icon icon)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return h_window::null();
        }

        h_window Platform::OpenTrayWindow(h_view view, h_icon icon)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return h_window::null();
        }

        void Platform::CloseWindow(h_window window)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        id_cloned_share Platform::SendNotify(h_view view, chars topic, id_share in, bool needout)
        {
            id_cloned_share Result = nullptr;
            ((View*) view.get())->SendNotify(NT_Normal, topic, in, (needout)? &Result : nullptr, false);
            return Result;
        }

        void Platform::SendDirectNotify(h_view view, chars topic, id_share in)
        {
            ((View*) view.get())->SendNotify(NT_Normal, topic, in, nullptr, true);
        }

        void Platform::BroadcastNotify(chars topic, id_share in, NotifyType type, chars viewclass, bool directly)
        {
            if(auto Views = View::SearchBegin(viewclass))
            {
                struct Payload
                {
                    chars topic;
                    id_share in;
                    NotifyType type;
                    bool directly;
                } Param = {topic, in, type, directly};

                Views->AccessByCallback([](const MapPath*, h_view* view, payload param)->void
                {
                    if(g_window)
                    {
                        const Payload* Param = (const Payload*) param;
                        ((View*) view->get())->SendNotify(Param->type, Param->topic, Param->in, nullptr, Param->directly);
                    }
                }, &Param);
                View::SearchEnd();
            }
        }

        void Platform::SendKeyEvent(h_view view, sint32 code, chars text, bool pressed)
        {
            BOSS_TRACE("SendKeyEvent(%d, %s)", code, (pressed)? "pressed" : "released");
            ((View*) view.get())->OnKey(code, text, pressed);
        }

        void Platform::PassAllViews(PassCB cb, payload data)
        {
            BOSS_ASSERT("콜백함수가 nullptr입니다", cb);
            if(auto Views = View::SearchBegin(nullptr))
            {
                struct Payload {PassCB cb; payload data; bool canceled;} Param = {cb, data, false};
                Views->AccessByCallback([](const MapPath*, h_view* view, payload param)->void
                {
                    Payload* Param = (Payload*) param;
                    if(Param->canceled) return;
                    Param->canceled = Param->cb(view->get(), Param->data);
                }, &Param);
                View::SearchEnd();
            }
        }

        void Platform::UpdateAllViews()
        {
            if(auto Views = View::SearchBegin(nullptr))
            {
                Views->AccessByCallback([](const MapPath*, h_view* view, payload param)->void
                {
                    ((View*) view->get())->DirtyAllSurfaces();
                    g_window->View()->UpdateFrame();
                }, nullptr);
                View::SearchEnd();
            }
        }

        ////////////////////////////////////////////////////////////////////////////////
        // POPUP
        ////////////////////////////////////////////////////////////////////////////////
        bool Platform::Popup::TextDialog(String& text, chars title, chars topic, bool ispassword)
        {
            bool IsOk = false;
            QString NewText = QInputDialog::getText(g_window,
                QString::fromUtf8(title, -1),
                QString::fromUtf8(topic, -1),
                (ispassword)? QLineEdit::Password : QLineEdit::Normal,
                QString::fromUtf8(text, -1), &IsOk);
            if(IsOk) text = NewText.toUtf8().constData();
            return IsOk;
        }

        bool Platform::Popup::ColorDialog(uint08& r, uint08& g, uint08& b, uint08& a, chars title)
        {
            QColor NewColor = QColorDialog::getColor(QColor(r, g, b, a), g_window,
                QString::fromUtf8(title, -1), QColorDialog::ShowAlphaChannel);
            const bool IsOk = NewColor.isValid();
            if(IsOk)
            {
                r = NewColor.red();
                g = NewColor.green();
                b = NewColor.blue();
                a = NewColor.alpha();
            }
            return IsOk;
        }

        bool Platform::Popup::FileDialog(DialogShellType type, String& path, String* shortpath, chars title, wchars filters, sint32* filterresult)
        {
            return PlatformImpl::Wrap::Popup_FileDialog(type, path, shortpath, title, filters, filterresult);
        }

        void Platform::Popup::FileContentDialog(wchars filters)
        {
            #if BOSS_WASM // getOpenFileContent의 호출은 일단 Windows에서 크래시발생하여 WASM에서만 사용키로 함
                const QString NameFilters = QString::fromUtf16((const char16_t*) filters);
                QFileDialog::getOpenFileContent(NameFilters,
                    [](const QString& filename, const QByteArray& filebuffer)->void
                    {
                        uint08s NewContent;
                        Memory::Copy(NewContent.AtDumpingAdded(filebuffer.size()),
                            filebuffer.constData(), filebuffer.size());
                        // 결과전달
                        Platform::BroadcastNotify(filename.toUtf8().constData(), NewContent, NT_FileContent);
                    });
            #else
                String Path;
                String ShortPath;
                if(Platform::Popup::FileDialog(DST_FileOpen, Path, &ShortPath, "Open", filters))
                {
                    if(auto CurFile = Platform::File::OpenForRead(Path))
                    {
                        auto FileSize = Platform::File::Size(CurFile);
                        uint08s NewContent;
                        Platform::File::Read(CurFile, NewContent.AtDumpingAdded(FileSize), FileSize);
                        Platform::File::Close(CurFile);
                        // 결과전달
                        Platform::BroadcastNotify(ShortPath, NewContent, NT_FileContent);
                    }
                }
            #endif
        }

        sint32 Platform::Popup::MessageDialog(chars title, chars text, DialogButtonType type)
        {
            return PlatformImpl::Wrap::Popup_MessageDialog(title, text, type);
        }

        bool Platform::Popup::OpenLocalDocument(chars path)
        {
            return PlatformImpl::Wrap::Popup_OpenLocalDocument(path);
        }

        void Platform::Popup::OpenProgramDialog(chars exepath, chars args, bool admin, bool hide, chars dirpath, ublock* getpid)
        {
            PlatformImpl::Wrap::Popup_ProgramDialog(exepath, args, admin, hide, dirpath, getpid);
        }

        void Platform::Popup::CloseProgramDialog(ublock pid)
        {
            PlatformImpl::Wrap::Popup_KillProgramDialog(pid);
        }

        sint64 Platform::Popup::FindWindowHandle(chars titlename)
        {
            return PlatformImpl::Wrap::Popup_FindWindowHandle(titlename);
        }

        bool Platform::Popup::MoveWindow(sint64 hwnd, sint32 left, sint32 top, sint32 right, sint32 bottom, bool repaint)
        {
            return PlatformImpl::Wrap::Popup_MoveWindow(hwnd, left, top, right, bottom, repaint);
        }

        bool Platform::Popup::MoveWindowGroup(sint64s windowparams)
        {
            return PlatformImpl::Wrap::Popup_MoveWindowGroup(windowparams);
        }

        bool Platform::Popup::MoveWindowGroupCaptured(sint64s windowparams, bool release)
        {
            return PlatformImpl::Wrap::Popup_MoveWindowGroupCaptured(windowparams, release);
        }

        static QString g_tracker_fontfamily;
        static sint32 g_tracker_fontsize = 0;
        void Platform::Popup::SetTrackerFont(chars family, sint32 pointsize)
        {
            g_tracker_fontfamily = QString::fromUtf8(family);
            g_tracker_fontsize = (sint32) Math::Round(pointsize * Platform::Utility::GetReversedGuiRatio());
        }

        bool Platform::Popup::OpenEditTracker(String& text, UIEditType type, sint32 l, sint32 t, sint32 r, sint32 b, bool* enter)
        {
            if(r <= l || b <= t) return false;

            EditTracker* NewTracker = new EditTracker(type, QString::fromUtf8(text, -1), g_window->View());
            if(0 < g_tracker_fontsize)
                NewTracker->setFont(QFont(g_tracker_fontfamily, g_tracker_fontsize));
            switch(NewTracker->Popup(l, t, r - l, b - t))
            {
            case EditTracker::TCT_Enter:
                if(enter) *enter = true;
                break;
            case EditTracker::TCT_Escape:
            case EditTracker::TCT_ForcedExit:
                delete NewTracker;
                return false;
            case EditTracker::TCT_FocusOut:
                break;
            }

            text = NewTracker->text().toUtf8().constData();
            delete NewTracker;
            return true;
        }

        sint32 Platform::Popup::OpenListTracker(Strings textes, sint32 l, sint32 t, sint32 r, sint32 b)
        {
            if(r <= l || b <= t) return -1;

            ListTracker* NewTracker = new ListTracker(textes, g_window->View());
            if(0 < g_tracker_fontsize)
                NewTracker->setFont(QFont(g_tracker_fontfamily, g_tracker_fontsize));
            const sint32 Result = NewTracker->Popup(l, t, r - l, b - t);
            delete NewTracker;
            return Result;
        }

        void Platform::Popup::CloseAllTracker()
        {
            Tracker::CloseAll(g_window->View());
        }

        bool Platform::Popup::HasOpenedTracker()
        {
            return Tracker::HasAnyone(g_window->View());
        }

        void Platform::Popup::ShowToolTip(String text)
        {
            QToolTip::showText(QCursor::pos(), QString::fromUtf8(text, -1));
        }

        void Platform::Popup::HideToolTip()
        {
            QToolTip::hideText();
        }

        static QSplashScreen* g_splash = nullptr;
        void Platform::Popup::ShowSplash(chars filepath)
        {
            HideSplash();
            g_splash = new QSplashScreen(QPixmap(filepath));
            g_splash->show();
        }

        void Platform::Popup::HideSplash()
        {
            delete g_splash;
            g_splash = nullptr;
        }

        ////////////////////////////////////////////////////////////////////////////////
        // UTILITY
        ////////////////////////////////////////////////////////////////////////////////
        static QRandomGenerator* g_RandomGenerator = nullptr;
        uint32 Platform::Utility::Random(bool forcereset)
        {
            if(!g_RandomGenerator || forcereset)
            {
                delete g_RandomGenerator;
                g_RandomGenerator = new QRandomGenerator((uint32) (CurrentTimeMsec() & 0xFFFFFFFF));
            }
            return g_RandomGenerator->generate();
        }

        void Platform::Utility::Sleep(sint32 ms, bool process_input, bool process_socket, bool block_event)
        {
            QTime StartTime = QTime::currentTime();
            if(process_input || process_socket)
            {
                QEventLoop EventLoop(QThread::currentThread());
                sint32 Flag = QEventLoop::AllEvents;
                if(!process_input) Flag |= QEventLoop::ExcludeUserInputEvents;
                if(!process_socket) Flag |= QEventLoop::ExcludeSocketNotifiers;
                EventLoop.processEvents((QEventLoop::ProcessEventsFlag) Flag, ms);
            }
            sint32 SleepTime = ms - StartTime.msecsTo(QTime::currentTime());
            if(0 < SleepTime) QThread::msleep(SleepTime);
        }

        void Platform::Utility::SetMinimize()
        {
            g_window->showMinimized();
        }

        void Platform::Utility::SetFullScreen(bool available_only, sint32 addheight)
        {
            g_window->showFullScreen();
        }

        bool Platform::Utility::IsFullScreen()
        {
            return ((g_window->windowState() & Qt::WindowFullScreen) != 0);
        }

        void Platform::Utility::SetNormalWindow()
        {
            g_window->showNormal();
        }

        void Platform::Utility::ExitProgram()
        {
            QApplication::quit();
        }

        String Platform::Utility::GetProgramPath(bool dironly)
        {
            String& FilePath = *BOSS_STORAGE_SYS(String);
            String& DirPath = *BOSS_STORAGE_SYS(String);
            if(dironly)
            {
                if(0 < DirPath.Length())
                    return DirPath;
            }
            else if(0 < FilePath.Length())
                return FilePath;

            FilePath = QCoreApplication::applicationFilePath().toUtf8().constData();
            FilePath = boss_normalpath(FilePath, nullptr);
            #if !BOSS_WINDOWS
                FilePath = "Q:/" + FilePath;
            #endif

            for(sint32 i = FilePath.Length() - 1; 0 <= i; --i)
            {
                if(FilePath[i] == '/')
                {
                    DirPath = FilePath.Left(i + 1); // '/'기호 포함
                    break;
                }
            }

            if(dironly)
                return DirPath;
            return FilePath;
        }

        chars Platform::Utility::GetArgument(sint32 i, sint32* getcount)
        {
            if(getcount) *getcount = g_argc;
            if(i < g_argc)
                return g_argv[i];
            return "";
        }

        String Platform::Utility::GetLaunchParameter(chars name)
        {
            if(!name || !*name) return String();
            #if BOSS_WASM
                const int size = MAIN_THREAD_EM_ASM_INT({
                    if(typeof window === 'undefined') return 0;
                    const value = new URLSearchParams(window.location.search).get(UTF8ToString($0));
                    return value ? lengthBytesUTF8(value) + 1 : 0;
                }, name);
                if(size <= 1) return String();
                QByteArray value(size, '\0');
                MAIN_THREAD_EM_ASM({
                    const result = new URLSearchParams(window.location.search).get(UTF8ToString($0));
                    stringToUTF8(result || '', $1, $2);
                }, name, value.data(), size);
                return String(value.constData());
            #else
                const QStringList args = QCoreApplication::arguments();
                const auto index = args.indexOf("-" + QString::fromUtf8(name), 1);
                if(index < 0 || index + 1 >= args.size()) return String();
                return String(args.at(index + 1).toUtf8().constData());
            #endif
        }

        bool Platform::Utility::TakeAndroidLaunch(String& appid, String& siteurl)
        {
            #if BOSS_ANDROID
                using Android = QNativeInterface::QAndroidApplication;
                if(!Android::isActivityContext()) return false;
                const QJniObject Activity = Android::context();
                if(!Activity.isValid()) return false;
                // Activity 클래스명이나 앱별 URL 규칙은 플랫폼에 고정하지 않는다.
                const auto Request = QJniObject::callStaticObjectMethod(
                    Activity.objectClass(), "takeLaunch", "()Ljava/lang/String;");
                if(!Request.isValid()) return false;
                const QString Value = Request.toString();
                const auto Separator = Value.indexOf('\n');
                if(Separator < 0 || Separator + 1 >= Value.size() || Value.lastIndexOf('\n') != Separator)
                    return false;
                appid = Value.left(Separator).toUtf8().constData();
                siteurl = Value.mid(Separator + 1).toUtf8().constData();
                return true;
            #else
                return false;
            #endif
        }

        void Platform::Utility::PrepareShortcutIcon(chars iconasset)
        {
            #if BOSS_WINDOWS
                ShortcutIcon(iconasset, true);
            #endif
        }

        bool Platform::Utility::CreateDesktopShortcut(chars title, chars key, chars value, chars iconasset, chars extrakey, chars extravalue)
        {
            #if BOSS_WINDOWS
                const auto icon = ShortcutIcon(iconasset);
                if(!icon) return false;
                const QByteArray path = icon->path.toUtf8();
                return PlatformImpl::Wrap::Utility_CreateDesktopShortcut(title, key, value, path.constData(), extrakey, extravalue);
            #else
                return false;
            #endif
        }

        void Platform::Utility::SetWebAppIdentity(chars title, chars iconasset)
        {
            #if BOSS_WASM
                SetWebWindowIcon(title, iconasset, QImage());
            #endif
        }

        #if BOSS_WASM
        static void SetWebWindowIcon(chars title, chars iconasset, const QImage& supplied)
        {
                if(!title) return;
                QByteArray data;
                if(supplied.isNull()) data = ReadShortcutPng(iconasset, 512);
                else
                {
                    QBuffer buffer(&data);
                    if(!buffer.open(QIODevice::WriteOnly) || !supplied.save(&buffer, "PNG")) data.clear();
                }
                const QByteArray png = data.toBase64();
                MAIN_THREAD_EM_ASM({
                    if(typeof document === "undefined") return;
                    document.title = UTF8ToString($0);
                    if(!$2 || !document.head) return;
                    const data = UTF8ToString($1);
                    const head = document.head;
                    // 홈으로 돌아갈 때 원래의 링크와 아이콘별 속성을 복원한다.
                    let state = Module["bossWindowIcons"];
                    if(!data) {
                        if(state) {
                            for(const link of state.active) link.remove();
                            for(const entry of state.saved) entry.marker.replaceWith(entry.link);
                            delete Module["bossWindowIcons"];
                        }
                        return;
                    }
                    if(!state) {
                        state = Module["bossWindowIcons"] = {};
                        state.saved = [];
                        state.active = [];
                        for(const link of head.querySelectorAll('link[rel~="icon" i],link[rel~="apple-touch-icon" i]')) {
                            const marker = document.createComment("boss-icon");
                            link.replaceWith(marker);
                            state.saved.push({marker:marker,link:link});
                        }
                        for(const rel of ["icon", "apple-touch-icon"]) {
                            const link = document.createElement("link");
                            link.rel = rel;
                            link.type = "image/png";
                            state.active.push(link);
                        }
                    }
                    for(const link of state.active) {
                        link.href = "data:image/png;base64," + data;
                        if(!link.parentNode) head.appendChild(link);
                    }
                }, title, png.constData(), int(iconasset != nullptr));
        }
        #endif

        String Platform::Utility::GetThisWebPageUrl()
        {
            return PlatformImpl::Wrap::Utility_GetThisWebPageUrl();
        }

        bool Platform::Utility::OpenWebPageWithQuery(chars url, chars target)
        {
            #if !BOSS_WASM && !BOSS_WINDOWS
                if(!url || !*url) return false;
                const QUrl address(QString::fromUtf8(url), QUrl::TolerantMode);
                return address.isValid() && !address.isRelative() && QDesktopServices::openUrl(address);
            #else
                return PlatformImpl::Wrap::Utility_OpenWebPage(url, target);
            #endif
        }

        bool Platform::Utility::ShowWebShortcutDialog(chars key, chars value, chars title, chars help, chars openlabel, chars closelabel, chars extrakey, chars extravalue)
        {
            #if BOSS_WASM
                if(!key || !*key || !value || !title || !help || !openlabel || !closelabel) return false;
                const bool extra = extrakey && *extrakey;
                if(extra? (!extravalue || !std::strcmp(key, extrakey)) : extravalue != nullptr) return false;
                return MAIN_THREAD_EM_ASM_INT({
                    if(typeof document === 'undefined' || !document.body) return 0;
                    const target = new URL(window.location.href);
                    const id = UTF8ToString($0);
                    target.searchParams.set(UTF8ToString($4), id);
                    if($6) target.searchParams.set(UTF8ToString($6), UTF8ToString($7));
                    // Use a real link so the new tab opens directly from a user gesture.
                    const oldDialog = document.getElementById('boss-platform-shortcut-dialog');
                    if(oldDialog) oldDialog.remove();
                    const dialog = document.createElement('dialog');
                    dialog.id = 'boss-platform-shortcut-dialog';
                    dialog.setAttribute('aria-label', UTF8ToString($5));
                    dialog.style.cssText = 'max-width:min(28rem,85vw);box-sizing:border-box;border:1px solid #94a7b6;border-radius:12px;padding:20px;font:16px/1.5 system-ui;color:#163a53;background:white';
                    const help = document.createElement('p');
                    help.textContent = UTF8ToString($1);
                    help.style.cssText = 'margin:0 0 16px;white-space:pre-line';
                    const link = document.createElement('a');
                    link.href = target.href;
                    link.target = '_blank';
                    link.rel = 'noopener';
                    link.textContent = UTF8ToString($2) + ' (' + UTF8ToString($5) + ')';
                    const close = document.createElement('button');
                    close.type = 'button';
                    close.textContent = UTF8ToString($3);
                    close.style.marginInlineStart = '16px';
                    close.onclick = function() { dialog.close(); };
                    dialog.addEventListener('close', function() { dialog.remove(); });
                    dialog.append(help, link, close);
                    document.body.appendChild(dialog);
                    try {
                        dialog.showModal();
                        return 1;
                    } catch(e) {
                        dialog.remove();
                        return 0;
                    }
                }, value, help, openlabel, closelabel, key, title, extra? extrakey : nullptr, extravalue) != 0;
            #else
                return false;
            #endif
        }

        bool Platform::Utility::TestUrlSchema(chars schema, chars comparepath)
        {
            #if BOSS_WINDOWS
                QUrl Scheme;
                Scheme.setScheme(QString::fromUtf8(schema));
                if(Scheme.scheme().isEmpty()) return false;

                // 조회는 사용자별 등록과 시스템 등록을 합친 경로에서 한다.
                QSettings Settings("HKEY_CLASSES_ROOT", QSettings::NativeFormat);
                QString Command = Settings.value(Scheme.scheme() + "/shell/open/command/Default").toString();
                if(Command.startsWith('"')) Command.remove(0, 1);
                const QString ComparePath = QDir::toNativeSeparators(QString::fromUtf8(comparepath));
                return !Command.isEmpty() && Command.startsWith(ComparePath, Qt::CaseInsensitive);
            #else
                return false;
            #endif
        }

        bool Platform::Utility::BindUrlSchema(chars schema, chars exepath, bool forcewrite)
        {
            #if BOSS_WINDOWS
                if(!exepath || !*exepath) return TestUrlSchema(schema, "");
                const QString Name = QString::fromUtf8(schema);
                QUrl Scheme;
                Scheme.setScheme(Name);
                if(Scheme.scheme().isEmpty()) return false;
                const QString Path = QDir::toNativeSeparators(QString::fromUtf8(exepath));
                if(Path.contains('"') || Path.contains('\r') || Path.contains('\n')) return false;

                // 현재 사용자에게만 등록한다. 실행파일이 이동했거나 명령행 형식이 바뀐 경우에도 갱신한다.
                QSettings Settings("HKEY_CURRENT_USER\\Software\\Classes\\" + Name, QSettings::NativeFormat);
                const QString Title = "URL:" + Name;
                const QString Icon = "\"" + Path + "\",0";
                const QString Command = "\"" + Path + "\" {urlschema:" + Name + "} \"%1\"";
                const auto IsRegistered = [&]()->bool
                {
                    return Settings.value("Default").toString() == Title
                        && Settings.contains("URL Protocol")
                        && Settings.value("DefaultIcon/Default").toString() == Icon
                        && Settings.value("shell/Default").toString() == "open"
                        && Settings.value("shell/open/command/Default").toString() == Command;
                };
                if(!forcewrite && IsRegistered()) return true;
                if(!Settings.isWritable()) return false;

                Settings.setValue("Default", Title);
                Settings.setValue("DefaultIcon/Default", Icon);
                Settings.setValue("shell/Default", "open");
                Settings.setValue("shell/open/command/Default", Command);
                Settings.setValue("URL Protocol", "");
                Settings.sync();
                if(Settings.status() != QSettings::NoError || !IsRegistered()) return false;
                ::SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
                return true;
            #else
                return false;
            #endif
        }

        bool Platform::Utility::BindExtProgram(chars extname, chars programid, chars exepath)
        {
            QSettings Settings1((chars) String::Format("HKEY_CLASSES_ROOT\\%s", extname), QSettings::NativeFormat);
            QSettings Settings2((chars) String::Format("HKEY_CLASSES_ROOT\\%s", programid), QSettings::NativeFormat);
            String ExePath = exepath;
            ExePath.Replace('/', '\\');

            // 관리자권한이 없으면 실패
            if(!Settings1.isWritable() || !Settings2.isWritable())
                return false;

            if(0 < ExePath.Length())
            {
                Settings1.setValue("Default", programid);
                Settings2.setValue("Default", (chars) String::Format("%s(%s)", programid, extname));
                Settings2.beginGroup("shell");
                    Settings2.beginGroup("open");
                        Settings2.beginGroup("command");
                            Settings2.setValue("Default", (chars) ("\"" + ExePath + "\" \"%1\""));
                        Settings2.endGroup();
                    Settings2.endGroup();
                Settings2.endGroup();
            }
            return true;
        }

        chars Platform::Utility::GetArgumentForUrlSchema(chars schema)
        {
            if(!schema || !*schema || g_argc != 3 || !g_argv || !g_argv[1] || !g_argv[2]) return "";
            const String SchemaToken = String::Format("{urlschema:%s}", schema);
            if(String::Compare(g_argv[1], SchemaToken)) return "";
            const sint32 Length = boss_strlen(schema);
            if(boss_strlen(g_argv[2]) <= Length || g_argv[2][Length] != ':'
                || String::CompareNoCase(g_argv[2], schema, Length)) return "";

            // 기존 schema:// 형식과 schema: 형식을 모두 지원한다.
            chars Value = g_argv[2] + Length + 1;
            return (Value[0] == '/' && Value[1] == '/')? Value + 2 : Value;
        }

        #if BOSS_WINDOWS
        // Chromium은 최초 접근 시 접근성 트리를 비동기로 구성하기도 한다.
        // 변경 통지만 받아 같은 MTA 작업에서 다시 검색한다. 콜백에서는 화면을 조작하지 않는다.
        class WebAckTreeChange final : public IUIAutomationStructureChangedEventHandler
        {
        public:
            HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override
            {
                if(!out) return E_POINTER;
                *out = nullptr;
                if(iid != __uuidof(IUnknown) && iid != __uuidof(IUIAutomationStructureChangedEventHandler))
                    return E_NOINTERFACE;
                *out = static_cast<IUIAutomationStructureChangedEventHandler*>(this);
                AddRef();
                return S_OK;
            }
            ULONG STDMETHODCALLTYPE AddRef() override {return ::InterlockedIncrement(&mRefs);}
            ULONG STDMETHODCALLTYPE Release() override
            {
                const ULONG count = ::InterlockedDecrement(&mRefs);
                if(!count) delete this;
                return count;
            }
            HRESULT STDMETHODCALLTYPE HandleStructureChangedEvent(IUIAutomationElement*, StructureChangeType, SAFEARRAY*) override
            {
                if(!mChanged.available()) mChanged.release();
                return S_OK;
            }
            QSemaphore mChanged;

        private:
            LONG mRefs {1};
        };

        // 입력란에서 가장 가까운 웹 문서의 실제 URL을 확인한다. 주소창, 창 제목, 다른 입력값은 읽지 않는다.
        static bool IsWebAckDocument(IUIAutomationTreeWalker* documents, IUIAutomationElement* field, const QString& url)
        {
            using Microsoft::WRL::ComPtr;
            ComPtr<IUIAutomationElement> document, outer;
            if(FAILED(documents->NormalizeElement(field, &document)) || !document) return false;
            CONTROLTYPEID type = 0;
            if(FAILED(document->get_CurrentControlType(&type)) || type != UIA_DocumentControlTypeId) return false;
            if(FAILED(documents->GetParentElement(document.Get(), &outer))) return false;
            if(outer && (FAILED(outer->get_CurrentControlType(&type)) || type == UIA_DocumentControlTypeId)) return false;
            ComPtr<IUIAutomationValuePattern> location;
            if(FAILED(document->GetCurrentPatternAs(UIA_ValuePatternId, IID_PPV_ARGS(location.GetAddressOf()))) || !location)
                return false;
            BSTR address = nullptr;
            const HRESULT result = location->get_CurrentValue(&address);
            const bool match = SUCCEEDED(result) && address && url == QString::fromWCharArray(address, ::SysStringLen(address));
            ::SysFreeString(address);
            return match;
        }

        static void SendWindowsWebAck(const QString& url, const QString& id, const QString& value)
        {
            using Microsoft::WRL::ComPtr;
            if(FAILED(::CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return;
            const auto cleanup = qScopeGuard([](){::CoUninitialize();});
            ComPtr<IUIAutomation> automation;
            if(FAILED(::CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER,
                IID_PPV_ARGS(automation.GetAddressOf())))) return;

            ComPtr<IUIAutomationCondition> byId, byDocument;
            VARIANT condition = {};
            condition.vt = VT_BSTR;
            condition.bstrVal = ::SysAllocString(reinterpret_cast<LPCWSTR>(id.utf16()));
            if(!condition.bstrVal) return;
            const HRESULT found = automation->CreatePropertyCondition(UIA_AutomationIdPropertyId, condition, &byId);
            ::VariantClear(&condition);
            if(FAILED(found)) return;
            condition.vt = VT_I4;
            condition.lVal = UIA_DocumentControlTypeId;
            if(FAILED(automation->CreatePropertyCondition(UIA_ControlTypePropertyId, condition, &byDocument))) return;
            ComPtr<IUIAutomationTreeWalker> documents;
            if(FAILED(automation->CreateTreeWalker(byDocument.Get(), &documents))) return;

            // 웹 브라우저 최상위 창만 대상으로 하며 포커스나 마우스 위치를 바꾸지 않는다.
            ComPtr<WebAckTreeChange> changes;
            changes.Attach(new WebAckTreeChange());
            QList<ComPtr<IUIAutomationElement>> windows, subscribed;
            const auto unsubscribe = qScopeGuard([&]()
            {
                for(const auto& window : subscribed)
                    automation->RemoveStructureChangedEventHandler(window.Get(), changes.Get());
            });
            for(const auto classname : {L"Chrome_WidgetWin_1", L"MozillaWindowClass"})
            {
                HWND hwnd = nullptr;
                while((hwnd = ::FindWindowExW(nullptr, hwnd, classname, nullptr)) != nullptr)
                {
                    if(!::IsWindowVisible(hwnd)) continue;
                    ComPtr<IUIAutomationElement> window;
                    if(FAILED(automation->ElementFromHandle(hwnd, &window)) || !window) continue;
                    windows.append(window);
                    if(SUCCEEDED(automation->AddStructureChangedEventHandler(window.Get(), TreeScope_Subtree,
                        nullptr, changes.Get()))) subscribed.append(window);
                }
            }

            // 기한은 이벤트 구독 회수용이다. 성공 판단이나 통지 시점을 정하는 데 쓰지 않는다.
            const QDeadlineTimer deadline(3000);
            do
            {
                ComPtr<IUIAutomationElement> target;
                for(const auto& window : windows)
                {
                    ComPtr<IUIAutomationElementArray> matches;
                    if(FAILED(window->FindAll(TreeScope_Descendants, byId.Get(), &matches)) || !matches) continue;
                    int count = 0;
                    if(FAILED(matches->get_Length(&count)) || !count) continue;
                    if(count != 1 || target || FAILED(matches->GetElement(0, &target)) || !target) return;
                }
                if(target)
                {
                    CONTROLTYPEID type = 0;
                    BOOL enabled = FALSE, password = TRUE, readonly = TRUE;
                    if(FAILED(target->get_CurrentControlType(&type)) || type != UIA_EditControlTypeId
                        || FAILED(target->get_CurrentIsEnabled(&enabled)) || !enabled
                        || FAILED(target->get_CurrentIsPassword(&password)) || password) return;
                    ComPtr<IUIAutomationValuePattern> edit;
                    if(FAILED(target->GetCurrentPatternAs(UIA_ValuePatternId, IID_PPV_ARGS(edit.GetAddressOf())))
                        || !edit || FAILED(edit->get_CurrentIsReadOnly(&readonly)) || readonly) return;
                    if(IsWebAckDocument(documents.Get(), target.Get(), url))
                    if(BSTR proof = ::SysAllocString(reinterpret_cast<LPCWSTR>(value.utf16())))
                    {
                        edit->SetValue(proof);
                        ::SysFreeString(proof);
                    }
                    return;
                }
            }
            while(!subscribed.isEmpty() && !deadline.hasExpired()
                && changes->mChanged.tryAcquire(1, int(deadline.remainingTime())));
        }
        #endif

        void Platform::Utility::SendWebLaunchAck(chars pageurl, chars elementid, chars value)
        {
            #if BOSS_WINDOWS
                const QString page = QString::fromUtf8(pageurl);
                const QString id = QString::fromUtf8(elementid);
                const QString proof = QString::fromUtf8(value);
                const QUrl url(page, QUrl::StrictMode);
                if(!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty()
                    || (url.scheme() != "https" && url.scheme() != "http")) return;
                if(!QRegularExpression(R"(\A[a-z][a-z0-9_]{0,31}_ack_[0-9a-f]{32}\z)").match(id).hasMatch()
                    || !QRegularExpression(R"(\A[0-9a-f]{32}\z)").match(proof).hasMatch() || id.endsWith(proof)) return;
                QThreadPool::globalInstance()->start([page, id, proof](){SendWindowsWebAck(page, id, proof);});
            #else
                (void) pageurl;
                (void) elementid;
                (void) value;
            #endif
        }

        sint32 Platform::Utility::GetScreenID(const point64& pos)
        {
            QPoint GeometryPoint(pos.x, pos.y);
            sint32 Index = 0;
            auto AllScreens = QGuiApplication::screens();
            for(auto Screen : AllScreens)
            {
                if(Screen->geometry().contains(GeometryPoint))
                    return Index;
                Index++;
            }
            return -1;
        }

        sint32 Platform::Utility::GetScreenCount()
        {
            return QGuiApplication::screens().count();
        }

        void Platform::Utility::GetScreenRect(rect128& rect, sint32 screenid, bool available_only)
        {
            const sint32 NumScreens = GetScreenCount();
            if(NumScreens == 0)
                rect.l = rect.t = rect.r = rect.b = 0;
            else if(screenid < NumScreens)
            {
                if(screenid == -1)
                {
                    rect128 TotalRect = {100000, 100000, -100000, -100000};
                    for(sint32 i = 0; i < NumScreens; ++i)
                    {
                        QRect GeometryRect = (available_only)?
                            QGuiApplication::screens()[i]->availableGeometry() :
                            QGuiApplication::screens()[i]->geometry();
                        TotalRect.l = Math::Min(TotalRect.l, GeometryRect.left());
                        TotalRect.t = Math::Min(TotalRect.t, GeometryRect.top());
                        TotalRect.r = Math::Max(TotalRect.r, GeometryRect.right());
                        TotalRect.b = Math::Max(TotalRect.b, GeometryRect.bottom());
                    }
                    rect.l = TotalRect.l;
                    rect.t = TotalRect.t;
                    rect.r = TotalRect.r;
                    rect.b = TotalRect.b;
                }
                else
                {
                    QRect GeometryRect = (available_only)?
                        QGuiApplication::screens()[screenid]->availableGeometry() :
                        QGuiApplication::screens()[screenid]->geometry();
                    rect.l = GeometryRect.left();
                    rect.t = GeometryRect.top();
                    rect.r = GeometryRect.right();
                    rect.b = GeometryRect.bottom();
                }
            }
        }

        bool Platform::Utility::IsScreenConnected()
        {
            #if BOSS_ANDROID
                id_file_read Hdmi = Platform::File::OpenForRead("/sys/devices/virtual/switch/hdmi/state");
                if(!Hdmi) Hdmi = Platform::File::OpenForRead("/sys/class/switch/hdmi/state");
                if(Hdmi)
                {
                    sint32 Value = 0;
                    Platform::File::Read(Hdmi, (uint08*) &Value, sizeof(sint32));
                    const bool HasPhygicalMonitor = ((Value & 1) == 1);
                    Platform::File::Close(Hdmi);
                    return HasPhygicalMonitor;
                }
            #endif
            return true;
        }

        id_image_read Platform::Utility::GetScreenshotImage(const rect128& rect)
        {
            QPixmap& ScreenshotPixmap = *BOSS_STORAGE_SYS(QPixmap);
            ScreenshotPixmap = QGuiApplication::primaryScreen()->grabWindow(
                0, rect.l, rect.t, rect.r - rect.l, rect.b - rect.t);
            return (id_image_read) &ScreenshotPixmap;
        }

        id_image_read Platform::Utility::GetWindowImage(const rect128& rect, float blur, bool use_repaint)
        {
            QPixmap& WindowPixmap = *BOSS_STORAGE_SYS(QPixmap);
            const bool HasBlur = (0.0f < blur);
            const sint32 BlurBorder = (HasBlur)? Math::Ceil(blur) : 0;
            const sint32 LogicalWidth = rect.r - rect.l;
            const sint32 LogicalHeight = rect.b - rect.t;

            QPixmap GrabPixmap;
            if(use_repaint)
            {
                const QRect area(rect.l - BlurBorder, rect.t - BlurBorder,
                    LogicalWidth + BlurBorder * 2, LogicalHeight + BlurBorder * 2);
                auto view = g_window->View();
                GrabPixmap = view? view->GrabContent(g_window, area) : g_window->grab(area);
            }
            else if(QScreen* Screen = g_window->windowHandle()->screen())
            {
                const QRect ScreenGeo = Screen->geometry();
                const QPoint GlobalPos = g_window->mapToGlobal(QPoint(rect.l - BlurBorder, rect.t - BlurBorder));            
                GrabPixmap = Screen->grabWindow(0, GlobalPos.x() - ScreenGeo.x(), GlobalPos.y() - ScreenGeo.y(),
                    LogicalWidth + BlurBorder * 2, LogicalHeight + BlurBorder * 2);
            }

            const sint32 PhysicalWidth = GrabPixmap.width();
            const sint32 PhysicalHeight = GrabPixmap.height();
            if(HasBlur)
            {
                QGraphicsScene Scene;
                auto Item = new QGraphicsPixmapItem(GrabPixmap);
                auto Blur = new QGraphicsBlurEffect();
                Blur->setBlurRadius(blur);
                Blur->setBlurHints(QGraphicsBlurEffect::QualityHint);
                Item->setGraphicsEffect(Blur);
                Scene.addItem(Item);
                QImage NewImage(LogicalWidth + BlurBorder * 2, LogicalHeight + BlurBorder * 2, QImage::Format_ARGB32_Premultiplied);
                NewImage.fill(Qt::transparent);
                QPainter Painter(&NewImage);
                Scene.render(&Painter, QRectF(0, 0, PhysicalWidth, PhysicalHeight), QRectF(0, 0, PhysicalWidth, PhysicalHeight));
                WindowPixmap.convertFromImage(NewImage.copy(BlurBorder, BlurBorder, LogicalWidth, LogicalHeight));
            }
            else WindowPixmap = GrabPixmap;
            return (id_image_read) &WindowPixmap;
        }

        id_bitmap Platform::Utility::ImageToBitmap(id_image_read image, orientationtype ori)
        {
            if(!image) return nullptr;
            QImage CurImage = ((QPixmap*) image)->toImage();
            if(!CurImage.constBits()) return nullptr;
            CurImage = CurImage.convertToFormat(QImage::Format_ARGB32_Premultiplied);
            id_bitmap Result = Bmp::CloneFromBits(CurImage.constBits(),
                CurImage.width(), CurImage.height(), CurImage.bitPlaneCount(), ori);
            return Result;
        }

        void Platform::Utility::SendToTextClipboard(chars text)
        {
            QClipboard* Clipboard = QApplication::clipboard();
            Clipboard->setText(text, QClipboard::Clipboard);
            if(Clipboard->supportsSelection())
                Clipboard->setText(text, QClipboard::Selection);
        }

        String Platform::Utility::RecvFromTextClipboard()
        {
            QClipboard* Clipboard = QApplication::clipboard();
            return Clipboard->text(QClipboard::Clipboard).toUtf8().constData();
        }

        void Platform::Utility::SendRequest(chars url, RequestEventCB cb, payload data,
            chars postdata, chars rawheader, sint32* httpstatus, sint32* responsesize, bool ignoreSslErrors)
        {
            if(httpstatus) *httpstatus = 0;
            if(responsesize) *responsesize = 0;
            if(postdata) BOSS_TRACE("[HTTP.POST] ENTER");
            #if BOSS_WASM
                // Native POST semantics (manual redirects and cookie isolation) are
                // not guaranteed by the browser transport. Do not send credentials.
                if(postdata)
                {
                    BOSS_TRACE("[HTTP.POST] REJECT: WASM not supported");
                    if(cb) cb(data, nullptr);
                    return;
                }
            #endif
            static QNetworkAccessManager Manager;
            QNetworkRequest NewRequest(QUrl(QString::fromUtf8(url)));
            // Request-scoped TLS exception; default requests remain strictly verified.
            if(ignoreSslErrors)
            {
                #if !BOSS_WASM && QT_CONFIG(ssl)
                    if(NewRequest.url().scheme() != QStringLiteral("https"))
                    {
                        if(cb) cb(data, nullptr);
                        return;
                    }
                #else
                    BOSS_TRACE("[HTTP] TLS exception unsupported on this platform");
                    if(cb) cb(data, nullptr);
                    return;
                #endif
            }
            if(postdata)
            {
                NewRequest.setRawHeader("Content-Type", "application/x-www-form-urlencoded; charset=UTF-8");
                NewRequest.setRawHeader("Accept", "application/json");
                NewRequest.setRawHeader("Cache-Control", "no-cache");
                // Prevent forwarding a sensitive POST body to a redirect target.
                #if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
                    NewRequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
                #elif QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
                    NewRequest.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
                #endif
                NewRequest.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
                NewRequest.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
            }
            if(rawheader)
            {
                const auto Headers = QByteArray(rawheader).split('\n');
                for(const auto& Header : Headers)
                {
                    const auto Line = Header.trimmed();
                    if(Line.isEmpty()) continue;
                    const auto Colon = Line.indexOf(':');
                    const auto Name = Line.left(Colon).trimmed();
                    const auto Value = Line.mid(Colon + 1).trimmed();
                    const auto Lower = Name.toLower();
                    bool Valid = (0 < Colon && !Name.isEmpty() && !Value.contains('\r') && !Value.contains('\n'));
                    for(const auto Ch : Name)
                        if(!(('A' <= Ch && Ch <= 'Z') || ('a' <= Ch && Ch <= 'z') ||
                            ('0' <= Ch && Ch <= '9') || Ch == '-')) Valid = false;
                    if(!Valid || Lower == "host" || Lower == "content-length" ||
                        Lower == "transfer-encoding" || Lower == "connection" ||
                        (postdata && Lower == "cookie"))
                    {
                        if(postdata) BOSS_TRACE("[HTTP.POST] REJECT: invalid header");
                        if(cb) cb(data, nullptr);
                        return;
                    }
                    NewRequest.setRawHeader(Name, Value);
                }
            }
            const bool IsPost = (postdata != nullptr);
            QNetworkAccessManager* RequestManager = &Manager;
            #if !BOSS_WASM && QT_CONFIG(ssl)
                if(ignoreSslErrors)
                {
                    // Use a separate manager per opt-in request: never reuse an
                    // unverified TLS connection for a normal verified request.
                    RequestManager = new QNetworkAccessManager(&Manager);
                    #if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
                        NewRequest.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
                    #elif QT_VERSION >= QT_VERSION_CHECK(5, 6, 0)
                        NewRequest.setAttribute(QNetworkRequest::FollowRedirectsAttribute, false);
                    #endif
                    NewRequest.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
                    NewRequest.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
                    QObject::connect(RequestManager, &QNetworkAccessManager::sslErrors, RequestManager,
                        [](QNetworkReply* Reply, const QList<QSslError>& Errors)->void
                        {
                            if(!Errors.isEmpty())
                            {
                                BOSS_TRACE("[HTTP] TLS certificate errors explicitly ignored (test request)");
                                Reply->ignoreSslErrors(Errors);
                            }
                        });
                }
            #endif
            if(IsPost) BOSS_TRACE("[HTTP.POST] dispatching POST");
            QNetworkReply* Reply = IsPost? RequestManager->post(NewRequest, QByteArray(postdata)) : RequestManager->get(NewRequest);
            if(IsPost) BOSS_TRACE("[HTTP.POST] POST dispatched");
            if(IsPost || responsesize || ignoreSslErrors)
                QTimer::singleShot(IsPost? 10000 : 30000, Reply, [Reply, IsPost]()->void
                {
                    if(!Reply->isFinished())
                    {
                        if(IsPost) BOSS_TRACE("[HTTP.POST] timeout after 10000ms; abort");
                        else BOSS_TRACE("[HTTP.GET] timeout after 30000ms; abort");
                        Reply->abort();
                    }
                });
            QObject::connect(Reply, &QNetworkReply::finished,
                [Reply, cb, data, IsPost, httpstatus, responsesize, RequestManager, ignoreSslErrors]()->void
                {
                    const sint32 HttpStatus = Reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                    if(httpstatus) *httpstatus = HttpStatus;
                    const QByteArray NewBytes = Reply->readAll();
                    if(IsPost) BOSS_TRACE("[HTTP.POST] FINISHED HTTP=%d QtError=%d bytes=%lld",
                        HttpStatus, (sint32) Reply->error(), (sint64) NewBytes.size());
                    // 기존 GET 콜백은 그대로 유지한다. POST/바이너리 GET은 성공 응답만 전달한다.
                    const bool Success = (!IsPost && !responsesize) ||
                        (Reply->error() == QNetworkReply::NoError && 200 <= HttpStatus && HttpStatus < 300 &&
                            (!responsesize || (HttpStatus != 206 && NewBytes.size() <= 0x7FFFFFFF)));
                    if(responsesize) *responsesize = Success? (sint32) NewBytes.size() : 0;
                    if(cb) cb(data, Success? NewBytes.constData() : nullptr);
                    Reply->deleteLater();
                    if(ignoreSslErrors) RequestManager->deleteLater();
                });
        }

        void Platform::Utility::SendAuthRequest(chars url, chars apikey, RequestEventCB cb, payload data)
        {
            static QNetworkAccessManager Manager;
            QNetworkRequest NewRequest(QUrl(QString::fromUtf8(url)));
            NewRequest.setRawHeader("Accept", "application/json");
            NewRequest.setRawHeader("Authorization", QByteArray("Bearer ") + QByteArray(apikey));
            QNetworkReply* Reply = Manager.get(NewRequest);
            QObject::connect(Reply, &QNetworkReply::finished,
                [Reply, cb, data]()->void
                {
                    QByteArray NewBytes = Reply->readAll();
                    if(cb) cb(data, NewBytes.constData());
                    Reply->deleteLater();
                });
        }

        void Platform::Utility::SendImageRequest(chars url, id_image_read image, RequestEventCB cb, payload data, chars rawheader)
        {
            if(const QPixmap* CurPixmap = (const QPixmap*) image)
            if(!CurPixmap->isNull())
            {
                QByteArray ImageBytes;
                QBuffer NewBuffer(&ImageBytes);
                NewBuffer.open(QIODevice::WriteOnly);
                CurPixmap->save(&NewBuffer, "PNG");
                NewBuffer.close();

                QHttpPart FilePart;
                FilePart.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant("form-data; name=\"file\"; filename=\"image.png\""));
                FilePart.setHeader(QNetworkRequest::ContentTypeHeader, QVariant("image/png"));
                FilePart.setBody(ImageBytes);
                QHttpMultiPart* MultiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
                MultiPart->append(FilePart);

                static QNetworkAccessManager Manager;
                QNetworkRequest NewRequest(QUrl(QString::fromUtf8(url)));
                NewRequest.setRawHeader("Accept", "application/json");
                if(rawheader && 0 < String(rawheader).Find(0, ":"))
                {
                    const String RawHeader(rawheader);
                    const sint32 ColonPos = RawHeader.Find(0, ":");
                    NewRequest.setRawHeader((chars) RawHeader.Left(ColonPos), (chars) RawHeader.Offset(ColonPos + 1));
                }
                QNetworkReply* Reply = Manager.post(NewRequest, MultiPart);
                MultiPart->setParent(Reply);
                QObject::connect(Reply, &QNetworkReply::finished,
                    [Reply, cb, data]() -> void
                    {
                        QByteArray NewBytes = Reply->readAll();
                        if(cb) cb(data, NewBytes.constData());
                        Reply->deleteLater();
                    });
            }
        }

        void Platform::Utility::SendCsvRequest(chars url, chars csv, RequestEventCB cb, payload data)
        {
            QByteArray CsvBytes = QString::fromUtf8(csv).toUtf8();

            QHttpPart FilePart;
            FilePart.setHeader(QNetworkRequest::ContentDispositionHeader, QVariant("form-data; name=\"file\"; filename=\"data.csv\""));
            FilePart.setHeader(QNetworkRequest::ContentTypeHeader, QVariant("text/csv; charset=utf-8"));
            FilePart.setBody(CsvBytes);
            QHttpMultiPart* MultiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);
            MultiPart->append(FilePart);

            static QNetworkAccessManager Manager;
            QNetworkRequest NewRequest(QUrl(QString::fromUtf8(url)));
            NewRequest.setRawHeader("Accept", "application/json");
            QNetworkReply* Reply = Manager.post(NewRequest, MultiPart);
            MultiPart->setParent(Reply);
            QObject::connect(Reply, &QNetworkReply::finished,
                [Reply, cb, data]() -> void
                {
                    QByteArray NewBytes = Reply->readAll();
                    if(cb) cb(data, NewBytes.constData());
                    Reply->deleteLater();
                });
        }

        Strings Platform::Utility::CreateSystemFont(bytes data, const sint32 size)
        {
            const sint32 NewFontID = QFontDatabase::addApplicationFontFromData(QByteArray((chars) data, size));
            Strings FontFamilies;
            for(auto& CurFontFamily : QFontDatabase::applicationFontFamilies(NewFontID))
                FontFamilies.AtAdding() = String(CurFontFamily.toUtf8().constData());
            return FontFamilies;
        }

        Strings Platform::Utility::EnumSystemFontStyles(chars fontfamily)
        {
            Strings FontStyles;
            for(auto& CurFontStyle : QFontDatabase::styles(fontfamily))
                FontStyles.AtAdding() = String(CurFontStyle.toUtf8().constData());
            return FontStyles;
        }

        void Platform::Utility::RemoveSystemFontAll()
        {
            QFontDatabase::removeAllApplicationFonts();
        }

        void Platform::Utility::SetCursor(CursorRole role)
        {
            switch(role)
            {
            case CR_Arrow: g_window->setCursor(Qt::ArrowCursor); break;
            case CR_UpArrow: g_window->setCursor(Qt::UpArrowCursor); break;
            case CR_Cross: g_window->setCursor(Qt::CrossCursor); break;
            case CR_Wait: g_window->setCursor(Qt::WaitCursor); break;
            case CR_IBeam: g_window->setCursor(Qt::IBeamCursor); break;
            case CR_Blank: g_window->setCursor(Qt::BlankCursor); break;
            case CR_SizeVer: g_window->setCursor(Qt::SizeVerCursor); break;
            case CR_SizeHor: g_window->setCursor(Qt::SizeHorCursor); break;
            case CR_SizeBDiag: g_window->setCursor(Qt::SizeBDiagCursor); break;
            case CR_SizeFDiag: g_window->setCursor(Qt::SizeFDiagCursor); break;
            case CR_SizeAll: g_window->setCursor(Qt::SizeAllCursor); break;
            case CR_PointingHand: g_window->setCursor(Qt::PointingHandCursor); break;
            case CR_OpenHand: g_window->setCursor(Qt::OpenHandCursor); break;
            case CR_ClosedHand: g_window->setCursor(Qt::ClosedHandCursor); break;
            case CR_Forbidden: g_window->setCursor(Qt::ForbiddenCursor); break;
            case CR_Busy: g_window->setCursor(Qt::BusyCursor); break;
            case CR_WhatsThis: g_window->setCursor(Qt::WhatsThisCursor); break;
            }
        }

        void Platform::Utility::GetCursorPos(point64& pos)
        {
            if(g_CursorState != CursorState::Unknown)
            {
                const QRect ClientRect = g_window->GetWindowRect();
                pos.x = ClientRect.left() + g_CursorPos.x();
                pos.y = ClientRect.top() + g_CursorPos.y();
            }
            else
            {
                const QPoint CursorPos = QCursor::pos();
                pos.x = CursorPos.x();
                pos.y = CursorPos.y();
            }
        }

        void Platform::Utility::SetCursorPos(point64 pos)
        {
            QCursor::setPos(pos.x, pos.y);
        }

        bool Platform::Utility::GetCursorPosInWindow(point64& pos)
        {
            if(!g_window) return false;
            const QRect ClientRect = g_window->GetWindowRect();
            if(g_CursorState != CursorState::Unknown)
            {
                pos.x = g_CursorPos.x();
                pos.y = g_CursorPos.y();
            }
            else
            {
                const QPoint CursorPos = QCursor::pos();
                pos.x = CursorPos.x() - ClientRect.left();
                pos.y = CursorPos.y() - ClientRect.top();
            }
            return !(pos.x < 0 || pos.y < 0 || ClientRect.width() <= pos.x || ClientRect.height() <= pos.y);
        }

        sint32 Platform::Utility::GetLogicalDpi()
        {
            return (g_window)? g_window->logicalDpiX() : 96;
        }

        sint32 Platform::Utility::GetPhysicalDpi()
        {
            return (g_window)? g_window->physicalDpiX() : 92;
        }

        float Platform::Utility::GetReversedGuiRatio()
        {
            return (g_window)? (96.0 / g_window->logicalDpiX()) * (g_window->physicalDpiX() / 92.0) : 1;
        }

        chars Platform::Utility::GetOSName()
        {
            return PlatformImpl::Wrap::Utility_GetOSName();
        }

        sint32 Platform::Utility::GetOSScale()
        {
            return Math::Round(g_window->devicePixelRatioF() * 100);
        }

        sint32 Platform::Utility::GetProgramElevation()
        {
            return PlatformImpl::Wrap::Utility_GetProgramElevation();
        }

        sint32 Platform::Utility::RelaunchProgramAsAdmin(sint64 host, chars args)
        {
            return PlatformImpl::Wrap::Utility_RelaunchProgramAsAdmin(host, args);
        }

        bool Platform::Utility::WaitForPreviousProgram(sint64 pid)
        {
            return PlatformImpl::Wrap::Utility_WaitForPreviousProgram(pid);
        }

        sint32 Platform::Utility::EnumPrograms(Context& programs, bool visible_only)
        {
            return PlatformImpl::Wrap::Utility_EnumPrograms(programs, visible_only);
        }

        bool Platform::Utility::SyncWindowOutlines(sint64 host)
        {
            return PlatformImpl::Wrap::Utility_SyncWindowOutlines(host);
        }

        bool Platform::Utility::UpdateProgramFrameOrder(sint64 host, sint64 targetPid, bool raise, bool& attempted, sint64 target)
        {
            return PlatformImpl::Wrap::Utility_UpdateProgramFrameOrder(host, targetPid, raise, attempted, target);
        }

        bool Platform::Utility::PrepareProgramWindow(sint64 hwnd, sint64 pid, chars identity, sint64 host, bool restore, bool* minimized, bool* above, ublock window)
        {
            return PlatformImpl::Wrap::Utility_PrepareProgramWindow(hwnd, pid, identity, host, restore, minimized, above, window);
        }

        bool Platform::Utility::ResizeProgramWindow(sint64 hwnd, sint64 pid, chars identity, sint32 width, sint32 height)
        {
            return PlatformImpl::Wrap::Utility_ResizeProgramWindow(hwnd, pid, identity, width, height);
        }

        ublock Platform::Utility::OpenProgramWindow(sint64 hwnd, sint64 pid, chars identity, sint64 overlay, bool followOwner, bool virtualMouse)
        {
            return PlatformImpl::Wrap::Utility_OpenProgramWindow(hwnd, pid, identity, overlay, followOwner, virtualMouse);
        }

        void Platform::Utility::CloseProgramWindow(ublock window)
        {
            PlatformImpl::Wrap::Utility_CloseProgramWindow(window);
        }

        bool Platform::Utility::GetProgramBounds(ublock window, rect128& rect, rect128* overlay, rect128* popup, bool* closed, sint32* popupDepth, bool* minimized, bool* maximized)
        {
            return PlatformImpl::Wrap::Utility_GetProgramBounds(window, rect, overlay, popup, closed, popupDepth, minimized, maximized);
        }

        bool Platform::Utility::SetWindowOutlines(sint64 hwnd, const rect128* rects, const uint32* colors, sint32 count, sint32 thickness, bool ellipse, bool* captureExcluded)
        {
            return PlatformImpl::Wrap::Utility_SetWindowOutlines(hwnd, rects, colors, count, thickness, ellipse, captureExcluded);
        }

        chars Platform::Utility::GetProgramCaptureInfo(ublock window, sint64& hwnd, sint64* lastInput)
        {
            return PlatformImpl::Wrap::Utility_GetProgramCaptureInfo(window, hwnd, lastInput);
        }

        bool Platform::Utility::CaptureProgramWindow(ublock window, uint08s& rgb, sint32& width, sint32& height, sint32 mask, chars* reason)
        {
            return PlatformImpl::Wrap::Utility_CaptureProgramWindow(window, rgb, width, height, mask, reason);
        }

        bool Platform::Utility::SetVirtualPointer(sint64 host, sint32 x, sint32 y, sint32 height, bool pressed, bool* captureExcluded)
        {
            return PlatformImpl::Wrap::Utility_SetVirtualPointer(host, x, y, height, pressed, captureExcluded);
        }

        bool Platform::Utility::SendProgramGesture(ublock window, sint32 kind, sint32 x, sint32 y, sint32 x2, sint32 y2, bool (*stop)(payload), payload data, bool* beforeDown, void (*pointer)(payload, sint32, sint32, bool))
        {
            return PlatformImpl::Wrap::Utility_SendProgramGesture(window, kind, x, y, x2, y2, stop, data, beforeDown, pointer);
        }

        bool Platform::Utility::SendProgramFocusedText(ublock window, sint32 x, sint32 y, chars text, bool (*stop)(payload), payload data, void (*pointer)(payload, sint32, sint32, bool))
        {
            return PlatformImpl::Wrap::Utility_SendProgramFocusedText(window, x, y, text, stop, data, pointer);
        }

        bool Platform::Utility::SendProgramText(ublock window, chars text, bool (*stop)(payload), payload data)
        {
            return PlatformImpl::Wrap::Utility_SendProgramText(window, text, stop, data);
        }

        bool Platform::Utility::SetProgramBreakMonitor(bool enable)
        {
            return PlatformImpl::Wrap::Utility_SetProgramBreakMonitor(enable);
        }

        bool Platform::Utility::IsProgramBreak()
        {
            return PlatformImpl::Wrap::Utility_IsProgramBreak();
        }

        String Platform::Utility::GetProgramControls(ublock window)
        {
            return PlatformImpl::Wrap::Utility_GetProgramControls(window);
        }

        chars Platform::Utility::GetDeviceID()
        {
            return PlatformImpl::Wrap::Utility_GetDeviceID();
        }

        sint64 Platform::Utility::GetProcessID()
        {
            return QCoreApplication::applicationPid();
        }

        chars Platform::Utility::GetLocaleBCP47()
        {
            static char BCP47Code[8] = {'\0'};
            if(BCP47Code[0] == '\0')
            {
                const QString BCP47Text = QLocale::system().bcp47Name();
                boss_strcpy(BCP47Code, BCP47Text.toUtf8().constData());
            }
            return BCP47Code;
        }

        void Platform::Utility::Threading(ThreadCB cb, payload data, prioritytype priority)
        {
            ThreadClass::Begin(cb, data, priority);
        }

        void* Platform::Utility::ThreadingEx(ThreadExCB cb, payload data, prioritytype priority)
        {
            return ThreadClass::BeginEx(cb, data, priority);
        }

        uint64 Platform::Utility::CurrentThreadID()
        {
            return (uint64) QThread::currentThreadId();
        }

        uint32 Platform::Utility::IdealThreadCount()
        {
            return (uint32) QThread::idealThreadCount();
        }

        uint64 Platform::Utility::CurrentTimeMsec()
        {
            return EpochToWindow(QDateTime::currentMSecsSinceEpoch());
        }

        sint64 Platform::Utility::CurrentAvailableMemory(sint64* totalbytes)
        {
            return PlatformImpl::Wrap::Utility_CurrentAvailableMemory(totalbytes);
        }

        sint64 Platform::Utility::CurrentAvailableDisk(sint32 drivecode, sint64* totalbytes)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        float Platform::Utility::CurrentTrafficCPU()
        {
            return (float) PlatformImpl::Wrap::Utility_CurrentTrafficCPU();
        }

        sint32 Platform::Utility::LastHotKey()
        {
            BOSS_ASSERT("Further development is needed.", false);
            return -1;
        }

        bool Platform::Utility::IsWordableKey(sint32 virtualkey)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        chars Platform::Utility::GetTimeRTC(chars devicepath,
            sint32* sec, sint32* min, sint32* hour, sint32* day, sint32* month, sint32* year, sint32* weekday)
        {
            return PlatformImpl::Wrap::Utility_GetTimeRTC(devicepath, sec, min, hour, day, month, year, weekday);
        }

        ////////////////////////////////////////////////////////////////////////////////
        // CLOCK
        ////////////////////////////////////////////////////////////////////////////////
        void Platform::Clock::SetBaseTime(chars timestring)
        {
            ClockClass::SetBaseTime(timestring);
        }

        id_clock Platform::Clock::Create(sint32 year, sint32 month, sint32 day,
            sint32 hour, sint32 min, sint32 sec, sint64 nsec)
        {
            buffer NewClock = Buffer::Alloc<ClockClass>(BOSS_DBG 1);
            ((ClockClass*) NewClock)->SetClock(year, month, day, hour, min, sec, nsec);
            return (id_clock) NewClock;
        }

        id_clock Platform::Clock::CreateAsWindowTime(uint64 msec)
        {
            buffer NewClock = Buffer::Alloc<ClockClass>(BOSS_DBG 1);
            ((ClockClass*) NewClock)->SetClock(msec);
            return (id_clock) NewClock;
        }

        id_clock Platform::Clock::CreateAsCurrent()
        {
            buffer NewClock = Buffer::Alloc<ClockClass>(BOSS_DBG 1);
            return (id_clock) NewClock;
        }

        id_clock Platform::Clock::CreateAsClone(id_clock_read clock)
        {
            BOSS_ASSERT("파라미터가 nullptr입니다", clock);
            buffer NewClock = Buffer::AllocNoConstructorOnce<ClockClass>(BOSS_DBG 1);
            BOSS_CONSTRUCTOR(NewClock, 0, ClockClass, *((const ClockClass*) clock));
            return (id_clock) NewClock;
        }

        void Platform::Clock::Release(id_clock clock)
        {
            Buffer::Free((buffer) clock);
        }

        sint64 Platform::Clock::GetPeriodNsec(id_clock_read from, id_clock_read to)
        {
            BOSS_ASSERT("파라미터가 nullptr입니다", from && to);
            return ((const ClockClass*) to)->GetLap() - ((const ClockClass*) from)->GetLap();
        }

        void Platform::Clock::AddNsec(id_clock dest, sint64 nsec)
        {
            BOSS_ASSERT("파라미터가 nullptr입니다", dest);
            ((ClockClass*) dest)->AddLap(nsec);
        }

        uint64 Platform::Clock::GetMsec(id_clock clock)
        {
            BOSS_ASSERT("파라미터가 nullptr입니다", clock);
            return ((const ClockClass*) clock)->GetTotalSec() * 1000 +
                (uint64) (((const ClockClass*) clock)->GetNSecInSec() / 1000000);
        }

        sint64 Platform::Clock::GetLocalMsecFromUTC()
        {
            return ClockClass::GetLocalTimeMSecFromUtc();
        }

        void Platform::Clock::GetDetail(id_clock clock, sint64* nsec,
            sint32* sec, sint32* min, sint32* hour, sint32* day, sint32* month, sint32* year, sint32* weekday)
        {
            BOSS_ASSERT("파라미터가 nullptr입니다", clock);
            const sint64 CurTotalSec = ((const ClockClass*) clock)->GetTotalSec();
            // JulianDay는 BC-4300년을 기점으로 계산된 일수
            const QDate CurDate = QDate::fromJulianDay(CurTotalSec / (60 * 60 * 24));
            if(nsec) *nsec = ((const ClockClass*) clock)->GetNSecInSec();
            if(sec) *sec = CurTotalSec % 60;
            if(min) *min = (CurTotalSec / 60) % 60;
            if(hour) *hour = (CurTotalSec / (60 * 60)) % 24;
            if(day) *day = CurDate.day();
            if(month) *month = CurDate.month();
            if(year) *year = CurDate.year();
            if(weekday) *weekday = CurDate.dayOfWeek();
        }

        ////////////////////////////////////////////////////////////////////////////////
        // OPTION
        ////////////////////////////////////////////////////////////////////////////////
        void Platform::Option::SetFlag(chars name, bool flag)
        {
            PlatformImpl::Wrap::Option_SetOptionFlag(name, flag);
        }

        bool Platform::Option::GetFlag(chars name)
        {
            return PlatformImpl::Wrap::Option_GetOptionFlag(name);
        }

        Strings Platform::Option::GetFlagNames()
        {
            return PlatformImpl::Wrap::Option_GetOptionFlagNames();
        }

        void Platform::Option::SetText(chars name, chars text)
        {
            PlatformImpl::Wrap::Option_SetOptionText(name, text);
        }

        chars Platform::Option::GetText(chars name)
        {
            return PlatformImpl::Wrap::Option_GetOptionText(name);
        }

        Strings Platform::Option::GetTextNames()
        {
            return PlatformImpl::Wrap::Option_GetOptionTextNames();
        }

        void Platform::Option::SetPayload(chars name, payload data)
        {
            PlatformImpl::Wrap::Option_SetOptionPayload(name, data);
        }

        payload Platform::Option::GetPayload(chars name)
        {
            return PlatformImpl::Wrap::Option_GetOptionPayload(name);
        }

        Strings Platform::Option::GetPayloadNames()
        {
            return PlatformImpl::Wrap::Option_GetOptionPayloadNames();
        }

        ////////////////////////////////////////////////////////////////////////////////
        // GRAPHICS
        ////////////////////////////////////////////////////////////////////////////////
        void Platform::Graphics::SetRenderingType(RenderingType type)
        {
            if(type != RT_CPU && type != RT_GPU) return;
            if(g_window && g_window->View())
                g_window->View()->RequestRenderingType(type);
            else g_startupRenderingType = type;
        }

        void Platform::Graphics::SetRenderHint(bool smooth, bool antialiasing)
        {
            CanvasClass::get()->SetRenderHint(smooth, antialiasing);
        }

        void Platform::Graphics::SetScissor(double x, double y, double w, double h)
        {
            const double LastZoom = CanvasClass::get()->zoom();
            CanvasClass::get()->SetScissor(
                Math::Floor(x * LastZoom) / LastZoom,
                Math::Floor(y * LastZoom) / LastZoom,
                Math::Ceil((x + w) * LastZoom) / LastZoom,
                Math::Ceil((y + h) * LastZoom) / LastZoom);
        }

        void Platform::Graphics::SetColor(uint08 r, uint08 g, uint08 b, uint08 a)
        {
            CanvasClass::get()->SetColor(r, g, b, a);
        }

        void Platform::Graphics::SetMask(MaskRole role)
        {
            switch(role)
            {
            case MR_SrcOver: CanvasClass::get()->SetMask(QPainter::CompositionMode_SourceOver); break;
            case MR_DstOver: CanvasClass::get()->SetMask(QPainter::CompositionMode_DestinationOver); break;
            case MR_Clear: CanvasClass::get()->SetMask(QPainter::CompositionMode_Clear); break;
            case MR_Src: CanvasClass::get()->SetMask(QPainter::CompositionMode_Source); break;
            case MR_Dst: CanvasClass::get()->SetMask(QPainter::CompositionMode_Destination); break;
            case MR_SrcIn: CanvasClass::get()->SetMask(QPainter::CompositionMode_SourceIn); break;
            case MR_DstIn: CanvasClass::get()->SetMask(QPainter::CompositionMode_DestinationIn); break;
            case MR_SrcOut: CanvasClass::get()->SetMask(QPainter::CompositionMode_SourceOut); break;
            case MR_DstOut: CanvasClass::get()->SetMask(QPainter::CompositionMode_DestinationOut); break;
            case MR_SrcAtop: CanvasClass::get()->SetMask(QPainter::CompositionMode_SourceAtop); break;
            case MR_DstAtop: CanvasClass::get()->SetMask(QPainter::CompositionMode_DestinationAtop); break;
            case MR_Xor: CanvasClass::get()->SetMask(QPainter::CompositionMode_Xor); break;
            case MR_Plus: CanvasClass::get()->SetMask(QPainter::CompositionMode_Plus); break;
            case MR_Multiply: CanvasClass::get()->SetMask(QPainter::CompositionMode_Multiply); break;
            case MR_Screen: CanvasClass::get()->SetMask(QPainter::CompositionMode_Screen); break;
            case MR_Overlay: CanvasClass::get()->SetMask(QPainter::CompositionMode_Overlay); break;
            case MR_Darken: CanvasClass::get()->SetMask(QPainter::CompositionMode_Darken); break;
            case MR_Lighten: CanvasClass::get()->SetMask(QPainter::CompositionMode_Lighten); break;
            case MR_ColorDodge: CanvasClass::get()->SetMask(QPainter::CompositionMode_ColorDodge); break;
            case MR_ColorBurn: CanvasClass::get()->SetMask(QPainter::CompositionMode_ColorBurn); break;
            case MR_HardLight: CanvasClass::get()->SetMask(QPainter::CompositionMode_HardLight); break;
            case MR_SoftLight: CanvasClass::get()->SetMask(QPainter::CompositionMode_SoftLight); break;
            case MR_Difference: CanvasClass::get()->SetMask(QPainter::CompositionMode_Difference); break;
            case MR_Exclusion: CanvasClass::get()->SetMask(QPainter::CompositionMode_Exclusion); break;
            }
        }

        void Platform::Graphics::SetShader(ShaderRole role)
        {
            CanvasClass::get()->SetShader(role);
        }

        void Platform::Graphics::SetFont(chars name, float height, float spacing)
        {
            #if BOSS_MAC_OSX
                const float DeviceRatio = 1.25 * Platform::Utility::GetReversedGuiRatio();
            #else
                const float DeviceRatio = Platform::Utility::GetReversedGuiRatio();
            #endif
            CanvasClass::get()->SetFont(name, Math::Max(1, height * DeviceRatio), 100 * spacing);
        }

        void Platform::Graphics::SetFontForFreeType(chars nickname, sint32 height)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Graphics::SetZoom(double zoom, OrientationRole orientation)
        {
            const sint32 Width = CanvasClass::get()->painter_width();
            const sint32 Height = CanvasClass::get()->painter_height();
            BOSS_ASSERT("호출시점이 적절하지 않습니다", CanvasClass::get());
            QTransform NewTransform(zoom, 0, 0, zoom, 0, 0);
            switch(orientation)
            {
            case OR_CW90:
                NewTransform.translate(Width / zoom, 0);
                NewTransform.rotate(89.999999); // QT버그대응
                break;
            case OR_CW180:
                NewTransform.translate(Width / zoom, Height / zoom);
                NewTransform.rotate(180);
                break;
            case OR_CW270:
                NewTransform.translate(0, Height / zoom);
                NewTransform.rotate(-89.999999); // QT버그대응
                break;
            }
            hook(CanvasClass::get()->painter())
                fish.setTransform(NewTransform);
        }

        double Platform::Graphics::GetDevicePixelRatio()
        {
            if(!CanvasClass::enabled()) return 1.0;
            const QPaintDevice* device = CanvasClass::get()->painter().device();
            return device ? device->devicePixelRatioF() : 1.0;
        }

        void Platform::Graphics::EraseRect(float x, float y, float w, float h)
        {
            auto OldCompositionMode = CanvasClass::get()->painter().compositionMode();
            CanvasClass::get()->painter().setCompositionMode(QPainter::CompositionMode_Clear);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().eraseRect(QRectF(x, y, w, h));
            CanvasClass::get()->painter().setCompositionMode(OldCompositionMode);
        }

        void Platform::Graphics::EraseRoundRect(float x, float y, float w, float h, sint32 r)
        {
            auto OldCompositionMode = CanvasClass::get()->painter().compositionMode();
            r = Math::Min(Math::MinF(w, h) * 0.5 + 0.5, r);
            CanvasClass::get()->painter().setCompositionMode(QPainter::CompositionMode_Clear);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            for(sint32 i = 0, ir = r, rr = r * r; i < r; ++i, --ir)
            {
                const sint32 CurR = Math::Max(0, r - Math::Sqrt(rr - ir * ir));
                CanvasClass::get()->painter().eraseRect(QRectF(x + CurR, y + i, w - CurR * 2, 1.5));
                CanvasClass::get()->painter().eraseRect(QRectF(x + CurR, y + h - i - 1.5, w - CurR * 2, 1.5));
            }
            CanvasClass::get()->painter().eraseRect(QRectF(x, y + r, w, h - r * 2));
            CanvasClass::get()->painter().setCompositionMode(OldCompositionMode);
        }

        void Platform::Graphics::FillRect(float x, float y, float w, float h)
        {
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().fillRect(QRectF(x, y, w, h), CanvasClass::get()->color());
        }

        void Platform::Graphics::FillRectToFBO(float x, float y, float w, float h, Color color, uint32 fbo)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Graphics::FillCircle(float x, float y, float w, float h)
        {
            CanvasClass::get()->painter().setPen(Qt::NoPen);
            CanvasClass::get()->painter().setBrush(QBrush(CanvasClass::get()->color()));
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawEllipse(QRectF(x, y, w, h));
        }

        void Platform::Graphics::FillPolygon(float x, float y, Points p)
        {
            const sint32 Count = p.Count();
            if(Count < 3) return;

            QPointF* NewPoint = new QPointF[Count];
            for(sint32 i = 0; i < Count; ++i)
            {
                NewPoint[i].setX(x + p[i].x);
                NewPoint[i].setY(y + p[i].y);
            }

            CanvasClass::get()->painter().setPen(Qt::NoPen);
            CanvasClass::get()->painter().setBrush(QBrush(CanvasClass::get()->color()));
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawPolygon(NewPoint, Count);
            delete[] NewPoint;
        }

        void Platform::Graphics::FillBezier(float x, float y, Points p, float curve)
        {
            const sint32 Count = p.Count();
            if(Count < 3) return;

            QPainterPath NewPath;
            NewPath.moveTo(x + p[0].x, y + p[0].y);
            for(sint32 i = 0; i < Count; ++i)
            {
                const sint32 A = (i + Count - 1) % Count, B = i, C = (i + 1) % Count, D = (i + 2) % Count;
                const float Ctrl1X = x + p[B].x + (p[C].x - p[A].x) * curve;
                const float Ctrl1Y = y + p[B].y + (p[C].y - p[A].y) * curve;
                const float Ctrl2X = x + p[C].x + (p[B].x - p[D].x) * curve;
                const float Ctrl2Y = y + p[C].y + (p[B].y - p[D].y) * curve;
                NewPath.cubicTo(Ctrl1X, Ctrl1Y, Ctrl2X, Ctrl2Y, x + p[C].x, y + p[C].y);
            }

            CanvasClass::get()->painter().setPen(Qt::NoPen);
            CanvasClass::get()->painter().setBrush(QBrush(CanvasClass::get()->color()));
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawPath(NewPath);
        }

        void Platform::Graphics::DrawRect(float x, float y, float w, float h, float thick)
        {
            QPen NewPen(QBrush(CanvasClass::get()->color()), thick);
            NewPen.setCapStyle(Qt::FlatCap);
            NewPen.setJoinStyle(Qt::MiterJoin);
            CanvasClass::get()->painter().setPen(NewPen);
            CanvasClass::get()->painter().setBrush(Qt::NoBrush);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawRect(QRectF(x - thick / 2, y - thick / 2, w + thick, h + thick));
        }

        void Platform::Graphics::DrawLine(const Point& begin, const Point& end, float thick)
        {
            CanvasClass::get()->painter().setPen(QPen(QBrush(CanvasClass::get()->color()), thick));
            CanvasClass::get()->painter().setBrush(Qt::NoBrush);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawLine(QPointF(begin.x, begin.y), QPointF(end.x, end.y));
        }

        void Platform::Graphics::DrawCircle(float x, float y, float w, float h, float thick)
        {
            CanvasClass::get()->painter().setPen(QPen(QBrush(CanvasClass::get()->color()), thick));
            CanvasClass::get()->painter().setBrush(Qt::NoBrush);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawEllipse(QRectF(x - thick / 2, y - thick / 2, w + thick, h + thick));
        }

        void Platform::Graphics::DrawBezier(const Vector& begin, const Vector& end, float thick)
        {
            QPainterPath NewPath;
            NewPath.moveTo(begin.x, begin.y);
            NewPath.cubicTo(begin.x + begin.vx, begin.y + begin.vy,
                end.x + end.vx, end.y + end.vy, end.x, end.y);

            CanvasClass::get()->painter().setPen(QPen(QBrush(CanvasClass::get()->color()), thick));
            CanvasClass::get()->painter().setBrush(Qt::NoBrush);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawPath(NewPath);
        }

        void Platform::Graphics::DrawPolyLine(float x, float y, Points p, float thick, bool ring)
        {
            const sint32 Count = p.Count();
            if(Count < 2) return;

            const sint32 RealCount = (ring)? Count + 1 : Count;
            QPointF* NewPoint = new QPointF[RealCount];
            for(sint32 i = 0; i < RealCount; ++i)
            {
                NewPoint[i].setX(x + p[i % Count].x);
                NewPoint[i].setY(y + p[i % Count].y);
            }

            CanvasClass::get()->painter().setPen(QPen(QBrush(CanvasClass::get()->color()), thick));
            CanvasClass::get()->painter().setBrush(Qt::NoBrush);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawPolyline(NewPoint, RealCount);
            delete[] NewPoint;
        }

        void Platform::Graphics::DrawPolyBezier(float x, float y, Points p, float thick, bool showfirst, bool showlast)
        {
            const sint32 Count = p.Count();
            if(Count < 4) return;

            QPainterPath NewPath;
            if(showfirst)
            {
                NewPath.moveTo(x + p[0].x, y + p[0].y);
                NewPath.lineTo(x + p[1].x, y + p[1].y);
            }
            else NewPath.moveTo(x + p[1].x, y + p[1].y);

            for(sint32 i = 2; i < Count - 1; ++i)
            {
                const sint32 A = i - 2, B = i - 1, C = i, D = i + 1;
                const float Ctrl1X = x + p[B].x + ((A == 0)? (p[B].x - p[A].x) * 6 : (p[C].x - p[A].x) / 6);
                const float Ctrl1Y = y + p[B].y + ((A == 0)? (p[B].y - p[A].y) * 6 : (p[C].y - p[A].y) / 6);
                const float Ctrl2X = x + p[C].x + ((D == Count - 1)? (p[C].x - p[D].x) * 6 : (p[B].x - p[D].x) / 6);
                const float Ctrl2Y = y + p[C].y + ((D == Count - 1)? (p[C].y - p[D].y) * 6 : (p[B].y - p[D].y) / 6);
                NewPath.cubicTo(Ctrl1X, Ctrl1Y, Ctrl2X, Ctrl2Y, x + p[C].x, y + p[C].y);
            }

            if(showlast)
                NewPath.lineTo(x + p[-1].x, y + p[-1].y);

            CanvasClass::get()->painter().setPen(QPen(QBrush(CanvasClass::get()->color()), thick));
            CanvasClass::get()->painter().setBrush(Qt::NoBrush);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawPath(NewPath);
        }

        void Platform::Graphics::DrawRingBezier(float x, float y, Points p, float thick, float curve)
        {
            const sint32 Count = p.Count();
            if(Count < 3) return;

            QPainterPath NewPath;
            NewPath.moveTo(x + p[0].x, y + p[0].y);
            for(sint32 i = 0; i < Count; ++i)
            {
                const sint32 A = (i + Count - 1) % Count, B = i, C = (i + 1) % Count, D = (i + 2) % Count;
                const float Ctrl1X = x + p[B].x + (p[C].x - p[A].x) * curve;
                const float Ctrl1Y = y + p[B].y + (p[C].y - p[A].y) * curve;
                const float Ctrl2X = x + p[C].x + (p[B].x - p[D].x) * curve;
                const float Ctrl2Y = y + p[C].y + (p[B].y - p[D].y) * curve;
                NewPath.cubicTo(Ctrl1X, Ctrl1Y, Ctrl2X, Ctrl2Y, x + p[C].x, y + p[C].y);
            }

            CanvasClass::get()->painter().setPen(QPen(QBrush(CanvasClass::get()->color()), thick));
            CanvasClass::get()->painter().setBrush(Qt::NoBrush);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawPath(NewPath);
        }

        void Platform::Graphics::DrawTextureToFBO(id_texture_read texture, float tx, float ty, float tw, float th,
            orientationtype ori, bool antialiasing, float x, float y, float w, float h, Color color, uint32 fbo)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        id_image Platform::Graphics::CreateImage(id_bitmap_read bitmap, bool mirrored)
        {
            const sint32 SrcWidth = Bmp::GetWidth(bitmap);
            const sint32 SrcHeight = Bmp::GetHeight(bitmap);
            QImage NewImage(SrcWidth, SrcHeight, QImage::Format_ARGB32);

            Bmp::bitmappixel* DstBits = (Bmp::bitmappixel*) NewImage.bits();
            const Bmp::bitmappixel* SrcBits = (const Bmp::bitmappixel*) Bmp::GetBits(bitmap);
            if(mirrored)
                Memory::Copy(DstBits, SrcBits, sizeof(Bmp::bitmappixel) * SrcWidth * SrcHeight);
            else for(sint32 y = 0; y < SrcHeight; ++y)
                Memory::Copy(&DstBits[y * SrcWidth], &SrcBits[(SrcHeight - 1 - y) * SrcWidth], sizeof(Bmp::bitmappixel) * SrcWidth);

            buffer NewPixmap = Buffer::Alloc<QPixmap>(BOSS_DBG 1);
            ((QPixmap*) NewPixmap)->convertFromImage(NewImage);
            return (id_image) NewPixmap;
        }

        sint32 Platform::Graphics::GetImageWidth(id_image_read image)
        {
            if(const QPixmap* CurPixmap = (const QPixmap*) image)
                return CurPixmap->width();
            return 0;
        }

        sint32 Platform::Graphics::GetImageHeight(id_image_read image)
        {
            if(const QPixmap* CurPixmap = (const QPixmap*) image)
                return CurPixmap->height();
            return 0;
        }

        void Platform::Graphics::RemoveImage(id_image image)
        {
            Buffer::Free((buffer) image);
        }

        static uint08 g_alphaTable[256 * 256];
        static uint08 g_colorTable[256 * 256];
        class ImageRoutine
        {
        public:
            ImageRoutine() {}
            ~ImageRoutine() {delete mPlatformPixmap;}

        public:
            void Build(id_bitmap_read bitmap, const Color coloring)
            {
                const sint32 Width = Bmp::GetWidth(bitmap);
                const sint32 Height = Bmp::GetHeight(bitmap);
                QImage NewImage(Width, Height, QImage::Format_ARGB32);
                Bmp::bitmappixel* DstBits = (Bmp::bitmappixel*) NewImage.bits();
                const Bmp::bitmappixel* SrcBits = (const Bmp::bitmappixel*) Bmp::GetBits(bitmap);
                if(coloring.argb == Color::ColoringDefault)
                {
                    for(sint32 dy = 0; dy < Height; ++dy)
                    {
                        Bmp::bitmappixel* CurDstBits = &DstBits[dy * Width];
                        const Bmp::bitmappixel* CurSrcBits = &SrcBits[(Height - 1 - dy) * Width];
                        Memory::Copy(CurDstBits, CurSrcBits, Width * sizeof(Bmp::bitmappixel));
                    }
                }
                else
                {
                    ValidColorTabling();
                    const uint08* CurTableA = &g_alphaTable[coloring.a * 256];
                    const uint08* CurTableR = &g_colorTable[coloring.r * 256];
                    const uint08* CurTableG = &g_colorTable[coloring.g * 256];
                    const uint08* CurTableB = &g_colorTable[coloring.b * 256];
                    for(sint32 dy = 0; dy < Height; ++dy)
                    {
                        Bmp::bitmappixel* CurDstBits = &DstBits[dy * Width];
                        const Bmp::bitmappixel* CurSrcBits = &SrcBits[(Height - 1 - dy) * Width];
                        for(sint32 x = 0; x < Width; ++x)
                        {
                            CurDstBits->a = CurTableA[CurSrcBits->a];
                            CurDstBits->r = CurTableR[CurSrcBits->r];
                            CurDstBits->g = CurTableG[CurSrcBits->g];
                            CurDstBits->b = CurTableB[CurSrcBits->b];
                            CurDstBits++;
                            CurSrcBits++;
                        }
                    }
                }
                delete mPlatformPixmap;
                mPlatformPixmap = new QPixmap();
                *mPlatformPixmap = QPixmap::fromImage(ToReference(NewImage));
            }

        public:
            QPixmap* mPlatformPixmap {nullptr};

        private:
            void ValidColorTabling()
            {
                static bool NeedTabling = true;
                if(NeedTabling)
                {
                    NeedTabling = false;
                    for(sint32 src = 0; src < 256; ++src)
                    for(sint32 key = 0; key < 256; ++key)
                    {
                        const sint32 i = key * 256 + src;
                        if(src < 0x80)
                        {
                            if(key < 0x80)
                            {
                                const sint32 key2 = 0x80 - key;
                                g_alphaTable[i] = (uint08) (src * key / 0x80);
                                g_colorTable[i] = (uint08) (src - key2 + key2 * (0x80 - src) / 0x80);
                            }
                            else
                            {
                                const sint32 src2 = src * 2;
                                g_alphaTable[i] = (uint08) (src2 - (src2 - src) * (0xFF - key) / 0x7F);
                                g_colorTable[i] = (uint08) (0xFF - (0xFF - src) * (0xFF - key) / 0x7F);
                            }
                        }
                        else
                        {
                            if(key < 0x80)
                            {
                                const uint08 value = (uint08) (src * key / 0x80);
                                g_alphaTable[i] = value;
                                g_colorTable[i] = value;
                            }
                            else
                            {
                                const sint32 key2 = key - 0x80;
                                const uint08 value = (uint08) (src + key2 - key2 * (src - 0x80) / 0x7F);
                                g_alphaTable[i] = value;
                                g_colorTable[i] = value;
                            }
                        }
                    }
                }
            }
        };

        id_image_routine Platform::Graphics::CreateImageRoutine(id_bitmap_read bitmap, sint32 resizing_width, sint32 resizing_height, const Color coloring)
        {
            auto NewImageRoutine = new ImageRoutine();
            NewImageRoutine->Build(bitmap, coloring);
            return (id_image_routine) NewImageRoutine;
        }

        void Platform::Graphics::UpdateImageRoutineTimeout(uint64 msec)
        {
        }

        id_image_read Platform::Graphics::BuildImageRoutineOnce(id_image_routine routine, bool use_timeout)
        {
            auto CurImageRoutine = (ImageRoutine*) routine;
            return (id_image_read) CurImageRoutine->mPlatformPixmap;
        }

        void Platform::Graphics::RemoveImageRoutine(id_image_routine routine)
        {
            delete (ImageRoutine*) routine;
        }

        void Platform::Graphics::DrawImage(id_image_read image, float ix, float iy, float iw, float ih, float x, float y, float w, float h, float degree, float opacity)
        {
            BOSS_ASSERT("image파라미터가 nullptr입니다", image);
            if(image == nullptr) return;

            if(degree != 0.0f)
            {
                QTransform NewTransform;
                NewTransform.translate(x + w / 2, y + h / 2);
                NewTransform.rotate(degree);
                NewTransform.translate(-x - w / 2, -y - h / 2);
                CanvasClass::get()->painter().setTransform(NewTransform);
            }

            CanvasClass::get()->painter().setOpacity(opacity);
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, false);
            CanvasClass::get()->painter().drawPixmap(QRectF(x, y, w, h), *((const QPixmap*) image), QRectF(ix, iy, iw, ih));
            CanvasClass::get()->painter().setOpacity(1.0f);

            if(degree != 0.0f)
                CanvasClass::get()->painter().resetTransform();
        }

        void Platform::Graphics::DrawPolyImageToFBO(id_image_read image, const Point (&ips)[3], float x, float y, const Point (&ps)[3], const Color (&colors)[3], uint32 fbo)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Graphics::DrawRotatedImageToFBO(id_image_read image, float ox, float oy, float degree, float x, float y, Color color, uint32 fbo)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        static Qt::Alignment _ExchangeAlignment(UIFontAlign align)
        {
            Qt::Alignment Result = Qt::AlignCenter;
            switch(align)
            {
            case UIFA_LeftTop: Result = (Qt::Alignment) (Qt::AlignLeft | Qt::AlignTop); break;
            case UIFA_CenterTop: Result = (Qt::Alignment) (Qt::AlignHCenter | Qt::AlignTop); break;
            case UIFA_RightTop: Result = (Qt::Alignment) (Qt::AlignRight | Qt::AlignTop); break;
            case UIFA_JustifyTop: Result = (Qt::Alignment) (Qt::AlignJustify | Qt::AlignTop); break;
            case UIFA_LeftMiddle: Result = (Qt::Alignment) (Qt::AlignLeft | Qt::AlignVCenter); break;
            case UIFA_CenterMiddle: Result = (Qt::Alignment) (Qt::AlignHCenter | Qt::AlignVCenter); break;
            case UIFA_RightMiddle: Result = (Qt::Alignment) (Qt::AlignRight | Qt::AlignVCenter); break;
            case UIFA_JustifyMiddle: Result = (Qt::Alignment) (Qt::AlignJustify | Qt::AlignVCenter); break;
            case UIFA_LeftAscent: Result = (Qt::Alignment) (Qt::AlignLeft | Qt::AlignBaseline); break;
            case UIFA_CenterAscent: Result = (Qt::Alignment) (Qt::AlignHCenter | Qt::AlignBaseline); break;
            case UIFA_RightAscent: Result = (Qt::Alignment) (Qt::AlignRight | Qt::AlignBaseline); break;
            case UIFA_JustifyAscent: Result = (Qt::Alignment) (Qt::AlignJustify | Qt::AlignBaseline); break;
            case UIFA_LeftBottom: Result = (Qt::Alignment) (Qt::AlignLeft | Qt::AlignBottom); break;
            case UIFA_CenterBottom: Result = (Qt::Alignment) (Qt::AlignHCenter | Qt::AlignBottom); break;
            case UIFA_RightBottom: Result = (Qt::Alignment) (Qt::AlignRight | Qt::AlignBottom); break;
            case UIFA_JustifyBottom: Result = (Qt::Alignment) (Qt::AlignJustify | Qt::AlignBottom); break;
            }
            return Result;
        }

        static Qt::TextElideMode _ExchangeTextElideMode(UIFontElide elide)
        {
            Qt::TextElideMode Result = Qt::ElideNone;
            switch(elide)
            {
            case UIFE_None: Result = Qt::ElideNone; break;
            case UIFE_Left: Result = Qt::ElideLeft; break;
            case UIFE_Center: Result = Qt::ElideMiddle; break;
            case UIFE_Right: Result = Qt::ElideRight; break;
            }
            return Result;
        }

        static inline sint32 _GetXFontAlignCode(UIFontAlign align)
        {
            sint32 Code = 0;
            switch(align)
            {
            case UIFA_LeftTop:    Code = 0; break; case UIFA_CenterTop:    Code = 1; break; case UIFA_RightTop:    Code = 2; break; case UIFA_JustifyTop:    Code = 3; break;
            case UIFA_LeftMiddle: Code = 0; break; case UIFA_CenterMiddle: Code = 1; break; case UIFA_RightMiddle: Code = 2; break; case UIFA_JustifyMiddle: Code = 3; break;
            case UIFA_LeftAscent: Code = 0; break; case UIFA_CenterAscent: Code = 1; break; case UIFA_RightAscent: Code = 2; break; case UIFA_JustifyAscent: Code = 3; break;
            case UIFA_LeftBottom: Code = 0; break; case UIFA_CenterBottom: Code = 1; break; case UIFA_RightBottom: Code = 2; break; case UIFA_JustifyBottom: Code = 3; break;
            }
            return Code;
        }

        static inline sint32 _GetYFontAlignCode(UIFontAlign align)
        {
            sint32 Code = 0;
            switch(align)
            {
            case UIFA_LeftTop:    Code = 0; break; case UIFA_CenterTop:    Code = 0; break; case UIFA_RightTop:    Code = 0; break; case UIFA_JustifyTop:    Code = 0; break;
            case UIFA_LeftMiddle: Code = 1; break; case UIFA_CenterMiddle: Code = 1; break; case UIFA_RightMiddle: Code = 1; break; case UIFA_JustifyMiddle: Code = 1; break;
            case UIFA_LeftAscent: Code = 2; break; case UIFA_CenterAscent: Code = 2; break; case UIFA_RightAscent: Code = 2; break; case UIFA_JustifyAscent: Code = 2; break;
            case UIFA_LeftBottom: Code = 3; break; case UIFA_CenterBottom: Code = 3; break; case UIFA_RightBottom: Code = 3; break; case UIFA_JustifyBottom: Code = 3; break;
            }
            return Code;
        }

        template<typename TYPE>
        static bool _DrawString(float x, float y, float w, float h, const TYPE* string, sint32 count, UIFontAlign align, UIFontElide elide)
        {
            CanvasClass::get()->painter().setPen(CanvasClass::get()->color());
            CanvasClass::get()->painter().setBrush(Qt::NoBrush);

            const QString Text = (sizeof(TYPE) == 1)?
                QString::fromUtf8((chars) string, count) : QString::fromWCharArray((wchars) string, count);
            if(elide != UIFE_None)
            {
                const QString ElidedText = CanvasClass::get()->painter().fontMetrics().elidedText(Text, _ExchangeTextElideMode(elide), w);
                if(ElidedText != Text)
                {
                    CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
                    CanvasClass::get()->painter().drawText(QRectF(x, y, w, h), ElidedText, QTextOption(_ExchangeAlignment(align)));
                    return true;
                }
            }
            CanvasClass::get()->painter().setRenderHint(QPainter::Antialiasing, CanvasClass::get()->antialiasing());
            CanvasClass::get()->painter().drawText(QRectF(x, y, w, h), Text, QTextOption(_ExchangeAlignment(align)));
            return false;
        }

        bool Platform::Graphics::DrawString(float x, float y, float w, float h, chars string, sint32 count, UIFontAlign align, UIFontElide elide)
        {
            return _DrawString(x, y, w, h, string, count, align, elide);
        }

        bool Platform::Graphics::DrawStringW(float x, float y, float w, float h, wchars string, sint32 count, UIFontAlign align, UIFontElide elide)
        {
            return _DrawString(x, y, w, h, string, count, align, elide);
        }

        template<typename TYPE>
        static sint32 _GetLengthOfString(bool byword, sint32 clipping_width, const TYPE* string, sint32 count)
        {
            const TYPE* StringFocus = string;
            if(count != -1)
            {
                const TYPE* StringFocusEnd = string + count;
                while(StringFocus < StringFocusEnd)
                {
                    const sint32 CurLetterLength = (sizeof(TYPE) == 1)?
                        String::GetLengthOfFirstLetter((chars) StringFocus) : WString::GetLengthOfFirstLetter((wchars) StringFocus);
                    const QString CurLetter = (sizeof(TYPE) == 1)?
                        QString::fromUtf8((chars) StringFocus, CurLetterLength) : QString::fromWCharArray((wchars) StringFocus, CurLetterLength);
                    clipping_width -= CanvasClass::get()->painter().fontMetrics().horizontalAdvance(CurLetter);
                    if(clipping_width < 0) break;
                    StringFocus += CurLetterLength;
                }
            }
            else while(*StringFocus)
            {
                const sint32 CurLetterLength = (sizeof(TYPE) == 1)?
                    String::GetLengthOfFirstLetter((chars) StringFocus) : WString::GetLengthOfFirstLetter((wchars) StringFocus);
                const QString CurLetter = (sizeof(TYPE) == 1)?
                    QString::fromUtf8((chars) StringFocus, CurLetterLength) : QString::fromWCharArray((wchars) StringFocus, CurLetterLength);
                clipping_width -= CanvasClass::get()->painter().fontMetrics().horizontalAdvance(CurLetter);
                if(clipping_width < 0) break;
                StringFocus += CurLetterLength;
            }
            return StringFocus - string;
        }

        sint32 Platform::Graphics::GetLengthOfString(bool byword, sint32 clipping_width, chars string, sint32 count)
        {
            return _GetLengthOfString(byword, clipping_width, string, count);
        }

        sint32 Platform::Graphics::GetLengthOfStringW(bool byword, sint32 clipping_width, wchars string, sint32 count)
        {
            return _GetLengthOfString(byword, clipping_width, string, count);
        }

        sint32 Platform::Graphics::GetStringWidth(chars string, sint32 count)
        {
            return CanvasClass::get()->painter().fontMetrics().horizontalAdvance(QString::fromUtf8(string, count));
        }

        sint32 Platform::Graphics::GetStringWidthW(wchars string, sint32 count)
        {
            return CanvasClass::get()->painter().fontMetrics().horizontalAdvance(QString::fromWCharArray(string, count));
        }

        sint32 Platform::Graphics::GetFreeTypeStringWidth(chars nickname, sint32 height, chars string, sint32 count)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Graphics::GetStringHeight()
        {
            return CanvasClass::get()->painter().fontMetrics().height();
        }

        sint32 Platform::Graphics::GetStringAscent()
        {
            return CanvasClass::get()->painter().fontMetrics().ascent();
        }

        bool Platform::Graphics::BeginGL()
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        void Platform::Graphics::EndGL()
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        id_texture Platform::Graphics::CreateTexture(bool nv21, bool bitmapcache, sint32 width, sint32 height, const void* bits)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_texture Platform::Graphics::CloneTexture(id_texture texture)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        bool Platform::Graphics::IsTextureNV21(id_texture_read texture)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        uint32 Platform::Graphics::GetTextureID(id_texture_read texture, sint32 i)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Graphics::GetTextureWidth(id_texture_read texture)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Graphics::GetTextureHeight(id_texture_read texture)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        void Platform::Graphics::RemoveTexture(id_texture texture)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        id_bitmap Platform::Graphics::CreateBitmapFromTextureGL(id_texture_read texture)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_bitmap Platform::Graphics::CreateBitmapFromTextureFast(id_texture texture)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_surface Platform::Graphics::CreateSurface(sint32 width, sint32 height)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        uint32 Platform::Graphics::GetSurfaceFBO(id_surface_read surface)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Graphics::GetSurfaceWidth(id_surface_read surface)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Graphics::GetSurfaceHeight(id_surface_read surface)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        void Platform::Graphics::RemoveSurface(id_surface surface)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Graphics::BindSurface(id_surface surface)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Graphics::UnbindSurface(id_surface surface)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Graphics::DrawSurface(id_surface_read surface, float sx, float sy, float sw, float sh, float x, float y, float w, float h)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Graphics::DrawSurfaceToFBO(id_surface_read surface, float sx, float sy, float sw, float sh,
            orientationtype ori, bool antialiasing, float x, float y, float w, float h, Color color, uint32 fbo)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        id_image_read Platform::Graphics::GetImageFromSurface(id_surface_read surface)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_bitmap_read Platform::Graphics::GetBitmapFromSurface(id_surface_read surface, orientationtype ori)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_depthscene Platform::Graphics::CreateDepthScene()
        {
            PlatformImpl::DepthSceneDevice* device = new(std::nothrow) QtDepthScene;
            return reinterpret_cast<id_depthscene>(device);
        }

        void Platform::Graphics::RemoveDepthScene(id_depthscene scene)
        {
            PlatformImpl::Wrap::Graphics_RemoveDepthScene(scene);
        }

        bool Platform::Graphics::ResetDepthScene(id_depthscene scene, const rect128& viewportPx)
        {
            return PlatformImpl::Wrap::Graphics_ResetDepthScene(scene, viewportPx);
        }

        bool Platform::Graphics::AddDepthSceneImage(id_depthscene scene, sint32 staticOrder, id_image_read image,
            const rect128f& src, const rect128f& dst, float opacity)
        {
            return PlatformImpl::Wrap::Graphics_AddDepthSceneImage(scene, staticOrder, image, src, dst, opacity);
        }

        void Platform::Graphics::DrawDepthScene(id_depthscene_read scene)
        {
            PlatformImpl::Wrap::Graphics_DrawDepthScene(scene);
        }

        void Platform::Graphics::DrawDepthSceneSprite(id_depthscene_read scene, sint32 afterStatic, id_image_read image,
            const rect128f& src, const rect128f& dst, float opacity)
        {
            PlatformImpl::Wrap::Graphics_DrawDepthSceneSprite(scene, afterStatic, image, src, dst, opacity);
        }

        ////////////////////////////////////////////////////////////////////////////////
        // ANIMATE
        ////////////////////////////////////////////////////////////////////////////////
        id_animate Platform::Animate::OpenForLottieFile(chars filename, bool use_cache)
        {
            buffer NewAnimate = Buffer::Alloc<AnimateLottieClass>(BOSS_DBG 1);
            if(((AnimateLottieClass*) NewAnimate)->OpenFile(filename, use_cache))
                return (id_animate) NewAnimate;
            Buffer::Free(NewAnimate);
            return nullptr;
        }

        id_animate Platform::Animate::OpenForLottieJson(chars jsontext, chars cachekey)
        {
            buffer NewAnimate = Buffer::Alloc<AnimateLottieClass>(BOSS_DBG 1);
            if(((AnimateLottieClass*) NewAnimate)->OpenJson(jsontext, cachekey))
                return (id_animate) NewAnimate;
            Buffer::Free(NewAnimate);
            return nullptr;
        }

        id_animate Platform::Animate::OpenForMovieFile(chars filename)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                buffer NewAnimate = Buffer::Alloc<AnimateMovieClass>(BOSS_DBG 1);
                if(((AnimateMovieClass*) NewAnimate)->OpenFile(filename, false))
                    return (id_animate) NewAnimate;
                Buffer::Free(NewAnimate);
            #else
                BOSS_TRACE("OpenForMovieFile(%s) failed - QT_HAVE_MULTIMEDIA is not defined", filename);
            #endif
            return nullptr;
        }

        id_animate Platform::Animate::OpenForAPngForData(bytes data, sint32 size)
        {
            buffer NewAnimate = Buffer::Alloc<AnimateAPngClass>(BOSS_DBG 1);
            if(((AnimateAPngClass*) NewAnimate)->OpenData(data, size))
                return (id_animate) NewAnimate;
            Buffer::Free(NewAnimate);
            return nullptr;
        }

        id_animate Platform::Animate::OpenForAPngForFile(chars filename)
        {
            buffer NewAnimate = Buffer::Alloc<AnimateAPngClass>(BOSS_DBG 1);
            if(((AnimateAPngClass*) NewAnimate)->OpenFile(filename, false))
                return (id_animate) NewAnimate;
            Buffer::Free(NewAnimate);
            return nullptr;
        }

        id_animate Platform::Animate::OpenForAPngForUrl(chars url)
        {
            buffer NewAnimate = Buffer::Alloc<AnimateAPngClass>(BOSS_DBG 1);
            if(((AnimateAPngClass*) NewAnimate)->OpenUrl(url))
                return (id_animate) NewAnimate;
            Buffer::Free(NewAnimate);
            return nullptr;
        }

        void Platform::Animate::Close(id_animate animate)
        {
            Buffer::Free((buffer) animate);
        }

        sint32 Platform::Animate::GetWidth(id_animate animate)
        {
            if(auto CurAnimate = (const AnimateClass*) animate)
                return CurAnimate->GetWidth();
            return 0;
        }

        sint32 Platform::Animate::GetHeight(id_animate animate)
        {
            if(auto CurAnimate = (const AnimateClass*) animate)
                return CurAnimate->GetHeight();
            return 0;
        }

        sint32 Platform::Animate::GetFrameCount(id_animate animate)
        {
            if(auto CurAnimate = (const AnimateClass*) animate)
                return CurAnimate->GetFrameCount();
            return 0;
        }

        float Platform::Animate::Seek(id_animate animate, float sec, bool loop)
        {
            if(auto CurAnimate = (AnimateClass*) animate)
                return CurAnimate->Seek(sec, loop);
            return 0;
        }

        sint32 Platform::Animate::Next(id_animate animate, bool loop)
        {
            if(auto CurAnimate = (AnimateClass*) animate)
                return CurAnimate->Next(loop);
            return 0;
        }

        void Platform::Animate::Draw(id_animate animate, float x, float y, float width, float height, float degree)
        {
            if(auto CurAnimate = (AnimateClass*) animate)
                CurAnimate->Draw(x, y, width, height, degree);
        }

        id_image_read Platform::Animate::GetImage(id_animate animate)
        {
            if(auto CurAnimate = (AnimateClass*) animate)
                return CurAnimate->GetImage();
            return nullptr;
        }

        ////////////////////////////////////////////////////////////////////////////////
        // FILE
        ////////////////////////////////////////////////////////////////////////////////
        void Platform::File::EnumStorage()
        {
            if(g_window)
                g_window->EnumStorage();
        }

        bool Platform::File::Exist(chars filename)
        {
            const String FilenameUTF8 = PlatformImpl::Core::NormalPath(filename);
            QFileInfo CurInfo(QString::fromUtf8(FilenameUTF8, -1));
            return CurInfo.exists() && CurInfo.isFile();
        }

        bool Platform::File::ExistForDir(chars dirname)
        {
            const String DirnameUTF8 = PlatformImpl::Core::NormalPath(dirname);
            QFileInfo CurInfo(QString::fromUtf8(DirnameUTF8, -1));
            return CurInfo.exists() && CurInfo.isDir();
        }

        id_file_read Platform::File::OpenForRead(chars filename)
        {
            const String FilenameUTF8 = PlatformImpl::Core::NormalPath(filename);
            QFile* NewFile = new QFile(QString::fromUtf8(FilenameUTF8, -1));
            if(!NewFile->open(QFileDevice::ReadOnly))
            {
                BOSS_TRACE("OpenForRead(%s) - The file is nonexistent", filename);
                delete NewFile;
                return nullptr;
            }
            BOSS_TRACE("OpenForRead(%s)", filename);
            return (id_file_read) NewFile;
        }

        static void _CreateMiddleDir(chars itemname)
        {
            String Dirname;
            for(chars iChar = itemname; *iChar; ++iChar)
            {
                const char OneChar = *iChar;
                if(OneChar == '/' || OneChar == '\\')
                {
                    if(QDir().mkdir(QString::fromUtf8(Dirname, -1)))
                        BOSS_TRACE("_CreateMiddleDir(%s)", (chars) Dirname);
                    Dirname += '/';
                }
                else Dirname += OneChar;
            }
        }

        id_file Platform::File::OpenForWrite(chars filename, bool autocreatedir)
        {
            const String FilenameUTF8 = PlatformImpl::Core::NormalPath(filename);
            QFile* NewFile = new QFile(QString::fromUtf8(FilenameUTF8, -1));
            if(!NewFile->open(QFileDevice::WriteOnly))
            {
                delete NewFile;
                if(autocreatedir)
                {
                    _CreateMiddleDir(FilenameUTF8);
                    return OpenForWrite(filename, false);
                }
                else
                {
                    BOSS_TRACE("OpenForWrite(%s) - The folder is nonexistent", filename);
                    return nullptr;
                }
            }
            BOSS_TRACE("OpenForWrite(%s)", filename);
            return (id_file) NewFile;
        }

        void Platform::File::Close(id_file_read file)
        {
            delete (QFile*) file;
        }

        const sint32 Platform::File::Size(id_file_read file)
        {
            BOSS_ASSERT("해당 파일이 없습니다", file);
            return ((QFile*) file)->size();
        }

        const sint32 Platform::File::Read(id_file_read file, uint08* data, const sint32 size)
        {
            BOSS_ASSERT("해당 파일이 없습니다", file);
            return ((QFile*) file)->read((char*) data, size);
        }

        const sint32 Platform::File::ReadLine(id_file_read file, char* text, const sint32 size)
        {
            BOSS_ASSERT("해당 파일이 없습니다", file);
            return ((QFile*) file)->readLine(text, size);
        }

        const sint32 Platform::File::Write(id_file file, bytes data, const sint32 size)
        {
            BOSS_ASSERT("해당 파일이 없습니다", file);
            return ((QFile*) file)->write((chars) data, size);
        }

        void Platform::File::Seek(id_file_read file, const sint32 focus)
        {
            BOSS_ASSERT("해당 파일이 없습니다", file);
            ((QFile*) file)->seek(focus);
        }

        const sint32 Platform::File::Focus(id_file_read file)
        {
            BOSS_ASSERT("해당 파일이 없습니다", file);
            return (sint32) ((QFile*) file)->pos();
        }

        sint32 Platform::File::Search(chars dirname, SearchCB cb, payload data, bool needfullpath, bool fileonly)
        {
            String ParsedDirname = dirname;
            if(!ParsedDirname.Right(2).Compare("/*") || !ParsedDirname.Right(2).Compare("\\*"))
                ParsedDirname.SubTail(2);

            const String PathUTF8 = PlatformImpl::Core::NormalPath(ParsedDirname);
            QString PathQ = QString::fromUtf8(PathUTF8, -1);
            sint32 FindPos = PathQ.lastIndexOf("assets:");
            if(0 <= FindPos) PathQ = PathQ.mid(FindPos);

            QDir TargetDir;
            bool Exists = false;
            if(FindPos < 0)
            {
                TargetDir = PathQ;
                Exists = TargetDir.exists();
            }
            else
            {
                TargetDir = QString((chars) RootForAssets().Left(RootForAssets().Length() - 1)) + PathQ.mid(7);
                Exists = TargetDir.exists();
                if(!Exists)
                {
                    TargetDir = QString((chars) RootForAssetsRem().Left(RootForAssets().Length() - 1)) + PathQ.mid(7);
                    Exists = TargetDir.exists();
                }
            }
            if(!Exists)
            {
                //BOSS_TRACE("Search(%s) - The TargetDir is nonexistent", (chars) PathUTF8);
                return -1;
            }

            const QStringList& List = TargetDir.entryList(((fileonly)? QDir::Files : QDir::Files | QDir::Dirs)
                | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
            //BOSS_TRACE("Search(%s) - %d", (chars) PathUTF8, List.size());

            if(cb)
            for(sint32 i = 0, iend = List.size(); i < iend; ++i)
            {
                if(needfullpath)
                    cb(PlatformImpl::Core::NormalPath(
                        String::Format("%s/%s", (chars) ParsedDirname, List.at(i).toUtf8().constData()), false), data);
                else cb(List.at(i).toUtf8().constData(), data);
                //BOSS_TRACE("Search() - Result: %s", List.at(i).toUtf8().constData());
            }
            return List.size();
        }

        sint32 Platform::File::GetAttributes(wchars itemname, uint64* size, uint64* ctime, uint64* atime, uint64* mtime)
        {
            const String ItemnameUTF8 = String::FromWChars(PlatformImpl::Core::NormalPathW(itemname));

            QFileInfo CurInfo(QString::fromUtf8(ItemnameUTF8, -1));
            if(!CurInfo.exists()) return -1; // INVALID_FILE_ATTRIBUTES

            sint32 Result = 0;
            if(!CurInfo.isWritable()) Result |= 0x1; // FILE_ATTRIBUTE_READONLY
            if(CurInfo.isHidden()) Result |= 0x2; // FILE_ATTRIBUTE_HIDDEN
            if(CurInfo.isDir()) Result |= 0x10; // FILE_ATTRIBUTE_DIRECTORY
            if(CurInfo.isSymLink()) Result |= 0x400; // FILE_ATTRIBUTE_REPARSE_POINT

            if(size) *size = (uint64) CurInfo.size();
            if(ctime) *ctime = 10 * 1000 * EpochToWindow(CurInfo.birthTime().toMSecsSinceEpoch());
            if(atime) *atime = 10 * 1000 * EpochToWindow(CurInfo.lastRead().toMSecsSinceEpoch());
            if(mtime) *mtime = 10 * 1000 * EpochToWindow(CurInfo.lastModified().toMSecsSinceEpoch());
            return Result;
        }

        void Platform::File::SetAttributeHidden(wchars itemname)
        {
            PlatformImpl::Wrap::File_SetAttributeHidden(itemname);
        }

        WString Platform::File::GetFullPath(wchars itemname)
        {
            const String ItemnameUTF8 = String::FromWChars(PlatformImpl::Core::NormalPathW(itemname, false));

            if((('A' <= ItemnameUTF8[0] && ItemnameUTF8[0] <= 'Z') ||
                ('a' <= ItemnameUTF8[0] && ItemnameUTF8[0] <= 'z')) && ItemnameUTF8[1] == ':')
                return WString::FromChars(ItemnameUTF8);

            QFileInfo CurInfo(QString::fromUtf8(BOSS::Platform::File::RootForAssetsRem() + ItemnameUTF8, -1));
            String AbsoluteName = CurInfo.absoluteFilePath().toUtf8().constData();
            if(AbsoluteName[-2] == '/' || AbsoluteName[-2] == '\\')
                AbsoluteName.SubTail(1);

            #if BOSS_WINDOWS
                return WString::FromChars(AbsoluteName);
            #else
                return WString::FromChars("Q:" + AbsoluteName);
            #endif
        }

        WString Platform::File::GetDirName(wchars itemname, wchar_t badslash, wchar_t goodslash)
        {
            return PlatformImpl::Wrap::File_GetDirName(itemname, badslash, goodslash);
        }

        WString Platform::File::GetShortName(wchars itemname)
        {
            return PlatformImpl::Wrap::File_GetShortName(itemname);
        }

        WString Platform::File::GetExtensionName(wchars itemname)
        {
            return PlatformImpl::Wrap::File_ExtensionName(itemname);
        }

        sint32 Platform::File::GetDriveCode()
        {
            return PlatformImpl::Wrap::File_GetDriveCode();
        }

        bool Platform::File::CanAccess(wchars itemname)
        {
            const String ItemnameUTF8 = String::FromWChars(PlatformImpl::Core::NormalPathW(itemname));
            QFileInfo CurInfo(QString::fromUtf8(ItemnameUTF8, -1));

            const bool Result = CurInfo.exists();
            BOSS_TRACE("CanAccess(%s)%s", (chars) ItemnameUTF8, Result? "" : " - Failed");
            return Result;
        }

        bool Platform::File::CanWritable(wchars itemname)
        {
            const String ItemnameUTF8 = String::FromWChars(PlatformImpl::Core::NormalPathW(itemname));
            QFileInfo CurInfo(QString::fromUtf8(ItemnameUTF8, -1));

            const bool Result = (CurInfo.exists() && CurInfo.isWritable());
            BOSS_TRACE("CanWritable(%s)%s", (chars) ItemnameUTF8, Result? "" : " - Failed");
            return Result;
        }

        static void _RemoveMiddleDir(chars itemname)
        {
            String Itemname, LastDirname;
            for(chars iChar = itemname; *iChar; ++iChar)
            {
                const char OneChar = *iChar;
                if(OneChar == '/' || OneChar == '\\')
                {
                    LastDirname = Itemname;
                    Itemname += '/';
                }
                else Itemname += OneChar;
            }
            if(0 < LastDirname.Length())
            {
                const bool Result = QDir().rmdir(QString::fromUtf8(LastDirname, -1));
                BOSS_TRACE("_RemoveMiddleDir(%s)%s", (chars) LastDirname, Result? "" : " - Failed");
                if(Result) _RemoveMiddleDir(LastDirname);
            }
        }

        bool Platform::File::Remove(wchars itemname, bool autoremovedir)
        {
            const String ItemnameUTF8 = String::FromWChars(PlatformImpl::Core::NormalPathW(itemname));

            const bool Result = QFile::remove(QString::fromUtf8(ItemnameUTF8, -1));
            if(Result && autoremovedir)
                _RemoveMiddleDir(ItemnameUTF8);
            BOSS_TRACE("Remove(%s)%s", (chars) ItemnameUTF8, Result? "" : " - Failed");
            return Result;
        }

        bool Platform::File::Rename(wchars existing_itemname, wchars new_itemname)
        {
            const String ExistingItemnameUTF8 = String::FromWChars(PlatformImpl::Core::NormalPathW(existing_itemname));
            const String NewItemnameUTF8 = String::FromWChars(PlatformImpl::Core::NormalPathW(new_itemname));

            const bool Result = QFile::rename(QString::fromUtf8(ExistingItemnameUTF8, -1), QString::fromUtf8(NewItemnameUTF8, -1));
            BOSS_TRACE("Rename(%s -> %s)%s", (chars) ExistingItemnameUTF8, (chars) NewItemnameUTF8, Result? "" : " - Failed");
            return Result;
        }

        bool Platform::File::Tempname(char* format, sint32 length)
        {
            return PlatformImpl::Wrap::File_Tempname(format, length);
        }

        bool Platform::File::CreateDir(wchars dirname, bool autocreatedir)
        {
            const String DirnameUTF8 = String::FromWChars(PlatformImpl::Core::NormalPathW(dirname));

            if(QDir(QString::fromUtf8(DirnameUTF8, -1)).exists())
            {
                BOSS_TRACE("CreateDir(%s) - Skipped", (chars) DirnameUTF8);
                return true;
            }

            if(!QDir().mkdir(QString::fromUtf8(DirnameUTF8, -1)))
            {
                if(autocreatedir)
                {
                    _CreateMiddleDir(DirnameUTF8);
                    return CreateDir(dirname, false);
                }
                else
                {
                    BOSS_TRACE("CreateDir(%s) - Failed", (chars) DirnameUTF8);
                    return false;
                }
            }
            BOSS_TRACE("CreateDir(%s)", (chars) DirnameUTF8);
            return true;
        }

        bool Platform::File::RemoveDir(wchars dirname, bool autoremovedir)
        {
            const String DirnameUTF8 = String::FromWChars(PlatformImpl::Core::NormalPathW(dirname));

            if(!QDir(QString::fromUtf8(DirnameUTF8, -1)).exists())
            {
                if(autoremovedir)
                    _RemoveMiddleDir(DirnameUTF8);
                BOSS_TRACE("RemoveDir(%s) - Skipped", (chars) DirnameUTF8);
                return true;
            }

            const bool Result = QDir().rmdir(QString::fromUtf8(DirnameUTF8, -1));
            if(Result && autoremovedir)
                _RemoveMiddleDir(DirnameUTF8);
            BOSS_TRACE("RemoveDir(%s)%s", (chars) DirnameUTF8, Result? "" : " - Failed");
            return Result;
        }

        extern chars _private_GetFileName(boss_file file);
        extern sint64 _private_GetFileOffset(boss_file file);
        extern void _private_SetFileRetain(boss_file file);

        class FDFile
        {
            BOSS_DECLARE_NONCOPYABLE_CLASS(FDFile)
        public:
            FDFile()
            {
                mID = -1;
                mFile = nullptr;
            }
            ~FDFile()
            {
                boss_fclose(mFile);
            }
        public:
            void SetID(sint32 id)
            {
                mID = id;
            }
            sint32 SetFile(boss_file file, bool retain)
            {
                mFile = file;
                if(retain)
                    _private_SetFileRetain(mFile);
                return mID;
            }
            boss_file GetRetainedFile()
            {
                _private_SetFileRetain(mFile);
                return mFile;
            }
        public:
            inline boss_file file() {return mFile;}
        private:
            sint32 mID;
            boss_file mFile;
        };

        class FDFilePool
        {
        public:
            FDFilePool() {mMutex = Mutex::Open();}
            ~FDFilePool() {Mutex::Close(mMutex);}
        private:
            static sint32 MakeID() {static sint32 _ = -1; return ++_;}
        public:
            FDFile& New()
            {
                Mutex::Lock(mMutex);
                const sint32 NewID = MakeID();
                FDFile& NewFile = mMap[NewID];
                NewFile.SetID(NewID);
                Mutex::Unlock(mMutex);
                return NewFile;
            }
            FDFile* Get(sint32 fd)
            {
                Mutex::Lock(mMutex);
                FDFile* CurFile = mMap.Access(fd);
                Mutex::Unlock(mMutex);
                return CurFile;
            }
            void Delete(sint32 fd)
            {
                Mutex::Lock(mMutex);
                mMap.Remove(fd);
                Mutex::Unlock(mMutex);
            }
        private:
            id_mutex mMutex;
            Map<FDFile> mMap;
        } gFilePool;

        sint32 Platform::File::FDOpen(wchars filename, bool writable, bool append, bool exclusive, bool truncate)
        {
            const String FileName = String::FromWChars(filename);
            if(exclusive && File::Exist(FileName))
                return -1;

            chars Mode = nullptr;
            if(writable)
            {
                if(append && !truncate)
                    Mode = "ab";
                else if(!truncate)
                    Mode = "r+b";
                else Mode = "wb";
            }
            else
            {
                if(truncate)
                    Mode = "w+b";
                else Mode = "rb";
            }

            FDFile& NewFile = gFilePool.New();
            return NewFile.SetFile(boss_fopen(FileName, Mode), false);
        }

        bool Platform::File::FDClose(sint32 fd)
        {
            FDFile* OldFile = gFilePool.Get(fd);
            if(OldFile)
            {
                gFilePool.Delete(fd);
                return true;
            }
            return false;
        }

        sint32 Platform::File::FDFromFile(boss_file file)
        {
            FDFile& NewFile = gFilePool.New();
            return NewFile.SetFile(file, true);
        }

        boss_file Platform::File::FDToFile(sint32 fd)
        {
            FDFile* CurFile = gFilePool.Get(fd);
            if(CurFile)
                return CurFile->GetRetainedFile();
            return nullptr;
        }

        sint64 Platform::File::FDRead(sint32 fd, void* data, sint64 size)
        {
            FDFile* CurFile = gFilePool.Get(fd);
            if(CurFile)
                return boss_fread(data, 1, size, CurFile->file());
            return -1;
        }

        sint64 Platform::File::FDWrite(sint32 fd, const void* data, sint64 size)
        {
            FDFile* CurFile = gFilePool.Get(fd);
            if(CurFile)
                return boss_fwrite(data, 1, size, CurFile->file());
            return -1;
        }

        sint64 Platform::File::FDSeek(sint32 fd, sint64 offset, sint32 origin)
        {
            FDFile* CurFile = gFilePool.Get(fd);
            if(CurFile)
            {
                const sint64 Result = boss_fseek(CurFile->file(), offset, origin);
                if(Result == 0)
                    return _private_GetFileOffset(CurFile->file());
            }
            return -1;
        }

        bool Platform::File::FDResize(sint32 fd, sint64 size)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        void* Platform::File::FDMap(boss_file file, sint64 offset, sint64 size, bool readonly)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        bool Platform::File::FDUnmap(const void* map)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        uint32 Platform::File::FDAttributes(sint32 fd, uint64* size, uint64* ctime, uint64* atime, uint64* mtime)
        {
            FDFile* CurFile = gFilePool.Get(fd);
            if(CurFile)
            {
                QFileInfo CurInfo(_private_GetFileName(CurFile->file()));

                uint32 Result = 0;
                if(!CurInfo.isWritable()) Result |= 0x1; // FILE_ATTRIBUTE_READONLY
                if(CurInfo.isHidden()) Result |= 0x2; // FILE_ATTRIBUTE_HIDDEN
                if(CurInfo.isDir()) Result |= 0x10; // FILE_ATTRIBUTE_DIRECTORY
                if(CurInfo.isSymLink()) Result |= 0x400; // FILE_ATTRIBUTE_REPARSE_POINT

                if(size) *size = (uint64) CurInfo.size();
                if(ctime) *ctime = 10 * 1000 * EpochToWindow(CurInfo.birthTime().toMSecsSinceEpoch());
                if(atime) *atime = 10 * 1000 * EpochToWindow(CurInfo.lastRead().toMSecsSinceEpoch());
                if(mtime) *mtime = 10 * 1000 * EpochToWindow(CurInfo.lastModified().toMSecsSinceEpoch());
                return Result;
            }
            return -1;
        }

        void Platform::File::ResetAssetsRoot(chars dirname)
        {
            PlatformImpl::Core::SetRoot(0, PlatformImpl::Core::NormalPath(dirname, false));
            BOSS_TRACE("Platform::File::ResetAssetsRoot() ==> [%s]", (chars) PlatformImpl::Core::GetCopiedRoot(0));
        }

        void Platform::File::ResetAssetsRemRoot(chars dirname)
        {
            PlatformImpl::Core::SetRoot(1, PlatformImpl::Core::NormalPath(dirname, false));
            BOSS_TRACE("Platform::File::ResetAssetsRemRoot() ==> [%s]", (chars) PlatformImpl::Core::GetCopiedRoot(1));
        }

        const String Platform::File::RootForAssets()
        {
            const String Result = PlatformImpl::Core::GetCopiedRoot(0);
            if(0 < Result.Length())
                return Result;

            #if BOSS_WINDOWS
                String NewPath = String::Format("%s/../assets/", QCoreApplication::applicationDirPath().toUtf8().constData());
                for(sint32 i = 1; i < 5; ++i)
                {
                    String AssetsPath = QCoreApplication::applicationDirPath().toUtf8().constData();
                    for(sint32 j = 0; j < i; ++j) AssetsPath += "/..";
                    if(Platform::File::ExistForDir(AssetsPath + "/assets"))
                    {
                        NewPath = AssetsPath + "/assets/";
                        break;
                    }
                }
            #elif BOSS_LINUX
                String NewPath = String::Format("Q:%s/../assets/", QCoreApplication::applicationDirPath().toUtf8().constData());
                for(sint32 i = 1; i < 5; ++i)
                {
                    String AssetsPath = String::Format("Q:%s", QCoreApplication::applicationDirPath().toUtf8().constData());
                    for(sint32 j = 0; j < i; ++j) AssetsPath += "/..";
                    if(Platform::File::ExistForDir(AssetsPath + "/assets"))
                    {
                        NewPath = AssetsPath + "/assets/";
                        break;
                    }
                }
            #elif BOSS_MAC_OSX
                String NewPath = String::Format("Q:%s/../../assets/", QCoreApplication::applicationDirPath().toUtf8().constData());
            #elif BOSS_IPHONE
                String NewPath = String::Format("Q:%s/assets/", QCoreApplication::applicationDirPath().toUtf8().constData());
            #elif BOSS_ANDROID
                String NewPath = "assets:/";
            #else
                String NewPath = "../assets/";
            #endif
            
            PlatformImpl::Core::SetRoot(0, PlatformImpl::Core::NormalPath(NewPath, false));
            BOSS_TRACE("Platform::File::RootForAssets() ==> [%s]", (chars) PlatformImpl::Core::GetCopiedRoot(0));
            return PlatformImpl::Core::GetCopiedRoot(0);
        }

        const String Platform::File::RootForAssetsRem()
        {
            const String Result = PlatformImpl::Core::GetCopiedRoot(1);
            if(0 < Result.Length())
                return Result;

            #if BOSS_WINDOWS
                String NewPath = String::Format("%s/..", QCoreApplication::applicationDirPath().toUtf8().constData());
                for(sint32 i = 1; i < 5; ++i)
                {
                    String AssetsPath = QCoreApplication::applicationDirPath().toUtf8().constData();
                    for(sint32 j = 0; j < i; ++j) AssetsPath += "/..";
                    if(Platform::File::ExistForDir(AssetsPath + "/assets"))
                    {
                        NewPath = AssetsPath;
                        break;
                    }
                }
            #elif BOSS_LINUX
                String NewPath = String::Format("Q:%s/..", QCoreApplication::applicationDirPath().toUtf8().constData());
                for(sint32 i = 1; i < 5; ++i)
                {
                    String AssetsPath = String::Format("Q:%s", QCoreApplication::applicationDirPath().toUtf8().constData());
                    for(sint32 j = 0; j < i; ++j) AssetsPath += "/..";
                    if(Platform::File::ExistForDir(AssetsPath + "/assets"))
                    {
                        NewPath = AssetsPath;
                        break;
                    }
                }
            #elif BOSS_MAC_OSX
                String NewPath = String::Format("Q:%s/../../../..", QCoreApplication::applicationDirPath().toUtf8().constData());
            #else
                String NewPath = String::Format("Q:%s", QStandardPaths::standardLocations(QStandardPaths::AppDataLocation).value(0).toUtf8().constData());
            #endif
            NewPath += "/assets-rem/";

            PlatformImpl::Core::SetRoot(1, PlatformImpl::Core::NormalPath(NewPath, false));
            _CreateMiddleDir(PlatformImpl::Core::NormalPath(PlatformImpl::Core::GetCopiedRoot(1)));
            BOSS_TRACE("Platform::File::RootForAssetsRem() ==> [%s]", (chars) PlatformImpl::Core::GetCopiedRoot(1));
            return PlatformImpl::Core::GetCopiedRoot(1);
        }

        const String Platform::File::RootForData()
        {
            const String Result = PlatformImpl::Core::GetCopiedRoot(2);
            if(0 < Result.Length())
                return Result;

            String NewPath;
            #if BOSS_LINUX | BOSS_MAC_OSX | BOSS_IPHONE
                NewPath = String::Format("Q:%s", QStandardPaths::standardLocations(QStandardPaths::AppDataLocation).value(0).toUtf8().constData());
            #elif BOSS_ANDROID
                String StoragePathes = getenv("SECONDARY_STORAGE");
                StoragePathes.Replace(':', '\0');
                if(File::ExistForDir((chars) StoragePathes))
                    NewPath = "Q:" + StoragePathes;
                else NewPath = String::Format("Q:%s", QStandardPaths::standardLocations(QStandardPaths::AppDataLocation).value(0).toUtf8().constData());
            #else
                NewPath = QStandardPaths::standardLocations(QStandardPaths::AppLocalDataLocation).value(0).toUtf8().constData();
            #endif
            NewPath += '/';

            PlatformImpl::Core::SetRoot(2, PlatformImpl::Core::NormalPath(NewPath, false));
            _CreateMiddleDir(PlatformImpl::Core::NormalPath(PlatformImpl::Core::GetCopiedRoot(2)));
            BOSS_TRACE("Platform::File::RootForData() ==> [%s]", (chars) PlatformImpl::Core::GetCopiedRoot(2));
            return PlatformImpl::Core::GetCopiedRoot(2);
        }

        const String Platform::File::RootForDesktop()
        {
            #if BOSS_LINUX | BOSS_MAC_OSX
                String NewPath = String::Format("Q:%s", QStandardPaths::standardLocations(QStandardPaths::DesktopLocation).value(0).toUtf8().constData());
            #elif BOSS_IPHONE
                String NewPath = String::Format("Q:%s", QStandardPaths::writableLocation(QStandardPaths::DownloadLocation).toUtf8().constData());
            #else
                String NewPath = QStandardPaths::standardLocations(QStandardPaths::DesktopLocation).value(0).toUtf8().constData();
            #endif

            NewPath = PlatformImpl::Core::NormalPath(NewPath + '/', false);
            _CreateMiddleDir(NewPath);
            BOSS_TRACE("Platform::File::RootForDesktop() ==> [%s]", (chars) NewPath);
            return NewPath;
        }

        const String Platform::File::RootForStartup()
        {
            String NewPath = QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation).value(0).toUtf8().constData();
            NewPath = PlatformImpl::Core::NormalPath(NewPath + '/', false);
            _CreateMiddleDir(NewPath);
            return NewPath;
        }

        const String Platform::File::RootForDocuments()
        {
            String NewPath = QStandardPaths::standardLocations(QStandardPaths::DocumentsLocation).value(0).toUtf8().constData();
            NewPath = PlatformImpl::Core::NormalPath(NewPath + '/', false);
            _CreateMiddleDir(NewPath);
            return NewPath;
        }

        ////////////////////////////////////////////////////////////////////////////////
        // SOUND
        ////////////////////////////////////////////////////////////////////////////////
        bool Platform::Sound::PlayWave(bytes data, sint32 size)
        {
            return PlatformImpl::Wrap::Sound_PlayWave(data, size);
        }

        Strings Platform::Sound::GetAllNames(String* spec)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                return SoundClass::EnumDevice(spec);
            #endif
            return Strings();
        }

        id_sound Platform::Sound::OpenForData(bytes data, sint32 size, bool loop)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* NewSound = new SoundClass(data, size, loop);
                return (id_sound) NewSound;
            #else
                return nullptr;
            #endif
        }

        id_sound Platform::Sound::OpenForFile(chars filename, bool loop)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                BOSS_ASSERT("해당 사운드파일이 존재하지 않습니다", Platform::File::Exist(filename));
                SoundClass* NewSound = new SoundClass(filename, loop, false);
                return (id_sound) NewSound;
            #else
                return nullptr;
            #endif
        }

        id_sound Platform::Sound::OpenForUrl(chars url, bool loop)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* NewSound = new SoundClass(url, loop, true);
                return (id_sound) NewSound;
            #else
                return nullptr;
            #endif
        }

        id_sound Platform::Sound::OpenForStream(sint32 channel, sint32 sample_rate, sint32 sample_size)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* NewSound = new SoundClass(channel, sample_rate, sample_size);
                return (id_sound) NewSound;
            #else
                return nullptr;
            #endif
        }

        void Platform::Sound::Close(id_sound sound)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* OldSound = (SoundClass*) sound;
                delete OldSound;
            #endif
        }        

        void Platform::Sound::SetDevice(id_sound sound, sint32 deviceindex)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* CurSound = (SoundClass*) sound;
                if(!CurSound) return;
                CurSound->SetDevice(deviceindex);
            #endif
        }

        void Platform::Sound::SetVolume(id_sound sound, float volume, sint32 apply_msec)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* CurSound = (SoundClass*) sound;
                if(!CurSound) return;
                CurSound->SetVolume(volume, apply_msec);
            #endif
        }

        bool Platform::Sound::ApplyVolumeOnce(id_sound sound)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* CurSound = (SoundClass*) sound;
                if(!CurSound) return false;
                return CurSound->ApplyVolumeOnce();
            #else
                return false;
            #endif
        }

        void Platform::Sound::Play(id_sound sound)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* CurSound = (SoundClass*) sound;
                if(!CurSound) return;
                CurSound->Play();
            #endif
        }

        void Platform::Sound::Stop(id_sound sound)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* CurSound = (SoundClass*) sound;
                if(!CurSound) return;
                CurSound->Stop();
            #endif
        }

        bool Platform::Sound::NowPlaying(id_sound sound)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* CurSound = (SoundClass*) sound;
                if(CurSound)
                    return CurSound->NowPlaying();
            #endif
            return false;
        }

        sint32 Platform::Sound::AddStreamForPlay(id_sound sound, bytes raw, sint32 size, sint32 timeout)
        {
            #ifdef QT_HAVE_MULTIMEDIA
                SoundClass* CurSound = (SoundClass*) sound;
                if(CurSound)
                    return CurSound->AddStreamForPlay(raw, size, timeout);
            #endif
            return false;
        }

        void Platform::Sound::StopAll()
        {
        }

        void Platform::Sound::PauseAll()
        {
        }

        void Platform::Sound::ResumeAll()
        {
        }

        ////////////////////////////////////////////////////////////////////////////////
        // SOCKET
        ////////////////////////////////////////////////////////////////////////////////
        id_socket Platform::Socket::OpenForTCP()
        {
            id_socket Result = nullptr;
            SocketBox::Create(Result, "TCP");
            return Result;
        }

        id_socket Platform::Socket::OpenForUDP()
        {
            id_socket Result = nullptr;
            SocketBox::Create(Result, "UDP");
            return Result;
        }

        id_socket Platform::Socket::OpenForWS(bool use_wss, bool message_mode)
        {
            id_socket Result = nullptr;
            SocketBox::Create(Result, (use_wss)? "WSS" : "WS");
            if(message_mode)
                if(auto CurSocketBox = SocketBox::Access(Result))
                {
                    CurSocketBox->m_wmessage_mode = true;
                    CurSocketBox->m_wsocket->setMaxAllowedIncomingMessageSize(4 * 1024 * 1024);
                    CurSocketBox->m_wsocket->setMaxAllowedIncomingFrameSize(4 * 1024 * 1024);
                }
            return Result;
        }

        bool Platform::Socket::Close(id_socket socket, sint32 timeout)
        {
            SocketBox* CurSocketBox = SocketBox::Access(socket);
            if(!CurSocketBox) return false;
            if(CurSocketBox->m_wmessage_mode)
            {
                CurSocketBox->m_wsocket->abort();
                SocketBox::Remove(socket);
                return true;
            }

            switch(CurSocketBox->m_type)
            {
            case SocketBox::Type::TCP:
            case SocketBox::Type::UDP:
                {
                    bool Result = (CurSocketBox->m_socket->error() == QAbstractSocket::UnknownSocketError);
                    if(CurSocketBox->m_socket->state() == QAbstractSocket::ConnectedState)
                    {
                        CurSocketBox->m_socket->disconnectFromHost();
                        Result &= (CurSocketBox->m_socket->state() == QAbstractSocket::UnconnectedState ||
                            CurSocketBox->m_socket->waitForDisconnected(timeout));
                    }
                    SocketBox::Remove(socket);
                    return Result;
                }
                break;
            case SocketBox::Type::WS:
            case SocketBox::Type::WSS:
                {
                    bool Result = (CurSocketBox->m_wsocket->error() == QAbstractSocket::UnknownSocketError);
                    if(CurSocketBox->m_wsocket->state() == QAbstractSocket::ConnectedState)
                        CurSocketBox->m_wsocket->disconnect();
                    SocketBox::Remove(socket);
                    return Result;
                }
                break;
            }
            return false;
        }

        bool Platform::Socket::Connect(id_socket socket, chars domain, uint16 port, sint32 timeout)
        {
            SocketBox* CurSocketBox = SocketBox::Access(socket);
            if(!CurSocketBox) return false;

            ConnectAsync(socket, domain, port);
            switch(CurSocketBox->m_type)
            {
            case SocketBox::Type::TCP:
                {
                    bool Result = CurSocketBox->m_socket->waitForConnected(timeout);
                    BOSS_TRACE("Connect-TCP(%s:%d)%s", domain, (sint32) port, Result? "" : " - Failed");
                    return Result;
                }
                break;
            case SocketBox::Type::UDP:
                {
                    BOSS_TRACE("Connect-UDP(%s:%d)", domain, (sint32) port);
                    return true;
                }
                break;
            case SocketBox::Type::WS:
            case SocketBox::Type::WSS:
                {
                    bool Result = true;
                    const uint64 WaitForMsec = Platform::Utility::CurrentTimeMsec() + timeout;
                    while(CurSocketBox->m_wsocket->state() != QAbstractSocket::ConnectedState)
                    {
                        Platform::Utility::Sleep(1, false, true, false);
                        if(WaitForMsec < Platform::Utility::CurrentTimeMsec())
                        {
                            Result = false;
                            break;
                        }
                    }
                    BOSS_TRACE("Connect-WS(%s:%d)%s", domain, (sint32) port, Result? "" : " - Failed");
                    return Result;
                }
                break;
            }
            return false;
        }

        void Platform::Socket::ConnectAsync(id_socket socket, chars domain, uint16 port)
        {
            SocketBox* CurSocketBox = SocketBox::Access(socket);
            if(CurSocketBox && CurSocketBox->m_wsocket)
            {
                const QString Domain = QString::fromUtf8(domain? domain : "");
                const bool FullUrl = (port == 0 && (Domain.startsWith("ws://") || Domain.startsWith("wss://")));
                if(FullUrl || CurSocketBox->m_wmessage_mode)
                {
                    const auto Scheme = (CurSocketBox->m_type == SocketBox::Type::WSS)? "wss" : "ws";
                    if(CurSocketBox->m_wmessage_mode)
                    {
                        CurSocketBox->m_wsocket->abort();
                        CurSocketBox->m_wmessages.clear();
                        CurSocketBox->m_wmessage_bytes = 0;
                        CurSocketBox->m_wmessage_error = false;
                    }
                    QUrl Url;
                    if(FullUrl) Url = QUrl(Domain, QUrl::StrictMode);
                    else
                    {
                        if(port == 0) return;
                        Url.setScheme(Scheme);
                        Url.setHost(Domain);
                        Url.setPort(port);
                    }
                    if(!Url.isValid() || Url.host().isEmpty() || Url.hasFragment() ||
                        !Url.userInfo().isEmpty() || Url.scheme() != Scheme)
                        return;
                    CurSocketBox->m_wsocket->open(Url);
                    return;
                }
            }
            if(CurSocketBox)
            switch(CurSocketBox->m_type)
            {
            case SocketBox::Type::TCP:
                {
                    CurSocketBox->m_socket->connectToHost(QString::fromUtf8(domain, -1), port);
                }
                break;
            case SocketBox::Type::UDP:
                {
                    // GetHostByName를 사용하지 않고 빠르게 IP구하기
                    sint32 FastIP[4] = {0, 0, 0, 0};
                    sint32 FastIPFocus = 0;
                    for(chars DomainFocus = domain; *DomainFocus != '\0'; ++DomainFocus)
                    {
                        if('0' <= *DomainFocus && *DomainFocus <= '9')
                        {
                            FastIP[FastIPFocus] = FastIP[FastIPFocus] * 10;
                            FastIP[FastIPFocus] += *DomainFocus - '0';
                            if(FastIP[FastIPFocus] <= 255)
                                continue;
                        }
                        else if(*DomainFocus == '.' && ++FastIPFocus < 4)
                            continue;
                        FastIPFocus = -1;
                        break;
                    }

                    if(FastIPFocus == 3)
                    {
                        quint32 ip4Address =
                            ((FastIP[0] & 0xFF) << 24) |
                            ((FastIP[1] & 0xFF) << 16) |
                            ((FastIP[2] & 0xFF) <<  8) |
                            ((FastIP[3] & 0xFF) <<  0);
                        CurSocketBox->m_udpip.setAddress(ip4Address);
                    }
                    else
                    {
                        Hostent* CurHostent = (Hostent*) GetHostByName(domain);
                        quint32 ip4Address = *((quint32*) CurHostent->h_addr_list[0]);
                        CurSocketBox->m_udpip.setAddress(ip4Address);
                    }
                    CurSocketBox->m_udpport = port;
                }
                break;
            case SocketBox::Type::WS:
                {
                    const String UrlText = String::Format("ws://%s:%d", domain, (sint32) port);
                    CurSocketBox->m_wsocket->open(QUrl((chars) UrlText));
                }
                break;
            case SocketBox::Type::WSS:
                {
                    const String UrlText = String::Format("wss://%s:%d", domain, (sint32) port);
                    CurSocketBox->m_wsocket->open(QUrl((chars) UrlText));
                    #ifndef QT_NO_SSL
                        CurSocketBox->m_wsocket->ignoreSslErrors();
                    #endif
                }
                break;
            }
        }

        bool Platform::Socket::IsConnected(id_socket socket)
        {
            SocketBox* CurSocketBox = SocketBox::Access(socket);
            if(CurSocketBox)
            switch(CurSocketBox->m_type)
            {
            case SocketBox::Type::TCP:
                return (CurSocketBox->m_socket->state() == QAbstractSocket::ConnectedState);
            case SocketBox::Type::UDP:
                return true;
            case SocketBox::Type::WS:
            case SocketBox::Type::WSS:
                return (CurSocketBox->m_wsocket->state() == QAbstractSocket::ConnectedState);
            }
            return false;
        }

        bool Platform::Socket::Disconnect(id_socket socket, sint32 timeout)
        {
            SocketBox* CurSocketBox = SocketBox::Access(socket);
            if(!CurSocketBox) return false;

            switch(CurSocketBox->m_type)
            {
            case SocketBox::Type::TCP:
                {
                    CurSocketBox->m_socket->abort();
                    bool Result = (CurSocketBox->m_socket->state() == QAbstractSocket::UnconnectedState ||
                        CurSocketBox->m_socket->waitForDisconnected(timeout));
                    BOSS_TRACE("Disconnect-TCP()%s", Result? "" : " - Failed");
                    return Result;
                }
                break;
            case SocketBox::Type::UDP:
                {
                    CurSocketBox->m_udpip.clear();
                    CurSocketBox->m_udpport = 0;
                    BOSS_TRACE("Disconnect-UDP()");
                    return true;
                }
                break;
            case SocketBox::Type::WS:
            case SocketBox::Type::WSS:
                {
                    CurSocketBox->m_wsocket->abort();
                    BOSS_TRACE("Disconnect-WS()");
                    return true;
                }
                break;
            }
            return false;
        }

        bool Platform::Socket::BindForUdp(id_socket socket, uint16 port, sint32 timeout)
        {
            SocketBox* CurSocketBox = SocketBox::Access(socket);
            if(!CurSocketBox) return false;

            switch(CurSocketBox->m_type)
            {
            case SocketBox::Type::UDP:
                {
                    auto UdpSocket = (QUdpSocket*) CurSocketBox->m_socket;
                    bool Result = UdpSocket->bind(port);
                    BOSS_TRACE("BindForUdp-UDP()%s", Result? "" : " - Failed");
                    return Result;
                }
                break;
            }
            return false;
        }

        sint32 Platform::Socket::RecvAvailable(id_socket socket)
        {
            SocketBox* CurSocketBox = SocketBox::Access(socket);
            if(!CurSocketBox) return -1;
            if(CurSocketBox->m_wmessage_mode)
            {
                if(CurSocketBox->m_wmessage_error) return -2;
                if(!CurSocketBox->m_wmessages.empty())
                    return (sint32) CurSocketBox->m_wmessages.front().data.size();
                return (CurSocketBox->m_wsocket->state() == QAbstractSocket::UnconnectedState)? -1 : 0;
            }
            if(!CurSocketBox->CheckState("RecvAvailable")) return -1;

            switch(CurSocketBox->m_type)
            {
            case SocketBox::Type::TCP:
                {
                    return CurSocketBox->m_socket->bytesAvailable();
                }
                break;
            case SocketBox::Type::UDP:
                {
                    auto UdpSocket = (QUdpSocket*) CurSocketBox->m_socket;
                    return (UdpSocket->hasPendingDatagrams())? UdpSocket->pendingDatagramSize() : 0;
                }
                break;
            case SocketBox::Type::WS:
            case SocketBox::Type::WSS:
                {
                    return CurSocketBox->m_wbytes.length();
                }
                break;
            }
            return -1;
        }

        sint32 Platform::Socket::Recv(id_socket socket, uint08* data, sint32 size, sint32 timeout, ip4address* ip_udp, uint16* port_udp, bool* utf8)
        {
            if(utf8) *utf8 = false;
            SocketBox* CurSocketBox = SocketBox::Access(socket);
            if(!CurSocketBox) return -1;
            if(CurSocketBox->m_wmessage_mode)
            {
                if(CurSocketBox->m_wmessage_error) return -2;
                if(size < 0 || (0 < size && !data)) return -1;
                if(CurSocketBox->m_wmessages.empty())
                    return (CurSocketBox->m_wsocket->state() == QAbstractSocket::UnconnectedState)? -1 : 0;
                auto& Message = CurSocketBox->m_wmessages.front();
                const sint32 Size = Math::Min(size, (sint32) Message.data.size());
                if(utf8) *utf8 = Message.utf8;
                if(0 < Size)
                {
                    Memory::Copy(data, Message.data.constData(), Size);
                    Message.data.remove(0, Size);
                    CurSocketBox->m_wmessage_bytes -= Size;
                    if(Message.data.isEmpty()) CurSocketBox->m_wmessages.pop_front();
                }
                return Size;
            }
            if(!CurSocketBox->CheckState("Recv")) return -1;

            sint32 Result = -1;
            switch(CurSocketBox->m_type)
            {
            case SocketBox::Type::TCP:
                {
                    if(CurSocketBox->m_socket->bytesAvailable() == 0 &&
                        !CurSocketBox->m_socket->waitForReadyRead(timeout))
                    {
                        BOSS_TRACE("Recv-TCP(-10035) - WSAEWOULDBLOCK");
                        return -10035; // WSAEWOULDBLOCK
                    }
                    Result = CurSocketBox->m_socket->read((char*) data, size);
                    BOSS_TRACE("Recv-TCP(%d)%s", Result, (0 <= Result)? "" : " - Failed");
                }
                break;
            case SocketBox::Type::UDP:
                {
                    auto UdpSocket = (QUdpSocket*) CurSocketBox->m_socket;
                    if(ip_udp || port_udp)
                    {
                        QHostAddress GetIP;
                        quint16 GetPort = 0;
                        Result = UdpSocket->readDatagram((char*) data, size, &GetIP, &GetPort);
                        if(ip_udp)
                        {
                            auto IPv4Address = GetIP.toIPv4Address();
                            ip_udp->ip[0] = (IPv4Address >> 24) & 0xFF;
                            ip_udp->ip[1] = (IPv4Address >> 16) & 0xFF;
                            ip_udp->ip[2] = (IPv4Address >>  8) & 0xFF;
                            ip_udp->ip[3] = (IPv4Address >>  0) & 0xFF;
                        }
                        if(port_udp) *port_udp = GetPort;
                    }
                    else Result = UdpSocket->readDatagram((char*) data, size);
                    BOSS_TRACE("Recv-UDP(%d)%s", Result, (0 <= Result)? "" : " - Failed");
                }
                break;
            case SocketBox::Type::WS:
            case SocketBox::Type::WSS:
                {
                    Result = Math::Min(size, CurSocketBox->m_wbytes.size());
                    Memory::Copy(data, CurSocketBox->m_wbytes.constData(), Result);
                    CurSocketBox->m_wbytes.remove(0, Result);
                }
                break;
            }
            return Result;
        }

        sint32 Platform::Socket::Send(id_socket socket, bytes data, sint32 size, sint32 timeout, bool utf8)
        {
            SocketBox* CurSocketBox = SocketBox::Access(socket);
            if(!CurSocketBox || !CurSocketBox->CheckState("Send"))
                return -1;

            switch(CurSocketBox->m_type)
            {
            case SocketBox::Type::TCP:
                {
                    if(CurSocketBox->m_socket->write((chars) data, size) < size ||
                        !CurSocketBox->m_socket->waitForBytesWritten(timeout))
                    {
                        BOSS_TRACE("Send-TCP(-1) - Failed");
                        return -1;
                    }
                    BOSS_TRACE("Send-TCP(%d)", size);
                }
                break;
            case SocketBox::Type::UDP:
                {
                    auto UdpSocket = (QUdpSocket*) CurSocketBox->m_socket;
                    if(UdpSocket->writeDatagram((chars) data, size, CurSocketBox->m_udpip, CurSocketBox->m_udpport) < size)
                    {
                        BOSS_TRACE("Send-UDP(-1) - Failed");
                        return -1;
                    }
                    BOSS_TRACE("Send-UDP(%d)", size);
                }
                break;
            case SocketBox::Type::WS:
            case SocketBox::Type::WSS:
                {
                    if(utf8)
                    {
                        if(CurSocketBox->m_wsocket->sendTextMessage(QString::fromUtf8((chars) data, size)) != size)
                        {
                            BOSS_TRACE("Send-WS-Text(-1) - Failed");
                            return -1;
                        }
                        BOSS_TRACE("Send-WS-Text(%d)", size);
                    }
                    else
                    {
                        if(CurSocketBox->m_wsocket->sendBinaryMessage(QByteArray((chars) data, size)) != size)
                        {
                            BOSS_TRACE("Send-WS-Binary(-1) - Failed");
                            return -1;
                        }
                        BOSS_TRACE("Send-WS-Binary(%d)", size);
                    }
                }
                break;
            }
            return size;
        }

        void* Platform::Socket::GetHostByName(chars name)
        {
            const QHostInfo& HostInfo = QHostInfo::fromName(name);
            const sint32 HostAddressCount = HostInfo.addresses().size();
            if(HostAddressCount == 0) return nullptr;

            Hostent& LastHostent = *BOSS_STORAGE_SYS(Hostent);
            LastHostent.Clear();

            // h_name
            String HostName = HostInfo.hostName().toUtf8().constData();
            char* NewName = new char[HostName.Length() + 1];
            Memory::Copy(NewName, (chars) HostName, HostName.Length() + 1);
            LastHostent.h_name = NewName;

            // h_addr_list
            LastHostent.h_addr_list = new bytes[HostAddressCount + 1];
            LastHostent.h_addr_list[HostAddressCount] = nullptr;
            for(sint32 i = 0; i < HostAddressCount; ++i)
            {
                const QHostAddress& CurAddress = HostInfo.addresses().at(i);
                const uint32 IPv4 = CurAddress.toIPv4Address();
                uint08* NewIPv4 = new uint08[4];
                Memory::Copy(NewIPv4, &IPv4, 4);
                LastHostent.h_addr_list[i] = NewIPv4;
            }
            return &LastHostent;
        }

        void* Platform::Socket::GetServByName(chars name, chars proto)
        {
            Servent& LastServent = *BOSS_STORAGE_SYS(Servent);
            LastServent.Clear();

            if(!LastServent.s_name)
            {
                // s_name
                String ServName = name;
                char* NewName = new char[ServName.Length() + 1];
                Memory::Copy(NewName, (chars) ServName, ServName.Length() + 1);
                LastServent.s_name = NewName;

                // s_port
                LastServent.s_port = (sint16) Parser(ServName).ReadInt();
            }
            return &LastServent;
        }

        ip4address Platform::Socket::GetLocalAddress(ip6address* ip6)
        {
            ip4address Result;
            Result.ip[0] = 127;
            Result.ip[1] = 0;
            Result.ip[2] = 0;
            Result.ip[3] = 1;
            #if !BOSS_WASM
                for(const QHostAddress& CurAddress : QNetworkInterface::allAddresses())
                {
                    if(CurAddress != QHostAddress(QHostAddress::LocalHost))
                    {
                        if(CurAddress.protocol() == QAbstractSocket::IPv4Protocol)
                        {
                            auto IPv4Address = CurAddress.toIPv4Address();
                            Result.ip[0] = (IPv4Address >> 24) & 0xFF;
                            Result.ip[1] = (IPv4Address >> 16) & 0xFF;
                            Result.ip[2] = (IPv4Address >>  8) & 0xFF;
                            Result.ip[3] = (IPv4Address >>  0) & 0xFF;
                            if(Result.ip[0] == 192 && Result.ip[1] == 168 && Result.ip[2] == 0) // 우선처리
                                break;
                        }
                        else if(ip6 && CurAddress.protocol() == QAbstractSocket::IPv6Protocol)
                        {
                            auto IPv6Address = CurAddress.toIPv6Address();
                            *ip6 = *((ip6address*) &IPv6Address);
                        }
                    }
                }
            #endif
            return Result;
        }

        ip4address Platform::Socket::GetPublicAddress(chars ipservice)
        {
            ip4address Result;
            Result.ip[0] = 127;
            Result.ip[1] = 0;
            Result.ip[2] = 0;
            Result.ip[3] = 1;
            #if !BOSS_WASM
                QNetworkAccessManager Manager;
                QEventLoop Loop;
                QTimer Timer;
                QNetworkRequest Request {QUrl(ipservice)};
                QNetworkReply* Reply = Manager.get(Request);

                Timer.setSingleShot(true);
                QObject::connect(&Timer, &QTimer::timeout, [&]()
                {
                    if(Reply && Reply->isRunning())
                        Reply->abort();
                    Loop.quit();
                });
                QObject::connect(Reply, &QNetworkReply::finished, &Loop, &QEventLoop::quit);
                Timer.start(5000);
                Loop.exec();

                if(Reply->error() == QNetworkReply::NoError)
                {
                    const QString Text = QString::fromUtf8(Reply->readAll()).trimmed();
                    const QStringList Parts = Text.split('.');

                    if(Parts.count() == 4)
                    {
                        bool Ok0 = false, Ok1 = false, Ok2 = false, Ok3 = false;
                        const int A = Parts[0].toInt(&Ok0);
                        const int B = Parts[1].toInt(&Ok1);
                        const int C = Parts[2].toInt(&Ok2);
                        const int D = Parts[3].toInt(&Ok3);
                        if(Ok0 && Ok1 && Ok2 && Ok3 &&
                            0 <= A && A <= 255 &&
                            0 <= B && B <= 255 &&
                            0 <= C && C <= 255 &&
                            0 <= D && D <= 255)
                        {
                            Result.ip[0] = (uint08) A;
                            Result.ip[1] = (uint08) B;
                            Result.ip[2] = (uint08) C;
                            Result.ip[3] = (uint08) D;
                        }
                    }
                }
                Reply->deleteLater();
            #endif
            return Result;
        }

        bool Platform::Socket::ConnectWifi(chars ssid, chars password)
        {
            if(g_window)
                return g_window->ConnectWifi(ssid, password);
            return false;
        }

        bool Platform::Socket::DisconnectWifi()
        {
            if(g_window)
                return g_window->DisconnectWifi();
            return false;
        }

        ////////////////////////////////////////////////////////////////////////////////
        // SERVER
        ////////////////////////////////////////////////////////////////////////////////
        id_server Platform::Server::CreateTCP(bool sizefield)
        {
            auto NewServer = (TCPServerClass*) Buffer::AllocNoConstructorOnce<TCPServerClass>(BOSS_DBG 1);
            BOSS_CONSTRUCTOR(NewServer, 0, TCPServerClass, sizefield);
            return (id_server)(ServerClass*) NewServer;
        }

        id_server Platform::Server::CreateWS(chars name, bool use_wss)
        {
            auto NewServer = (WSServerClass*) Buffer::AllocNoConstructorOnce<WSServerClass>(BOSS_DBG 1);
            BOSS_CONSTRUCTOR(NewServer, 0, WSServerClass, name, use_wss);
            return (id_server)(ServerClass*) NewServer;
        }

        void Platform::Server::Release(id_server server)
        {
            Buffer::Free((buffer) server);
        }

        bool Platform::Server::Listen(id_server server, uint16 port)
        {
            if(auto CurAgent = (ServerClass*) server)
                return CurAgent->Listen(port);
            return false;
        }

        bool Platform::Server::TryNextPacket(id_server server)
        {
            if(auto CurAgent = (ServerClass*) server)
                return CurAgent->TryPacket();
            return false;
        }

        packettype Platform::Server::GetPacketType(id_server server)
        {
            if(auto CurAgent = (ServerClass*) server)
            {
                auto FocusedPacket = CurAgent->GetFocusedPacket();
                return FocusedPacket->Type;
            }
            return packettype_null;
        }

        sint32 Platform::Server::GetPacketPeerID(id_server server)
        {
            if(auto CurAgent = (ServerClass*) server)
            {
                auto FocusedPacket = CurAgent->GetFocusedPacket();
                return FocusedPacket->PeerID;
            }
            return -1;
        }

        bytes Platform::Server::GetPacketBuffer(id_server server, sint32* getsize)
        {
            if(auto CurAgent = (ServerClass*) server)
            {
                auto FocusedPacket = CurAgent->GetFocusedPacket();
                if(getsize) *getsize = Buffer::CountOf(FocusedPacket->Buffer);
                return (bytes) FocusedPacket->Buffer;
            }
            return nullptr;
        }

        bool Platform::Server::SendToPeer(id_server server, sint32 peerid, const void* buffer, sint32 buffersize, bool utf8)
        {
            if(auto CurAgent = (ServerClass*) server)
                return CurAgent->SendPacket(peerid, buffer, buffersize, utf8);
            return false;
        }

        bool Platform::Server::KickPeer(id_server server, sint32 peerid)
        {
            if(auto CurAgent = (ServerClass*) server)
                return CurAgent->KickPeer(peerid);
            return false;
        }

        bool Platform::Server::GetPeerInfo(id_server server, sint32 peerid, ip4address* ip4, ip6address* ip6, uint16* port)
        {
            if(auto CurAgent = (ServerClass*) server)
                return CurAgent->GetPeerAddress(peerid, ip4, ip6, port);
            return false;
        }

        ////////////////////////////////////////////////////////////////////////////////
        // PIPE
        ////////////////////////////////////////////////////////////////////////////////
        id_pipe Platform::Pipe::Open(chars name, EventCB cb, payload data)
        {
            // 서버
            SharedMemoryClass* Semaphore = new SharedMemoryClass(name);
            if(!Semaphore->attach() && Semaphore->create(1))
            {
                QLocalServer* NewServer = new QLocalServer();
                if(NewServer->listen(name))
                    return (id_pipe)(PipeClass*) new PipeServerClass(NewServer, Semaphore, cb, data);
                delete NewServer;
            }
            delete Semaphore;

            // 클라이언트
            Semaphore = new SharedMemoryClass((chars) (String(name) + ".client"));
            if(!Semaphore->attach() && Semaphore->create(1))
                return (id_pipe)(PipeClass*) new PipeClientClass(name, Semaphore, cb, data);
            delete Semaphore;
            return nullptr;
        }

        void Platform::Pipe::Close(id_pipe pipe)
        {
            auto OldPipe = (PipeClass*) pipe;
            delete OldPipe;
        }

        bool Platform::Pipe::IsServer(id_pipe pipe)
        {
            auto CurPipe = (PipeClass*) pipe;
            if(!CurPipe) return false;
            return CurPipe->IsServer();
        }

        ConnectStatus Platform::Pipe::Status(id_pipe pipe)
        {
            auto CurPipe = (PipeClass*) pipe;
            if(!CurPipe) return CS_Disconnected;
            return CurPipe->Status();
        }

        sint32 Platform::Pipe::RecvAvailable(id_pipe pipe)
        {
            auto CurPipe = (PipeClass*) pipe;
            if(!CurPipe) return 0;
            return CurPipe->RecvAvailable();
        }

        sint32 Platform::Pipe::Recv(id_pipe pipe, uint08* data, sint32 size)
        {
            auto CurPipe = (PipeClass*) pipe;
            if(!CurPipe) return 0;
            return CurPipe->Recv(data, size);
        }

        const Context* Platform::Pipe::RecvJson(id_pipe pipe)
        {
            auto CurPipe = (PipeClass*) pipe;
            if(!CurPipe) return nullptr;
            return CurPipe->RecvJson();
        }

        bool Platform::Pipe::Send(id_pipe pipe, bytes data, sint32 size)
        {
            auto CurPipe = (PipeClass*) pipe;
            if(!CurPipe) return false;
            return CurPipe->Send(data, size);
        }

        bool Platform::Pipe::SendJson(id_pipe pipe, const String& json)
        {
            auto CurPipe = (PipeClass*) pipe;
            if(!CurPipe) return false;
            return CurPipe->SendJson(json);
        }

        ////////////////////////////////////////////////////////////////////////////////
        // WEB
        ////////////////////////////////////////////////////////////////////////////////
        h_web Platform::Web::Create(chars url, sint32 width, sint32 height, bool clearcookies, EventCB cb, payload data)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return h_web::null();
        }

        void Platform::Web::Release(h_web web)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Web::Reload(h_web web, chars url)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        bool Platform::Web::NowLoading(h_web web, float* rate)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        bool Platform::Web::Resize(h_web web, sint32 width, sint32 height)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        void Platform::Web::SendTouchEvent(h_web web, TouchType type, sint32 x, sint32 y)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Web::SendKeyEvent(h_web web, sint32 code, chars text, bool pressed)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Web::CallJSFunction(h_web web, chars script, sint32 matchid)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        id_texture_read Platform::Web::GetPageTexture(h_web web)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_image_read Platform::Web::GetPageImage(h_web web)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_bitmap_read Platform::Web::GetPageBitmap(h_web web, orientationtype ori)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        h_web_native Platform::Web::CreateNative(chars url, bool clearcookies, EventCB cb, payload data)
        {
            return PlatformImpl::Wrap::Web_CreateNative(url, clearcookies, cb, data);
        }

        void Platform::Web::ReleaseNative(h_web_native web_native)
        {
            PlatformImpl::Wrap::Web_ReleaseNative(web_native);
        }

        void Platform::Web::ReloadNative(h_web_native web_native, chars url)
        {
            PlatformImpl::Wrap::Web_ReloadNative(web_native, url);
        }

        ////////////////////////////////////////////////////////////////////////////////
        // PURCHASE
        ////////////////////////////////////////////////////////////////////////////////
        id_purchase Platform::Purchase::Open(chars name, PurchaseType type)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        void Platform::Purchase::Close(id_purchase purchase)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        bool Platform::Purchase::IsPurchased(id_purchase purchase)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        bool Platform::Purchase::Purchasing(id_purchase purchase, PurchaseCB cb)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        ////////////////////////////////////////////////////////////////////////////////
        // BLUETOOTH
        ////////////////////////////////////////////////////////////////////////////////
        void Platform::Bluetooth::SearchingDeviceBegin()
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Bluetooth::SearchingDeviceEnd()
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Bluetooth::SearchingServiceBegin(chars deviceaddress, Strings uuidfilters)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Bluetooth::SearchingServiceEnd()
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        id_bluetooth Platform::Bluetooth::CreateServer(chars service, chars uuid, bool ble)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_bluetooth Platform::Bluetooth::CreateClient(chars uuid)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        void Platform::Bluetooth::Release(id_bluetooth bluetooth)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        bool Platform::Bluetooth::Connected(id_bluetooth bluetooth)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        sint32 Platform::Bluetooth::ReadAvailable(id_bluetooth bluetooth)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Bluetooth::Read(id_bluetooth bluetooth, uint08* data, const sint32 size)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return -1;
        }

        bool Platform::Bluetooth::Write(id_bluetooth bluetooth, bytes data, const sint32 size)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        void Platform::Bluetooth::Content::MusicPlayWithSelector()
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Bluetooth::Content::MusicStop()
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        void Platform::Bluetooth::Content::SetVolume(float value)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        ////////////////////////////////////////////////////////////////////////////////
        // SERIAL
        ////////////////////////////////////////////////////////////////////////////////
        Strings Platform::Serial::GetAllNames(String* spec)
        {
            #if defined(QT_HAVE_SERIALPORT) || BOSS_WASM
                return SerialClass::EnumDevice(spec);
            #endif
            return Strings();
        }

        void Platform::Serial::AttachOnce()
        {
            #if BOSS_WASM
                SerialClass::AttachOnce();
            #endif
        }

        id_serial Platform::Serial::Open(chars name, sint32 baudrate, SerialDecodeCB dec, SerialEncodeCB enc)
        {
            #if defined(QT_HAVE_SERIALPORT) || BOSS_WASM
                SerialClass* NewSerial = new SerialClass(name, baudrate);
                if(NewSerial->IsValid())
                    return (id_serial) NewSerial;
                delete NewSerial;
            #endif
            return nullptr;
        }

        void Platform::Serial::Close(id_serial serial)
        {
            #if defined(QT_HAVE_SERIALPORT) || BOSS_WASM
                delete (SerialClass*) serial;
            #endif
        }

        bool Platform::Serial::Connected(id_serial serial)
        {
            #if defined(QT_HAVE_SERIALPORT) || BOSS_WASM
                if(serial)
                {
                    SerialClass* CurSerial = (SerialClass*) serial;
                    return CurSerial->Connected();
                }
            #endif
            return false;
        }

        bool Platform::Serial::ReadReady(id_serial serial, sint32* gettype)
        {
            #if defined(QT_HAVE_SERIALPORT) || BOSS_WASM
                if(serial)
                {
                    SerialClass* CurSerial = (SerialClass*) serial;
                    return CurSerial->ReadReady();
                }
            #endif
            return false;
        }

        sint32 Platform::Serial::ReadAvailable(id_serial serial)
        {
            #if defined(QT_HAVE_SERIALPORT) || BOSS_WASM
                if(serial)
                {
                    SerialClass* CurSerial = (SerialClass*) serial;
                    return CurSerial->ReadAvailable();
                }
            #endif
            return 0;
        }

        sint32 Platform::Serial::Read(id_serial serial, chars format, ...)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Serial::Write(id_serial serial, chars format, ...)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Serial::ReadData(id_serial serial, uint08* data, const sint32 size)
        {
            #if defined(QT_HAVE_SERIALPORT) || BOSS_WASM
                if(serial)
                {
                    SerialClass* CurSerial = (SerialClass*) serial;
                    return CurSerial->ReadData(data, size);
                }
            #endif
            return 0;
        }

        bool Platform::Serial::WriteData(id_serial serial, bytes data, const sint32 size)
        {
            #if defined(QT_HAVE_SERIALPORT) || BOSS_WASM
                if(serial)
                {
                    SerialClass* CurSerial = (SerialClass*) serial;
                    CurSerial->WriteData(data, size);
                    return true;
                }
            #endif
            return false;
        }

        void Platform::Serial::WriteFlush(id_serial serial, sint32 type)
        {
            #if defined(QT_HAVE_SERIALPORT) || BOSS_WASM
                if(serial)
                {
                    SerialClass* CurSerial = (SerialClass*) serial;
                    CurSerial->WriteFlush();
                }
            #endif
        }

        ////////////////////////////////////////////////////////////////////////////////
        // CAMERA
        ////////////////////////////////////////////////////////////////////////////////
        Strings Platform::Camera::GetAllNames(String* spec)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return Strings();
        }

        id_camera Platform::Camera::Open(chars name, sint32 width, sint32 height)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        void Platform::Camera::Close(id_camera camera)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        id_camera Platform::Camera::Clone(id_camera camera)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        void Platform::Camera::Capture(id_camera camera, bool preview, bool needstop)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        id_texture Platform::Camera::CloneCapturedTexture(id_camera camera, bool bitmapcache)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_image_read Platform::Camera::LastCapturedImage(id_camera camera, sint32 maxwidth, sint32 maxheight, sint32 rotate)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        id_bitmap_read Platform::Camera::LastCapturedBitmap(id_camera camera, orientationtype ori)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        size64 Platform::Camera::LastCapturedSize(id_camera camera)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return {0, 0};
        }

        uint64 Platform::Camera::LastCapturedTimeMsec(id_camera camera, sint32* avgmsec)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Camera::TotalPictureShotCount(id_camera camera)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Camera::TotalPreviewShotCount(id_camera camera)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        ////////////////////////////////////////////////////////////////////////////////
        // MICROPHONE
        ////////////////////////////////////////////////////////////////////////////////
        Strings Platform::Microphone::GetAllNames(String* spec)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return Strings();
        }

        id_microphone Platform::Microphone::Open(chars name, sint32 samplerate, sint32 channelcount, sint32 maxqueue)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }

        void Platform::Microphone::Close(id_microphone microphone)
        {
            BOSS_ASSERT("Further development is needed.", false);
        }

        sint32 Platform::Microphone::GetBitRate(id_microphone microphone)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Microphone::GetChannel(id_microphone microphone)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        sint32 Platform::Microphone::GetSampleRate(id_microphone microphone)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return 0;
        }

        bool Platform::Microphone::TryNextSound(id_microphone microphone)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return false;
        }

        const float* Platform::Microphone::GetSoundData(id_microphone microphone, sint32* count, sint32* channel, uint64* timems)
        {
            BOSS_ASSERT("Further development is needed.", false);
            return nullptr;
        }
    }

#endif
