#pragma once
#include <platform/boss_platform.hpp>

namespace BOSS
{
    namespace PlatformImpl
    {
        // Backend-independent, viewport-local compositor. All pixels use premultiplied ARGB32.
        class DepthScene
        {
        public:
            DepthScene() = default;
            ~DepthScene();
            DepthScene(const DepthScene&) = delete;
            DepthScene& operator=(const DepthScene&) = delete;

            bool Reset(const rect128& viewportPx);
            const rect128& Viewport() const {return mViewport;}
            const uint32* Pixels() const {return mPixels;}

            // Backends rasterize and clip to the viewport before calling Add or Filter.
            // Strides are in pixels. Add accepts nondecreasing orders (including ties).
            bool Add(sint32 order, sint32 x, sint32 y, sint32 width, sint32 height,
                const uint32* pixels, sint32 stride);
            void Filter(sint32 afterStatic, sint32 x, sint32 y, sint32 width, sint32 height,
                uint32* pixels, sint32 stride) const;

        private:
            struct Visibility;
            struct Layer;
            bool ContainsRaster(sint32 x, sint32 y, sint32 width, sint32 height, sint32 stride) const;
            bool ReserveLayers(uint64 additional);

            rect128 mViewport = {};
            sint32 mWidth = 0, mHeight = 0, mLastOrder = -1;
            uint32* mPixels = nullptr;
            Visibility* mVisibility = nullptr;
            Layer* mLayers = nullptr;
            uint32 mLayerCount = 0, mLayerCapacity = 0;
        };

        // 일반함수와 전역인스턴스
        namespace Core
        {
            void FlushProcedure();
            bool CallProcedures(sint32 msec);
            String NormalPath(chars itemname, bool QCodeTest = true);
            WString NormalPathW(wchars itemname, bool QCodeTest = true);
            void SetRoot(sint32 i, chars dirname);
            String GetCopiedRoot(sint32 i);

            extern View::CreatorCB g_Creator;
        }

        // 현재 렌더링 백엔드가 제공하는 깊이 장면. 픽셀 합성 규칙은 공통 DepthScene이 담당합니다.
        class DepthSceneDevice
        {
        public:
            virtual ~DepthSceneDevice() = default;
            virtual bool Reset(const rect128& viewportPx) = 0;
            virtual bool AddImage(sint32 staticOrder, id_image_read image,
                const rect128f& src, const rect128f& dst, float opacity) = 0;
            virtual void Draw() const = 0;
            virtual void DrawSprite(sint32 afterStatic, id_image_read image,
                const rect128f& src, const rect128f& dst, float opacity) const = 0;
        };

        // 래핑함수
        namespace Wrap
        {
            sint32 AddProcedure(ProcedureCB cb, payload data, sint32 msec);
            void SubProcedure(sint32 id);
            void SetUserEventListener(chars event, UserEventCB cb, payload data);
            void ClearUserEventListener(chars event);
            void SendUserEvent(chars event, chars args);

            String Utility_GetThisWebPageUrl();
            bool Utility_OpenWebPage(chars url, chars target);
            bool Utility_CreateDesktopShortcut(chars title, chars key, chars value, bytes png, sint32 pngsize, chars extrakey, chars extravalue);
            chars Utility_GetOSName();
            sint32 Utility_EnumPrograms(Context& programs, bool visible_only);
            chars Utility_GetDeviceID();
            sint64 Utility_CurrentAvailableMemory(sint64* totalbytes);
            double Utility_CurrentTrafficCPU();
            chars Utility_GetTimeRTC(chars devicepath, sint32* sec, sint32* min, sint32* hour, sint32* day, sint32* month, sint32* year, sint32* weekday);

            void Option_SetOptionFlag(chars name, bool flag);
            bool Option_GetOptionFlag(chars name);
            Strings Option_GetOptionFlagNames();
            void Option_SetOptionText(chars name, chars text);
            chars Option_GetOptionText(chars name);
            Strings Option_GetOptionTextNames();
            void Option_SetOptionPayload(chars name, payload data);
            payload Option_GetOptionPayload(chars name);
            Strings Option_GetOptionPayloadNames();

            bool Popup_FileDialog(DialogShellType type, String& path, String* shortpath, chars title, wchars filters, sint32* filterresult);
            sint32 Popup_MessageDialog(chars title, chars text, DialogButtonType type);
            void Popup_ProgramDialog(chars exepath, chars args, bool admin, bool hide, chars dirpath, ublock* getpid = nullptr);
            void Popup_KillProgramDialog(ublock pid);
            sint64 Popup_FindWindowHandle(chars titlename);
            bool Popup_MoveWindow(sint64 hwnd, sint32 left, sint32 top, sint32 right, sint32 bottom, bool repaint);
            bool Popup_MoveWindowGroup(sint64s windowparams);
            bool Popup_MoveWindowGroupCaptured(sint64s windowparams, bool release);

            void Graphics_RemoveDepthScene(id_depthscene scene);
            bool Graphics_ResetDepthScene(id_depthscene scene, const rect128& viewportPx);
            bool Graphics_AddDepthSceneImage(id_depthscene scene, sint32 staticOrder, id_image_read image,
                const rect128f& src, const rect128f& dst, float opacity);
            void Graphics_DrawDepthScene(id_depthscene_read scene);
            void Graphics_DrawDepthSceneSprite(id_depthscene_read scene, sint32 afterStatic, id_image_read image,
                const rect128f& src, const rect128f& dst, float opacity);

            void File_SetAttributeHidden(wchars itemname);
            WString File_GetDirName(wchars itemname, wchar_t badslash, wchar_t goodslash);
            WString File_GetShortName(wchars itemname);
            WString File_ExtensionName(wchars itemname);
            sint32 File_GetDriveCode();
            bool File_Tempname(char* format, sint32 length);

            h_web_native Web_CreateNative(chars url, bool clearcookies, Platform::Web::EventCB cb, payload data);
            void Web_ReleaseNative(h_web_native web_native);
            void Web_ReloadNative(h_web_native web_native, chars url);
        }
    }
}
