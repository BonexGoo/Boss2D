#pragma once
#include <platform/boss_platform.hpp>
#include <platform/boss_platform_impl.hpp>
#include <memory>
#include <utility>
#include <cmath>

#undef size_t
#undef ssize_t

#ifdef BOSS_PLATFORM_QT6

    #include <QApplication>
    #include <QCoreApplication>
    #include <QGuiApplication>
    #include <QScreen>
    #include <QTimer>
    #include <QDateTime>
    #include <QDir>
    #include <QFile>
    #include <QFileInfo>
    #include <QFileDialog>
    #include <QInputDialog>
    #include <QColorDialog>
    #include <QThread>
    #include <QDateTime>
    #include <QStandardPaths>
    #include <QRandomGenerator>
    #include <QClipboard>
    #include <QFontDatabase>
    #include <QMessageBox>
    #include <QSettings>
    #include <QStorageInfo>
    #include <QTextStream>
    #include <QRegularExpression>
    #include <QCryptographicHash>
    #if BOSS_LINUX
        #include <unistd.h>
    #endif
    #if BOSS_WASM
        #include <emscripten.h>
    #else
        #include <QException>
    #endif

    #ifdef QT_HAVE_GRAPHICS
        #include <QMainWindow>
        #include <QWindow>
        #include <QPainter>
        #include <QOpenGLContext>
        #include <QOffscreenSurface>
        #include <QtOpenGL/QOpenGLFramebufferObject>
        #include <QOpenGLFunctions>
        #include <QPaintEngine>
        #include <QScopedValueRollback>
        #include <QtOpenGL/QOpenGLPaintDevice>
        #include <QImageReader>
        #include <QPainterPath>
        #include <QCloseEvent>
        #include <QResizeEvent>
        #include <QPaintEvent>
        #include <QMouseEvent>
        #include <QWheelEvent>
        #include <QKeyEvent>
        #include <QLineEdit>
        #include <QListWidget>
        #include <QToolTip>
        #include <QSplashScreen>
        #include <QStackedLayout>
        #include <QGridLayout>
        #include <QGraphicsScene>
        #include <QGraphicsPixmapItem>
        #include <QGraphicsBlurEffect>
        #if defined(__has_include)
            #if __has_include(<rlottie.h>)
                #include <rlottie.h>
                #define BOSS_HAVE_RLOTTIE 1
            #endif
        #endif
        #ifndef BOSS_HAVE_RLOTTIE
            #define BOSS_HAVE_RLOTTIE 0
        #endif
    #endif

    #include <QImage>
    #include <QProcess>
    #include <QLocalSocket>
    #include <QLocalServer>
    #include <QSharedMemory>
    #include <QBuffer>
    #include <QHostInfo>
    #include <QTcpSocket>
    #include <QUdpSocket>
    #include <QWebSocket>
    #include <deque>
    #include <QNetworkInterface>
    #include <QSslCertificate>
    #include <QSslKey>
    #include <QTcpServer>
    #include <QWebSocketServer>
    #include <QHttpMultiPart>
    #include <QHttpPart>
    #include <QUrl>
    #include <QNetworkAccessManager>
    #include <QNetworkRequest>
    #include <QNetworkReply>
    #include <QPointer>
    #include <QElapsedTimer>

    #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
        #include <QCefContext.h>
        #include <QCefView.h>
    #endif

    #ifdef QT_HAVE_SERIALPORT
        #include <QSerialPort>
        #include <QSerialPortInfo>
        #if BOSS_LINUX
            #include <libudev.h>
            #include <QSocketNotifier>
        #endif
    #endif

    #ifdef QT_HAVE_MULTIMEDIA
        #include <QtMultimedia>
        #include <QMediaPlayer>
        #include <QMediaDevices>
        #include <QVideoSink>
        #include <QVideoFrame>
        #include <QEventLoop>
        #include <QAudioOutput>
        #include <QAudioSink>
        #include <QAudioFormat>
        #include <QAudioDevice>
        #include <QIODevice>
    #endif

    #if BOSS_WINDOWS
        #include <Windows.h>
        #include <Dbt.h>
        #include <wlanapi.h>
        #pragma comment(lib, "wlanapi.lib")
    #endif

    // Load through the asset system so installed and embedded icons follow the same search path.
    static inline QByteArray ReadShortcutPng(chars assetname, int maximum)
    {
        if(!assetname || !*assetname) return QByteArray();
        buffer data = Asset::ToBuffer(assetname);
        if(!data) return QByteArray();
        QByteArray png((const char*) data, Buffer::CountOf(data));
        Buffer::Free(data);
        const QImage image = QImage::fromData(png, "PNG");
        if(image.isNull()) return QByteArray();
        if(image.width() <= maximum && image.height() <= maximum) return png;
        QByteArray resized;
        QBuffer out(&resized);
        if(!out.open(QIODevice::WriteOnly) || !image.scaled(maximum, maximum,
            Qt::KeepAspectRatio, Qt::SmoothTransformation).save(&out, "PNG")) return QByteArray();
        return resized;
    }

    #define USER_FRAMECOUNT (60)
    extern h_view g_view;
    extern QPoint g_CursorPos;
    enum class CursorState
    {
        Unknown,
        MouseHover,
        MousePressed,
        TouchPressed
    };
    extern CursorState g_CursorState;

    class FTFontClass
    {
    public:
        FTFontClass()
        {
            mHeight = 0;
        }
        ~FTFontClass()
        {
        }
        FTFontClass(const FTFontClass& rhs)
        {
            operator=(rhs);
        }
        FTFontClass& operator=(const FTFontClass& rhs)
        {
            mNickName = ToReference(rhs.mNickName);
            mHeight = ToReference(rhs.mHeight);
            return *this;
        }

    public:
        String mNickName;
        sint32 mHeight;
    };

    class CanvasClass
    {
    public:
        CanvasClass();
        CanvasClass(QPaintDevice* device);
        CanvasClass(QPaintDevice* device, const QSize& logicalSize) : CanvasClass(device)
        {
            mPainterWidth = logicalSize.width();
            mPainterHeight = logicalSize.height();
        }
        ~CanvasClass();

    public:
        void Bind(QPaintDevice* device);
        void Unbind();

    private:
        void BindCore(QPaintDevice* device);
        void UnbindCore();

    public:
        // Getter
        static inline bool enabled() {return (ST() != ST_FIRST());}
        static inline CanvasClass* get() {return ST();}
        inline QPainter& painter() {return mPainter;}
        inline sint32 painter_width() const {return mPainterWidth;}
        inline sint32 painter_height() const {return mPainterHeight;}
        inline double zoom() const {return mPainter.transform().m11();}
        inline bool& smooth() {static bool _ = true; return _;}
        inline bool& antialiasing() {static bool _ = true; return _;}
        inline const QRect& scissor() const {return mScissor;}
        inline const QColor& color() const {return mColor;}
        inline const ShaderRole& shader() const {return mShader;}
        // Setter
        inline void SetRenderHint(bool s, bool a)
        {
            smooth() = s;
            antialiasing() = a;
        }
        inline void SetFont(chars name, sint32 height, sint32 spacing)
        {
            BOSS_ASSERT("SetFont의 height는 0보다 커야 합니다", 0 < height);
            const String FamilyAndStyle(name);
            const sint32 DotPos = FamilyAndStyle.Find(0, ".");
            QFont CurFont;
            if(DotPos != -1) CurFont = QFontDatabase::font(
                (chars) FamilyAndStyle.Left(DotPos), (chars) FamilyAndStyle.Offset(DotPos + 1), 12);
            else CurFont = QFontDatabase::font(name, "", 12);
            CurFont.setPixelSize(height);
            CurFont.setLetterSpacing(QFont::PercentageSpacing, spacing);
            mPainter.setFont(CurFont);
        }
        inline void SetScissor(sint32 l, sint32 t, sint32 r, sint32 b)
        {
            mScissor = QRect(l, t, r - l, b - t);
            mPainter.setClipRect(mScissor);
        }
        inline void SetColor(uint08 r, uint08 g, uint08 b, uint08 a)
        {mColor.setRgb(r, g, b, a);}
        inline void SetMask(QPainter::CompositionMode mask)
        {mPainter.setCompositionMode(mask);}
        inline void SetShader(ShaderRole role)
        {mShader = role;}

    private:
        static inline CanvasClass* ST_FIRST() {static CanvasClass _; return &_;}
        static inline CanvasClass*& ST() {static CanvasClass* _ = ST_FIRST(); return _;}

    private: // 서피스관련
        const bool mIsTypeSurface;
        bool mIsSurfaceBinded;

    private: // 페인터관련
        CanvasClass* mSavedCanvas;
        ZoomState mSavedZoom;
        QFont mSavedFont;
        QPainter::CompositionMode mSavedMask;
        QPainter mPainter;
        sint32 mPainterWidth;
        sint32 mPainterHeight;
    private: // 오리지널옵션
        QRect mScissor;
        QColor mColor;
        ShaderRole mShader;
    };

    // Qt owns the sampled images and the active paint target. Pixel depth and
    // translucent-layer composition are shared by all paint engines.
    class QtDepthScene : public BOSS::PlatformImpl::DepthSceneDevice
    {
    public:
        bool Reset(const rect128& viewportPx) override
        {
            if(!mScene.Reset(viewportPx)) return false;
            mSmooth = CanvasClass::get()->smooth();
            mBackgroundTiles.clear();
            return true;
        }

        bool AddImage(sint32 staticOrder, id_image_read image, const rect128f& src,
            const rect128f& dst, float opacity) override
        {
            QRect bounds;
            QImage pixels;
            if(!Rasterize(image, src, dst, opacity, bounds, pixels)) return false;
            if(pixels.isNull()) return mScene.Add(staticOrder, 0, 0, 0, 0, nullptr, 0);
            if(!mScene.Add(staticOrder, bounds.x(), bounds.y(), bounds.width(), bounds.height(),
                reinterpret_cast<const uint32*>(pixels.constBits()), pixels.bytesPerLine() / sizeof(uint32)))
                return false;
            mBackgroundTiles.clear();
            return true;
        }

        void Draw() const override
        {
            if(!CanvasClass::enabled() || !mScene.Pixels()) return;
            const rect128& viewport = mScene.Viewport();
            const QImage view(reinterpret_cast<const uchar*>(mScene.Pixels()),
                viewport.r - viewport.l, viewport.b - viewport.t, QImage::Format_ARGB32_Premultiplied);
            DrawPixels(view, viewport.l, viewport.t, true);
        }

        void DrawSprite(sint32 afterStatic, id_image_read image, const rect128f& src,
            const rect128f& dst, float opacity) const override
        {
            if(!CanvasClass::enabled()) return;
            QRect bounds;
            QImage pixels;
            if(!Rasterize(image, src, dst, opacity, bounds, pixels) || pixels.isNull()) return;
            mScene.Filter(afterStatic, bounds.x(), bounds.y(), bounds.width(), bounds.height(),
                reinterpret_cast<uint32*>(pixels.bits()), pixels.bytesPerLine() / sizeof(uint32));
            const rect128& viewport = mScene.Viewport();
            DrawPixels(pixels, viewport.l + bounds.x(), viewport.t + bounds.y(), false);
        }

    private:
        static QRectF ImageRect(const rect128f& r)
        {
            if(!qIsFinite(r.l) || !qIsFinite(r.t) || !qIsFinite(r.r) || !qIsFinite(r.b)
                || r.r <= r.l || r.b <= r.t) return QRectF();
            return QRectF(QPointF(r.l, r.t), QPointF(r.r, r.b));
        }

        bool Rasterize(id_image_read image, const rect128f& src, const rect128f& dst,
            float opacity, QRect& bounds, QImage& pixels) const
        {
            if(!image || !mScene.Pixels() || !qIsFinite(opacity)) return false;
            const QPixmap& pixmap = *reinterpret_cast<const QPixmap*>(image);
            const QRectF source = ImageRect(src);
            const QRectF target = ImageRect(dst);
            const rect128& viewport = mScene.Viewport();
            const QRectF visible = target.intersected(QRectF(0, 0,
                viewport.r - viewport.l, viewport.b - viewport.t));
            if(pixmap.isNull() || source.isEmpty() || target.isEmpty()) return false;
            if(opacity <= 0 || visible.isEmpty() || !source.intersects(QRectF(pixmap.rect()))) return true;

            // Allocate only the visible area. Preserve the full source rectangle
            // so the smooth sampler can read neighbours just beyond the clip.
            bounds = visible.toAlignedRect();
            pixels = QImage(bounds.size(), QImage::Format_ARGB32_Premultiplied);
            if(pixels.isNull()) return false;
            pixels.fill(Qt::transparent);
            {
                QPainter raster(&pixels);
                if(!raster.isActive()) return false;
                raster.setRenderHint(QPainter::SmoothPixmapTransform, mSmooth);
                raster.setOpacity(qMin(1.0f, opacity));
                raster.drawPixmap(target.translated(-bounds.x(), -bounds.y()), pixmap, source);
            }
            return true;
        }

        struct PixmapTile
        {
            QPoint offset;
            QPixmap pixmap;
        };

        void DrawGLPixels(QPainter& painter, const QImage& pixels, sint32 x, sint32 y,
            bool background) const
        {
            QOpenGLContext* context = QOpenGLContext::currentContext();
            if(!context) return;
            if(mContext != context)
            {
                mBackgroundTiles.clear();
                mContext = context;
                context->functions()->glGetIntegerv(GL_MAX_TEXTURE_SIZE, &mTextureLimit);
            }
            if(mTextureLimit <= 0) return;

            QList<PixmapTile> spriteTiles;
            QList<PixmapTile>& tiles = background ? mBackgroundTiles : spriteTiles;
            if(tiles.isEmpty())
            {
                // Only split images that exceed the active device's texture limit.
                for(int top = 0; top < pixels.height();)
                {
                    const int h = qMin(mTextureLimit, pixels.height() - top);
                    for(int left = 0; left < pixels.width();)
                    {
                        const int w = qMin(mTextureLimit, pixels.width() - left);
                        const QRect tile(left, top, w, h);
                        // The static view borrows DepthScene memory. Give its retained
                        // pixmap an owning copy; ordinary sprites can share their raster.
                        QImage part = (!background && tile == pixels.rect()) ? pixels : pixels.copy(tile);
                        QPixmap pixmap = QPixmap::fromImage(std::move(part));
                        if(pixmap.isNull())
                        {
                            tiles.clear();
                            return;
                        }
                        tiles.append({tile.topLeft(), std::move(pixmap)});
                        left += w;
                    }
                    top += h;
                }
            }

            // Qt 6.8's GL drawImage may resize non-power-of-two textures even for a
            // 1:1 draw on WebGL. The fragment path uploads the native pixmap and
            // uses clamp-to-edge, preserving texels and the cached background key.
            for(const PixmapTile& tile : std::as_const(tiles))
            {
                const QRectF src(tile.pixmap.rect());
                const QPointF center = QPointF(x, y) + tile.offset + src.center();
                const auto fragment = QPainter::PixmapFragment::create(center, src);
                painter.drawPixmapFragments(&fragment, 1, tile.pixmap);
            }
        }

        void DrawPixels(const QImage& pixels, sint32 x, sint32 y, bool background) const
        {
            if(pixels.isNull()) return;
            QPainter& painter = CanvasClass::get()->painter();
            if(!painter.isActive()) return;
            painter.save();
            painter.resetTransform();
            // Coordinates already include the view zoom and device pixel ratio.
            // Keep any QWidget backing-store origin and the active device clip.
            const qreal scale = 1.0 / painter.device()->devicePixelRatioF();
            painter.scale(scale, scale);
            painter.setOpacity(1.0);
            painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
            painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
            if(painter.paintEngine()->type() == QPaintEngine::OpenGL2)
                DrawGLPixels(painter, pixels, x, y, background);
            else
            {
                if(background) mBackgroundTiles.clear();
                painter.drawImage(QPointF(x, y), pixels);
            }
            painter.restore();
        }

        BOSS::PlatformImpl::DepthScene mScene;
        mutable QList<PixmapTile> mBackgroundTiles;
        mutable QPointer<QOpenGLContext> mContext;
        mutable GLint mTextureLimit = 0;
        bool mSmooth = true;
    };

    class MainView : public QWidget
    {
        Q_OBJECT

    public:
        enum WidgetRequest {WR_Null, WR_NeedExit = -1, WR_NeedHide = -2, WR_NeedShow = -3, WR_NeedShowBy = -4};

    public:
        MainView(QWidget* parent) : QWidget(parent)
        {
            #if BOSS_WINDOWS
                setAttribute(Qt::WA_PaintOnScreen);
            #endif
            setAttribute(Qt::WA_NoSystemBackground);
            setAttribute(Qt::WA_AcceptTouchEvents);
            setAttribute(Qt::WA_Hover);
            setMouseTracking(true);
            setFocusPolicy(Qt::StrongFocus);
            setAutoFillBackground(false);

            connect(&mTickTimer, &QTimer::timeout, this, &MainView::TickTimeout);
            connect(&mUpdateTimer, &QTimer::timeout, this, &MainView::UpdateTimeout);
            connect(&mTooltipTimer, &QTimer::timeout, this, &MainView::TooltipTimeout);
            connect(&mLongpressTimer, &QTimer::timeout, this, &MainView::LongpressTimeout);
            connect(&mRepeatpressTimer, &QTimer::timeout, this, &MainView::RepeatpressTimeout);
        }
        ~MainView()
        {
            ReleaseGpuTarget();
            if(mViewManager)
            {
                SendDestroy();
                mViewManager->SetView(h_view::null());
                delete mViewManager;
            }
        }

    public:
        void RequestRenderingType(RenderingType type)
        {
            if(mRequestedType == type) return;
            mRequestedType = type;
            UpdateFrame();
        }
        void UpdateFrame()
        {
            #if BOSS_WASM
                if(mWasmPaused) return;
            #endif
            update();
        }
        #if BOSS_WASM
            // 웹페이지가 가린 동안에는 뷰만 멈춘다. Qt 이벤트 루프는 재개 요청을 받아야 한다.
            void SetWasmPaused(bool paused)
            {
                if(mWasmPaused == paused) return;
                mWasmPaused = paused;
                if(paused)
                {
                    mTickTimer.stop();
                    mUpdateTimer.stop();
                    mTooltipTimer.stop();
                    mLongpressTimer.stop();
                    mRepeatpressTimer.stop();
                    g_CursorState = CursorState::Unknown;
                    SendActivate(false);
                }
                else if(mViewManager)
                {
                    mTickTimer.start(1000 / USER_FRAMECOUNT);
                    if(0 < mPaintCount)
                        mUpdateTimer.start(1000 / USER_FRAMECOUNT);
                    if(isActiveWindow()) SendActivate(true);
                    UpdateFrame();
                }
            }
        #endif
        QPixmap GrabContent(QWidget* top, const QRect& area);

        h_view ChangeViewManager(View* manager)
        {
            if(mViewManager)
            {
                SendDestroy();
                mViewManager->SetView(h_view::null());
                delete mViewManager;
            }
            mViewManager = manager;
            if(mViewManager)
            {
                g_view = h_view::create_by_ptr(BOSS_DBG manager);
                mViewManager->SetView(g_view);
                mViewManager->SetCallback(
                    [](payload data, sint32 count, chars arg)->void
                    {((MainView*) data)->Update(count, arg);}, (payload) this);
                SendCreate();
                SendSizeWhenValid();
                return g_view;
            }
            return h_view::null();
        }

    private:
        void SendCreate()
        {
            if(mViewManager)
                mViewManager->OnCreate();
            #if BOSS_WASM
                if(mWasmPaused) return;
            #endif
            mTickTimer.start(1000 / USER_FRAMECOUNT);
        }
        bool CanQuit()
        {
            if(mViewManager)
                return mViewManager->OnCanQuit();
            return true;
        }
        void SendDestroy()
        {
            mTickTimer.stop();
            if(mViewManager)
                mViewManager->OnDestroy();
        }
        void SendActivate(bool actived)
        {
            if(mViewManager)
                mViewManager->OnActivate(actived);
        }
        void SendSizeWhenValid()
        {
            if(mViewManager && 0 < mWidth && 0 < mHeight)
                mViewManager->OnSize(mWidth, mHeight);
        }
        void SendDeviceArrival(bool connected)
        {
            if(mViewManager)
                mViewManager->OnDeviceArrival(connected);
        }
        void SendStorageMounted(chars path)
        {
            if(mViewManager)
                mViewManager->OnStorageMounted(path);
        }
        void SendStorageUnmounted(chars path)
        {
            if(mViewManager)
                mViewManager->OnStorageUnmounted(path);
        }
        void SendNetworkChanged(chars state)
        {
            if(mViewManager)
                mViewManager->OnNetworkChanged(state);
        }
        void Update(sint32 count, chars arg)
        {
            if(count <= WR_NeedExit)
            {
                mRequest = (WidgetRequest) count;
                if(arg) mRequestArg = arg;
            }
            else if(mPaintCount < count)
            {
                #if BOSS_WASM
                    if(mWasmPaused)
                    {
                        // 비동기 로드의 갱신 요청은 재개할 때 처리한다.
                        mPaintCount = count;
                        return;
                    }
                #endif
                if(mPaintCount == 0)
                    mUpdateTimer.start(1000 / USER_FRAMECOUNT);
                mPaintCount = count;
            }
        }
        static bool CloseAllWindows()
        {
            QList<QWindow*> processedWindows;
            while(auto w = QApplication::activeModalWidget())
            {
                if(QWindow* window = w->windowHandle())
                {
                    if(!window->close()) return false;
                    processedWindows.append(window);
                }
            }
            for(auto w : QApplication::topLevelWidgets())
            {
                if(w->windowType() == Qt::Desktop)
                    continue;
                if(QWindow* window = w->windowHandle())
                {
                    if(!window->close()) return false;
                    processedWindows.append(window);
                }
            }
            return true;
        }

    public:
        void OnActivateEvent(bool actived)
        {
            #if BOSS_WASM
                if(mWasmPaused) return;
            #endif
            SendActivate(actived);
        }
        void OnDeviceArrivalEvent(bool connected)
        {
            SendDeviceArrival(connected);
        }
        void OnStorageMountedEvent(chars path, sint64 freespace, sint64 totalspace)
        {
            SendStorageMounted(String::Format("%s|%lld|%lld", path, freespace, totalspace));
        }
        void OnStorageUnmountedEvent(chars path)
        {
            SendStorageUnmounted(path);
        }
        void OnNetworkChangedEvent(chars state)
        {
            SendNetworkChanged(state);
        }
        void OnCloseEvent(QCloseEvent* event)
        {
            Platform::Popup::CloseAllTracker();
            if(!mViewManager || mViewManager->OnCanQuit())
            {
                event->accept();
                CloseAllWindows();
            }
            else event->ignore();
        }
        void ForcedKeyClick(sint32 code, chars text)
        {
            if(mViewManager)
            {
                mViewManager->OnKey(code, text, true);
                mViewManager->OnKey(code, text, false);
            }
        }

    protected:
        bool event(QEvent* event) Q_DECL_OVERRIDE
        {
            #if BOSS_WASM
                if(mWasmPaused && (event->isInputEvent() || event->type() == QEvent::Paint))
                    return true;
            #endif
            switch(event->type())
            {
            case QEvent::TouchBegin: return touchPressEvent(static_cast<QTouchEvent*>(event));
            case QEvent::TouchUpdate: return touchDragEvent(static_cast<QTouchEvent*>(event));
            case QEvent::TouchEnd: return touchReleaseEvent(static_cast<QTouchEvent*>(event));
            }
            return QWidget::event(event);
        }
        void resizeEvent(QResizeEvent* event) Q_DECL_OVERRIDE
        {
            mWidth = event->size().width();
            mHeight = event->size().height();
            SendSizeWhenValid();
        }
        void paintEvent(QPaintEvent* event) Q_DECL_OVERRIDE
        {
            if(mCapturing) RenderFrame(this);
            else BeginFrame();
        }
        void closeEvent(QCloseEvent* event) Q_DECL_OVERRIDE
        {
            if(!mViewManager || mViewManager->OnCanQuit())
            {
                event->accept();
                setAttribute(Qt::WA_DeleteOnClose);
            }
            else event->ignore();
        }
        void enterEvent(QEnterEvent* event) Q_DECL_OVERRIDE
        {
            g_CursorPos = event->position().toPoint();
            if(g_CursorState == CursorState::Unknown)
                g_CursorState = CursorState::MouseHover;
        }
        void leaveEvent(QEvent* event) Q_DECL_OVERRIDE
        {
            if(g_CursorState == CursorState::MouseHover)
                g_CursorState = CursorState::Unknown;
        }
        bool touchPressEvent(QTouchEvent* event)
        {
            const auto points = event->points();
            if(points.isEmpty()) return false;
            cursorPressEvent(Qt::LeftButton, points[0].position().toPoint(), true);
            return true;
        }
        bool touchDragEvent(QTouchEvent* event)
        {
            const auto points = event->points();
            if(points.isEmpty()) return false;
            cursorMoveEvent(Qt::LeftButton, points[0].position().toPoint(), true);
            return true;
        }
        bool touchReleaseEvent(QTouchEvent* event)
        {
            const auto points = event->points();
            if(points.isEmpty()) return false;
            cursorReleaseEvent(Qt::LeftButton, points[0].position().toPoint(), true);
            return true;
        }
        void mousePressEvent(QMouseEvent* event) Q_DECL_OVERRIDE
        {
            cursorPressEvent(event->button(), event->position().toPoint(), false);
        }
        void mouseDoubleClickEvent(QMouseEvent* event) Q_DECL_OVERRIDE
        {
            cursorPressEvent(event->button(), event->position().toPoint(), false);
        }
        void mouseMoveEvent(QMouseEvent* event) Q_DECL_OVERRIDE
        {
            cursorMoveEvent(event->buttons(), event->position().toPoint(), false);
        }
        void mouseReleaseEvent(QMouseEvent* event) Q_DECL_OVERRIDE
        {
            cursorReleaseEvent(event->button(), event->position().toPoint(), false);
        }
        void cursorPressEvent(Qt::MouseButton button, QPoint pos, bool touch)
        {
            if(!mViewManager) return;
            g_CursorPos = pos;
            g_CursorState = (touch)? CursorState::TouchPressed : CursorState::MousePressed;
            if(button == Qt::LeftButton)
            {
                mViewManager->OnTouch(TT_Press, 0, g_CursorPos.x(), g_CursorPos.y());
                mLongpressTimer.start(500);
                mLongpressX = g_CursorPos.x();
                mLongpressY = g_CursorPos.y();
                mRepeatpressTimer.start(300);
            }
            else if(button == Qt::RightButton)
                mViewManager->OnTouch(TT_ExtendPress, 0, g_CursorPos.x(), g_CursorPos.y());
            else if(button == Qt::MiddleButton)
                mViewManager->OnTouch(TT_WheelPress, 0, g_CursorPos.x(), g_CursorPos.y());
            mTooltipTimer.stop();
        }
        void cursorMoveEvent(Qt::MouseButtons buttons, QPoint pos, bool touch)
        {
            if(!mViewManager) return;
            g_CursorPos = pos;
            if(buttons == Qt::NoButton)
            {
                g_CursorState = CursorState::MouseHover;
                mViewManager->OnTouch(TT_Moving, 0, g_CursorPos.x(), g_CursorPos.y());
                mTooltipTimer.start(300);
                Platform::Popup::HideToolTip();
            }
            else
            {
                g_CursorState = (touch)? CursorState::TouchPressed : CursorState::MousePressed;
                if(buttons & Qt::LeftButton)
                    mViewManager->OnTouch(TT_Dragging, 0, g_CursorPos.x(), g_CursorPos.y());
                if(buttons & Qt::RightButton)
                    mViewManager->OnTouch(TT_ExtendDragging, 0, g_CursorPos.x(), g_CursorPos.y());
                if(buttons & Qt::MiddleButton)
                    mViewManager->OnTouch(TT_WheelDragging, 0, g_CursorPos.x(), g_CursorPos.y());
            }
            if(5 < Math::Distance(mLongpressX, mLongpressY, g_CursorPos.x(), g_CursorPos.y()))
                mLongpressTimer.stop();
        }
        void cursorReleaseEvent(Qt::MouseButton button, QPoint pos, bool touch)
        {
            if(!mViewManager) return;
            g_CursorPos = pos;
            g_CursorState = (touch)? CursorState::Unknown : CursorState::MouseHover;
            if(button == Qt::LeftButton)
                mViewManager->OnTouch(TT_Release, 0, g_CursorPos.x(), g_CursorPos.y());
            else if(button == Qt::RightButton)
                mViewManager->OnTouch(TT_ExtendRelease, 0, g_CursorPos.x(), g_CursorPos.y());
            else if(button == Qt::MiddleButton)
                mViewManager->OnTouch(TT_WheelRelease, 0, g_CursorPos.x(), g_CursorPos.y());
            mLongpressTimer.stop();
            mRepeatpressTimer.stop();
        }
        void wheelEvent(QWheelEvent* event) Q_DECL_OVERRIDE
        {
            if(!mViewManager) return;
            g_CursorPos = event->position().toPoint();
            float WheelValue = event->angleDelta().y() / 120.0f;
            while (0 < WheelValue)
            {
                WheelValue = Math::MaxF(0, WheelValue - 1);
                mViewManager->OnTouch(TT_WheelUp, 0, g_CursorPos.x(), g_CursorPos.y());
            }
            while (WheelValue < 0)
            {
                WheelValue = Math::MinF(WheelValue + 1, 0);
                mViewManager->OnTouch(TT_WheelDown, 0, g_CursorPos.x(), g_CursorPos.y());
            }
        }
        void keyPressEvent(QKeyEvent* event) Q_DECL_OVERRIDE
        {
            if(mViewManager && !event->isAutoRepeat())
            {
                #if BOSS_WASM
                    mViewManager->OnKey(event->key(), event->text().toUtf8().constData(), true);
                #else
                    mViewManager->OnKey(event->nativeVirtualKey(), event->text().toUtf8().constData(), true);
                #endif
            }
        }
        void keyReleaseEvent(QKeyEvent* event) Q_DECL_OVERRIDE
        {
            if(mViewManager && !event->isAutoRepeat())
            {
                #if BOSS_WASM
                    mViewManager->OnKey(event->key(), event->text().toUtf8().constData(), false);
                #else
                    mViewManager->OnKey(event->nativeVirtualKey(), event->text().toUtf8().constData(), false);
                #endif
            }
        }

    private:
        void TickTimeout()
        {
            #if BOSS_WASM
                if(mWasmPaused) return;
            #endif
            // Procedure
            const uint64 LimitMsec = Platform::Utility::CurrentTimeMsec() + 20;
            do {PlatformImpl::Core::FlushProcedure();}
            while(PlatformImpl::Core::CallProcedures(LimitMsec - Platform::Utility::CurrentTimeMsec()));

            // Tick
            if(mRequest == WR_Null)
                mViewManager->OnTick();
            else
            {
                if(mRequest == WR_NeedExit)
                    QApplication::closeAllWindows();
                else if(mRequest == WR_NeedHide)
                    hide();
                else if(mRequest == WR_NeedShow)
                    show();
                else if(mRequest == WR_NeedShowBy)
                {
                    auto Args = String::Split(mRequestArg);
                    if(Args.Count() == 4)
                    {
                        setGeometry(
                            Parser::GetInt(Args[0]), Parser::GetInt(Args[1]),
                            Parser::GetInt(Args[2]), Parser::GetInt(Args[3]));
                        show();
                        activateWindow();
                        raise();
                    }
                }
                mRequest = WR_Null;
                mRequestArg.Empty();
            }
        }
        void UpdateTimeout()
        {
            if(mPaintCount == 0)
                mUpdateTimer.stop();
            UpdateFrame();
        }
        void TooltipTimeout()
        {
            mTooltipTimer.stop();
            point64 CursorPos;
            if(Platform::Utility::GetCursorPosInWindow(CursorPos))
                mViewManager->OnTouch(TT_ToolTip, 0, CursorPos.x, CursorPos.y);
        }
        void LongpressTimeout()
        {
            mLongpressTimer.stop();
            mViewManager->OnTouch(TT_LongPress, 0, mLongpressX, mLongpressY);
        }
        void RepeatpressTimeout()
        {
            mRepeatpressTimer.start(100);
            point64 CursorPos;
            if(Platform::Utility::GetCursorPosInWindow(CursorPos))
                mViewManager->OnTouch(TT_RepeatPress, 0, CursorPos.x, CursorPos.y);
        }

    private:
        void BeginFrame();
        void ReleaseGpuTarget();
        bool RenderGpuFrame();
        bool RenderFrame(QPaintDevice* device);

        RenderingType mRequestedType {RT_CPU};
        bool mFrameInProgress {false};
        std::unique_ptr<QOffscreenSurface> mGpuSurface;
        std::unique_ptr<QOpenGLContext> mGpuContext;
        std::unique_ptr<QOpenGLFramebufferObject> mGpuTarget;
        bool mCapturing {false};
        View* mViewManager {nullptr};
        sint32 mWidth {0};
        sint32 mHeight {0};
        #if BOSS_WASM
            bool mWasmPaused {false};
        #endif
        QTimer mTickTimer;
        QTimer mUpdateTimer;
        QTimer mTooltipTimer;
        QTimer mLongpressTimer;
        sint32 mLongpressX {0};
        sint32 mLongpressY {0};
        QTimer mRepeatpressTimer;
        sint32 mPaintCount {0};
        WidgetRequest mRequest {WR_Null};
        String mRequestArg;
    };

    #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
        class CefWebView : public QCefView
        {
            Q_OBJECT

        public:
            CefWebView(const QString url, const QCefSetting* setting, QWidget* parent = nullptr)
                : QCefView(url, setting, parent)
            {
                //QPalette pal = palette();
                //pal.setColor(QPalette::Window, Qt::green);
                //setPalette(pal);

                //setContextMenuPolicy(Qt::NoContextMenu);
                //setContextMenuPolicy(Qt::ActionsContextMenu);
                //setContextMenuPolicy(Qt::CustomContextMenu);
                //setContextMenuPolicy(Qt::PreventContextMenu);
                //setContextMenuPolicy(Qt::DefaultContextMenu);

                //setAcceptDrops(true);
                //setAllowDrag(true);

                connect(this, &QCefView::draggableRegionChanged, this, &CefWebView::onDraggableRegionChanged);
                connect(this, &QCefView::nativeBrowserCreated, this, &CefWebView::onNativeBrowserWindowCreated);
                connect(this, &QCefView::invokeMethod, this, &CefWebView::onInvokeMethod);
                connect(this, &QCefView::cefUrlRequest, this, &CefWebView::onQCefUrlRequest);
                connect(this, &QCefView::cefQueryRequest, this, &CefWebView::onQCefQueryRequest);
                connect(this, &QCefView::reportJavascriptResult, this, &CefWebView::onJavascriptResult);
                connect(this, &QCefView::loadStart, this, &CefWebView::onLoadStart);
                connect(this, &QCefView::loadEnd, this, &CefWebView::onLoadEnd);
                connect(this, &QCefView::loadError, this, &CefWebView::onLoadError);
            }
            ~CefWebView()
            {
            }

        public:
            void SendPythonStart(chars pid, chars filename, chars args)
            {
                executeJavascriptWithResult(QCefView::MainFrameID,
                    (chars) String::Format("boss_start('%s','%s',`%s`);", pid, filename, args), "", "BossChannel");
            }
            void SendPythonStop(chars pid)
            {
                executeJavascriptWithResult(QCefView::MainFrameID,
                    (chars) String::Format("boss_stop('%s');", pid), "", "BossChannel");
            }
            void SendPythonStopAll()
            {
                executeJavascriptWithResult(QCefView::MainFrameID,
                    "boss_stop_all();", "", "BossChannel");
            }
            void SendPythonCall(chars pid, chars func, chars args)
            {
                executeJavascriptWithResult(QCefView::MainFrameID,
                    (chars) String::Format("boss_call('%s','%s',%s);", pid, func, args), "", "BossChannel");
            }

        public:
            void load(const QUrl &url)
            {
                navigateToUrl(url.toEncoded());
            }
            void reload()
            {
                browserReload();
            }

        protected slots:
            void onScreenChanged(QScreen* screen)
            {
            }
            void onNativeBrowserWindowCreated(QWindow* window)
            {
                if(window)
                    connect(this->window()->windowHandle(), SIGNAL(screenChanged(QScreen*)), this, SLOT(onScreenChanged(QScreen*)));
            }
            void onDraggableRegionChanged(const QRegion& draggableRegion, const QRegion& nonDraggableRegion)
            {
                m_draggableRegion = draggableRegion;
                m_nonDraggableRegion = nonDraggableRegion;
            }
            void onInvokeMethod(const QCefBrowserId& browserId, const QCefFrameId& frameId, const QString& method, const QVariantList& arguments)
            {
                branch;
                // DOM처리
                jump(method == "boss_log")
                {
                    const String Text = arguments.value(0).toString().toUtf8().constData();
                    ((View*) g_view.get())->SendNotify(NT_WindowWeb, "PythonLog", Text, nullptr, false);
                }
                jump(method == "boss_set")
                {
                    Strings Args;
                    Args.AtAdding() = arguments.value(0).toString().toUtf8().constData(); // Key
                    Args.AtAdding() = arguments.value(1).toString().toUtf8().constData(); // Value
                    ((View*) g_view.get())->SendNotify(NT_WindowWeb, "PythonSet", Args, nullptr, false);
                }
                jump(method == "boss_setjson")
                {
                    Strings Args;
                    Args.AtAdding() = arguments.value(0).toString().toUtf8().constData(); // KeyHead
                    Args.AtAdding() = arguments.value(1).toString().toUtf8().constData(); // Json
                    ((View*) g_view.get())->SendNotify(NT_WindowWeb, "PythonSetJson", Args, nullptr, false);
                }
                jump(method == "boss_get")
                {
                    const sint32 CallID = arguments.value(0).toInt();
                    const String Key = arguments.value(1).toString().toUtf8().constData();
                    id_cloned_share Out = nullptr;
                    ((View*) g_view.get())->SendNotify(NT_WindowWeb, "PythonGet", Key, &Out, true);
                    if(Out)
                    {
                        const String Value(Out);
                        executeJavascriptWithResult(frameId, (chars) String::Format(
                            "boss_get_return(%d,'%s');", CallID, (chars) Value), "", "BossChannel");
                    }
                    else executeJavascriptWithResult(frameId, (chars) String::Format(
                        "boss_get_return(%d,'');", CallID), "", "BossChannel");
                }
                jump(method == "boss_rem")
                {
                    const String KeyHead = arguments.value(0).toString().toUtf8().constData();
                    ((View*) g_view.get())->SendNotify(NT_WindowWeb, "PythonRem", KeyHead, nullptr, false);
                }
                jump(method == "boss_gluecall")
                {
                    Strings Args;
                    Args.AtAdding() = arguments.value(0).toString().toUtf8().constData(); // Name
                    for(sint32 i = 1, iend = arguments.count(); i < iend; ++i)
                        Args.AtAdding() = arguments.value(i).toString().toUtf8().constData(); // Params
                    ((View*) g_view.get())->SendNotify(NT_WindowWeb, "PythonGlueCall", Args, nullptr, false);
                }
                jump(method == "boss_jumpcall")
                {
                    const String Name = arguments.value(0).toString().toUtf8().constData();
                    ((View*) g_view.get())->SendNotify(NT_WindowWeb, "PythonJumpCall", Name, nullptr, false);
                }
                // 파일처리
                jump(method == "boss_findfile")
                {
                    const sint32 CallID = arguments.value(0).toInt();
                    const String DirPath = String("webpython/") + arguments.value(1).toString().toUtf8().constData();
                    Context Files;
                    if(auto NewPath = AssetPath::Create())
                    {
                        AssetPath::AddPath(NewPath, DirPath);
                        AssetPath::Search(NewPath, [](chars filepath, chars filename, payload data)->void
                            {
                                auto& Files = *((Context*) data);
                                Files.AtAdding().Set(filename);
                            }, &Files);
                        AssetPath::Release(NewPath);
                    }
                    if(0 < Files.LengthOfIndexable())
                        executeJavascriptWithResult(frameId, (chars) String::Format(
                            "boss_findfile_return(%d,%s);", CallID, (chars) Files.SaveJson()), "", "BossChannel");
                    else executeJavascriptWithResult(frameId, (chars) String::Format(
                        "boss_findfile_return(%d,[]);", CallID), "", "BossChannel");
                }
                jump(method == "boss_pickupfile")
                {
                    const sint32 CallID = arguments.value(0).toInt();
                    const WString FilterW = WString::FromChars(String(arguments.value(1).toString().toUtf8().constData()).Trim().Replace("/", ";*."));
                    const String FileTitle = String("webpython/") + arguments.value(2).toString().toUtf8().constData();
                    wchararray FilterScriptW;
                    if(FilterW.Length() == 0)
                        Memory::Copy(FilterScriptW.AtDumpingAdded(20), L"All Files(*.*)\0*.*\0", sizeof(wchar_t) * 20);
                    else
                    {
                        Memory::Copy(FilterScriptW.AtDumpingAdded(13), L"Some files\0*.", sizeof(wchar_t) * 13);
                        Memory::Copy(FilterScriptW.AtDumpingAdded(FilterW.Length()), (wchars) FilterW, sizeof(wchar_t) * FilterW.Length());
                        Memory::Copy(FilterScriptW.AtDumpingAdded(2), L"\0", sizeof(wchar_t) * 2);
                    }
                    String TargetFilePath;
                    String FilePath;
                    if(Platform::Popup::FileDialog(DST_FileOpen, FilePath, nullptr, "Please select a file", &FilterScriptW[0]))
                    if(auto OldFile = Platform::File::OpenForRead(FilePath))
                    {
                        auto ExtName = String::FromWChars(Platform::File::GetExtensionName(WString::FromChars(FilePath)));
                        auto FileSize = Platform::File::Size(OldFile);
                        auto NewBuffer = Buffer::Alloc(BOSS_DBG FileSize);
                        Platform::File::Read(OldFile, (uint08*) NewBuffer, FileSize);
                        Platform::File::Close(OldFile);
                        if(auto NewAsset = Asset::OpenForWrite(FileTitle + ExtName, true))
                        {
                            Asset::Write(NewAsset, (bytes) NewBuffer, FileSize);
                            Asset::Close(NewAsset);
                            TargetFilePath = FileTitle + ExtName;
                        }
                    }
                    executeJavascriptWithResult(frameId, (chars) String::Format(
                        "boss_pickupfile_return(%d,'%s');", CallID, (chars) TargetFilePath), "", "BossChannel");
                }
                jump(method == "boss_infofile")
                {
                    const sint32 CallID = arguments.value(0).toInt();
                    const String FilePath = String("webpython/") + arguments.value(1).toString().toUtf8().constData();
                    uint64 Size = 0, CTime = 0, ATime = 0, MTime = 0;
                    if(Asset::Exist(FilePath, nullptr, &Size, &CTime, &ATime, &MTime))
                        executeJavascriptWithResult(frameId, (chars) String::Format(
                            "boss_infofile_return(%d,{'exist':true,'size':%llu,'ctime':%llu,'atime':%llu,'mtime':%llu});",
                            CallID, Size, CTime, ATime, MTime), "", "BossChannel");
                    else executeJavascriptWithResult(frameId, (chars) String::Format(
                        "boss_infofile_return(%d,{'exist':false});", CallID), "", "BossChannel");
                }
                jump(method == "boss_readfile")
                {
                    const sint32 CallID = arguments.value(0).toInt();
                    const String FilePath = String("webpython/") + arguments.value(1).toString().toUtf8().constData();
                    if(auto NewBuffer = Asset::ToBuffer(FilePath))
                    {
                        const sint32 FileSize = Buffer::CountOf(NewBuffer);
                        executeJavascriptWithResult(frameId, (chars) String::Format("boss_readfile_return(%d,'%s');",
                            CallID, QByteArray((chars) NewBuffer, FileSize).toBase64().constData()), "", "BossChannel");
                        Buffer::Free(NewBuffer);
                    }
                    else executeJavascriptWithResult(frameId, (chars) String::Format(
                        "boss_readfile_return(%d,'');", CallID), "", "BossChannel");
                }
                jump(method == "boss_writefile")
                {
                    const sint32 CallID = arguments.value(0).toInt();
                    const String FilePath = String("webpython/") + arguments.value(1).toString().toUtf8().constData();
                    const auto NewBytes = QByteArray::fromBase64(arguments.value(2).toString().toUtf8());
                    sint32 FileSize = 0;
                    if(NewBytes.size() <= 0x7FFFFFFF)
                    if(auto NewAsset = Asset::OpenForWrite(FilePath, true))
                    {
                        FileSize = Asset::Write(NewAsset, (bytes) NewBytes.constData(), (sint32) NewBytes.size());
                        Asset::Close(NewAsset);
                    }
                    executeJavascriptWithResult(frameId, (chars) String::Format(
                        "boss_writefile_return(%d,%d);", CallID, FileSize), "", "BossChannel");
                }
                jump(method == "boss_resetfile")
                {
                    const sint32 CallID = arguments.value(0).toInt();
                    const String FilePath = String("webpython/") + arguments.value(1).toString().toUtf8().constData();
                    const bool Success = Asset::RemoveForWrite(FilePath, true);
                    executeJavascriptWithResult(frameId, (chars) String::Format(
                        "boss_resetfile_return(%d,%s);", CallID, (Success)? "true" : "false"), "", "BossChannel");
                }
                jump(method == "boss_movefile")
                {
                    const sint32 CallID = arguments.value(0).toInt();
                    const String OldFilePath = String("webpython/") + arguments.value(1).toString().toUtf8().constData();
                    const String NewFilePath = String("webpython/") + arguments.value(2).toString().toUtf8().constData();
                    const bool Success = Asset::RenameForWrite(OldFilePath, NewFilePath);
                    executeJavascriptWithResult(frameId, (chars) String::Format(
                        "boss_movefile_return(%d,%s);", CallID, (Success)? "true" : "false"), "", "BossChannel");
                }
                jump(method == "boss_hashfile")
                {
                    const sint32 CallID = arguments.value(0).toInt();
                    const String FilePath = String("webpython/") + arguments.value(1).toString().toUtf8().constData();
                    if(auto NewBuffer = Asset::ToBuffer(FilePath))
                    {
                        const sint32 FileSize = Buffer::CountOf(NewBuffer);
                        executeJavascriptWithResult(frameId, (chars) String::Format("boss_hashfile_return(%d,'%s');",
                            CallID, QCryptographicHash::hash(QByteArray((chars) NewBuffer, FileSize), QCryptographicHash::Sha256).toBase64().constData()), "", "BossChannel");
                        Buffer::Free(NewBuffer);
                    }
                    else executeJavascriptWithResult(frameId, (chars) String::Format(
                        "boss_hashfile_return(%d,'');", CallID), "", "BossChannel");
                }
            }
            void onQCefUrlRequest(const QCefBrowserId& browserId, const QCefFrameId& frameId, const QString& url)
            {
            }
            void onQCefQueryRequest(const QCefBrowserId& browserId, const QCefFrameId& frameId, const QCefQuery& query)
            {
            }
            void onJavascriptResult(const QCefBrowserId& browserId, const QCefFrameId& frameId, const QString& context, const QVariant& result)
            {
            }
            void onLoadStart(const QCefBrowserId& browserId, const QCefFrameId& frameId, bool isMainFrame, int transitionType)
            {
            }
            void onLoadEnd(const QCefBrowserId& browserId, const QCefFrameId& frameId, bool isMainFrame, int httpStatusCode)
            {
            }
            void onLoadError(const QCefBrowserId& browserId, const QCefFrameId& frameId, bool isMainFrame, int errorCode, const QString& errorMsg, const QString& failedUrl)
            {
            }

        protected:
            bool onNewPopup(const QCefFrameId& sourceFrameId, const QString& targetUrl, QString& targetFrameName,
                QCefView::CefWindowOpenDisposition targetDisposition, QRect& rect, QCefSetting& settings, bool& disableJavascriptAccess) override
            {
                return false;
            }
            void onNewDownloadItem(const QSharedPointer<QCefDownloadItem>& item, const QString& suggestedName) override
            {
                //DownloadManager::getInstance().AddNewDownloadItem(item);
            }
            void onUpdateDownloadItem(const QSharedPointer<QCefDownloadItem>& item) override
            {
                //DownloadManager::getInstance().UpdateDownloadItem(item);
            }

        protected:
            void resizeEvent(QResizeEvent* event) override
            {
                QCefView::resizeEvent(event);
            }
            void mousePressEvent(QMouseEvent* event) override
            {
                QCefView::mousePressEvent(event);
            }

        private:
            QRegion m_draggableRegion;
            QRegion m_nonDraggableRegion;
        };
    #endif

    class GroupingWindow : public QMainWindow
    {
        Q_OBJECT

    public:
        typedef std::function<void(bool active)> ActivatorCB;
        void SetActivator(ActivatorCB cb) {mActivatorCB = cb;}

    protected:
        void changeEvent(QEvent* event) Q_DECL_OVERRIDE
        {
            auto EventType = event->type();
            if(EventType == QEvent::ActivationChange)
                mActivatorCB(isActiveWindow());
            QWidget::changeEvent(event);
        }

    private:
        ActivatorCB mActivatorCB;
    };

    class UsbStorageWatcher : public QObject
    {
        Q_OBJECT
    public:
        explicit UsbStorageWatcher(QWidget* parent) : QObject(parent) {}

        void Start()
        {
            #if BOSS_LINUX
                StartLinux();
            #elif BOSS_WINDOWS
                SnapshotWindowsMounted();
            #endif
        }

        void Stop()
        {
            #if BOSS_LINUX
                StopLinux();
            #endif
        }

        void Enum()
        {
            for(const QStorageInfo& v : QStorageInfo::mountedVolumes())
            {
                if(!v.isValid() || !v.isReady()) continue;
                if(IsLikelyUsbStorage(v))
                {
                    const QString mountPath = v.rootPath();
                    const QString devNode = QString::fromUtf8(v.device()); // Linux에서 의미 있음
                    emit UsbStorageChanged(true, mountPath, devNode);
                }
            }
        }

        // Windows: call from nativeEvent(WM_DEVICECHANGE)
        bool OnWindowsDeviceChange()
        {
            bool IsDeviceStorage = false;
            #if BOSS_WINDOWS
                const QSet<QString> Cur = CurrentMountedRootsWindows();
                for(const auto& Root : Cur)
                    if(!mWinMounted.contains(Root))
                    {
                        IsDeviceStorage = true;
                        emit UsbStorageChanged(true, Root, QString());
                    }
                for(const auto& Root : mWinMounted)
                    if(!Cur.contains(Root))
                    {
                        IsDeviceStorage = true;
                        emit UsbStorageChanged(false, Root, QString());
                    }
                mWinMounted = Cur;
            #endif
            return IsDeviceStorage;
        }

    signals:
        // mounted=true: mountPath valid (may be empty if path resolution failed)
        void UsbStorageChanged(bool mounted, const QString& mountPath, const QString& devNode);

    private:
        static bool IsLikelyUsbStorage(const QStorageInfo& v)
        {
            if(!v.isValid() || !v.isReady())
                return false;
            const QString root = v.rootPath();
            if(root.isEmpty())
                return false;

            #if BOSS_WINDOWS
                if(GetDriveTypeW((LPCWSTR) root.utf16()) == DRIVE_REMOVABLE)
                    return true;
            #elif BOSS_LINUX
                const QByteArray dev = v.device();  // "/dev/sda1"
                const QString devStr = QString::fromUtf8(dev);

                if(devStr.startsWith("/dev/sd") ||
                   devStr.startsWith("/dev/mmc") ||
                   devStr.startsWith("/dev/nvme"))
                {
                    // mount 위치도 같이 확인
                    if(root.startsWith("/media") ||
                       root.startsWith("/run/media") ||
                       root.startsWith("/mnt"))
                        return true;
                }
            #endif
            return false;
        }

    private:
        // ---------------- Windows helpers ----------------
        #if BOSS_WINDOWS
            QSet<QString> mWinMounted;

            void SnapshotWindowsMounted()
            {
                mWinMounted = CurrentMountedRootsWindows();
            }

            static QSet<QString> CurrentMountedRootsWindows()
            {
                QSet<QString> Out;
                const DWORD Mask = GetLogicalDrives();
                for(sint32 i = 0; i < 26; ++i)
                {
                    if(!(Mask & (1 << i))) continue;
                    wchar_t RootW[4] = {0, 0, 0, 0};
                    RootW[0] = wchar_t(L'A' + i);
                    RootW[1] = L':';
                    RootW[2] = wchar_t(0x5C);
                    if(GetDriveTypeW(RootW) == DRIVE_REMOVABLE)
                        Out.insert(QString(QChar(wchar_t(L'A' + i))) + ":/");
                }
                return Out;
            }
        #endif

        // ---------------- Linux udev(block/partition) ----------------
        #if BOSS_LINUX
            udev* mUdev = nullptr;
            udev_monitor* mMon = nullptr;
            QSocketNotifier* mNotifier = nullptr;
            QHash<QString, QString> mDevNodeToMountPath;
            QHash<QString, sint32> mDevNodeToMountCount;

            void StartLinux()
            {
                if(mUdev) return;
                if(!(mUdev = udev_new())) return;
                if(!(mMon = udev_monitor_new_from_netlink(mUdev, "udev"))) return;

                // Mass storage appears under "block" subsystem (partitions: /dev/sdX1)
                udev_monitor_filter_add_match_subsystem_devtype(mMon, "block", nullptr);
                if(udev_monitor_enable_receiving(mMon) < 0) return;

                const int FD = udev_monitor_get_fd(mMon);
                mNotifier = new QSocketNotifier(FD, QSocketNotifier::Read, this);
                connect(mNotifier, &QSocketNotifier::activated, this, &UsbStorageWatcher::OnUsbStorageActivated);
                // udev does not replay already-attached devices → enumerate once
                QTimer::singleShot(0, this, [this](){ EnumLinuxExisting(); });
            }

            void StopLinux()
            {
                if(mNotifier)
                {
                    mNotifier->setEnabled(false);
                    mNotifier->deleteLater();
                    mNotifier = nullptr;
                }
                if(mMon)
                {
                    udev_monitor_unref(mMon);
                    mMon = nullptr;
                }
                if(mUdev)
                {
                    udev_unref(mUdev);
                    mUdev = nullptr;
                }
                mDevNodeToMountCount.clear();
            }

            void EnumLinuxExisting()
            {
                if(!mUdev) return;

                udev_enumerate* En = udev_enumerate_new(mUdev);
                if(!En) return;

                udev_enumerate_add_match_subsystem(En, "block");
                udev_enumerate_scan_devices(En);

                udev_list_entry* Devices = udev_enumerate_get_list_entry(En);
                for(udev_list_entry* Entry = Devices; Entry; Entry = udev_list_entry_get_next(Entry))
                {
                    const char* SyspathC = udev_list_entry_get_name(Entry);
                    if(!SyspathC) continue;

                    udev_device* Dev = udev_device_new_from_syspath(mUdev, SyspathC);
                    if(!Dev) continue;

                    if(!IsInterestingPartition(Dev))
                    {
                        udev_device_unref(Dev);
                        continue;
                    }

                    const QString DevNode = DevNodeOf(Dev); // "/dev/sda1"
                    if(!DevNode.isEmpty())
                    {
                        // already mounted?
                        BeginMountCheckLinux(DevNode, 12, false);
                    }

                    udev_device_unref(Dev);
                }

                udev_enumerate_unref(En);
            }

        private slots:
            void OnUsbStorageActivated(int fd)
            {
                while(true)
                {
                    udev_device* Dev = udev_monitor_receive_device(mMon);
                    if(!Dev) break;

                    const char* ActionC = udev_device_get_action(Dev);
                    const QString Action = ActionC ? QString::fromUtf8(ActionC) : QString();

                    if(!IsInterestingPartition(Dev))
                    {
                        udev_device_unref(Dev);
                        continue;
                    }

                    const QString DevNode = DevNodeOf(Dev); // "/dev/sda1"

                    if(Action == "add" || Action == "change")
                    {
                        // auto-mount may lag slightly
                        BeginMountCheckLinux(DevNode, 8, false);
                    }
                    else if(Action == "remove")
                    {
                        // MountPath확인
                        QString OldMountPath;
                        if(!DevNode.isEmpty())
                        {
                            mDevNodeToMountCount[DevNode]++;
                            auto it = mDevNodeToMountPath.find(DevNode);
                            if(it != mDevNodeToMountPath.end())
                            {
                                OldMountPath = it.value();
                                mDevNodeToMountPath.erase(it);
                            }
                        }
                        if(!DevNode.isEmpty())
                            TryUnmountByUdisks(DevNode, OldMountPath);
                        emit UsbStorageChanged(false, OldMountPath, DevNode);
                    }

                    udev_device_unref(Dev);
                }
            }

        private:
            static QString DevNodeOf(udev_device* dev)
            {
                const char* Node = udev_device_get_devnode(dev);
                return Node ? QString::fromUtf8(Node) : QString();
            }

            static bool IsUsbBus(udev_device* dev)
            {
                if(const char* Bus = udev_device_get_property_value(dev, "ID_BUS"))
                    if(QString::fromUtf8(Bus) == "usb")
                        return true;

                // fallback: walk parents to find usb subsystem
                udev_device* P = udev_device_get_parent(dev);
                while(P)
                {
                    const char* Sub = udev_device_get_subsystem(P);
                    if(Sub && QString::fromUtf8(Sub) == "usb")
                        return true;
                    P = udev_device_get_parent(P);
                }
                return false;
            }

            static bool IsInterestingPartition(udev_device* dev)
            {
                const char* DevType = udev_device_get_devtype(dev);
                if(!DevType || QString::fromUtf8(DevType) != "partition")
                    return false;

                if(!IsUsbBus(dev))
                    return false;

                const char* FsUsage = udev_device_get_property_value(dev, "ID_FS_USAGE");
                if(!FsUsage || QString::fromUtf8(FsUsage) != "filesystem")
                    return false;

                const char* FsType = udev_device_get_property_value(dev, "ID_FS_TYPE");
                if(!FsType) return false;

                const QString Node = DevNodeOf(dev);
                return !Node.isEmpty();
            }

			static QString UnescapeMountFieldLinux(QString s)
			{
			    // /proc/mounts escapes:
			    //  - space      -> \040
			    //  - tab        -> \011
			    //  - newline    -> \012
			    //  - backslash  -> \134
			    return s.replace("\\040", " ")
			            .replace("\\011", "\t")
			            .replace("\\012", "\n")
			            .replace("\\134", "\\");
			}

			static bool DevNodeMatchesLinux(const QString& mountedDev, const QString& targetDev)
			{
			    if(mountedDev == targetDev) return true;

			    // Handle disk event "/dev/sda" vs mounted partition "/dev/sda1"
			    if(!mountedDev.isEmpty() && !targetDev.isEmpty())
			    {
			        if(mountedDev.startsWith(targetDev)) return true;
			        if(targetDev.startsWith(mountedDev)) return true;
			    }
			    return false;
			}

			static QString FindMountPathForDeviceLinux(const QString& devNode)
			{
			    if(devNode.isEmpty()) return QString();

			    QFileInfo fi(devNode);
			    const QString Target = fi.exists() ? fi.canonicalFilePath() : devNode;

			    // /proc/self/mounts (non-blocking path for udev event thread)
			    {
			        QFile F("/proc/self/mounts");
			        if(F.open(QIODevice::ReadOnly))
			        {
			            QTextStream ts(&F);
			            while(!ts.atEnd())
			            {
			                const QString line = ts.readLine();
			                if(line.isEmpty()) continue;

			                const QStringList cols = line.split(' ', Qt::SkipEmptyParts);
			                if(cols.size() < 2) continue;

			                const QString mdev = cols[0];
			                const QString mnt  = UnescapeMountFieldLinux(cols[1]);

			                QFileInfo mfi(mdev);
			                const QString mcanon = mfi.exists() ? mfi.canonicalFilePath() : mdev;

			                if(DevNodeMatchesLinux(mcanon, Target))
			                    return mnt;
			            }
			        }
			    }

			    return QString();
			}

            void BeginMountCheckLinux(const QString& DevNode, sint32 RetryCount, bool MountRequested)
            {
                if(DevNode.isEmpty()) return;

                const sint32 CurCount = mDevNodeToMountCount.value(DevNode, 0);
                QString MountPath = FindMountPathForDeviceLinux(DevNode);
                if(!MountPath.isEmpty())
                {
                    mDevNodeToMountPath[DevNode] = MountPath;
                    emit UsbStorageChanged(true, MountPath, DevNode);
                    return;
                }

                if(0 < RetryCount)
                {
                    QTimer::singleShot(150, this, [this, DevNode, RetryCount, MountRequested, CurCount]()
                    {
                        if(mDevNodeToMountCount.value(DevNode, 0) != CurCount) return;
                        BeginMountCheckLinux(DevNode, RetryCount - 1, MountRequested);
                    });
                    return;
                }

                if(!MountRequested)
                {
                    BOSS_TRACE("USB storage mount requested (%s)", DevNode.toUtf8().constData());
                    EnsureMountedByUdisksAsync(DevNode);
                    return;
                }

                // MountPath가 비어있는 상태에서 mounted=true를 보내면
                // onUsbStorageChanged()에서 조용히 return되어
                // "USB저장장치를 연결하였습니다" 로그가 출력되지 않는다.
                BOSS_TRACE("USB storage mount failed (%s) - mountPath is empty", DevNode.toUtf8().constData());
            }

            void EnsureMountedByUdisksAsync(const QString& DevNode)
            {
                if(DevNode.isEmpty()) return;

                sint32& Count = mDevNodeToMountCount[DevNode];
                Count++;
                const sint32 CurCount = Count;

                QProcess* P = new QProcess(this);
                connect(P, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    this, [this, P, DevNode, CurCount](int exitCode, QProcess::ExitStatus exitStatus)
                {
                    const QString StdOut = QString::fromUtf8(P->readAllStandardOutput()).trimmed();
                    const QString StdErr = QString::fromUtf8(P->readAllStandardError()).trimmed();
                    P->deleteLater();
                    if(mDevNodeToMountCount.value(DevNode, 0) != CurCount) return;

                    BOSS_TRACE("udisksctl mount result dev=%s exit=%d status=%d out=%s err=%s",
                        DevNode.toUtf8().constData(), exitCode, (int) exitStatus,
                        StdOut.toUtf8().constData(), StdErr.toUtf8().constData());

                    if(exitStatus == QProcess::NormalExit && exitCode == 0)
                    {
                        QTimer::singleShot(150, this, [this, DevNode, CurCount]()
                        {
                            if(mDevNodeToMountCount.value(DevNode, 0) != CurCount) return;
                            BeginMountCheckLinux(DevNode, 16, true);
                        });
                        return;
                    }

                    EnsureMountedByMountAsync(DevNode, CurCount);
                });
                P->start("udisksctl", {"mount", "-b", DevNode, "--no-user-interaction"});
                if(!P->waitForStarted(1000))
                {
                    BOSS_TRACE("udisksctl mount start failed dev=%s", DevNode.toUtf8().constData());
                    P->deleteLater();
                    EnsureMountedByMountAsync(DevNode, CurCount);
                }
            }

            void EnsureMountedByMountAsync(const QString& DevNode, sint32 CurCount)
            {
                if(DevNode.isEmpty()) return;

                const QString MountPoint = ChooseMountPointLinux(DevNode);
                const bool IsRoot = (geteuid() == 0);

                QProcess* Mk = new QProcess(this);
                connect(Mk, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    this, [this, Mk, DevNode, MountPoint, CurCount, IsRoot](int mkExitCode, QProcess::ExitStatus mkExitStatus)
                {
                    const QString MkOut = QString::fromUtf8(Mk->readAllStandardOutput()).trimmed();
                    const QString MkErr = QString::fromUtf8(Mk->readAllStandardError()).trimmed();
                    Mk->deleteLater();

                    if(mDevNodeToMountCount.value(DevNode, 0) != CurCount) return;

                    BOSS_TRACE("mount mkdir result dev=%s point=%s sudo=%d exit=%d status=%d out=%s err=%s",
                        DevNode.toUtf8().constData(), MountPoint.toUtf8().constData(), IsRoot ? 0 : 1,
                        mkExitCode, (int) mkExitStatus,
                        MkOut.toUtf8().constData(), MkErr.toUtf8().constData());

                    if(mkExitStatus != QProcess::NormalExit || mkExitCode != 0)
                    {
                        BOSS_TRACE("USB storage mount failed (%s) - mkdir failed", DevNode.toUtf8().constData());
                        return;
                    }

                    QProcess* M = new QProcess(this);
                    connect(M, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                        this, [this, M, DevNode, MountPoint, CurCount, IsRoot](int mountExitCode, QProcess::ExitStatus mountExitStatus)
                    {
                        const QString MountOut = QString::fromUtf8(M->readAllStandardOutput()).trimmed();
                        const QString MountErr = QString::fromUtf8(M->readAllStandardError()).trimmed();
                        M->deleteLater();

                        if(mDevNodeToMountCount.value(DevNode, 0) != CurCount) return;

                        BOSS_TRACE("mount fallback result dev=%s point=%s sudo=%d exit=%d status=%d out=%s err=%s",
                            DevNode.toUtf8().constData(), MountPoint.toUtf8().constData(), IsRoot ? 0 : 1,
                            mountExitCode, (int) mountExitStatus,
                            MountOut.toUtf8().constData(), MountErr.toUtf8().constData());

                        if(mountExitStatus == QProcess::NormalExit && mountExitCode == 0)
                        {
                            QDir Dir(MountPoint);
                            if(Dir.exists())
                            {
                                mDevNodeToMountPath[DevNode] = MountPoint;
                                BOSS_TRACE("USB storage mounted by fallback dev=%s point=%s",
                                    DevNode.toUtf8().constData(), MountPoint.toUtf8().constData());

                                emit UsbStorageChanged(true, MountPoint, DevNode);
                                return;
                            }

                            BOSS_TRACE("USB storage mount failed (%s) - mount point does not exist (%s)",
                                DevNode.toUtf8().constData(), MountPoint.toUtf8().constData());
                            return;
                        }

                        BeginMountCheckLinux(DevNode, 16, true);
                    });

                    if(IsRoot)
                        M->start("mount", {DevNode, MountPoint});
                    else
                        M->start("sudo", {"-n", "mount", DevNode, MountPoint});

                    if(!M->waitForStarted(1000))
                    {
                        BOSS_TRACE("mount fallback start failed dev=%s point=%s sudo=%d",
                            DevNode.toUtf8().constData(), MountPoint.toUtf8().constData(), IsRoot ? 0 : 1);
                        M->deleteLater();
                    }
                });

                if(IsRoot)
                    Mk->start("mkdir", {"-p", MountPoint});
                else
                    Mk->start("sudo", {"-n", "mkdir", "-p", MountPoint});

                if(!Mk->waitForStarted(1000))
                {
                    BOSS_TRACE("mount mkdir start failed dev=%s point=%s sudo=%d",
                        DevNode.toUtf8().constData(), MountPoint.toUtf8().constData(), IsRoot ? 0 : 1);
                    Mk->deleteLater();
                }
            }

            static QString SanitizeMountName(QString s)
            {
                if(s.isEmpty()) return s;
                // allow [A-Za-z0-9._-], replace others with '_'
                for(int i = 0; i < s.length(); ++i)
                {
                    const QChar c = s.at(i);
                    const bool ok =
                        (c >= 'a' && c <= 'z') ||
                        (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') ||
                        c == '.' || c == '_' || c == '-';
                    if(!ok) s[i] = '_';
                }
                // prevent empty/awkward names
                s = s.trimmed();
                if(s.isEmpty()) s = "usb";
                return s;
            }

            static QString BlkidValue(const QString& devNode, const QString& key)
            {
                if(devNode.isEmpty()) return QString();
                QProcess P;
                P.start("blkid", {"-o", "value", "-s", key, devNode});
                if(!P.waitForFinished(1500)) return QString();
                if(P.exitStatus() != QProcess::NormalExit) return QString();
                return QString::fromUtf8(P.readAllStandardOutput()).trimmed();
            }

            static QString ChooseMountPointLinux(const QString& devNode)
            {
                // Prefer LABEL, then UUID suffix
                QString label = SanitizeMountName(BlkidValue(devNode, "LABEL"));
                if(label.isEmpty()) label = "usb";

                QString base = "/mnt";
                QString name = "usb_" + label;
                QString path = base + "/" + name;

                // Avoid collisions (multi-USB)
                for(int i = 0; i < 32; ++i)
                {
                    const QString candidate = (i == 0) ? path : (path + "_" + QString::number(i + 1));
                    QFileInfo fi(candidate);
                    if(!fi.exists() || fi.isDir())
                        return candidate;
                }
                // fallback
                return "/mnt/usb";
            }

            static bool EnsureMountedByUdisks(const QString& devNode)
			{
			    if(devNode.isEmpty()) return false;

			    // 1) Try udisksctl (works when udisks2 + polkit allow non-root mounting)
			    {
			        QProcess P;
			        P.start("udisksctl", {"mount", "-b", devNode, "--no-user-interaction"});
			        if(P.waitForFinished(4000) && P.exitStatus() == QProcess::NormalExit && P.exitCode() == 0)
			            return true;
			    }

			    // 2) Fallback: classic mount (ONLY if running as root)
			    if(geteuid() != 0)
			        return false;

			    const QString mountPoint = ChooseMountPointLinux(devNode);

			    {
			        QProcess Mk;
			        Mk.start("mkdir", {"-p", mountPoint});
			        Mk.waitForFinished(1500);
			    }

			    QProcess M;
			    M.start("mount", {devNode, mountPoint});
			    if(!M.waitForFinished(5000)) return false;
			    return (M.exitStatus() == QProcess::NormalExit && M.exitCode() == 0);
			}

            static bool TryUnmountByUdisks(const QString& devNode, const QString& mountPathHint)
            {
                if(devNode.isEmpty() && mountPathHint.isEmpty()) return false;

                // 1) Try udisksctl first
                if(!devNode.isEmpty())
                {
                    QProcess P;
                    P.start("udisksctl", {"unmount", "-b", devNode});
                    if(P.waitForFinished(3000) && P.exitStatus() == QProcess::NormalExit && P.exitCode() == 0)
                        return true;
                }

                // 2) Fallback: umount by mount path or dev node
                QString target = !mountPathHint.isEmpty() ? mountPathHint : devNode;
                if(target.isEmpty()) return false;

                QProcess U;
                U.start("umount", {target});
                if(!U.waitForFinished(4000)) return false;
                return (U.exitStatus() == QProcess::NormalExit && U.exitCode() == 0);
            }
        #endif
    };

    class NetworkWatcher : public QObject
    {
        Q_OBJECT
    public:
        explicit NetworkWatcher(QObject* parent) : QObject(parent)
        {
            connect(&mTimer, &QTimer::timeout, this, &NetworkWatcher::Enum);
        }

        void Start()
        {
            #if BOSS_LINUX
                StartLinuxMonitor();
                Enum();
            #elif BOSS_WINDOWS
                if(!mWlan)
                {
                    DWORD Ver = 0;
                    if(WlanOpenHandle(2, nullptr, &Ver, &mWlan) == ERROR_SUCCESS)
                    {
                        DWORD Prev = 0;
                        WlanRegisterNotification(mWlan,
                            WLAN_NOTIFICATION_SOURCE_ACM | WLAN_NOTIFICATION_SOURCE_MSM,
                            FALSE, &NetworkWatcher::WlanNotify, this, nullptr, &Prev);
                    }
                }
                // Windows에서 3초 주기 Wi-Fi 열거/스캔은 UI 버벅임의 원인이다.
                // 최초 1회만 백그라운드로 조회하고, 이후는 WLAN 알림시에만 debounce 조회한다.
                RequestWindowsEnum();
            #endif
        }

        void Stop()
        {
            mTimer.stop();
            #if BOSS_LINUX
                StopLinuxProcesses();
            #elif BOSS_WINDOWS
                mWindowsStarted = false;
                mWindowsEnumDebounce.stop();
                mWindowsEnumPending = false;
                if(mWlan)
                {
                    DWORD Prev = 0;
                    WlanRegisterNotification(mWlan, WLAN_NOTIFICATION_SOURCE_NONE,
                        TRUE, nullptr, nullptr, nullptr, &Prev);
                    WlanCloseHandle(mWlan, nullptr);
                    mWlan = nullptr;
                }
            #endif
        }
        bool ConnectWifi(const QString& ssid, const QString& password)
        {
            #if BOSS_WINDOWS
                if(ssid.isEmpty()) return false;
                if(!mWlan)
                {
                    DWORD Ver = 0;
                    if(WlanOpenHandle(2, nullptr, &Ver, &mWlan) != ERROR_SUCCESS)
                        return false;
                }

                PWLAN_INTERFACE_INFO_LIST IfList = nullptr;
                if(WlanEnumInterfaces(mWlan, nullptr, &IfList) != ERROR_SUCCESS || !IfList)
                    return false;

                bool Result = false;
                for(DWORD i = 0; i < IfList->dwNumberOfItems && !Result; ++i)
                {
                    const WLAN_INTERFACE_INFO& If = IfList->InterfaceInfo[i];
                    const QString Ssid = XmlEscape(ssid);
                    const QString Password = XmlEscape(password);
                    const QString Xml = password.isEmpty()?
                        QString("<?xml version=\"1.0\"?>"
                            "<WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\">"
                            "<name>%1</name>"
                            "<SSIDConfig><SSID><name>%1</name></SSID></SSIDConfig>"
                            "<connectionType>ESS</connectionType>"
                            "<connectionMode>manual</connectionMode>"
                            "<MSM><security><authEncryption>"
                            "<authentication>open</authentication>"
                            "<encryption>none</encryption>"
                            "<useOneX>false</useOneX>"
                            "</authEncryption></security></MSM>"
                            "</WLANProfile>").arg(Ssid) :
                        QString("<?xml version=\"1.0\"?>"
                            "<WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\">"
                            "<name>%1</name>"
                            "<SSIDConfig><SSID><name>%1</name></SSID></SSIDConfig>"
                            "<connectionType>ESS</connectionType>"
                            "<connectionMode>manual</connectionMode>"
                            "<MSM><security>"
                            "<authEncryption>"
                            "<authentication>WPA2PSK</authentication>"
                            "<encryption>AES</encryption>"
                            "<useOneX>false</useOneX>"
                            "</authEncryption>"
                            "<sharedKey>"
                            "<keyType>passPhrase</keyType>"
                            "<protected>false</protected>"
                            "<keyMaterial>%2</keyMaterial>"
                            "</sharedKey>"
                            "</security></MSM>"
                            "</WLANProfile>").arg(Ssid, Password);

                    DWORD Reason = 0;
                    if(WlanSetProfile(mWlan, &If.InterfaceGuid, 0, (LPCWSTR) Xml.utf16(),
                        nullptr, TRUE, nullptr, &Reason) == ERROR_SUCCESS)
                    {
                        WLAN_CONNECTION_PARAMETERS Params = {};
                        Params.wlanConnectionMode = wlan_connection_mode_profile;
                        Params.strProfile = (LPCWSTR) ssid.utf16();
                        Params.dot11BssType = dot11_BSS_type_infrastructure;
                        if(WlanConnect(mWlan, &If.InterfaceGuid, &Params, nullptr) == ERROR_SUCCESS)
                            Result = true;
                    }
                }

                WlanFreeMemory(IfList);
                RequestWindowsEnum();
                return Result;
            #elif BOSS_LINUX
                if(ssid.isEmpty()) return false;

                const QString Ssid = ssid;
                const QString Password = password;
                QThread* Thread = QThread::create([this, Ssid, Password]()
                {
                    auto RunNmcli = [](const QStringList& args)->bool
                    {
                        QProcess P;
                        P.start("nmcli", args);
                        if(!P.waitForFinished(15000))
                        {
                            qDebug() << "[WIFI] timeout =" << args;
                            P.kill();
                            P.waitForFinished();
                            return false;
                        }

                        const QString StdOut = QString::fromUtf8(P.readAllStandardOutput());
                        const QString StdErr = QString::fromUtf8(P.readAllStandardError());
                        qDebug() << "[WIFI] args =" << args;
                        qDebug() << "[WIFI] stdout =" << StdOut;
                        qDebug() << "[WIFI] stderr =" << StdErr;
                        qDebug() << "[WIFI] exitCode =" << P.exitCode();

                        return (P.exitStatus() == QProcess::NormalExit && P.exitCode() == 0);
                    };

                    RunNmcli({"connection", "delete", Ssid});

                    bool Result = RunNmcli({"connection", "add",
                        "type", "wifi",
                        "ifname", "wlan0",
                        "con-name", Ssid,
                        "ssid", Ssid});

                    if(Result && !Password.isEmpty())
                        Result = RunNmcli({"connection", "modify", Ssid,
                            "wifi-sec.key-mgmt", "wpa-psk",
                            "wifi-sec.psk", Password});

                    if(Result)
                        Result = RunNmcli({"connection", "up", Ssid});

                    qDebug() << "[WIFI] connectResult =" << Result;
                    QMetaObject::invokeMethod(this, &NetworkWatcher::Enum, Qt::QueuedConnection);
                });
                connect(Thread, &QThread::finished, Thread, &QObject::deleteLater);
                Thread->start();
                return true;
            #else
                (void) ssid;
                (void) password;
                return false;
            #endif
        }

        bool DisconnectWifi()
        {
            #if BOSS_WINDOWS
                if(!mWlan)
                {
                    DWORD Ver = 0;
                    if(WlanOpenHandle(2, nullptr, &Ver, &mWlan) != ERROR_SUCCESS)
                        return false;
                }

                PWLAN_INTERFACE_INFO_LIST IfList = nullptr;
                if(WlanEnumInterfaces(mWlan, nullptr, &IfList) != ERROR_SUCCESS || !IfList)
                    return false;

                bool Result = false;
                for(DWORD i = 0; i < IfList->dwNumberOfItems; ++i)
                {
                    const WLAN_INTERFACE_INFO& If = IfList->InterfaceInfo[i];
                    if(WlanDisconnect(mWlan, &If.InterfaceGuid, nullptr) == ERROR_SUCCESS)
                        Result = true;
                }

                WlanFreeMemory(IfList);
                RequestWindowsEnum();
                return Result;
            #elif BOSS_LINUX
                QThread* Thread = QThread::create([this]()
                {
                    auto RunNmcli = [](const QStringList& args, int timeout)->QString
                    {
                        QProcess P;
                        P.start("nmcli", args);
                        if(!P.waitForFinished(timeout))
                        {
                            qDebug() << "[WIFI] timeout =" << args;
                            P.kill();
                            P.waitForFinished();
                            return QString();
                        }

                        const QString StdOut = QString::fromUtf8(P.readAllStandardOutput());
                        const QString StdErr = QString::fromUtf8(P.readAllStandardError());
                        qDebug() << "[WIFI] args =" << args;
                        qDebug() << "[WIFI] stdout =" << StdOut;
                        qDebug() << "[WIFI] stderr =" << StdErr;
                        qDebug() << "[WIFI] exitCode =" << P.exitCode();
                        return (P.exitStatus() == QProcess::NormalExit && P.exitCode() == 0)? StdOut : QString();
                    };

                    bool Result = false;
                    const QString Out = RunNmcli({"-t", "-f", "DEVICE,TYPE,STATE", "dev", "status"}, 3000);
                    const QStringList Lines = Out.split('\n', Qt::SkipEmptyParts);
                    for(const QString& Line : Lines)
                    {
                        const QStringList Cols = Line.split(':');
                        if(3 <= Cols.size() && Cols[1] == "wifi" && Cols[2] == "connected")
                        {
                            const QString Ret = RunNmcli({"dev", "disconnect", Cols[0]}, 8000);
                            if(!Ret.isEmpty()) Result = true;
                        }
                    }

                    qDebug() << "[WIFI] disconnectResult =" << Result;
                    QMetaObject::invokeMethod(this, &NetworkWatcher::Enum, Qt::QueuedConnection);
                });
                connect(Thread, &QThread::finished, Thread, &QObject::deleteLater);
                Thread->start();
                return true;
            #else
                return false;
            #endif
        }

        void Enum()
        {
            #if BOSS_LINUX
                EnumLinuxAsync();
            #elif BOSS_WINDOWS
                RequestWindowsEnum();
            #endif
        }

    signals:
        void NetworkChanged(const QString& state);

    private:
        struct NetItem
        {
            bool Connected {false};
            QString Ssid;
            sint32 Signal {0};
            QString Security;
            QString Ip;
        };

        static void MergeItem(QList<NetItem>& items, const NetItem& item)
        {
            for(NetItem& Cur : items)
            {
                if(Cur.Ssid == item.Ssid)
                {
                    if(item.Connected) Cur.Connected = true;
                    if(Cur.Signal < item.Signal) Cur.Signal = item.Signal;
                    if(Cur.Security.isEmpty()) Cur.Security = item.Security;
                    if(!item.Ip.isEmpty()) Cur.Ip = item.Ip;
                    return;
                }
            }
            items.append(item);
        }

        static QString BuildState(const QList<NetItem>& items)
        {
            QStringList Lines;
            for(const NetItem& Cur : items)
            {
                Lines << QString("%1|%2|%3|%4|%5")
                    .arg(Cur.Connected ? 1 : 0)
                    .arg(Cur.Ssid)
                    .arg(Cur.Signal)
                    .arg(Cur.Security)
                    .arg(Cur.Ip);
            }
            return Lines.join('\n');
        }

        #if BOSS_LINUX
            QProcess* mLinuxMonitorProcess = nullptr;
            bool mLinuxStarted = false;
            QProcess* mWifiEnumProcess = nullptr;
            QProcess* mIpEnumProcess = nullptr;
            QList<NetItem> mEnumItems;
            bool mEnumRunning = false;
            bool mEnumPending = false;

            void StartLinuxMonitor()
            {
                mLinuxStarted = true;
                if(mLinuxMonitorProcess)
                    return;

                QProcess* P = new QProcess(this);
                mLinuxMonitorProcess = P;

                connect(P, &QProcess::readyReadStandardOutput, this, [this, P]()
                {
                    if(mLinuxMonitorProcess != P)
                        return;
                    P->readAllStandardOutput();
                    RequestLinuxEnum();
                });
                connect(P, &QProcess::readyReadStandardError, this, [P]()
                {
                    P->readAllStandardError();
                });
                connect(P, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    this, [this, P](int, QProcess::ExitStatus)
                {
                    if(mLinuxMonitorProcess != P)
                        return;
                    mLinuxMonitorProcess = nullptr;
                    P->deleteLater();
                    if(mLinuxStarted)
                        QTimer::singleShot(3000, this, &NetworkWatcher::StartLinuxMonitor);
                });
                connect(P, &QProcess::errorOccurred, this, [this, P](QProcess::ProcessError)
                {
                    if(mLinuxMonitorProcess != P)
                        return;
                    mLinuxMonitorProcess = nullptr;
                    P->deleteLater();
                    if(mLinuxStarted)
                        QTimer::singleShot(3000, this, &NetworkWatcher::StartLinuxMonitor);
                });

                // nmcli monitor는 장시간 대기하면서 변경 이벤트만 알려준다.
                // dev wifi list처럼 3초마다 AP 스캔을 강제하지 않는다.
                P->start("nmcli", {"monitor"});
            }

            void StopLinuxProcesses()
            {
                auto KillProcess = [](QProcess*& p)
                {
                    if(p)
                    {
                        QObject::disconnect(p, nullptr, nullptr, nullptr);
                        if(p->state() != QProcess::NotRunning)
                            p->kill();
                        p->deleteLater();
                        p = nullptr;
                    }
                };
                KillProcess(mLinuxMonitorProcess);
                KillProcess(mWifiEnumProcess);
                KillProcess(mIpEnumProcess);
                mLinuxStarted = false;
                mEnumRunning = false;
                mEnumPending = false;
                mEnumItems.clear();
            }

            void RequestLinuxEnum()
            {
                if(!mLinuxEnumDebounce.isActive())
                {
                    mLinuxEnumDebounce.setSingleShot(true);
                    connect(&mLinuxEnumDebounce, &QTimer::timeout, this, &NetworkWatcher::EnumLinuxAsync, Qt::UniqueConnection);
                }
                mLinuxEnumDebounce.start(700);
            }

            QTimer mLinuxEnumDebounce;

            void EnumLinuxAsync()
            {
                if(mEnumRunning)
                {
                    mEnumPending = true;
                    return;
                }

                mEnumRunning = true;
                mEnumPending = false;
                mEnumItems.clear();
                StartWifiEnumProcess();
            }

            void FinishLinuxEnum(const QString& state)
            {
                mEnumRunning = false;

                if(state != mLastState)
                {
                    mLastState = state;
                    emit NetworkChanged(state);
                }

                if(mEnumPending)
                    QTimer::singleShot(0, this, &NetworkWatcher::EnumLinuxAsync);
            }

            void StartWifiEnumProcess()
            {
                if(mWifiEnumProcess)
                    return;

                QProcess* P = new QProcess(this);
                mWifiEnumProcess = P;

                connect(P, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    this, [this, P](int, QProcess::ExitStatus ExitStatus)
                {
                    if(mWifiEnumProcess != P)
                        return;

                    if(ExitStatus == QProcess::NormalExit)
                    {
                        const QString Out = QString::fromUtf8(P->readAllStandardOutput());
                        const QStringList Lines = Out.split('\n', Qt::SkipEmptyParts);
                        for(const QString& Line : Lines)
                        {
                            const QStringList Cols = Line.split(':');
                            if(4 <= Cols.size())
                            {
                                NetItem Cur;
                                Cur.Connected = (Cols[0] == "yes");
                                Cur.Ssid = Cols[1];
                                Cur.Signal = Cols[2].toInt();
                                Cur.Security = Cols.mid(3).join(":");
                                if(!Cur.Ssid.isEmpty())
                                    MergeItem(mEnumItems, Cur);
                            }
                        }
                    }

                    mWifiEnumProcess = nullptr;
                    P->deleteLater();
                    StartIpEnumProcess();
                });
                connect(P, &QProcess::errorOccurred, this, [this, P](QProcess::ProcessError)
                {
                    if(mWifiEnumProcess != P)
                        return;
                    mWifiEnumProcess = nullptr;
                    P->deleteLater();
                    StartIpEnumProcess();
                });
                QTimer::singleShot(3000, P, [this, P]()
                {
                    if(mWifiEnumProcess == P && P->state() != QProcess::NotRunning)
                        P->kill();
                });

                // --rescan no: 주기적인 강제 Wi-Fi 스캔을 피한다.
                // nmcli 버전에 따라 --rescan 미지원이면 errorOccurred/finished 후 IP만 갱신된다.
                P->start("nmcli", {"-t", "-f", "ACTIVE,SSID,SIGNAL,SECURITY", "dev", "wifi", "list", "--rescan", "no"});
            }

            void StartIpEnumProcess()
            {
                if(mIpEnumProcess)
                    return;

                QProcess* P = new QProcess(this);
                mIpEnumProcess = P;

                connect(P, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    this, [this, P](int, QProcess::ExitStatus ExitStatus)
                {
                    if(mIpEnumProcess != P)
                        return;

                    if(ExitStatus == QProcess::NormalExit)
                    {
                        const QString Ip = QString::fromUtf8(P->readAllStandardOutput()).trimmed().split(' ', Qt::SkipEmptyParts).value(0);
                        for(NetItem& Cur : mEnumItems)
                            if(Cur.Connected)
                                Cur.Ip = Ip;
                    }

                    const QString State = BuildState(mEnumItems);
                    mIpEnumProcess = nullptr;
                    P->deleteLater();
                    FinishLinuxEnum(State);
                });
                connect(P, &QProcess::errorOccurred, this, [this, P](QProcess::ProcessError)
                {
                    if(mIpEnumProcess != P)
                        return;
                    const QString State = BuildState(mEnumItems);
                    mIpEnumProcess = nullptr;
                    P->deleteLater();
                    FinishLinuxEnum(State);
                });
                QTimer::singleShot(1000, P, [this, P]()
                {
                    if(mIpEnumProcess == P && P->state() != QProcess::NotRunning)
                        P->kill();
                });
                P->start("hostname", {"-I"});
            }
        #endif

        #if BOSS_WINDOWS
            HANDLE mWlan = nullptr;
            bool mWindowsStarted = true;
            bool mWindowsEnumRunning = false;
            bool mWindowsEnumPending = false;
            QTimer mWindowsEnumDebounce;

            void RequestWindowsEnum()
            {
                if(!mWindowsStarted)
                    return;
                if(!mWindowsEnumDebounce.isActive())
                {
                    mWindowsEnumDebounce.setSingleShot(true);
                    connect(&mWindowsEnumDebounce, &QTimer::timeout,
                        this, &NetworkWatcher::EnumWindowsAsync, Qt::UniqueConnection);
                }
                mWindowsEnumDebounce.start(700);
            }

            void EnumWindowsAsync()
            {
                if(mWindowsEnumRunning)
                {
                    mWindowsEnumPending = true;
                    return;
                }

                mWindowsEnumRunning = true;
                mWindowsEnumPending = false;

                QPointer<NetworkWatcher> Self(this);
                QThread* Thread = QThread::create([Self]()
                {
                    const QString State = EnumWindowsSnapshot();
                    QMetaObject::invokeMethod(qApp, [Self, State]()
                    {
                        if(!Self)
                            return;

                        Self->mWindowsEnumRunning = false;
                        if(State != Self->mLastState)
                        {
                            Self->mLastState = State;
                            emit Self->NetworkChanged(State);
                        }
                        if(Self->mWindowsEnumPending)
                            Self->RequestWindowsEnum();
                    }, Qt::QueuedConnection);
                });
                connect(Thread, &QThread::finished, Thread, &QObject::deleteLater);
                Thread->start();
            }

            static QString XmlEscape(const QString& text)
            {
                QString Result = text;
                Result.replace("&", "&amp;");
                Result.replace("<", "&lt;");
                Result.replace(">", "&gt;");
                Result.replace("\"", "&quot;");
                Result.replace("'", "&apos;");
                return Result;
            }

            static QString SsidToString(const DOT11_SSID& ssid)
            {
                if(ssid.uSSIDLength == 0) return QString();
                return QString::fromUtf8((const char*) ssid.ucSSID, (int) ssid.uSSIDLength);
            }

            static QString AuthToString(DOT11_AUTH_ALGORITHM auth)
            {
                switch(auth)
                {
                case DOT11_AUTH_ALGO_80211_OPEN: return "OPEN";
                case DOT11_AUTH_ALGO_80211_SHARED_KEY: return "SHARED";
                case DOT11_AUTH_ALGO_WPA: return "WPA";
                case DOT11_AUTH_ALGO_WPA_PSK: return "WPA-PSK";
                case DOT11_AUTH_ALGO_WPA_NONE: return "WPA-NONE";
                case DOT11_AUTH_ALGO_RSNA: return "WPA2";
                case DOT11_AUTH_ALGO_RSNA_PSK: return "WPA2-PSK";
                case DOT11_AUTH_ALGO_WPA3: return "WPA3";
                case DOT11_AUTH_ALGO_WPA3_SAE: return "WPA3-SAE";
                case DOT11_AUTH_ALGO_OWE: return "OWE";
                default: break;
                }
                return QString::number((int) auth);
            }

            static QString LocalIp()
            {
                const QList<QHostAddress> List = QNetworkInterface::allAddresses();
                for(const QHostAddress& Cur : List)
                    if(Cur.protocol() == QAbstractSocket::IPv4Protocol && !Cur.isLoopback())
                        return Cur.toString();
                return QString();
            }


            static void EnumWindowsNetsh(QList<NetItem>& items, const QString& connectedSsid, const QString& connectedIp)
            {
                QProcess P;
                P.start("netsh.exe", {"wlan", "show", "networks", "mode=bssid"});
                if(!P.waitForFinished(5000) || P.exitStatus() != QProcess::NormalExit)
                    return;

                const QString Out = QString::fromLocal8Bit(P.readAllStandardOutput());
                const QStringList Lines = Out.split('\n', Qt::SkipEmptyParts);
                NetItem Cur;
                bool HasItem = false;

                auto Flush = [&]()
                {
                    if(HasItem && !Cur.Ssid.isEmpty() && (0 < Cur.Signal || !Cur.Security.isEmpty()))
                    {
                        Cur.Connected = (!connectedSsid.isEmpty() && Cur.Ssid == connectedSsid);
                        if(Cur.Connected) Cur.Ip = connectedIp;
                        MergeItem(items, Cur);
                    }
                    Cur = NetItem();
                    HasItem = false;
                };

                for(QString Line : Lines)
                {
                    Line = Line.trimmed();
                    const sint32 Pos = Line.indexOf(':');
                    if(Pos < 0) continue;

                    const QString Key = Line.left(Pos).trimmed();
                    const QString Value = Line.mid(Pos + 1).trimmed();
                    if(Key.startsWith("SSID", Qt::CaseInsensitive) && !Key.startsWith("BSSID", Qt::CaseInsensitive))
                    {
                        Flush();
                        Cur.Ssid = Value;
                        HasItem = true;
                    }
                    else if(HasItem && 0 <= Value.indexOf('%'))
                    {
                        Cur.Signal = Value.left(Value.indexOf('%')).trimmed().toInt();
                    }
                    else if(HasItem && (0 <= Key.indexOf("Authentication", 0, Qt::CaseInsensitive) || 0 <= Key.indexOf(QString::fromUtf8("인증"))))
                    {
                        Cur.Security = Value;
                    }
                }
                Flush();
            }

            static QString EnumWindowsSnapshot()
            {
                QList<NetItem> Items;

                HANDLE Wlan = nullptr;
                DWORD Ver = 0;
                if(WlanOpenHandle(2, nullptr, &Ver, &Wlan) != ERROR_SUCCESS || !Wlan)
                    return BuildState(Items);

                PWLAN_INTERFACE_INFO_LIST IfList = nullptr;
                if(WlanEnumInterfaces(Wlan, nullptr, &IfList) != ERROR_SUCCESS || !IfList)
                {
                    WlanCloseHandle(Wlan, nullptr);
                    return BuildState(Items);
                }

                for(DWORD i = 0; i < IfList->dwNumberOfItems; ++i)
                {
                    const WLAN_INTERFACE_INFO& If = IfList->InterfaceInfo[i];
                    QString ConnectedSsid;
                    QString ConnectedIp;

                    DWORD DataSize = 0;
                    WLAN_OPCODE_VALUE_TYPE OpCode;
                    PWLAN_CONNECTION_ATTRIBUTES Attr = nullptr;
                    if(WlanQueryInterface(Wlan, &If.InterfaceGuid,
                        wlan_intf_opcode_current_connection, nullptr,
                        &DataSize, (PVOID*) &Attr, &OpCode) == ERROR_SUCCESS && Attr)
                    {
                        if(Attr->isState == wlan_interface_state_connected)
                        {
                            ConnectedSsid = SsidToString(Attr->wlanAssociationAttributes.dot11Ssid);
                            ConnectedIp = LocalIp();

                            NetItem Cur;
                            Cur.Connected = true;
                            Cur.Ssid = ConnectedSsid;
                            Cur.Signal = (sint32) Attr->wlanAssociationAttributes.wlanSignalQuality;
                            Cur.Security = AuthToString(Attr->wlanSecurityAttributes.dot11AuthAlgorithm);
                            Cur.Ip = ConnectedIp;
                            if(!Cur.Ssid.isEmpty())
                                MergeItem(Items, Cur);
                        }
                        WlanFreeMemory(Attr);
                    }

                    // 중요: WlanScan()과 netsh.exe 호출은 하지 않는다.
                    // 둘 다 Windows WLAN 서비스/드라이버를 건드려 2~4초 주기 UI 스터터를 만든다.
                    // 캐시된 목록만 가져와서 UI를 막지 않는 백그라운드 스냅샷으로 사용한다.
                    PWLAN_AVAILABLE_NETWORK_LIST NetList = nullptr;
                    if(WlanGetAvailableNetworkList(Wlan, &If.InterfaceGuid, 0, nullptr, &NetList) == ERROR_SUCCESS && NetList)
                    {
                        for(DWORD j = 0; j < NetList->dwNumberOfItems; ++j)
                        {
                            const WLAN_AVAILABLE_NETWORK& Net = NetList->Network[j];
                            NetItem Cur;
                            Cur.Ssid = SsidToString(Net.dot11Ssid);
                            Cur.Signal = (sint32) Net.wlanSignalQuality;
                            Cur.Security = AuthToString(Net.dot11DefaultAuthAlgorithm);
                            Cur.Connected = ((Net.dwFlags & WLAN_AVAILABLE_NETWORK_CONNECTED) != 0) || (!ConnectedSsid.isEmpty() && Cur.Ssid == ConnectedSsid);
                            if(Cur.Connected) Cur.Ip = ConnectedIp;
                            if(!Cur.Ssid.isEmpty())
                                MergeItem(Items, Cur);
                        }
                        WlanFreeMemory(NetList);
                    }
                }

                WlanFreeMemory(IfList);
                WlanCloseHandle(Wlan, nullptr);
                return BuildState(Items);
            }

            static void WINAPI WlanNotify(PWLAN_NOTIFICATION_DATA data, PVOID context)
            {
                NetworkWatcher* Self = (NetworkWatcher*) context;
                if(!Self || !data) return;

                bool NeedEnum = false;
                if(data->NotificationSource == WLAN_NOTIFICATION_SOURCE_ACM)
                {
                    switch(data->NotificationCode)
                    {
                    case wlan_notification_acm_connection_complete:
                    case wlan_notification_acm_disconnected:
                    case wlan_notification_acm_scan_complete:
                    case wlan_notification_acm_scan_fail:
                        NeedEnum = true;
                        break;
                    default:
                        break;
                    }
                }
                else if(data->NotificationSource == WLAN_NOTIFICATION_SOURCE_MSM)
                {
                    switch(data->NotificationCode)
                    {
                    case wlan_notification_msm_connected:
                    case wlan_notification_msm_disconnected:
                    case wlan_notification_msm_signal_quality_change:
                        // Windows에서 이 이벤트는 너무 자주 오므로 UI 갱신 트리거로 쓰지 않는다.
                        break;
                    default:
                        break;
                    }
                }
                if(NeedEnum)
                    QMetaObject::invokeMethod(Self, [Self](){Self->RequestWindowsEnum();}, Qt::QueuedConnection);
            }
        #endif

    private:
        QTimer mTimer;
        QString mLastState;
    };

    class MainWindow : public GroupingWindow
    {
        Q_OBJECT

    public:
        MainWindow(QApplication* app = nullptr) : mRefApplication(app)
        {
            setUnifiedTitleAndToolBarOnMac(true);
            mWindowRect.setRect(0, 0, 640, 480);

            #if defined(QT_HAVE_SERIALPORT) && BOSS_LINUX
                if(mUsbUdev = udev_new())
                if(mUsbUdevMon = udev_monitor_new_from_netlink(mUsbUdev, "udev"))
                {
                    udev_monitor_filter_add_match_subsystem_devtype(mUsbUdevMon, "usb", "usb_device");
                    if(0 <= udev_monitor_enable_receiving(mUsbUdevMon))
                    {
                        int UdevMonFD = udev_monitor_get_fd(mUsbUdevMon);
                        mUsbNotifier = new QSocketNotifier(UdevMonFD, QSocketNotifier::Read, this);
                        connect(mUsbNotifier, &QSocketNotifier::activated, this, &MainWindow::onUsbDeviceActivated);
                    }
                }
            #endif

            mUsbStorageWatcher = new UsbStorageWatcher(this);
            connect(mUsbStorageWatcher, &UsbStorageWatcher::UsbStorageChanged,
                this, &MainWindow::onUsbStorageChanged);
            mNetworkWatcher = new NetworkWatcher(this);
            connect(mNetworkWatcher, &NetworkWatcher::NetworkChanged,
                this, &MainWindow::onNetworkChanged);
            QTimer::singleShot(0, this, [this]()
            {
                if(mUsbStorageWatcher)
                    mUsbStorageWatcher->Start();
                if(mNetworkWatcher)
                    mNetworkWatcher->Start();
            });
        }
        ~MainWindow()
        {
            delete mView;
            delete mBgWindow;
            delete mWebWindow;

            #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
                delete mWebConfig;
                delete mWebContext;
            #endif

            if(mUsbStorageWatcher)
            {
                mUsbStorageWatcher->Stop();
                delete mUsbStorageWatcher;
                mUsbStorageWatcher = nullptr;
            }
            if(mNetworkWatcher)
            {
                mNetworkWatcher->Stop();
                delete mNetworkWatcher;
                mNetworkWatcher = nullptr;
            }

            #if defined(QT_HAVE_SERIALPORT) && BOSS_LINUX
                if(mUsbNotifier) mUsbNotifier->deleteLater();
                if(mUsbUdevMon) udev_monitor_unref(mUsbUdevMon);
                if(mUsbUdev) udev_unref(mUsbUdev);
            #endif
        }

    public:
        inline void SetInitedPlatform() {mInited = true;}
        inline bool InitedPlatform() const {return mInited;}
        inline void SetFirstVisible(bool visible) {mNeedVisible = visible;}
        inline bool FirstVisible() const {return mNeedVisible;}
        inline MainView* View() {return mView;}

    public:
        void InitForWidget(bool frameless, bool topmost, QWidget* bgwidget, chars bgweb)
        {
            mView = new MainView(this);
            SetDefaultActivator(this);
            setCentralWidget(mView);
            Qt::WindowFlags TypeCollector = Qt::Widget;
            if(frameless)
            {
                setAttribute(Qt::WA_TranslucentBackground);
                #if BOSS_MAC_OSX
                    TypeCollector |= Qt::CustomizeWindowHint | Qt::WindowMinimizeButtonHint | Qt::WindowCloseButtonHint;
                #elif BOSS_WINDOWS | BOSS_LINUX
                    TypeCollector |= Qt::FramelessWindowHint;
                #endif
            }
            if(topmost)
                TypeCollector |= Qt::WindowStaysOnTopHint;
            if(TypeCollector != Qt::Widget)
                setWindowFlags(TypeCollector);
            setGeometry(mWindowRect);

            if(bgwidget)
            {
                mBgWindow = NewGroupingWindow(bgwidget, mWindowRect, true);
                bgwidget->setParent(mBgWindow);
            }
            if(bgweb)
            {
                #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
                    mWebConfig = new QCefConfig();
                    mWebConfig->setUserAgent("BossCefView");
                    mWebConfig->setLogLevel(QCefConfig::LOGSEVERITY_DEFAULT);
                    mWebConfig->setBridgeObjectName("BossChannel");
                    mWebConfig->setBuiltinSchemeName("CefView");
                    mWebConfig->setRemoteDebuggingPort(9000);
                    mWebConfig->setWindowlessRenderingEnabled(false);
                    mWebConfig->setStandaloneMessageLoopEnabled(true);
                    mWebConfig->setSandboxDisabled(true);
                    mWebConfig->addCommandLineSwitch("use-mock-keychain");
                    mWebConfig->addCommandLineSwitch("allow-file-access");
                    mWebConfig->addCommandLineSwitch("allow-file-access-from-files");
                    //mWebConfig->addCommandLineSwitch("disable-gpu");
                    //mWebConfig->addCommandLineSwitch("enable-media-stream");
                    //mWebConfig->addCommandLineSwitch("disable-spell-checking");
                    //mWebConfig->addCommandLineSwitch("disable-site-isolation-trials");
                    //mWebConfig->addCommandLineSwitch("enable-aggressive-domstorage-flushing");
                    mWebConfig->addCommandLineSwitchWithValue("renderer-process-limit", "1");
                    mWebConfig->addCommandLineSwitchWithValue("remote-allow-origins", "*");
                    mWebConfig->setCachePath(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/BossCefView");
                    mWebContext = new QCefContext(mRefApplication, 0, nullptr, mWebConfig);

                    QDir dir = QCoreApplication::applicationDirPath();
                    QString webResourceDir = QDir::toNativeSeparators(dir.filePath("webres"));
                    QCefContext::instance()->addLocalFolderResource(webResourceDir, "http://QCefViewDoc");

                    QCefSetting WebSetting;
                    WebSetting.setHardwareAccelerationEnabled(true);
                    WebSetting.setWindowlessFrameRate(60);
                    mWebView = new CefWebView(bgweb, &WebSetting);
                    mWebWindow = NewGroupingWindow(mWebView, mWindowRect, false);
                    mWebView->setParent(mWebWindow);
                #endif
            }
        }
        void EnumStorage()
        {
            mUsbStorageWatcher->Enum();
        }
        void EnumNetwork()
        {
            mNetworkWatcher->Enum();
        }
        bool ConnectWifi(chars ssid, chars password)
        {
            if(mNetworkWatcher)
                return mNetworkWatcher->ConnectWifi(QString::fromUtf8(ssid),
                    (password && password[0])? QString::fromUtf8(password) : QString());
            return false;
        }
        bool DisconnectWifi()
        {
            if(mNetworkWatcher)
                return mNetworkWatcher->DisconnectWifi();
            return false;
        }
        void SetWindowWebUrl(chars bgweb)
        {
            #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
                if(mWebView)
                {
                    if(bgweb && *bgweb)
                    {
                        mWebView->load(QUrl(bgweb));
                        mWebView->show();
                    }
                    else
                    {
                        mWebView->hide();
                    }
                }
            #endif
        }
        void ReloadWindowWeb()
        {
            #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
                if(mWebView)
                    mWebView->reload();
            #endif
        }
        void SendWindowWebPythonStart(chars pid, chars filename, chars args)
        {
            #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
                if(mWebView)
                    mWebView->SendPythonStart(pid, filename, args);
            #endif
        }
        void SendWindowWebPythonStop(chars pid)
        {
            #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
                if(mWebView)
                    mWebView->SendPythonStop(pid);
            #endif
        }
        void SendWindowWebPythonStopAll()
        {
            #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
                if(mWebView)
                    mWebView->SendPythonStopAll();
            #endif
        }
        void SendWindowWebPythonCall(chars pid, chars func, chars args)
        {
            #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
                if(mWebView)
                    mWebView->SendPythonCall(pid, func, args);
            #endif
        }
        QRect GetWindowRect() const
        {
            return mWindowRect;
        }
        void SetWindowRect(sint32 x, sint32 y, sint32 width, sint32 height)
        {
            const bool EnableMove = (mWindowRect.x() != x || mWindowRect.y() != y);
            const bool EnableSize = (mWindowRect.width() != width || mWindowRect.height() != height);
            mWindowRect.setRect(x, y, width, height);
            // 논리좌표계를 DeferWindowPos에서 사용할 물리좌료계로 제대로 바뀌지 않아서
            // 일단 SetWindowRect에는 사용보류
            //if(mView && !SetGroupGeometry(EnableMove, EnableSize, x, y, width, height))
            {
                setGeometry(x, y, width, height);
                if(mBgWindow) mBgWindow->setGeometry(x, y, width, height);
                if(mWebWindow) mWebWindow->setGeometry(x, y, width, height);
            }
        }
        bool SetGroupGeometry(bool enable_move, bool enable_size, sint32 x = 0, sint32 y = 0, sint32 width = 0, sint32 height = 0)
        {
            #if BOSS_WINDOWS
                if(auto ViewWinId = reinterpret_cast<HWND>(winId()))
                {
                    if(enable_move || enable_size)
                    {
                        POINT TopLeft = {x, y};
                        POINT BottomRight = {x + width, y + height};
                        LogicalToPhysicalPointForPerMonitorDPI(ViewWinId, &TopLeft);
                        LogicalToPhysicalPointForPerMonitorDPI(ViewWinId, &BottomRight);
                        x = TopLeft.x;
                        y = TopLeft.y;
                        width = BottomRight.x - TopLeft.x;
                        height = BottomRight.y - TopLeft.y;
                    }
                    auto BgWinId = (mBgWindow)? reinterpret_cast<HWND>(mBgWindow->winId()) : NULL;
                    auto WebWinId = (mWebWindow)? reinterpret_cast<HWND>(mWebWindow->winId()) : NULL;
                    if(auto WinPos = BeginDeferWindowPos(1 + (BgWinId != NULL) + (WebWinId != NULL)))
                    {
                        const UINT Flag = SWP_NOACTIVATE | ((enable_move)? 0 : SWP_NOMOVE) | ((enable_size)? 0 : SWP_NOSIZE);
                        WinPos = DeferWindowPos(WinPos, ViewWinId, HWND_TOP, x, y, width, height, Flag);
                        if(BgWinId) WinPos = DeferWindowPos(WinPos, BgWinId, ViewWinId, x, y, width, height, Flag);
                        if(WebWinId) WinPos = DeferWindowPos(WinPos, WebWinId, (BgWinId)? BgWinId : ViewWinId, x, y, width, height, Flag);
                        EndDeferWindowPos(WinPos);
                        return true;
                    }
                }
            #endif
            return false;
        }

    protected:
        void closeEvent(QCloseEvent* event) Q_DECL_OVERRIDE
        {
            mView->OnCloseEvent(event);
        }
        bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) Q_DECL_OVERRIDE
        {
            #ifdef Q_OS_WIN
                MSG* msg = static_cast<MSG*>(message);
                if(msg->message == WM_KEYDOWN || msg->message == WM_SYSKEYDOWN)
                {
                    if(msg->wParam == VK_HANGUL || msg->wParam == VK_HANJA)
                    {
                        mView->ForcedKeyClick(msg->wParam, "");
                        *result = 1;
                        return true;
                    }
                }
                else if(msg->message == WM_DEVICECHANGE)
                {
                    if(msg->wParam == DBT_DEVICEARRIVAL)
                    {
                        if(!mUsbStorageWatcher->OnWindowsDeviceChange())
                        {
                            BOSS_TRACE("USB device connected");
                            mView->OnDeviceArrivalEvent(true);
                        }
                    }
                    else if(msg->wParam == DBT_DEVICEREMOVECOMPLETE)
                    {
                        if(!mUsbStorageWatcher->OnWindowsDeviceChange())
                        {
                            BOSS_TRACE("USB device disconnected");
                            mView->OnDeviceArrivalEvent(false);
                        }
                    }
                }
            #endif
            return QMainWindow::nativeEvent(eventType, message, result);
        }

    private slots:
		void onUsbStorageChanged(bool mounted, const QString& mountPath, const QString& devNode)
		{
		    if(mounted)
            {
                if(mountPath.isEmpty()) return;
                String DirPath = mountPath.toUtf8().constData();
                DirPath = boss_normalpath(DirPath, nullptr);
                #if !BOSS_WINDOWS
                    QStorageInfo Storage(mountPath);
                    Storage.refresh();
                    DirPath = "Q:/" + DirPath;
                    const qint64 FreeSpace = Storage.bytesAvailable();
                    const qint64 TotalSpace = Storage.bytesTotal();
                #else
                    qint64 FreeSpace = 0;
                    qint64 TotalSpace = 0;
                    ULARGE_INTEGER FreeBytesAvailable;
                    ULARGE_INTEGER TotalNumberOfBytes;
                    ULARGE_INTEGER TotalNumberOfFreeBytes;
                    memset(&FreeBytesAvailable, 0, sizeof(FreeBytesAvailable));
                    memset(&TotalNumberOfBytes, 0, sizeof(TotalNumberOfBytes));
                    memset(&TotalNumberOfFreeBytes, 0, sizeof(TotalNumberOfFreeBytes));
                    const QString RootPath = mountPath.endsWith('/')? mountPath : mountPath + "/";
                    if(GetDiskFreeSpaceExW((LPCWSTR) RootPath.utf16(), &FreeBytesAvailable, &TotalNumberOfBytes, &TotalNumberOfFreeBytes))
                    {
                        FreeSpace = sint64(FreeBytesAvailable.QuadPart);
                        TotalSpace = sint64(TotalNumberOfBytes.QuadPart);
                    }
                #endif
                if(DirPath.Right(1) != '/')
                    DirPath += '/';

                BOSS_TRACE("USB storage connected (%s)", (chars) DirPath);
                if(mView) mView->OnStorageMountedEvent(DirPath, FreeSpace, TotalSpace);
            }
		    else if(!mounted)
            {
                BOSS_TRACE("USB storage disconnected (%s)", mountPath.toUtf8().constData());
                if(mView) mView->OnStorageUnmountedEvent(mountPath.toUtf8().constData());
            }
		}
        void onNetworkChanged(const QString& state)
        {
            if(mView) mView->OnNetworkChangedEvent(state.toUtf8().constData());
        }
        #if defined(QT_HAVE_SERIALPORT) && BOSS_LINUX
		    void onUsbDeviceActivated(int fd)
		    {
		        while(true)
		        {
		            udev_device* CurDev = udev_monitor_receive_device(mUsbUdevMon);
		            if(!CurDev) break;
		            if(const char* CurAction = udev_device_get_action(CurDev))
		            {
		                if(!String::Compare(CurAction, "add"))
                        {
                            BOSS_TRACE("USB device connected");
		                    mView->OnDeviceArrivalEvent(true);
                        }
		                else if(!String::Compare(CurAction, "remove"))
                        {
                            BOSS_TRACE("USB device disconnected");
                            mView->OnDeviceArrivalEvent(false);
                        }
		            }
		            udev_device_unref(CurDev);
		        }
		    }
	    #endif

    private:
        GroupingWindow* NewGroupingWindow(QWidget* widget, QRect rect, bool transparency)
        {
            auto NewWindow = new GroupingWindow();
            SetDefaultActivator(NewWindow);
            NewWindow->setCentralWidget(widget);
            if(transparency)
                NewWindow->setAttribute(Qt::WA_TranslucentBackground);
            #if BOSS_MAC_OSX
                NewWindow->setWindowFlags(Qt::Tool | Qt::CustomizeWindowHint | Qt::WindowMinimizeButtonHint | Qt::WindowCloseButtonHint);
            #elif BOSS_WINDOWS | BOSS_LINUX
                NewWindow->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
            #endif
            NewWindow->setGeometry(rect);
            NewWindow->show();
            return NewWindow;
        }
        void SetDefaultActivator(GroupingWindow* window)
        {
            window->SetActivator([this](bool active)->void
            {
                if(active)
                {
                    mView->OnActivateEvent(true);
                    SetGroupGeometry(false, false);
                }
                else mView->OnActivateEvent(false);
            });
        }

    private:
        QApplication* const mRefApplication;
        MainView* mView {nullptr};
        GroupingWindow* mBgWindow {nullptr};
        GroupingWindow* mWebWindow {nullptr};
        #if !BOSS_WASM & BOSS_NEED_CEF_WEBVIEW
            CefWebView* mWebView {nullptr};
            QCefConfig* mWebConfig {nullptr};
            QCefContext* mWebContext {nullptr};
        #endif
        QRect mWindowRect;
        bool mInited {false};
        bool mNeedVisible {true};
        #if defined(QT_HAVE_SERIALPORT) && BOSS_LINUX
            struct udev* mUsbUdev {nullptr};
            struct udev_monitor* mUsbUdevMon {nullptr};
            QSocketNotifier* mUsbNotifier {nullptr};
        #endif
        UsbStorageWatcher* mUsbStorageWatcher {nullptr};
        NetworkWatcher* mNetworkWatcher {nullptr};
    };

    class ThreadClass : public QThread
    {
        Q_OBJECT

    public:
        static void Begin(ThreadCB cb, payload data, prioritytype priority)
        {
            auto pThread = new ThreadClass(cb, nullptr, data, priority);

            connect(pThread, &ThreadClass::started,pThread, &ThreadClass::runslot);
            QObject::connect(pThread, &ThreadClass::finished, pThread, &QObject::deleteLater);
            pThread->moveToThread(pThread);
            pThread->start();
        }
        static void* BeginEx(ThreadExCB cb, payload data, prioritytype priority)
        {
            return new ThreadClass(nullptr, cb, data, priority);
        }

    private:
        ThreadClass(ThreadCB cb1, ThreadExCB cb2, payload data, prioritytype priority)
        {
            BOSS_ASSERT("cb1와 cb2가 모두 nullptr일 순 없습니다", cb1 || cb2);
            m_cb1 = cb1;
            m_cb2 = cb2;
            m_data = data;
            connect(this, SIGNAL(finished()), SLOT(OnFinished()));
            switch(priority)
            {
            case prioritytype_lowest: start(QThread::Priority::LowestPriority); break;
            case prioritytype_low: start(QThread::Priority::LowPriority); break;
            case prioritytype_normal: start(QThread::Priority::NormalPriority); break;
            case prioritytype_high: start(QThread::Priority::HighPriority); break;
            case prioritytype_highest: start(QThread::Priority::HighestPriority); break;
            }
        }
        virtual ~ThreadClass() {}

    private slots:
        void runslot()
        {
            if (m_cb1) this->m_cb1(m_data);
            else if (m_cb2) this->m_cb2(m_data);
        }

        void OnFinished()
        {
            delete this;
        }

    private:
        ThreadCB m_cb1;
        ThreadExCB m_cb2;
        payload m_data;
    };

    class ClockClass
    {
    public:
        ClockClass()
        {
            m_prev = GetHead();
            m_next = m_prev->m_next;
            m_prev->m_next = this;
            m_next->m_prev = this;
            if(!GetTimer().isValid())
            {
                GetTotalMSecFromJulianDay() = ((sint64) EpochToJulian(QDateTime::currentMSecsSinceEpoch())) + GetLocalTimeMSecFromUtc();
                GetTimer().start();
            }
            m_laptime = GetTimer().nsecsElapsed();
        }
        ClockClass(const ClockClass& rhs)
        {
            m_prev = GetHead();
            m_next = m_prev->m_next;
            m_prev->m_next = this;
            m_next->m_prev = this;
            operator=(rhs);
        }
        ~ClockClass()
        {
            m_prev->m_next = m_next;
            m_next->m_prev = m_prev;
        }

    public:
        void SetClock(sint32 year, sint32 month, sint32 day, sint32 hour, sint32 min, sint32 sec, sint64 nsec)
        {
            QDateTime NewTime = QDateTime::fromString(
                (chars) String::Format("%04d-%02d-%02d %02d:%02d:%02d",
                                       year, month, day, hour, min, sec), "yyyy-MM-dd HH:mm:ss");
            const sint64 NewClockMSec = ((sint64) EpochToJulian(NewTime.toMSecsSinceEpoch())) + GetLocalTimeMSecFromUtc();
            m_laptime = (NewClockMSec - GetTotalMSecFromJulianDay()) * 1000000 + nsec;
        }
        void SetClock(uint64 windowtime_msec)
        {
            const uint64 NewWindowMSec = WindowToEpoch(windowtime_msec);
            const sint64 NewClockMSec = ((sint64) EpochToJulian(NewWindowMSec)) + GetLocalTimeMSecFromUtc();
            m_laptime = (NewClockMSec - GetTotalMSecFromJulianDay()) * 1000000;
        }

    public:
        inline ClockClass& operator=(const ClockClass& rhs)
        {m_laptime = rhs.m_laptime; return *this;}

    public:
        inline sint64 GetLap() const {return m_laptime;}
        inline void AddLap(sint64 nsec) {m_laptime += nsec;}
        inline sint64 GetTotalSec() const
        {return GetTotalMSecFromJulianDay() / 1000 + m_laptime / 1000000000;}
        inline sint64 GetNSecInSec() const
        {return ((GetTotalMSecFromJulianDay() % 1000) * 1000000 + 1000000000 + (m_laptime % 1000000000)) % 1000000000;}

    public:
        static void SetBaseTime(chars timestring)
        {
            QDateTime CurrentTime = QDateTime::fromString(timestring, "yyyy-MM-dd HH:mm:ss");
            GetTotalMSecFromJulianDay() = ((sint64) EpochToJulian(CurrentTime.toMSecsSinceEpoch())) + GetLocalTimeMSecFromUtc();

            const sint64 ChangedNSec = GetTimer().restart() * 1000000;
            ClockClass* CurNode = GetHead();
            while((CurNode = CurNode->m_next) != GetHead())
                CurNode->m_laptime -= ChangedNSec;
        }
        static sint64 GetLocalTimeMSecFromUtc() {static sint64 _ = (sint64) (QDateTime::currentDateTime().offsetFromUtc() * 1000); return _;}

    private:
        static ClockClass* GetHead() {static ClockClass _(0); return &_;}
        static QElapsedTimer& GetTimer() {static QElapsedTimer _; return _;}
        static sint64& GetTotalMSecFromJulianDay() {static sint64 _ = 0; return _;}

    private:
        ClockClass(int) // Head전용
        {
            m_prev = this;
            m_next = this;
        }

    private:
        ClockClass* m_prev;
        ClockClass* m_next;
        sint64 m_laptime;
    };

    class AnimateClass
    {
        BOSS_DECLARE_NONCOPYABLE_CLASS(AnimateClass)
    public:
        AnimateClass() = default;
        virtual ~AnimateClass() = default;

    public:
        virtual bool OpenFile(chars filename, bool use_cache) = 0;
        virtual bool OpenJson(chars jsontext, chars cachekey) = 0;
        virtual sint32 GetWidth() const = 0;
        virtual sint32 GetHeight() const = 0;
        virtual sint32 GetFrameCount() const = 0;
        virtual float Seek(float sec, bool loop) = 0;
        virtual sint32 Next(bool loop) = 0;
        virtual void Draw(float x, float y, float width, float height, float degree) = 0;
        virtual id_image_read GetImage() {return nullptr;}
    };

    class AnimateLottieClass : public AnimateClass
    {
        BOSS_DECLARE_NONCOPYABLE_CLASS(AnimateLottieClass)
    public:
        AnimateLottieClass() = default;
        ~AnimateLottieClass() override = default;

    public:
        bool OpenFile(chars filename, bool use_cache) override
        {
            #if BOSS_HAVE_RLOTTIE
                mAni = rlottie::Animation::loadFromFile(filename, use_cache);
                if(!mAni)
                {
                    BOSS_TRACE("AnimateLottieClass::OpenFile(%s) failed - loadFromFile returned nullptr", filename);
                    return false;
                }

                SetupAnimationInfo("OpenFile", filename);
                return (0 < mWidth && 0 < mHeight && 0 < mFrameCount);
            #else
                BOSS_TRACE("AnimateLottieClass::OpenFile(%s) failed - BOSS_HAVE_RLOTTIE=0", filename);
                return false;
            #endif
        }

        bool OpenJson(chars jsontext, chars cachekey) override
        {
            #if BOSS_HAVE_RLOTTIE
                mAni = rlottie::Animation::loadFromData(jsontext, (cachekey)? cachekey : "", "", cachekey != nullptr);
                if(!mAni)
                {
                    BOSS_TRACE("AnimateLottieClass::OpenJson failed - loadFromData returned nullptr");
                    return false;
                }

                SetupAnimationInfo("OpenJson", "");
                return (0 < mWidth && 0 < mHeight && 0 < mFrameCount);
            #else
                BOSS_TRACE("AnimateLottieClass::OpenJson failed - BOSS_HAVE_RLOTTIE=0");
                return false;
            #endif
        }

        sint32 GetWidth() const override
        {
            #if BOSS_HAVE_RLOTTIE
                return mWidth;
            #else
                return 0;
            #endif
        }

        sint32 GetHeight() const override
        {
            #if BOSS_HAVE_RLOTTIE
                return mHeight;
            #else
                return 0;
            #endif
        }

        sint32 GetFrameCount() const override
        {
            #if BOSS_HAVE_RLOTTIE
                return mFrameCount;
            #else
                return 0;
            #endif
        }

        float Seek(float sec, bool loop) override
        {
            #if BOSS_HAVE_RLOTTIE
                if(!mAni) return 0.0f;

                if(0.0f < mDuration)
                {
                    if(loop)
                    {
                        sec = (float) std::fmod(sec, mDuration);
                        if(sec < 0.0f) sec += mDuration;
                    }
                    else
                    {
                        if(sec < 0.0f) sec = 0.0f;
                        if(mDuration < sec) sec = mDuration;
                    }
                }
                else sec = 0.0f;

                double Pos = (0.0f < mDuration)? (double) sec / (double) mDuration : 0.0;
                if(Pos < 0.0) Pos = 0.0;
                if(1.0 < Pos) Pos = 1.0;

                mCurFrame = (sint32) mAni->frameAtPos(Pos);
                if(mCurFrame < 0) mCurFrame = 0;
                if(0 < mFrameCount && mFrameCount <= mCurFrame)
                    mCurFrame = mFrameCount - 1;
                return mDuration;
            #else
                return 0.0f;
            #endif
        }

        sint32 Next(bool loop) override
        {
            #if BOSS_HAVE_RLOTTIE
                if(!mAni || mFrameCount <= 0) return -1;

                sint32 NewFrame = mCurFrame + 1;
                if(mFrameCount <= NewFrame)
                    NewFrame = (loop)? 0 : mFrameCount - 1;

                mCurFrame = NewFrame;
                return mCurFrame;
            #else
                return -1;
            #endif
        }

        void Draw(float x, float y, float width, float height, float degree) override
        {
            #if BOSS_HAVE_RLOTTIE
                if(!mAni || !CanvasClass::enabled()) return;

                const sint32 TargetWidth = (sint32) (width + 0.5f);
                const sint32 TargetHeight = (sint32) (height + 0.5f);
                if(TargetWidth <= 0 || TargetHeight <= 0) return;

                if(mCacheWidth != TargetWidth || mCacheHeight != TargetHeight || mPixels.empty() || mImage.isNull())
                {
                    mCacheWidth = TargetWidth;
                    mCacheHeight = TargetHeight;
                    const size_t PixelCount = (size_t) mCacheWidth * (size_t) mCacheHeight;
                    mPixels.resize(PixelCount);
                    mImage = QImage((uchar*) mPixels.data(), mCacheWidth, mCacheHeight,
                        mCacheWidth * (sint32) sizeof(uint32_t), QImage::Format_ARGB32_Premultiplied);
                    mCachedFrame = -1;
                }
                if(mPixels.empty() || mImage.isNull()) return;

                if(mCachedFrame != mCurFrame)
                {
                    memset(mPixels.data(), 0, mPixels.size() * sizeof(uint32_t));
                    rlottie::Surface Surface(mPixels.data(),
                        (size_t) mCacheWidth, (size_t) mCacheHeight, (size_t) (mCacheWidth * sizeof(uint32_t)));
                    mAni->renderSync((size_t) mCurFrame, Surface, false);
                    mCachedFrame = mCurFrame;
                }

                QPainter& Painter = CanvasClass::get()->painter();
                Painter.save();
                Painter.translate(x + width / 2.0f, y + height / 2.0f);
                Painter.rotate(degree);
                Painter.drawImage(QRectF(-width / 2.0f, -height / 2.0f, width, height), mImage);
                Painter.restore();
            #endif
        }

    private:
        #if BOSS_HAVE_RLOTTIE
            void SetupAnimationInfo(chars tag, chars filename)
            {
                size_t AniWidth = 0, AniHeight = 0;
                mAni->size(AniWidth, AniHeight);
                mWidth = (sint32) AniWidth;
                mHeight = (sint32) AniHeight;
                mFrameCount = (sint32) mAni->totalFrame();
                mFrameRate = (0 < mAni->frameRate())? (float) mAni->frameRate() : 60.0f;
                mDuration = (float) mAni->duration();
                if(mDuration <= 0.0f && 0 < mFrameCount)
                    mDuration = (float) mFrameCount / mFrameRate;
                mCurFrame = 0;
                ClearCache();
                BOSS_TRACE("AnimateLottieClass::%s(%s) size=%dx%d frameCount=%d frameRate=%f duration=%f",
                    tag, filename, mWidth, mHeight, mFrameCount, mFrameRate, mDuration);
            }

            void ClearCache()
            {
                mPixels.clear();
                mImage = QImage();
                mCachedFrame = -1;
                mCacheWidth = 0;
                mCacheHeight = 0;
            }

        private:
            std::unique_ptr<rlottie::Animation> mAni;
            std::vector<uint32_t> mPixels;
            QImage mImage;
            sint32 mCachedFrame {-1};
            sint32 mCacheWidth {0};
            sint32 mCacheHeight {0};
            sint32 mWidth {0};
            sint32 mHeight {0};
            sint32 mFrameCount {0};
            sint32 mCurFrame {0};
            float mFrameRate {60.0f};
            float mDuration {0.0f};
        #endif
    };

    class AnimateAPngClass : public AnimateClass
    {
        BOSS_DECLARE_NONCOPYABLE_CLASS(AnimateAPngClass)

        struct Chunk
        {
            QByteArray Type;
            QByteArray Data;
        };

        struct Frame
        {
            quint32 Width {0};
            quint32 Height {0};
            quint32 X {0};
            quint32 Y {0};
            quint16 DelayNum {0};
            quint16 DelayDen {100};
            quint8 DisposeOp {0};
            quint8 BlendOp {0};
            QByteArray Compressed;
            bool UsesIDAT {false};
        };

    public:
        AnimateAPngClass() = default;
        ~AnimateAPngClass() override
        {
            if(mUrlReply)
            {
                QObject::disconnect(mUrlReply, nullptr, nullptr, nullptr);
                mUrlReply->abort();
                mUrlReply->deleteLater();
            }
        }

    public:
        bool OpenData(bytes data, sint32 size)
        {
            if(!data || size <= 0)
                return false;
            return OpenSource(QByteArray((const char*) data, size), "OpenData", "(buffer)");
        }

        bool OpenFile(chars filename, bool use_cache) override
        {
            if(!filename || !*filename)
                return false;

            const String FilenameUTF8 = PlatformImpl::Core::NormalPath(filename);
            const QString FilePath = QString::fromUtf8(FilenameUTF8, -1);

            QFile File(FilePath);
            if(!File.open(QIODevice::ReadOnly))
            {
                BOSS_TRACE("AnimateAPngClass::OpenFile(%s) failed - inaccessible file (resolved=%s)",
                    filename, FilePath.toUtf8().constData());
                return false;
            }

            const QByteArray Source = File.readAll();
            File.close();
            return OpenSource(Source, "OpenFile", filename);
        }

        bool OpenUrl(chars url)
        {
            if(!url || !*url)
                return false;

            QUrl Url(QString::fromUtf8(url));
            #if BOSS_WASM
                // HTML페이지를 기준으로 상대경로를 절대 URL로 변환
                if(Url.isRelative())
                {
                    QByteArray FullUrl(8192, '\0');
                    EM_ASM({
                        try
                        {
                            const Resolved = new URL(UTF8ToString($0), window.location.href).href;
                            stringToUTF8(Resolved, $1, $2);
                        }
                        catch(e) {}
                    }, url, FullUrl.data(), FullUrl.size());
                    Url = QUrl(QString::fromUtf8(FullUrl.constData()));
                }
            #endif
            if(!Url.isValid() || Url.isRelative() ||
                (Url.scheme() != "http" && Url.scheme() != "https"))
            {
                BOSS_TRACE("AnimateAPngClass::OpenUrl(%s) failed - invalid URL", url);
                return false;
            }

            static QNetworkAccessManager Manager;
            QNetworkReply* Reply = Manager.get(QNetworkRequest(Url));
            mUrlReply = Reply;
            QObject::connect(Reply, &QNetworkReply::finished,
                [this, Reply, Url]()->void
                {
                    mUrlReply = nullptr;
                    if(Reply->error() == QNetworkReply::NoError)
                    {
                        const QByteArray Source = Reply->readAll();
                        OpenSource(Source, "OpenUrl", Url.toString().toUtf8().constData());
                    }
                    else BOSS_TRACE("AnimateAPngClass::OpenUrl(%s) failed - %s",
                        Url.toString().toUtf8().constData(), Reply->errorString().toUtf8().constData());
                    Reply->deleteLater();
                    Platform::UpdateAllViews();
                });
            return true;
        }

        bool OpenJson(chars jsontext, chars cachekey) override
        {
            BOSS_TRACE("AnimateAPngClass::OpenJson failed - APNG supports data, file or URL sources only");
            return false;
        }

        sint32 GetWidth() const override {return mWidth;}
        sint32 GetHeight() const override {return mHeight;}
        sint32 GetFrameCount() const override {return mFrameCount;}

        float Seek(float sec, bool loop) override
        {
            if(mFrameCount <= 0 || mDuration <= 0.0f)
            {
                mCurFrame = 0;
                return 0.0f;
            }

            if(loop)
            {
                sec = (float) std::fmod(sec, mDuration);
                if(sec < 0.0f) sec += mDuration;
            }
            else
            {
                if(sec < 0.0f) sec = 0.0f;
                if(mDuration < sec) sec = mDuration;
            }

            float Time = 0.0f;
            for(sint32 i = 0; i < mFrameCount; ++i)
            {
                const float NextTime = Time + mDelays[i] / 1000.0f;
                if(sec < NextTime || i == mFrameCount - 1)
                {
                    mCurFrame = i;
                    break;
                }
                Time = NextTime;
            }
            return mDuration;
        }

        sint32 Next(bool loop) override
        {
            if(mFrameCount <= 0)
                return -1;

            sint32 NewFrame = mCurFrame + 1;
            if(mFrameCount <= NewFrame)
                NewFrame = (loop)? 0 : mFrameCount - 1;
            mCurFrame = NewFrame;
            return mCurFrame;
        }

        void Draw(float x, float y, float width, float height, float degree) override
        {
            if(!CanvasClass::enabled()) return;
            const QImage* Image = CurrentImage();
            if(!Image || Image->isNull()) return;

            QPainter& Painter = CanvasClass::get()->painter();
            Painter.save();
            Painter.translate(x + width / 2.0f, y + height / 2.0f);
            Painter.rotate(degree);
            Painter.drawImage(QRectF(-width / 2.0f, -height / 2.0f, width, height), *Image);
            Painter.restore();
        }

        id_image_read GetImage() override
        {
            if(mPixmapFrame != mCurFrame)
            {
                const QImage* Image = CurrentImage();
                if(!Image || Image->isNull()) return nullptr;
                mFramePixmap = QPixmap::fromImage(*Image);
                if(mFramePixmap.isNull()) return nullptr;
                mPixmapFrame = mCurFrame;
            }
            return reinterpret_cast<id_image_read>(&mFramePixmap);
        }

    private:
        const QImage* CurrentImage()
        {
            if(mCurFrame < 0 || mFrameCount <= mCurFrame) return nullptr;
            #if BOSS_WASM
                return ComposeUntil(mCurFrame)? &mRenderedImage : nullptr;
            #else
                return &mFrames[mCurFrame];
            #endif
        }

        bool OpenSource(const QByteArray& source, chars method, chars filename)
        {
            if(source.isEmpty())
            {
                BOSS_TRACE("AnimateAPngClass::%s(%s) failed - empty or inaccessible source", method, filename);
                return false;
            }

            if(!DecodeAPng(source))
            {
                BOSS_TRACE("AnimateAPngClass::%s(%s) failed - invalid or unsupported APNG", method, filename);
                return false;
            }

            BOSS_TRACE("AnimateAPngClass::%s(%s) size=%dx%d frameCount=%d duration=%f",
                method, filename, mWidth, mHeight, mFrameCount, mDuration);
            return true;
        }

        static quint32 ReadBE32(const uchar* data)
        {
            return ((quint32) data[0] << 24)
                | ((quint32) data[1] << 16)
                | ((quint32) data[2] << 8)
                | ((quint32) data[3]);
        }

        static quint16 ReadBE16(const uchar* data)
        {
            return (quint16) (((quint16) data[0] << 8) | data[1]);
        }

        static void WriteBE32(QByteArray& dst, quint32 value)
        {
            dst.append((char) ((value >> 24) & 0xFF));
            dst.append((char) ((value >> 16) & 0xFF));
            dst.append((char) ((value >> 8) & 0xFF));
            dst.append((char) (value & 0xFF));
        }

        static quint32 Crc32(const uchar* data, sint32 size)
        {
            quint32 Crc = 0xFFFFFFFF;
            for(sint32 i = 0; i < size; ++i)
            {
                Crc ^= data[i];
                for(sint32 j = 0; j < 8; ++j)
                    Crc = (Crc >> 1) ^ ((Crc & 1)? 0xEDB88320 : 0);
            }
            return Crc ^ 0xFFFFFFFF;
        }

        static void AppendChunk(QByteArray& png, const QByteArray& type, const QByteArray& data)
        {
            WriteBE32(png, (quint32) data.size());
            const sint32 CrcBegin = png.size();
            png.append(type);
            png.append(data);
            const quint32 Crc = Crc32((const uchar*) png.constData() + CrcBegin, type.size() + data.size());
            WriteBE32(png, Crc);
        }

        QByteArray MakeFramePng(const Frame& frame, const QByteArray& ihdr, const std::vector<Chunk>& globals) const
        {
            static const uchar PngSignature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

            QByteArray Png;
            Png.append((const char*) PngSignature, 8);

            QByteArray FrameIHDR = ihdr;
            if(FrameIHDR.size() != 13)
                return QByteArray();

            FrameIHDR[0] = (char) ((frame.Width >> 24) & 0xFF);
            FrameIHDR[1] = (char) ((frame.Width >> 16) & 0xFF);
            FrameIHDR[2] = (char) ((frame.Width >> 8) & 0xFF);
            FrameIHDR[3] = (char) (frame.Width & 0xFF);
            FrameIHDR[4] = (char) ((frame.Height >> 24) & 0xFF);
            FrameIHDR[5] = (char) ((frame.Height >> 16) & 0xFF);
            FrameIHDR[6] = (char) ((frame.Height >> 8) & 0xFF);
            FrameIHDR[7] = (char) (frame.Height & 0xFF);

            AppendChunk(Png, "IHDR", FrameIHDR);
            for(const Chunk& CurChunk : globals)
                AppendChunk(Png, CurChunk.Type, CurChunk.Data);
            AppendChunk(Png, "IDAT", frame.Compressed);
            AppendChunk(Png, "IEND", QByteArray());
            return Png;
        }

        #if BOSS_WASM
            // 프레임을 PNG 압축 상태로 보관하고 실제 출력 프레임까지만 합성한다.
            // 원래의 모든 프레임을 QImage로 캐싱하는 방식은 WASM에서 메모리를
            // 수백 MB ~ 수 GB 소모할 수 있어 로딩 자체가 실패할 수 있다.
            bool ComposeUntil(sint32 target)
            {
                if(target < 0 || mFrameCount <= target)
                    return false;
                if(target == mCachedFrame && !mRenderedImage.isNull())
                    return true;

                if(mPreparedFrame >= target || mCanvas.isNull())
                {
                    mCanvas = QImage(mWidth, mHeight, QImage::Format_ARGB32_Premultiplied);
                    if(mCanvas.isNull())
                    {
                        BOSS_TRACE("AnimateAPngClass::ComposeUntil failed - canvas allocation %dx%d",
                            mWidth, mHeight);
                        return false;
                    }
                    mCanvas.fill(Qt::transparent);
                    mPreparedFrame = -1;
                }
                mCachedFrame = -1;
                mRenderedImage = QImage();

                for(sint32 i = mPreparedFrame + 1; i <= target; ++i)
                {
                    const Frame& CurFrame = mRawFrames[i];
                    const QByteArray FramePng = MakeFramePng(CurFrame, mIHDR, mGlobals);
                    if(FramePng.isEmpty())
                    {
                        BOSS_TRACE("AnimateAPngClass::ComposeUntil failed - reconstruct PNG frame=%d", i);
                        return false;
                    }

                    QImage Image = QImage::fromData(FramePng, "PNG");
                    if(Image.isNull()
                        || Image.width() != (sint32) CurFrame.Width
                        || Image.height() != (sint32) CurFrame.Height)
                    {
                        QBuffer PngBuffer;
                        PngBuffer.setData(FramePng);
                        PngBuffer.open(QIODevice::ReadOnly);
                        QImageReader Reader(&PngBuffer, "PNG");
                        Reader.read();
                        const bool HasPNG = QImageReader::supportedImageFormats().contains("png")
                            || QImageReader::supportedImageFormats().contains("PNG");
                        BOSS_TRACE("AnimateAPngClass::ComposeUntil PNG decode failed frame=%d/%d pngSupported=%d reason=%s",
                            i, mFrameCount, (sint32) HasPNG, Reader.errorString().toUtf8().constData());
                        return false;
                    }
                    Image = Image.convertToFormat(QImage::Format_ARGB32_Premultiplied);

                    QImage Previous;
                    if(CurFrame.DisposeOp == 2)
                        Previous = mCanvas.copy();
                    {
                        QPainter Painter(&mCanvas);
                        Painter.setCompositionMode((CurFrame.BlendOp == 0)
                            ? QPainter::CompositionMode_Source
                            : QPainter::CompositionMode_SourceOver);
                        Painter.drawImage(QPoint((sint32) CurFrame.X, (sint32) CurFrame.Y), Image);
                    }
                    if(i == target)
                        mRenderedImage = mCanvas.copy();

                    // 다음 프레임의 합성 기준은 dispose 처리 이후의 캔버스다.
                    if(CurFrame.DisposeOp == 1 || (CurFrame.DisposeOp == 2 && i == 0))
                    {
                        QPainter Painter(&mCanvas);
                        Painter.setCompositionMode(QPainter::CompositionMode_Source);
                        Painter.fillRect(QRect(
                            (sint32) CurFrame.X, (sint32) CurFrame.Y,
                            (sint32) CurFrame.Width, (sint32) CurFrame.Height), Qt::transparent);
                    }
                    else if(CurFrame.DisposeOp == 2)
                        mCanvas = Previous;
                    mPreparedFrame = i;
                }
                mCachedFrame = target;
                return !mRenderedImage.isNull();
            }
        #endif

        bool DecodeAPng(const QByteArray& source)
        {
            static const uchar PngSignature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};

            #if BOSS_WASM
                mRawFrames.clear();
                mGlobals.clear();
                mIHDR.clear();
                mCanvas = QImage();
                mRenderedImage = QImage();
                mPreparedFrame = -1;
                mCachedFrame = -1;
            #else
                mFrames.clear();
            #endif
            mFramePixmap = QPixmap();
            mPixmapFrame = -1;
            mDelays.clear();
            mWidth = 0;
            mHeight = 0;
            mFrameCount = 0;
            mCurFrame = 0;
            mDuration = 0.0f;

            if(source.size() < 8 || memcmp(source.constData(), PngSignature, 8) != 0)
                return false;

            QByteArray IHDR;
            std::vector<Chunk> Globals;
            std::vector<Frame> RawFrames;
            Frame Current;
            bool HasCurrent = false;
            bool HasACTL = false;
            bool SeenImageData = false;
            bool AllowGlobalChunk = true;

            sint32 Pos = 8;
            while(Pos + 12 <= source.size())
            {
                const uchar* Base = (const uchar*) source.constData() + Pos;
                const quint32 Length = ReadBE32(Base);
                if(0x7FFFFFFF < Length)
                    return false;
                if(source.size() - Pos < (sint32) Length + 12)
                    return false;

                const QByteArray Type(source.constData() + Pos + 4, 4);
                const QByteArray Data(source.constData() + Pos + 8, (sint32) Length);
                Pos += (sint32) Length + 12;

                if(Type == "IHDR")
                {
                    if(Data.size() != 13)
                        return false;
                    IHDR = Data;
                    mWidth = (sint32) ReadBE32((const uchar*) Data.constData());
                    mHeight = (sint32) ReadBE32((const uchar*) Data.constData() + 4);
                    if(mWidth <= 0 || mHeight <= 0)
                        return false;
                }
                else if(Type == "acTL")
                {
                    if(Data.size() != 8)
                        return false;
                    HasACTL = true;
                }
                else if(Type == "fcTL")
                {
                    if(Data.size() != 26)
                        return false;

                    if(HasCurrent)
                    {
                        if(Current.Compressed.isEmpty())
                            return false;
                        RawFrames.push_back(Current);
                    }

                    const uchar* P = (const uchar*) Data.constData();
                    Current = Frame();
                    Current.Width = ReadBE32(P + 4);
                    Current.Height = ReadBE32(P + 8);
                    Current.X = ReadBE32(P + 12);
                    Current.Y = ReadBE32(P + 16);
                    Current.DelayNum = ReadBE16(P + 20);
                    Current.DelayDen = ReadBE16(P + 22);
                    if(Current.DelayDen == 0) Current.DelayDen = 100;
                    Current.DisposeOp = P[24];
                    Current.BlendOp = P[25];
                    Current.UsesIDAT = !SeenImageData;
                    HasCurrent = true;
                    AllowGlobalChunk = false;

                    if(Current.Width == 0 || Current.Height == 0
                        || mWidth < (sint32) (Current.X + Current.Width)
                        || mHeight < (sint32) (Current.Y + Current.Height)
                        || 2 < Current.DisposeOp || 1 < Current.BlendOp)
                        return false;
                }
                else if(Type == "IDAT")
                {
                    SeenImageData = true;
                    AllowGlobalChunk = false;
                    if(HasCurrent && Current.UsesIDAT)
                        Current.Compressed.append(Data);
                }
                else if(Type == "fdAT")
                {
                    SeenImageData = true;
                    AllowGlobalChunk = false;
                    if(!HasCurrent || Data.size() < 4)
                        return false;
                    Current.Compressed.append(Data.constData() + 4, Data.size() - 4);
                }
                else if(Type == "IEND")
                {
                    if(HasCurrent)
                    {
                        if(Current.Compressed.isEmpty())
                            return false;
                        RawFrames.push_back(Current);
                        HasCurrent = false;
                    }
                    break;
                }
                else if(AllowGlobalChunk && Type != "IHDR")
                {
                    Globals.push_back({Type, Data});
                }
            }

            if(!HasACTL || IHDR.size() != 13 || RawFrames.empty())
                return false;

            #if BOSS_WASM
                mIHDR = std::move(IHDR);
                mGlobals = std::move(Globals);
                mRawFrames = std::move(RawFrames);
                mFrameCount = (sint32) mRawFrames.size();

                for(const Frame& CurFrame : mRawFrames)
                {
                    sint32 Delay = (sint32) std::round(
                        1000.0 * (double) CurFrame.DelayNum / (double) CurFrame.DelayDen);
                    if(Delay <= 0) Delay = 1;
                    mDelays.push_back(Delay);
                    mDuration += Delay / 1000.0f;
                }
                // 조기에 PNG 디코더/자산 오류를 검출하고 첫 프레임을 준비한다.
                return ComposeUntil(0);
            #else
            QImage Canvas(mWidth, mHeight, QImage::Format_ARGB32_Premultiplied);
            Canvas.fill(Qt::transparent);

            for(sint32 i = 0; i < (sint32) RawFrames.size(); ++i)
            {
                const Frame& CurFrame = RawFrames[i];
                const QByteArray FramePng = MakeFramePng(CurFrame, IHDR, Globals);
                if(FramePng.isEmpty())
                    return false;

                QImage Image = QImage::fromData(FramePng, "PNG");
                if(Image.isNull()
                    || Image.width() != (sint32) CurFrame.Width
                    || Image.height() != (sint32) CurFrame.Height)
                    return false;

                Image = Image.convertToFormat(QImage::Format_ARGB32_Premultiplied);

                QImage Previous;
                if(CurFrame.DisposeOp == 2)
                    Previous = Canvas.copy();

                {
                    QPainter Painter(&Canvas);
                    Painter.setCompositionMode((CurFrame.BlendOp == 0)
                        ? QPainter::CompositionMode_Source
                        : QPainter::CompositionMode_SourceOver);
                    Painter.drawImage(QPoint((sint32) CurFrame.X, (sint32) CurFrame.Y), Image);
                }

                mFrames.push_back(Canvas.copy());

                sint32 Delay = (sint32) std::round(
                    1000.0 * (double) CurFrame.DelayNum / (double) CurFrame.DelayDen);
                if(Delay <= 0) Delay = 1;
                mDelays.push_back(Delay);
                mDuration += Delay / 1000.0f;

                if(CurFrame.DisposeOp == 1 || (CurFrame.DisposeOp == 2 && i == 0))
                {
                    QPainter Painter(&Canvas);
                    Painter.setCompositionMode(QPainter::CompositionMode_Source);
                    Painter.fillRect(QRect(
                        (sint32) CurFrame.X, (sint32) CurFrame.Y,
                        (sint32) CurFrame.Width, (sint32) CurFrame.Height), Qt::transparent);
                }
                else if(CurFrame.DisposeOp == 2)
                    Canvas = Previous;
            }

            mFrameCount = (sint32) mFrames.size();
            return (0 < mFrameCount);
            #endif
        }

    private:
        #if BOSS_WASM
            QByteArray mIHDR;
            std::vector<Chunk> mGlobals;
            std::vector<Frame> mRawFrames;
            QImage mCanvas;        // 다음 프레임의 합성 기반(이미 dispose 완료)
            QImage mRenderedImage; // 현재 출력할 프레임 하나만 유지
            sint32 mPreparedFrame {-1};
            sint32 mCachedFrame {-1};
        #else
            std::vector<QImage> mFrames;
        #endif
        QPixmap mFramePixmap;
        sint32 mPixmapFrame {-1};
        QPointer<QNetworkReply> mUrlReply;
        std::vector<sint32> mDelays;
        sint32 mWidth {0};
        sint32 mHeight {0};
        sint32 mFrameCount {0};
        sint32 mCurFrame {0};
        float mDuration {0.0f};
    };

    #ifdef QT_HAVE_MULTIMEDIA
        class AnimateMovieClass : public AnimateClass
        {
            BOSS_DECLARE_NONCOPYABLE_CLASS(AnimateMovieClass)
        public:
            AnimateMovieClass()
            {
                mVideoSink = new QVideoSink();
                mPlayer = new QMediaPlayer();
                mPlayer->setVideoSink(mVideoSink);

                QObject::connect(mVideoSink, &QVideoSink::videoFrameChanged,
                    [this](const QVideoFrame& frame)->void
                    {
                        if(frame.isValid())
                        {
                            const QSize Size = frame.size();
                            if(Size.isValid())
                            {
                                mWidth = Size.width();
                                mHeight = Size.height();
                            }
                        }
                    });

                QObject::connect(mPlayer, &QMediaPlayer::durationChanged,
                    [this](qint64 duration)->void
                    {
                        if(0 < duration)
                        {
                            mDuration = (float) duration / 1000.0f;
                            mFrameCount = Math::Max(1, (sint32) (mDuration * mFrameRate + 0.5f));
                        }
                    });
            }

            ~AnimateMovieClass() override
            {
                if(mPlayer)
                {
                    mPlayer->stop();
                    mPlayer->setVideoSink(nullptr);
                }
                delete mPlayer;
                delete mVideoSink;
            }

        public:
            bool OpenFile(chars filename, bool use_cache) override
            {
                if(!filename || !*filename)
                    return false;

                QUrl SourceUrl;
                #if BOSS_WASM
                    const QUrl WebUrl(QString::fromUtf8(filename), QUrl::StrictMode);
                    if(WebUrl.scheme() == "http" || WebUrl.scheme() == "https")
                    {
                        if(!WebUrl.isValid() || WebUrl.isRelative() || WebUrl.host().isEmpty())
                            return false;
                        SourceUrl = WebUrl;
                    }
                    else
                #endif
                {
                    const String FilenameUTF8 = PlatformImpl::Core::NormalPath(filename);
                    const QString FilePath = QString::fromUtf8(FilenameUTF8, -1);
                    if(!QFileInfo(FilePath).exists())
                    {
                        BOSS_TRACE("AnimateMovieClass::OpenFile(%s) failed - file not found", filename);
                        return false;
                    }
                    SourceUrl = QUrl::fromLocalFile(FilePath);
                }

                mImage = QImage();
                mWidth = 0;
                mHeight = 0;
                mFrameCount = 1;
                mCurFrame = 0;
                mLastCapturedUSec = -2;
                mDuration = 0.0f;

                mPlayer->stop();
                mPlayer->setSource(SourceUrl);

                const QSize VideoSize = mVideoSink->videoSize();
                if(VideoSize.isValid())
                {
                    mWidth = VideoSize.width();
                    mHeight = VideoSize.height();
                }

                // Movie는 Lottie처럼 임의 위치로 seek해서 프레임을 뽑지 않는다.
                // Qt Multimedia 디코더를 자연 재생시켜 두고, Draw() 호출 시점의 sink 프레임만 즉시 그린다.
                mPlayer->play();

                BOSS_TRACE("AnimateMovieClass::OpenFile(%s) size=%dx%d frameCount=%d frameRate=%f duration=%f",
                    filename, mWidth, mHeight, mFrameCount, mFrameRate, mDuration);
                return true;
            }

            bool OpenJson(chars jsontext, chars cachekey) override
            {
                BOSS_TRACE("AnimateMovieClass::OpenJson failed - movie animation supports file source only");
                return false;
            }

            sint32 GetWidth() const override {return mWidth;}
            sint32 GetHeight() const override {return mHeight;}
            sint32 GetFrameCount() const override {return mFrameCount;}

            float Seek(float sec, bool loop) override
            {
                // Movie는 임의 위치 점프를 지원하지 않는다.
                // 호출자는 기존 AnimateClass 호환을 위해 이 함수를 호출할 수 있지만 모두 무시한다.
                return mDuration;
            }

            sint32 Next(bool loop) override
            {
                if(mFrameCount <= 0)
                    return -1;

                mCurFrame++;
                if(mFrameCount <= mCurFrame)
                {
                    if(loop)
                    {
                        mCurFrame = 0;
                        if(mPlayer)
                        {
                            mLastCapturedUSec = -2;
                            mPlayer->setPosition(0);
                            mPlayer->play();
                        }
                    }
                    else
                    {
                        mCurFrame = mFrameCount - 1;
                        if(mPlayer)
                            mPlayer->pause();
                    }
                }
                return mCurFrame;
            }

            void Draw(float x, float y, float width, float height, float degree) override
            {
                if(!mVideoSink || !CanvasClass::enabled()) return;

                const QVideoFrame CurFrame = mVideoSink->videoFrame();
                if(CurFrame.isValid())
                {
                    const qint64 StartUSec = CurFrame.startTime();
                    if(mImage.isNull() || mLastCapturedUSec != StartUSec)
                    {
                        QImage NewImage = CurFrame.toImage();
                        if(!NewImage.isNull())
                        {
                            mImage = NewImage.convertToFormat(QImage::Format_ARGB32_Premultiplied);
                            mLastCapturedUSec = StartUSec;
                            mWidth = mImage.width();
                            mHeight = mImage.height();
                        }
                    }
                }

                if(mImage.isNull()) return;

                QPainter& Painter = CanvasClass::get()->painter();
                Painter.save();
                Painter.translate(x + width / 2.0f, y + height / 2.0f);
                Painter.rotate(degree);
                Painter.drawImage(QRectF(-width / 2.0f, -height / 2.0f, width, height), mImage);
                Painter.restore();
            }

        private:
            QMediaPlayer* mPlayer {nullptr};
            QVideoSink* mVideoSink {nullptr};
            QImage mImage;
            sint32 mWidth {0};
            sint32 mHeight {0};
            sint32 mFrameCount {1};
            sint32 mCurFrame {0};
            qint64 mLastCapturedUSec {-2};
            float mFrameRate {30.0f};
            float mDuration {0.0f};
        };
    #endif

    #ifdef QT_HAVE_MULTIMEDIA
        #if BOSS_WASM
            extern "C" int BossWasmSound_Open(const char* url, int loop);
            extern "C" void BossWasmSound_Close(int id);
            extern "C" void BossWasmSound_Play(int id);
            extern "C" void BossWasmSound_Stop(int id);
            extern "C" void BossWasmSound_SetVolume(int id, double volume);
            extern "C" int BossWasmSound_IsPlaying(int id);
        #endif

        class SoundClass
        {
        public:
            static Strings EnumDevice(String* spec)
            {
                Strings Result;
                Context SpecCollector;
                const QList<QAudioDevice>& AllDevices = QMediaDevices::audioOutputs();
                foreach(const auto& CurDevice, AllDevices)
                {
                    Result.AtAdding() = CurDevice.description().toUtf8().constData();
                    if(spec)
                    {
                        Context& NewChild = SpecCollector.At(SpecCollector.LengthOfIndexable());
                        NewChild.At("description").Set(CurDevice.description().toUtf8().constData());
                        NewChild.At("is_default").Set((CurDevice.isDefault())? "1" : "0");
                        NewChild.At("min_samplerate").Set(String::FromInteger(CurDevice.minimumSampleRate()));
                        NewChild.At("max_samplerate").Set(String::FromInteger(CurDevice.maximumSampleRate()));
                        NewChild.At("min_channelcount").Set(String::FromInteger(CurDevice.minimumChannelCount()));
                        NewChild.At("max_channelcount").Set(String::FromInteger(CurDevice.maximumChannelCount()));
                    }
                }
                if(spec)
                    *spec = SpecCollector.SaveJson(*spec);
                return Result;
            }

        public:
            SoundClass(bytes data, sint32 size, bool loop)
            {
                m_player = new QMediaPlayer();
                m_player_output = new QAudioOutput();
                m_player->setAudioOutput(m_player_output);
                auto NewData = new QBuffer(m_player);
                NewData->setData((const char*) data, size);
                NewData->open(QIODevice::ReadOnly);
                m_player->setSourceDevice(NewData);
                m_player->setLoops((loop)? QMediaPlayer::Infinite : 1);
            }
            SoundClass(chars path, bool loop, bool url_or_file)
            {
                #if BOSS_WASM
                    if(url_or_file)
                    {
                        m_wasm_sound_id = BossWasmSound_Open(path ? path : "", (loop)? 1 : 0);
                        ApplyVolumeToBackend(m_volume_pos);
                        return;
                    }
                #endif

                m_player = new QMediaPlayer();
                m_player_output = new QAudioOutput();
                m_player->setAudioOutput(m_player_output);
                if(url_or_file)
                {
                    const QUrl UrlPath = QUrl(QString::fromUtf8(path));
                    m_player->setSource(UrlPath);
                }
                else
                {
                    const String PathUTF8 = PlatformImpl::Core::NormalPath(path);
                    const QUrl FilePath = QUrl::fromLocalFile(QString::fromUtf8((chars) PathUTF8));
                    m_player->setSource(FilePath);
                }
                m_player->setLoops((loop)? QMediaPlayer::Infinite : 1);
                ApplyVolumeToBackend(m_volume_pos);
            }
            SoundClass(sint32 channel, sint32 sample_rate, sint32 sample_size)
            {
                QAudioFormat format;
                format.setChannelCount(channel);
                format.setSampleRate(sample_rate);
                format.setSampleFormat(ToSampleFormat(sample_size));
                m_sink = new QAudioSink(format);
                const int bytesPerSample = SampleBytes(format.sampleFormat());
                const int bufferBytes = Math::Max(1, sample_rate * channel * bytesPerSample / 10);
                m_sink->setBufferSize(bufferBytes);
                m_outputmutex = Mutex::Open();
                ApplyVolumeToBackend(m_volume_pos);
            }
            ~SoundClass()
            {
                Stop();
                #if BOSS_WASM
                    if(0 < m_wasm_sound_id)
                    {
                        BossWasmSound_Close(m_wasm_sound_id);
                        m_wasm_sound_id = 0;
                    }
                #endif
                delete m_player;
                delete m_player_output;
                delete m_sink;
                if(m_outputmutex)
                    Mutex::Close(m_outputmutex);
            }

        public:
            void SetDevice(sint32 deviceindex)
            {
                if(!m_player_output) return;
                const QList<QAudioDevice>& AllDevices = QMediaDevices::audioOutputs();
                foreach(const auto& CurDevice, AllDevices)
                {
                    if(0 == deviceindex--)
                    {
                        m_player_output->setDevice(CurDevice);
                        break;
                    }
                }
            }
            void SetVolume(float volume, sint32 apply_msec)
            {
                const sint32 NewVolume = Math::Clamp(100 * volume, 0, 100);
                if(apply_msec <= 0 || m_volume_pos == NewVolume)
                {
                    m_volume_pos = NewVolume;
                    m_volume_target = NewVolume;
                    m_volume_pos_msec = 0;
                    m_volume_target_msec = 0;
                    ApplyVolumeToBackend(m_volume_pos);
                }
                else
                {
                    m_volume_target = NewVolume;
                    m_volume_pos_msec = Platform::Utility::CurrentTimeMsec();
                    m_volume_target_msec = m_volume_pos_msec + apply_msec;
                }
            }
            sint32 CalcedVolume() const
            {
                if(m_volume_target_msec == 0)
                    return m_volume_pos;
                const uint64 CurMsec = Platform::Utility::CurrentTimeMsec();
                const float Rate = Math::ClampF((CurMsec - m_volume_pos_msec) / float(m_volume_target_msec - m_volume_pos_msec), 0, 1);
                return m_volume_pos * (1 - Rate) + m_volume_target * Rate;
            }
            bool ApplyVolumeOnce()
            {
                if(m_volume_target_msec == 0)
                    return false;
                const uint64 CurMsec = Platform::Utility::CurrentTimeMsec();
                if(m_volume_target_msec <= CurMsec)
                {
                    m_volume_pos = m_volume_target;
                    m_volume_pos_msec = 0;
                    m_volume_target_msec = 0;
                    ApplyVolumeToBackend(m_volume_pos);
                    return false;
                }
                ApplyVolumeToBackend(CalcedVolume());
                return true;
            }
            void Play()
            {
                #if BOSS_WASM
                    if(0 < m_wasm_sound_id)
                    {
                        ApplyVolumeToBackend(CalcedVolume());
                        BossWasmSound_Play(m_wasm_sound_id);
                        return;
                    }
                #endif

                branch;
                jump(m_player)
                {
                    ApplyVolumeToBackend(CalcedVolume());
                    m_player->play();
                }
                jump(m_sink)
                {
                    if(!m_outputdevice)
                    {
                        Mutex::Lock(m_outputmutex);
                        m_outputdevice = m_sink->start();
                        Mutex::Unlock(m_outputmutex);
                    }
                }
            }
            void Stop()
            {
                #if BOSS_WASM
                    if(0 < m_wasm_sound_id)
                    {
                        BossWasmSound_Stop(m_wasm_sound_id);
                        return;
                    }
                #endif

                branch;
                jump(m_player) m_player->stop();
                jump(m_sink)
                {
                    if(m_outputdevice)
                    {
                        Mutex::Lock(m_outputmutex);
                        m_sink->stop();
                        m_outputdevice = nullptr;
                        Mutex::Unlock(m_outputmutex);
                    }
                }
            }
            bool NowPlaying()
            {
                #if BOSS_WASM
                    if(0 < m_wasm_sound_id)
                        return (BossWasmSound_IsPlaying(m_wasm_sound_id) != 0);
                #endif

                branch;
                jump(m_player)
                {
                    if(m_player->playbackState() == QMediaPlayer::PlayingState)
                        return true;
                }
                jump(m_sink)
                {
                    if(m_outputdevice && m_sink->state() == QAudio::ActiveState)
                        return true;
                }
                return false;
            }
            sint32 AddStreamForPlay(bytes raw, sint32 size, sint32 timeout)
            {
                Mutex::Lock(m_outputmutex);
                qint64 WrittenBytes = -1;
                if(m_outputdevice)
                    WrittenBytes = m_outputdevice->write((const char*) raw, size);
                Mutex::Unlock(m_outputmutex);

                if(WrittenBytes < 0)
                    return -1;
                while(WrittenBytes < size)
                {
                    const uint64 BeginMsec = Platform::Utility::CurrentTimeMsec();
                    while(Platform::Utility::CurrentTimeMsec() < BeginMsec + (uint64) timeout)
                    {
                        Platform::Utility::Sleep(1, false, false, true);
                        raw += WrittenBytes;
                        size -= (sint32) WrittenBytes;

                        Mutex::Lock(m_outputmutex);
                        WrittenBytes = -1;
                        if(m_outputdevice)
                            WrittenBytes = m_outputdevice->write((const char*) raw, size);
                        Mutex::Unlock(m_outputmutex);

                        if(WrittenBytes < 0)
                            return -1;
                        if(WrittenBytes == size)
                            return CalcedVolume();
                    }
                    return -1; // Timeout
                }
                return CalcedVolume();
            }

        private:
            static QAudioFormat::SampleFormat ToSampleFormat(sint32 sample_size)
            {
                switch(sample_size)
                {
                case 8:  return QAudioFormat::UInt8; // Qt6에는 Int8 직접 enum 없음
                case 16: return QAudioFormat::Int16;
                case 32: return QAudioFormat::Int32;
                }
                return QAudioFormat::Unknown;
            }
            static sint32 SampleBytes(QAudioFormat::SampleFormat fmt)
            {
                switch(fmt)
                {
                case QAudioFormat::UInt8: return 1;
                case QAudioFormat::Int16: return 2;
                case QAudioFormat::Int32: return 4;
                case QAudioFormat::Float: return 4;
                }
                return 2;
            }
            void ApplyVolumeToBackend(sint32 volume_0_100)
            {
                const qreal QtVolume = Math::ClampF(volume_0_100 / 100.0f, 0.0f, 1.0f);
                #if BOSS_WASM
                    if(0 < m_wasm_sound_id)
                    {
                        BossWasmSound_SetVolume(m_wasm_sound_id, QtVolume);
                        return;
                    }
                #endif
                if(m_player_output)
                    m_player_output->setVolume(QtVolume);
                if(m_sink)
                    m_sink->setVolume(QtVolume);
            }

        private:
            sint32 m_volume_pos {100};
            sint32 m_volume_target {100};
            uint64 m_volume_pos_msec {0};
            uint64 m_volume_target_msec {0};
            #if BOSS_WASM
                sint32 m_wasm_sound_id {0};
            #endif
            QMediaPlayer* m_player {nullptr};
            QAudioOutput* m_player_output {nullptr};
            QAudioSink* m_sink {nullptr};
            QIODevice* m_outputdevice {nullptr};
            id_mutex m_outputmutex {nullptr};
        };
    #endif

    #if !BOSS_WASM
        typedef QSharedMemory SharedMemoryClass;
        class PipeClass : public QObject
        {
            Q_OBJECT

        public:
            PipeClass(SharedMemoryClass* semaphore, Platform::Pipe::EventCB cb, payload data)
            {
                mStatus = CS_Connecting;
                mTempContext = nullptr;
                mSemaphore = semaphore;
                mEventCB = cb;
                mCBData = data;
            }
            virtual ~PipeClass()
            {
                delete mTempContext;
                delete mSemaphore;
            }

        public:
            inline ConnectStatus Status() const {return mStatus;}
            inline sint32 RecvAvailable() const {return mData.Count();}
            sint32 Recv(uint08* data, sint32 size)
            {
                const sint32 MinSize = Math::Min(size, mData.Count());
                Memory::Copy(data, &mData[0], MinSize);
                if(MinSize == mData.Count()) mData.SubtractionAll();
                else mData.SubtractionSection(0, MinSize);
                return MinSize;
            }
            bool Send(bytes data, sint32 size)
            {
                bool Result = SendCore(data, size);
                FlushCore();
                return Result;
            }

        public:
            virtual bool IsServer() const = 0;
            virtual bool SendCore(bytes data, sint32 size) = 0;
            virtual void FlushCore() = 0;

        public:
            const Context* RecvJson()
            {
                static const String JsonBegin("#json begin");
                static const String JsonEnd("#json end");
                delete mTempContext;
                mTempContext = nullptr;

                if(JsonEnd.Length() < mData.Count())
                {
                    String Message(mData);
                    sint32 BeginPos = 0, EndPos = 0;
                    if((EndPos = Message.Find(0, JsonEnd)) != -1)
                    {
                        if((BeginPos = Message.Find(0, JsonBegin)) != -1)
                        {
                            const sint32 JsonPos = BeginPos + JsonBegin.Length();
                            const sint32 JsonSize = EndPos - JsonPos;
                            mTempContext = new Context(ST_Json, SO_NeedCopy, &mData[JsonPos], JsonSize);
                        }
                        mData.SubtractionSection(0, EndPos + JsonEnd.Length());
                    }
                }
                return mTempContext;
            }
            bool SendJson(const String& json)
            {
                bool Result = true;
                Result &= SendCore((bytes) "#json begin", 11);
                Result &= SendCore((bytes) (chars) json, json.Length());
                Result &= SendCore((bytes) "#json end", 9);
                FlushCore();
                return Result;
            }

        protected:
            ConnectStatus mStatus;
            chararray mData;
            Context* mTempContext;
            SharedMemoryClass* mSemaphore;
            Platform::Pipe::EventCB mEventCB;
            payload mCBData;
        };

        class PipeServerClass : public PipeClass
        {
            Q_OBJECT

        public:
            PipeServerClass(QLocalServer* server, SharedMemoryClass* semaphore, Platform::Pipe::EventCB cb, payload data) : PipeClass(semaphore, cb, data)
            {
                mServer = server;
                mLastClient = nullptr;
                connect(server, &QLocalServer::newConnection, this, &PipeServerClass::OnNewConnection);
            }
            ~PipeServerClass() override
            {
                delete mServer;
            }

        private:
            bool IsServer() const override
            {
                return true;
            }
            bool SendCore(bytes data, sint32 size) override
            {
                if(mLastClient)
                    return (mLastClient->write((chars) data, size) == size);
                return false;
            }
            void FlushCore() override
            {
                if(mLastClient)
                    mLastClient->flush();
            }

        private slots:
            void OnNewConnection()
            {
                QLocalSocket* NewClient = mServer->nextPendingConnection();
                if(mStatus == CS_Connecting)
                {
                    mStatus = CS_Connected;
                    mLastClient = NewClient;
                    if(mEventCB)
                        mEventCB(Platform::Pipe::Connected, mCBData);
                    connect(mLastClient, &QLocalSocket::readyRead, this, &PipeServerClass::OnReadyRead);
                    connect(mLastClient, &QLocalSocket::disconnected, this, &PipeServerClass::OnDisconnected);
                }
                else NewClient->disconnectFromServer();
            }
            void OnReadyRead()
            {
                mLastClient = (QLocalSocket*) sender();
                if(sint64 PacketSize = mLastClient->bytesAvailable())
                    mLastClient->read((char*) mData.AtDumpingAdded(PacketSize), PacketSize);
                if(mEventCB)
                    mEventCB(Platform::Pipe::Received, mCBData);
            }
            void OnDisconnected()
            {
                mStatus = CS_Connecting;
                mLastClient = nullptr;
                if(mEventCB)
                    mEventCB(Platform::Pipe::Disconnected, mCBData);
            }

        private:
            QLocalServer* mServer;
            QLocalSocket* mLastClient;
        };

        class PipeClientClass : public PipeClass
        {
            Q_OBJECT

        public:
            PipeClientClass(chars name, SharedMemoryClass* semaphore, Platform::Pipe::EventCB cb, payload data) : PipeClass(semaphore, cb, data)
            {
                mClient = new QLocalSocket();
                connect(mClient, &QLocalSocket::readyRead, this, &PipeClientClass::OnReadyRead);
                connect(mClient, &QLocalSocket::connected, this, &PipeClientClass::OnConnected);
                connect(mClient, &QLocalSocket::disconnected, this, &PipeClientClass::OnDisconnected);

                mClient->abort();
                mClient->connectToServer(name);
            }
            ~PipeClientClass() override
            {
                delete mClient;
            }

        private:
            bool IsServer() const override
            {
                return false;
            }
            bool SendCore(bytes data, sint32 size) override
            {
                return (mClient->write((chars) data, size) == size);
            }
            void FlushCore() override
            {
                mClient->flush();
            }

        private slots:
            void OnReadyRead()
            {
                if(sint64 PacketSize = mClient->bytesAvailable())
                    mClient->read((char*) mData.AtDumpingAdded(PacketSize), PacketSize);
                if(mEventCB)
                    mEventCB(Platform::Pipe::Received, mCBData);
            }
            void OnConnected()
            {
                mStatus = CS_Connected;
                if(mEventCB)
                    mEventCB(Platform::Pipe::Connected, mCBData);
            }
            void OnDisconnected()
            {
                mStatus = CS_Disconnected;
                if(mEventCB)
                    mEventCB(Platform::Pipe::Disconnected, mCBData);
            }

        private:
            QLocalSocket* mClient;
        };
    #else
        class SharedMemoryClass
        {
        public:
            SharedMemoryClass(chars name) {}
            ~SharedMemoryClass() {}
        public:
            bool attach() {return true;}
            bool create(sint32 size) {return false;}
        };
        class PipeClass : public QObject
        {
            Q_OBJECT
        public:
            inline ConnectStatus Status() const {return CS_Disconnected;}
            inline sint32 RecvAvailable() const {return 0;}
            sint32 Recv(uint08* data, sint32 size) {return 0;}
            bool Send(bytes data, sint32 size) {return false;}
        public:
            virtual bool IsServer() const {return false;}
            virtual bool SendCore(bytes data, sint32 size) {return false;}
            virtual void FlushCore() {}
        public:
            const Context* RecvJson() {return nullptr;}
            bool SendJson(const String& json) {return false;}
        };
        class PipeServerClass : public PipeClass
        {
            Q_OBJECT
        public:
            PipeServerClass(QLocalServer* server, SharedMemoryClass* semaphore, Platform::Pipe::EventCB cb, payload data) {}
            ~PipeServerClass() {}
        };
        class PipeClientClass : public PipeClass
        {
            Q_OBJECT
        public:
            PipeClientClass(chars name, SharedMemoryClass* semaphore, Platform::Pipe::EventCB cb, payload data) {}
            ~PipeClientClass() {}
        };
    #endif

    class Tracker
    {
        typedef void (*ExitCB)(void*);

    public:
        Tracker(QWidget* parent, ExitCB exit, void* data)
        {
            m_parent = parent;
            m_exit = exit;
            m_data = data;
            m_next = nullptr;
            if(m_parent)
                Top().Insert(this);
        }
        ~Tracker()
        {
            if(m_parent)
                Top().Remove(this);
        }

    public:
        void Lock()
        {
            m_loop.exec();
        }
        void Unlock()
        {
            m_loop.quit();
        }
        static void CloseAll(QWidget* parent)
        {
            Tracker* CurNode = Top().m_next;
            while(CurNode)
            {
                Tracker* NextNode = CurNode->m_next;
                if(CurNode->m_parent == parent)
                {
                    Top().Remove(CurNode);
                    CurNode->m_exit(CurNode->m_data);
                }
                CurNode = NextNode;
            }
        }
        static bool HasAnyone(QWidget* parent)
        {
            Tracker* CurNode = Top().m_next;
            while(CurNode)
            {
                Tracker* NextNode = CurNode->m_next;
                if(CurNode->m_parent == parent)
                    return true;
                CurNode = NextNode;
            }
            return false;
        }

    private:
        void Insert(Tracker* rhs)
        {
            rhs->m_next = m_next;
            m_next = rhs;
        }
        void Remove(Tracker* rhs)
        {
            Tracker* CurNode = this;
            while(CurNode)
            {
                if(CurNode->m_next == rhs)
                {
                    CurNode->m_next = CurNode->m_next->m_next;
                    break;
                }
                CurNode = CurNode->m_next;
            }
        }
        static Tracker& Top()
        {static Tracker _(nullptr, nullptr, nullptr); return _;}

    private:
        QWidget* m_parent;
        QEventLoop m_loop;
        ExitCB m_exit;
        void* m_data;
        Tracker* m_next;
    };

    class EditTracker : public QLineEdit
    {
        Q_OBJECT

    public:
        enum TrackerClosingType {TCT_Null, TCT_Enter, TCT_Escape, TCT_FocusOut, TCT_ForcedExit};

    public:
        EditTracker(UIEditType type, const QString& contents, QWidget* parent)
            : QLineEdit(contents, nullptr), m_tracker(parent, OnExit, this)
        {
            if(parent)
                m_parentpos = parent->mapToGlobal(QPoint(0, 0));
            else m_parentpos = QPoint(0, 0);

            m_closing = TCT_Null;
            #if BOSS_WINDOWS
                setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
            #else
                setWindowFlags(Qt::FramelessWindowHint);
            #endif
            setFrame(false);
            selectAll();

            switch(type)
            {
            case UIET_Int: setValidator(new QIntValidator(this)); break;
            case UIET_Float: setValidator(new QDoubleValidator(this)); break;
            default: break;
            }

            QPalette Palette = palette();
            Palette.setColor(QPalette::Base, QColor(255, 255, 255));
            Palette.setColor(QPalette::Text, QColor(0, 0, 0));
            setPalette(Palette);
        }
        ~EditTracker() override
        {
        }
        TrackerClosingType Popup(sint32 x, sint32 y, sint32 w, sint32 h)
        {
            move(m_parentpos.x() + x, m_parentpos.y() + y);
            resize(w, h);
            show();
            activateWindow();
            setFocus();
            m_tracker.Lock();
            return m_closing;
        }

    protected:
        static void OnExit(void* data)
        {
            EditTracker* This = (EditTracker*) data;
            if(This->m_closing == TCT_Null)
                This->m_closing = TCT_ForcedExit;
            This->close();
            This->m_tracker.Unlock();
        }

    private:
        void focusOutEvent(QFocusEvent* event) Q_DECL_OVERRIDE
        {
            if(m_closing == TCT_Null)
                m_closing = TCT_FocusOut;
            close();
            m_tracker.Unlock();
        }

        void keyPressEvent(QKeyEvent* event) Q_DECL_OVERRIDE
        {
            if(event->nativeVirtualKey() == 13) // Enter
            {
                if(m_closing == TCT_Null)
                    m_closing = TCT_Enter;
                close();
                m_tracker.Unlock();
            }
            else if(event->nativeVirtualKey() == 27) // Esc
            {
                if(m_closing == TCT_Null)
                    m_closing = TCT_Escape;
                close();
                m_tracker.Unlock();
            }
            else QLineEdit::keyPressEvent(event);
        }

    private:
        Tracker m_tracker;
        TrackerClosingType m_closing;
        QPoint m_parentpos;
    };

    class ListTracker : public QListWidget
    {
        Q_OBJECT

    public:
        ListTracker(const Strings& strings, QWidget* parent)
            : QListWidget(nullptr), m_tracker(parent, OnExit, this)
        {
            for(sint32 i = 0, iend = strings.Count(); i < iend; ++i)
            {
                QListWidgetItem* NewItem = new QListWidgetItem(QString::fromUtf8(strings[i], -1), this);
                NewItem->setTextAlignment(Qt::AlignCenter);
                addItem(NewItem);
            }

            if(parent)
                m_parentpos = parent->mapToGlobal(QPoint(0, 0));
            else m_parentpos = QPoint(0, 0);

            m_select = -1;
            #if BOSS_WINDOWS
                setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
            #else
                setWindowFlags(Qt::FramelessWindowHint);
            #endif

            connect(this, SIGNAL(itemPressed(QListWidgetItem*)), SLOT(onItemPressed(QListWidgetItem*)));
        }
        ~ListTracker()
        {
        }
        sint32 Popup(sint32 x, sint32 y, sint32 w, sint32 h)
        {
            move(m_parentpos.x() + x, m_parentpos.y() + y);
            resize(w, h);
            show();
            activateWindow();
            setFocus();
            m_tracker.Lock();
            return m_select;
        }

    protected:
        static void OnExit(void* data)
        {
            ListTracker* This = (ListTracker*) data;
            This->m_select = -1;
            This->close();
            This->m_tracker.Unlock();
        }

    private:
        void focusOutEvent(QFocusEvent* event) Q_DECL_OVERRIDE
        {
            close();
            m_tracker.Unlock();
        }

    private slots:
        void onItemPressed(QListWidgetItem* item)
        {
            m_select = row(item);
            close();
            m_tracker.Unlock();
        }

    private:
        Tracker m_tracker;
        sint32 m_select;
        QPoint m_parentpos;
    };

    class PeerPacket
    {
    public:
        const packettype Type;
        const sint32 PeerID;
        buffer Buffer;

    public:
        PeerPacket(packettype type, sint32 peerid, sint32 buffersize)
            : Type(type), PeerID(peerid) {Buffer = Buffer::Alloc(BOSS_DBG buffersize);}
        ~PeerPacket() {Buffer::Free(Buffer);}

    public:
        void DestroyMe() {delete this;}
        static sint32 MakeID() {static sint32 _ = -1; return ++_;}
    };

    class ServerClass : public QObject
    {
        Q_OBJECT

    protected:
        Queue<PeerPacket*> mPacketQueue;
        PeerPacket* mFocusedPacket;

    public:
        ServerClass()
        {
            mFocusedPacket = new PeerPacket(packettype_null, -1, 0);
        }
        virtual ~ServerClass()
        {
            for(PeerPacket* UnusedPacket = nullptr; UnusedPacket = mPacketQueue.Dequeue();)
                UnusedPacket->DestroyMe();
            delete mFocusedPacket;
        }

    public:
        bool TryPacket()
        {
            PeerPacket* PopPacket = mPacketQueue.Dequeue();
            if(!PopPacket) return false;
            delete mFocusedPacket;
            mFocusedPacket = PopPacket;
            return true;
        }

        PeerPacket* GetFocusedPacket()
        {
            return mFocusedPacket;
        }

    public:
        virtual bool Listen(uint16 port) = 0;
        virtual bool SendPacket(int peerid, const void* buffer, sint32 buffersize, bool utf8) = 0;
        virtual bool KickPeer(int peerid) = 0;
        virtual bool GetPeerAddress(int peerid, ip4address* ip4, ip6address* ip6, uint16* port) = 0;
    };

    class TCPServerClass : public ServerClass
    {
        Q_OBJECT

    private:
        QTcpServer* mServer;
        bool mUsingSizeField;
        Map<QTcpSocket*> mPeers;

    public:
        TCPServerClass(bool sizefield = false)
        {
            mServer = new QTcpServer(this);
            mUsingSizeField = sizefield;
            connect(mServer, SIGNAL(newConnection()), this, SLOT(acceptPeer()));
        }

        ~TCPServerClass() override
        {
            mServer->close();
        }

        TCPServerClass& operator=(const TCPServerClass&)
        {
            BOSS_ASSERT("호출불가", false);
            return *this;
        }

    private slots:
        void acceptPeer()
        {
            QTcpSocket* Peer = mServer->nextPendingConnection();
            const sint32 NewPeerID = PeerPacket::MakeID();
            Peer->setProperty("id", NewPeerID);
            Peer->setProperty("needs", 0);
            mPeers[NewPeerID] = Peer;
            mPacketQueue.Enqueue(new PeerPacket(packettype_entrance, NewPeerID, 0));

            if(!mUsingSizeField) connect(Peer, SIGNAL(readyRead()), this, SLOT(readyPeer()));
            else connect(Peer, SIGNAL(readyRead()), this, SLOT(readyPeerWithSizeField()));
            connect(Peer, SIGNAL(disconnected()), this, SLOT(disconnected()));
            Platform::BroadcastNotify("entrance", nullptr, NT_SocketReceive, nullptr, true);
        }

        void readyPeer()
        {
            QTcpSocket* Peer = (QTcpSocket*) sender();
            const sint32 PeerID = Peer->property("id").toInt();
            const sint64 PacketSize = Peer->bytesAvailable();

            if(0 < PacketSize)
            {
                PeerPacket* NewPacket = new PeerPacket(packettype_message, PeerID, PacketSize);
                Peer->read((char*) NewPacket->Buffer, PacketSize);
                mPacketQueue.Enqueue(NewPacket);
            }
            Platform::BroadcastNotify("message", nullptr, NT_SocketReceive, nullptr, true);
        }

        void readyPeerWithSizeField()
        {
            QTcpSocket* Peer = (QTcpSocket*) sender();
            const sint32 PeerID = Peer->property("id").toInt();
            sint32 PeerNeeds = Peer->property("needs").toInt();
            sint64 PacketSize = Peer->bytesAvailable();

            while(0 < PacketSize)
            {
                if(PeerNeeds == 0)
                {
                    if(4 <= PacketSize)
                    {
                        PacketSize -= 4;
                        int GetPacketSize = 0;
                        Peer->read((char*) &GetPacketSize, 4);
                        PeerNeeds = GetPacketSize;
                    }
                    else break;
                }
                if(0 < PeerNeeds)
                {
                    if(PeerNeeds <= PacketSize)
                    {
                        PacketSize -= PeerNeeds;
                        PeerPacket* NewPacket = new PeerPacket(packettype_message, PeerID, PeerNeeds);
                        Peer->read((char*) NewPacket->Buffer, PeerNeeds);
                        mPacketQueue.Enqueue(NewPacket);
                        PeerNeeds = 0;
                    }
                    else break;
                }
            }
            Peer->setProperty("needs", PeerNeeds);
            Platform::BroadcastNotify("message", nullptr, NT_SocketReceive, nullptr, true);
        }

        void disconnected()
        {
            QTcpSocket* Peer = (QTcpSocket*) sender();
            const sint32 PeerID = Peer->property("id").toInt();
            if(mPeers.Access(PeerID))
            {
                mPeers.Remove(PeerID);
                mPacketQueue.Enqueue(new PeerPacket(packettype_leaved, PeerID, 0));
                Platform::BroadcastNotify("leaved", nullptr, NT_SocketReceive);
            }
        }

    private:
        bool Listen(uint16 port) override
        {
            if(mServer->isListening()) return true;
            return mServer->listen(QHostAddress::Any, port);
        }

        bool SendPacket(int peerid, const void* buffer, sint32 buffersize, bool utf8) override
        {
            if(QTcpSocket** Peer = mPeers.Access(peerid))
            {
                if((*Peer)->write((chars) buffer, buffersize) == buffersize)
                    return true;

                mPeers.Remove(peerid);
                mPacketQueue.Enqueue(new PeerPacket(packettype_leaved, peerid, 0));
                Platform::BroadcastNotify("leaved", nullptr, NT_SocketReceive);
            }
            return false;
        }

        bool KickPeer(int peerid) override
        {
            if(QTcpSocket** Peer = mPeers.Access(peerid))
            {
                (*Peer)->deleteLater();
                mPeers.Remove(peerid);
                mPacketQueue.Enqueue(new PeerPacket(packettype_kicked, peerid, 0));
                Platform::BroadcastNotify("kicked", nullptr, NT_SocketReceive);
                return true;
            }
            return false;
        }

        bool GetPeerAddress(int peerid, ip4address* ip4, ip6address* ip6, uint16* port) override
        {
            if(QTcpSocket** Peer = mPeers.Access(peerid))
            {
                if(ip4)
                {
                    auto IPv4Address = (*Peer)->peerAddress().toIPv4Address();
                    ip4->ip[0] = (IPv4Address >> 24) & 0xFF;
                    ip4->ip[1] = (IPv4Address >> 16) & 0xFF;
                    ip4->ip[2] = (IPv4Address >>  8) & 0xFF;
                    ip4->ip[3] = (IPv4Address >>  0) & 0xFF;
                }
                if(ip6)
                {
                    auto IPv6Address = (*Peer)->peerAddress().toIPv6Address();
                    *ip6 = *((ip6address*) &IPv6Address);
                }
                if(port) *port = (*Peer)->peerPort();
                return true;
            }
            return false;
        }
    };

    class WSServerClass : public ServerClass
    {
        Q_OBJECT

    private:
        QWebSocketServer* mServer;
        Map<QWebSocket*> mPeers;

    public:
        WSServerClass(chars name = "noname", bool use_wss = false)
        {
            #if !BOSS_WASM
                mServer = new QWebSocketServer(name, (use_wss)? QWebSocketServer::SecureMode : QWebSocketServer::NonSecureMode, this);
            #else
                mServer = new QWebSocketServer(name, QWebSocketServer::NonSecureMode, this);
            #endif
            connect(mServer, &QWebSocketServer::newConnection, this, &WSServerClass::acceptPeer);

            #if !BOSS_WASM
                if(use_wss)
                {
                    connect(mServer, &QWebSocketServer::sslErrors, this, &WSServerClass::sslErrors);
                    if(QSslSocket::supportsSsl())
                    {
                        const QByteArray CertText = QByteArray::fromStdString(
                            "-----BEGIN CERTIFICATE-----\r\n"
                            "MIIEBzCCAr+gAwIBAgIQLqRnqmW9PgQ0XO4HOU1bGTANBgkqhkiG9w0BAQUFADA8\r\n"
                            "MQswCQYDVQQGEwJHQjEZMBcGA1UEChMQV2VzdHBvaW50IENBIEtleTESMBAGA1UE\r\n"
                            "ChMJV2VzdHBvaW50MB4XDTEyMTIxOTE3MjIwNVoXDTEyMTIxOTE3MjIwNVowOzEL\r\n"
                            "MAkGA1UEBhMCR0IxEjAQBgNVBAoTCVdlc3Rwb2ludDEYMBYGA1UEAxMPd3d3LmV4\r\n"
                            "YW1wbGUuY29tMIIBUjANBgkqhkiG9w0BAQEFAAOCAT8AMIIBOgKCATEAuxSykwJE\r\n"
                            "8S0sNP07NAEvD9zvLqZ4OIXCTnEEe3zrvQjZP9HRygE1Lp8uFmRu1U0vJi4VlQko\r\n"
                            "ebcbk0ts2oPZxCQw1VRmVi5V83fDzd0qHpo5MF8YUWt/nl+DB99vMv9mddyESU3Q\r\n"
                            "z0Boj77NvIcDIq9GQU4ds1leHO6LTRfKXC5aeBzZpoTc6NMFHFEy36PKG1Tjh2HK\r\n"
                            "P/voiP3D1fZ12m0kj8JM0MZXqxYdcA0/Dyl24CLUpnGKfK1tABwEjtN/Ck4neFqv\r\n"
                            "m8kJLE2dbrMhOlclnqWPeIl0o11E3BiBD3fxxbG4hSXWPZC6hvZCDWd/zD91N8CW\r\n"
                            "ocfP9Qdfj22O0/P8uauGNV5CHXWTxLd6ab/KGxVyA7tfRiWAb9bMvIIV9PfRLcF6\r\n"
                            "D5/Hbz6zQY8wdwIDAQABo4GlMIGiMCwGA1UdEQQlMCOCD3d3dy5leGFtcGxlLmNv\r\n"
                            "bYEQdGVzdEBleGFtcGxlLmNvbTAMBgNVHRMBAf8EAjAAMBMGA1UdJQQMMAoGCCsG\r\n"
                            "AQUFBwMBMA8GA1UdDwEB/wQFAwMHKAAwHQYDVR0OBBYEFBJA2exOAIVq7qe+UC7Q\r\n"
                            "aiiWhOOAMB8GA1UdIwQYMBaAFJiD+YDrKjcu2I6T2dWGIwNbjjPzMA0GCSqGSIb3\r\n"
                            "DQEBBQUAA4IBMQCYRGhuU6tuH3X4NtWBfI3cPlqo/O0KzTgHzy9tUD015NOWunb9\r\n"
                            "r5wum3V36JUDS2BcRHWI0mz9LZZlvx7a+xhlmcD3yXIawjrjNbbKTHmgWvKFsIau\r\n"
                            "XwnxIbMcN+s5MMvcIw0U3QczxmpuqVQKrlBcPdzwSQYlQ5S08QOFcXKbsNOifxJW\r\n"
                            "7FNOmQYZVuYZ+MWmes/Ppk8SF+wE3bFgWrTc6o5e0RprhUHKLsPRKLbMQmIFdGI4\r\n"
                            "TCgC5+VxZb/Qaf+/J/KNABwHXPqpQxJkXfYQCjeuOFEEnA8sAEeuQFXZTjtC0gnH\r\n"
                            "6z2+erl20gitjt/AEDvW65cblahpIWS2F/OCSEzrVS/YY0AjYZUHJCUDLjv306qv\r\n"
                            "NeiqhoJa7CNjb+4/gVolKRoFmCjMzR4kXML3\r\n"
                            "-----END CERTIFICATE-----");
                        const QByteArray KeyText = QByteArray::fromStdString(
                            "-----BEGIN RSA PRIVATE KEY-----\r\n"
                            "MIIFfAIBAAKCATEAuxSykwJE8S0sNP07NAEvD9zvLqZ4OIXCTnEEe3zrvQjZP9HR\r\n"
                            "ygE1Lp8uFmRu1U0vJi4VlQkoebcbk0ts2oPZxCQw1VRmVi5V83fDzd0qHpo5MF8Y\r\n"
                            "UWt/nl+DB99vMv9mddyESU3Qz0Boj77NvIcDIq9GQU4ds1leHO6LTRfKXC5aeBzZ\r\n"
                            "poTc6NMFHFEy36PKG1Tjh2HKP/voiP3D1fZ12m0kj8JM0MZXqxYdcA0/Dyl24CLU\r\n"
                            "pnGKfK1tABwEjtN/Ck4neFqvm8kJLE2dbrMhOlclnqWPeIl0o11E3BiBD3fxxbG4\r\n"
                            "hSXWPZC6hvZCDWd/zD91N8CWocfP9Qdfj22O0/P8uauGNV5CHXWTxLd6ab/KGxVy\r\n"
                            "A7tfRiWAb9bMvIIV9PfRLcF6D5/Hbz6zQY8wdwIDAQABAoIBMQCp4FN/NlJQBcrc\r\n"
                            "mw3FXUXUy7PM0pDcEmmsPOfrEjYlwwEy+F3dZldabGS3JJ+XxKyJqNMkL9q3G1RI\r\n"
                            "3faMPanid1J4hFkg7JZTrG76Yle6ziQcDl3QoSKTNvuOjI826b+qSoE85xIy/7Ny\r\n"
                            "w7mh9Z8dQbcz2bESiJXzA5EugenY5qZz5w6kLIVETUmYuwrNFLeTNfQdnOjAS3qB\r\n"
                            "azGIZp+kqm0p9zay+OUyvoQGxpr+vYV8JaHU4eBpxslr97GclJ88sk8CpsYy7mRd\r\n"
                            "81ONGE8nwFHRm4uZDL2o5NzjawHQo3adNpRum/1PCmqJAK2xjPBswwOuYHbS7utc\r\n"
                            "mfuvRuXaY9FQDPmp7B7nZ5iQD2ned5vAR86gg/f6d09EaFw3i2ARSf4QdbZWY9Nn\r\n"
                            "qPXTDejhAoGZAOdDwcsNhfJYqU3+fUfyENBfw2sQ5PnH/WPhIn5yO672gzU2Iuno\r\n"
                            "9tAP32FwloKbOpq5TiczIZgW0LblJk9E07F/dTbSiLxUQMxctY+U5XYMZ0uJyKZm\r\n"
                            "1pWLBJQXAsXFxnV19WwMYys4aTWEHnIw02zLvKrvYrOIWX4BICTsNqw8FQv0wG+r\r\n"
                            "VcrwLc5WkleUxdHhFF1X/leZAoGZAM8XJWaGCUmdyV75zTpxmZvtXUjTajxBctRG\r\n"
                            "/cx75ZSUj+p3Fv6q9oVZL6IN+G4s+WT1PY5fYJSFZK61uQtoY2w8pe20LhHAkeif\r\n"
                            "bpkOMK7ie6+NiF1GCiPMBFtEZOawdq3x2EwbNbqpbgJOz1yNAT/nEenx1cDxyqyr\r\n"
                            "K+4ZIh4Dufs9eoYftMyjO5BrXWSOGNFliaGZH5KPAoGZAKdAvJYCiL31WzR5+dcf\r\n"
                            "fQOGTolPJZp0BZDHkK/MI9fsloXUSjnK7z0YTaBl0aRRaXfezmPROdmJnpa3cRZh\r\n"
                            "G4zCNl5YsuUpNdfWsMRPlgfi/o2F72RQ+Z4bdUs4vRuVZmsqzTzAVLQ8TvKSQ4ao\r\n"
                            "Qy/qxN8G0+YtlTNo0vuBDiVQKpSEBOx+CEUFoMsalynaAZtBYf4EFoD5AoGYVfl+\r\n"
                            "BXpQEMf4+f0rPsA6zYlV2Q4sZKenTInMhEBLp8ulk+mtGj1P6zyDkfvKz7LMNyW5\r\n"
                            "UIo4RnC6w+2dzSahYCYtnOnY1nXkHXdTKyfA/ln4j4Fqw454VzQz+tACM+O+4agt\r\n"
                            "7Cq/u6brjPm7DOldQ3Ji9YT5AQlg4x6NNmQozd0uMSfs3hH7tZlu+R4Zv81ecFB/\r\n"
                            "Ox+fA/ECgZhPv9P/wK1ZrgOcpfvbLOYOfxo2WET/oxuqh2SDgW6Ar0bURJDJQIUX\r\n"
                            "7LaK4cNFHjmLYN0N/5hdcuSFTw5ZPtXWdcJFJ9I3cYNZ/tMCxqL1lgu7Oj4tO6Rr\r\n"
                            "9H2YCWY3G2D4VKR9rJNqMm/ZWpJbuV0DbbC7OpHcU5HcMMk39ojuAEWpqd7e6xpY\r\n"
                            "JyITLVhZp3B9M8WfKXFylw==\r\n"
                            "-----END RSA PRIVATE KEY-----");

                        const QSslCertificate Certificate(CertText, QSsl::Pem);
                        const QSslKey SslKey(KeyText, QSsl::Rsa, QSsl::Pem);
                        QSslConfiguration SslConfiguration = QSslConfiguration::defaultConfiguration();
                        SslConfiguration.setLocalCertificate(Certificate);
                        SslConfiguration.setPrivateKey(SslKey);
                        SslConfiguration.setPeerVerifyMode(QSslSocket::VerifyNone);
                        SslConfiguration.setProtocol(QSsl::SecureProtocols);
                        mServer->setSslConfiguration(SslConfiguration);
                    }
                }
            #endif
        }

        ~WSServerClass() override
        {
            mServer->close();
        }

        WSServerClass& operator=(const WSServerClass&)
        {
            BOSS_ASSERT("호출불가", false);
            return *this;
        }

    private slots:
        void acceptPeer()
        {
            QWebSocket* Peer = mServer->nextPendingConnection();
            const sint32 NewPeerID = PeerPacket::MakeID();
            Peer->setProperty("id", NewPeerID);
            Peer->setProperty("needs", 0);
            mPeers[NewPeerID] = Peer;
            mPacketQueue.Enqueue(new PeerPacket(packettype_entrance, NewPeerID, 0));

            connect(Peer, &QWebSocket::textFrameReceived, this, &WSServerClass::textReceived);
            connect(Peer, &QWebSocket::binaryFrameReceived, this, &WSServerClass::binaryReceived);
            connect(Peer, &QWebSocket::disconnected, this, &WSServerClass::disconnected);
            Platform::BroadcastNotify("entrance", nullptr, NT_SocketReceive, nullptr, true);
        }

        void textReceived(const QString& frame, bool isLastFrame)
        {
            binaryReceived(frame.toUtf8(), isLastFrame);
        }

        void binaryReceived(const QByteArray& frame, bool isLastFrame)
        {
            QWebSocket* Peer = (QWebSocket*) sender();
            const sint32 PeerID = Peer->property("id").toInt();
            const sint64 PacketSize = frame.size();

            if(0 < PacketSize)
            {
                PeerPacket* NewPacket = new PeerPacket(packettype_message, PeerID, PacketSize);
                Memory::Copy((void*) NewPacket->Buffer, frame.constData(), PacketSize);
                mPacketQueue.Enqueue(NewPacket);
            }
            Platform::BroadcastNotify("message", nullptr, NT_SocketReceive, nullptr, true);
        }

        void disconnected()
        {
            QWebSocket* Peer = (QWebSocket*) sender();
            const sint32 PeerID = Peer->property("id").toInt();
            if(mPeers.Access(PeerID))
            {
                mPeers.Remove(PeerID);
                mPacketQueue.Enqueue(new PeerPacket(packettype_leaved, PeerID, 0));
                Platform::BroadcastNotify("leaved", nullptr, NT_SocketReceive);
            }
        }

        #if !BOSS_WASM
            void sslErrors(const QList<QSslError>& errors)
            {
                foreach(const auto& CurError, errors)
                {
                    String ErrorText = CurError.errorString().toUtf8().constData();
                    Platform::BroadcastNotify("error", ErrorText, NT_SocketReceive);
                }
            }
        #endif

    private:
        bool Listen(uint16 port) override
        {
            if(mServer->isListening()) return true;
            return mServer->listen(QHostAddress::Any, port);
        }

        bool SendPacket(int peerid, const void* buffer, sint32 buffersize, bool utf8) override
        {
            if(QWebSocket** Peer = mPeers.Access(peerid))
            {
                if(utf8)
                {
                    if((*Peer)->sendTextMessage(QString::fromUtf8((chars) buffer, buffersize)) == buffersize)
                        return true;
                }
                else if((*Peer)->sendBinaryMessage(QByteArray((chars) buffer, buffersize)) == buffersize)
                    return true;

                mPeers.Remove(peerid);
                mPacketQueue.Enqueue(new PeerPacket(packettype_leaved, peerid, 0));
                Platform::BroadcastNotify("leaved", nullptr, NT_SocketReceive);
            }
            return false;
        }

        bool KickPeer(int peerid) override
        {
            if(QWebSocket** Peer = mPeers.Access(peerid))
            {
                (*Peer)->deleteLater();
                mPeers.Remove(peerid);
                mPacketQueue.Enqueue(new PeerPacket(packettype_kicked, peerid, 0));
                Platform::BroadcastNotify("kicked", nullptr, NT_SocketReceive);
                return true;
            }
            return false;
        }

        bool GetPeerAddress(int peerid, ip4address* ip4, ip6address* ip6, uint16* port) override
        {
            if(QWebSocket** Peer = mPeers.Access(peerid))
            {
                if(ip4)
                {
                    auto IPv4Address = (*Peer)->peerAddress().toIPv4Address();
                    ip4->ip[0] = (IPv4Address >> 24) & 0xFF;
                    ip4->ip[1] = (IPv4Address >> 16) & 0xFF;
                    ip4->ip[2] = (IPv4Address >>  8) & 0xFF;
                    ip4->ip[3] = (IPv4Address >>  0) & 0xFF;
                }
                if(ip6)
                {
                    auto IPv6Address = (*Peer)->peerAddress().toIPv6Address();
                    *ip6 = *((ip6address*) &IPv6Address);
                }
                if(port) *port = (*Peer)->peerPort();
                return true;
            }
            return false;
        }
    };

    class SocketBox : public QObject
    {
        Q_OBJECT

    public:
        SocketBox()
        {
            m_type = Type::NIL;
            m_socket = nullptr;
            m_wsocket = nullptr;
            m_udpip.clear();
            m_udpport = 0;
        }
        virtual ~SocketBox()
        {
            delete m_socket;
            delete m_wsocket;
        }

    public:
        void Init(chars type)
        {
            if(!String::Compare(type, "TCP"))
            {
                m_type = Type::TCP;
                m_socket = (QAbstractSocket*) new QTcpSocket();
            }
            else if(!String::Compare(type, "UDP"))
            {
                m_type = Type::UDP;
                m_socket = (QAbstractSocket*) new QUdpSocket();
            }
            else if(!String::Compare(type, "WS"))
            {
                m_type = Type::WS;
                m_wsocket = new QWebSocket();
            }
            else if(!String::Compare(type, "WSS"))
            {
                m_type = Type::WSS;
                m_wsocket = new QWebSocket();
            }

            if(m_socket)
            {
                connect(m_socket, &QAbstractSocket::connected, this, &SocketBox::OnConnected);
                connect(m_socket, &QAbstractSocket::disconnected, this, &SocketBox::OnDisconnected);
                connect(m_socket, &QAbstractSocket::readyRead, this, &SocketBox::OnReadyRead);
            }
            else if(m_wsocket)
            {
                connect(m_wsocket, &QWebSocket::connected, this, &SocketBox::OnWebConnected);
                connect(m_wsocket, &QWebSocket::disconnected, this, &SocketBox::OnWebDisconnected);
                connect(m_wsocket, &QWebSocket::textMessageReceived, this, &SocketBox::OnWebTextMessageReceived);
                connect(m_wsocket, &QWebSocket::binaryMessageReceived, this, &SocketBox::OnWebBinaryMessageReceived);
            }
        }
        bool CheckState(chars name)
        {
            switch(m_type)
            {
            case Type::TCP:
                if(!m_socket->isValid())
                    return false;
                if(m_socket->state() == QAbstractSocket::UnconnectedState)
                    return false;
                return true;
            case Type::UDP:
                return true;
            case Type::WS:
            case Type::WSS:
                if(!m_wsocket->isValid())
                    return false;
                if(m_wsocket->state() == QAbstractSocket::UnconnectedState)
                    return false;
                return true;
            }
            return false;
        }

    private slots:
        void OnConnected()
        {
            Platform::BroadcastNotify("connected", nullptr, NT_SocketReceive);
        }
        void OnDisconnected()
        {
            Platform::BroadcastNotify("disconnected", nullptr, NT_SocketReceive);
        }
        void OnReadyRead()
        {
            Platform::BroadcastNotify("message", nullptr, NT_SocketReceive);
        }
        void OnWebConnected()
        {
            if(!m_wmessage_mode)
                Platform::BroadcastNotify("connected", nullptr, NT_SocketReceive);
        }
        void OnWebDisconnected()
        {
            if(!m_wmessage_mode)
                Platform::BroadcastNotify("disconnected", nullptr, NT_SocketReceive);
        }
        void OnWebTextMessageReceived(const QString& message)
        {
            if(m_wmessage_mode) PushWebMessage(message.toUtf8(), true);
            else OnWebBinaryMessageReceived(message.toUtf8());
        }
        void OnWebBinaryMessageReceived(const QByteArray& message)
        {
            if(m_wmessage_mode) PushWebMessage(message, false);
            else
            {
                m_wbytes += message;
                Platform::BroadcastNotify("message", nullptr, NT_SocketReceive);
            }
        }

    private:
        void PushWebMessage(const QByteArray& message, bool utf8)
        {
            if(m_wmessage_error || message.isEmpty()) return;
            if(256 <= m_wmessages.size() || 4 * 1024 * 1024 < m_wmessage_bytes + message.size())
            {
                m_wmessage_error = true;
                m_wmessages.clear();
                m_wmessage_bytes = 0;
                m_wsocket->abort();
                return;
            }
            m_wmessages.emplace_back(WebMessage{message, utf8});
            m_wmessage_bytes += message.size();
        }

    public:
        enum class Type {NIL, TCP, UDP, WS, WSS} m_type;
        QAbstractSocket* m_socket;
        QWebSocket* m_wsocket;
        QByteArray m_wbytes;
        struct WebMessage { QByteArray data; bool utf8; };
        bool m_wmessage_mode {false};
        bool m_wmessage_error {false};
        qint64 m_wmessage_bytes {0};
        std::deque<WebMessage> m_wmessages;
        QHostAddress m_udpip;
        quint16 m_udpport;

    private:
        class STClass
        {
        public:
            STClass()
            {
                static uint64 LastThreadID = 0;
                m_lastId = (++LastThreadID) << 20;
            }
            ~STClass() {}
        public:
            Map<SocketBox> m_map;
            ublock m_lastId;
        };
        static inline STClass& ST() {return *BOSS_STORAGE_SYS(STClass);}

    public:
        static void Create(id_socket& result, chars type)
        {
            STClass& CurClass = ST();
            CurClass.m_map[++CurClass.m_lastId].Init(type);
            result = (id_socket) AnyTypeToPtr(CurClass.m_lastId);
        }
        static SocketBox* Access(id_socket id)
        {
            if(id == nullptr) return nullptr;
            BOSS_ASSERT("타 스레드에서 생성된 소켓입니다", (ST().m_lastId >> 20) == (((ublock) id) >> 20));
            return ST().m_map.Access(PtrToUint64(id));
        }
        static void Remove(id_socket id)
        {
            ST().m_map.Remove(PtrToUint64(id));
        }
    };

    class Hostent
    {
    public:
        Hostent() :
            h_addrtype(2), // AF_INET
            h_length(4) // IPv4
        {
            h_name = nullptr;
            h_aliases = nullptr;
            h_addr_list = nullptr;
        }
        ~Hostent()
        {
            Clear();
        }

    public:
        void Clear()
        {
            delete[] h_name;
            if(h_aliases)
            for(chars* ptr_aliases = h_aliases; *ptr_aliases; ++ptr_aliases)
                delete[] *ptr_aliases;
            delete[] h_aliases;
            if(h_addr_list)
            for(bytes* ptr_addr_list = h_addr_list; *ptr_addr_list; ++ptr_addr_list)
                delete[] *ptr_addr_list;
            delete[] h_addr_list;
            h_name = nullptr;
            h_aliases = nullptr;
            h_addr_list = nullptr;
        }

    public:
        chars h_name;
        chars* h_aliases;
        const sint16 h_addrtype;
        const sint16 h_length;
        bytes* h_addr_list;
    };

    class Servent
    {
    public:
        Servent()
        {
            s_name = nullptr;
            s_aliases = nullptr;
            s_port = 0;
            s_proto = nullptr;
        }
        ~Servent()
        {
            Clear();
        }

    public:
        void Clear()
        {
            delete[] s_name;
            for(chars* ptr_aliases = s_aliases; ptr_aliases; ++ptr_aliases)
                delete[] *ptr_aliases;
            delete[] s_aliases;
            delete[] s_proto;
            s_name = nullptr;
            s_aliases = nullptr;
            s_port = 0;
            s_proto = nullptr;
        }

    public:
        chars s_name;
        chars* s_aliases;
        sint16 s_port;
        chars s_proto;
    };

    #ifdef QT_HAVE_SERIALPORT
        class SerialClass : public QSerialPort
        {
            Q_OBJECT

        public:
            static Strings EnumDevice(String* spec)
            {
                Strings Result;
                Context SpecCollector;
                const QList<QSerialPortInfo>& AllPorts = QSerialPortInfo::availablePorts();
                foreach(const auto& CurPort, AllPorts)
                {
                    String CurName = CurPort.portName().toUtf8().constData();
                    if(CurName.Length() == 0)
                        CurName = CurPort.description().toUtf8().constData();
                    Result.AtAdding() = CurName;
                    if(spec)
                    {
                        Context& NewChild = SpecCollector.At(SpecCollector.LengthOfIndexable());
                        NewChild.At("portname").Set(CurPort.portName().toUtf8().constData());
                        NewChild.At("description").Set(CurPort.description().toUtf8().constData());
                        NewChild.At("systemlocation").Set(CurPort.systemLocation().toUtf8().constData());
                        NewChild.At("manufacturer").Set(CurPort.manufacturer().toUtf8().constData());
                        NewChild.At("serialnumber").Set(CurPort.serialNumber().toUtf8().constData());
                    }
                }
                if(spec)
                    *spec = SpecCollector.SaveJson(*spec);
                return Result;
            }

        public:
            SerialClass(chars port, sint32 baudrate)
            {
                mPort = port;
				mReadFocus = 0;
                mReadMutex = Mutex::Open();
                mWriteMutex = Mutex::Open();
                const QList<QSerialPortInfo>& AllPorts = QSerialPortInfo::availablePorts();
                foreach(const auto& CurPort, AllPorts)
                {
                    if(*port == '\0' || CurPort.portName() == port)
                    {
                        if(baudrate != -1)
                        {
                            setPortName(port);
                            setBaudRate((QSerialPort::BaudRate) baudrate);
                            setDataBits(QSerialPort::Data8);
                            setParity(QSerialPort::NoParity);
                            setStopBits(QSerialPort::OneStop);
                            setFlowControl(QSerialPort::NoFlowControl);
                        }
                        else setPort(CurPort);
                        break;
                    }
                }
                if(open(QIODevice::ReadWrite))
                {
                    connect(this, &QSerialPort::errorOccurred, this, &SerialClass::OnErrorOccurred);
                    connect(this, &QSerialPort::readyRead, this, &SerialClass::OnRead);
                }
                else OnErrorOccurred(error());
            }
            ~SerialClass()
            {
                Mutex::Close(mReadMutex);
				Mutex::Close(mWriteMutex);
            }

        private slots:
            void OnErrorOccurred(QSerialPort::SerialPortError error)
            {
                const String ErrorText = String::Format(":%s at %s", errorString().toUtf8().constData(), portName().toUtf8().constData());
                BOSS_TRACE("Serial communication error occurred (%s)", (chars) ErrorText);
                Platform::BroadcastNotify("error", mPort + ErrorText, NT_Serial);
            }
            void OnRead()
            {
                QByteArray NewArray = readAll();
                if(0 < NewArray.length())
                {
                    Mutex::Lock(mReadMutex);
                    {
                        if(0 < mReadFocus)
                        {
                            const sint32 CopyLength = mReadStream.Count() - mReadFocus;
                            if(0 < CopyLength)
								mReadStream.SubtractionSection(0, mReadFocus);
                            else mReadStream.SubtractionAll();
                            mReadFocus = 0;
                        }
                        Memory::Copy(mReadStream.AtDumpingAdded(NewArray.length()), NewArray.constData(), NewArray.length());
                    }
                    Mutex::Unlock(mReadMutex);
                    Platform::BroadcastNotify("message", mPort, NT_Serial);
                }
            }

        public:
            bool IsValid()
            {
                return isOpen();
            }
            bool Connected()
            {
                auto ErrorCode = error();
                return (ErrorCode == QSerialPort::NoError);
            }
            bool ReadReady()
            {
                return (0 < ReadAvailable());
            }
            sint32 ReadAvailable()
            {
                sint32 ReadSize = 0;
                Mutex::Lock(mReadMutex);
                {
                    ReadSize = mReadStream.Count() - mReadFocus;
                }
                Mutex::Unlock(mReadMutex);
                return ReadSize;
            }
            sint32 ReadData(uint08* data, const sint32 size)
            {
                sint32 CopySize = 0;
                Mutex::Lock(mReadMutex);
                {
                    CopySize = Math::Min(size, mReadStream.Count() - mReadFocus);
                    if(0 < CopySize)
                    {
                        Memory::Copy(data, &mReadStream[mReadFocus], CopySize);
                        mReadFocus += CopySize;
                    }
                }
                Mutex::Unlock(mReadMutex);
                return CopySize;
            }
            void WriteData(bytes data, const sint32 size)
            {
				Mutex::Lock(mWriteMutex);
				{
					Memory::Copy(mWriteStream.AtDumpingAdded(size), data, size);
				}
				Mutex::Unlock(mWriteMutex);
            }
            bool WriteFlush(uint08s* get = nullptr)
            {
				Mutex::Lock(mWriteMutex);
				{
					write((const char*) &mWriteStream[0], mWriteStream.Count());
					if(get) *get = ToReference(mWriteStream);
					else mWriteStream.SubtractionAll();
				}
				Mutex::Unlock(mWriteMutex);
				return flush();;
            }

        private:
            String mPort;
			sint32 mReadFocus;
            id_mutex mReadMutex;
            id_mutex mWriteMutex;
            uint08s mReadStream;
            uint08s mWriteStream;
        };
    #elif BOSS_WASM
        extern "C" int WasmSerial_GetNames(char* dst, int dstsize);
        extern "C" void WasmSerial_AttachOnce();
        extern "C" int WasmSerial_Open(void* self, const char* name, int baudrate);
        extern "C" void WasmSerial_Close(int handle);
        extern "C" void WasmSerial_Write(int handle, const unsigned char* data, int size);
        extern "C" void WasmSerial_Flush(int handle);
        extern "C" int WasmSerial_GetState(int handle);
        extern "C" int WasmSerial_GetError(int handle, char* dst, int dstsize);

        class SerialClass
        {
        public:
            static Strings EnumDevice(String* spec)
            {
                char SpecBuffer[8192] = {0};
                WasmSerial_GetNames(SpecBuffer, 8192);
                if(spec) *spec = SpecBuffer;

                Strings Result;
                const char* Cur = SpecBuffer;
                while((Cur = strstr(Cur, "\"name\":\"")))
                {
                    Cur += 8;
                    char Name[256] = {0};
                    sint32 i = 0;
                    while(*Cur && *Cur != '\"' && i < 255)
                        Name[i++] = *Cur++;
                    if(0 < i) Result.AtAdding() = Name;
                }
                return Result;
            }
            static void AttachOnce()
            {
                // WASM Web Serial: this is not an actual connect/open step.
                // It only asks the browser for one serial-port authorization.
                // On success, JS refreshes navigator.serial.getPorts(), so the
                // newly authorized port appears in EnumDevice() as WCOMN,
                // and then sends CT_DeviceArrival(true).
                WasmSerial_AttachOnce();
            }

        public:
            SerialClass(chars port, sint32 baudrate)
            {
                mPort = (port && *port)? port : "";
                mHandle = 0;
                mConnected = false;
                mClosing = false;
                mOpenFinished = false;
                mOpenSucceeded = false;
                mOpenError = "";
                mReadFocus = 0;
                // WASM runs this SerialClass on the browser/main event loop.
                // Do not use Boss mutexes here: closing while an async WebSerial
                // callback/read path is unwinding can leave a mutex busy and freeze
                // during destruction. Keep the desktop QSerialPort contract at the
                // API boundary, but store the buffers without platform mutexes.
                mReadMutex = nullptr;
                mWriteMutex = nullptr;

                // WASM has no "default COM port" concept. The caller must pass
                // an explicit EnumDevice() result such as WCOM1. If no port name
                // is supplied, fail exactly here instead of inventing a dummy item.
                if(!port || !*port)
                {
                    mOpenFinished = true;
                    mOpenSucceeded = false;
                    mOpenError = "Port name is empty";
                    OnErrorOccurred(mOpenError);
                    return;
                }

                mHandle = WasmSerial_Open(this, mPort, baudrate);

                // Keep the WASM path behavior close to the QSerialPort path:
                // constructor returns after the open result is known, then
                // Platform::Serial::Connected() can be checked immediately.
                const uint64 BeginMsec = Platform::Utility::CurrentTimeMsec();
                while(!mOpenFinished && Platform::Utility::CurrentTimeMsec() - BeginMsec < 1500)
                {
                    const sint32 State = WasmSerial_GetState(mHandle);
                    if(State == 1)
                    {
                        mConnected = true;
                        mOpenSucceeded = true;
                        mOpenFinished = true;
                        break;
                    }
                    else if(State < 0)
                    {
                        char ErrorText[1024] = {0};
                        WasmSerial_GetError(mHandle, ErrorText, 1024);
                        mConnected = false;
                        mOpenSucceeded = false;
                        mOpenFinished = true;
                        mOpenError = (*ErrorText)? ErrorText : "Open failed";
                        break;
                    }
                    // In Qt/WASM, JS Promise continuations for navigator.serial.open()
                    // do not reliably run while we stay inside a tight C++ stack.
                    // Yield to the browser event loop so WasmSerial_Open() can finish
                    // and update item.state through OnWasmSerialConnected/Error.
                    emscripten_sleep(10);
                }

                if(!mOpenFinished)
                {
                    mOpenFinished = true;
                    mOpenSucceeded = false;
                    OnErrorOccurred("Open timeout");
                }
                else if(!mOpenSucceeded && 0 < mOpenError.Length())
                {
                    OnErrorOccurred(mOpenError);
                }
            }
            ~SerialClass()
            {
                // Stop accepting any late read/write path first. WebSerial close
                // is asynchronous, so JS must detach self before the mutexes are
                // destroyed here.
                mClosing = true;
                mConnected = false;
                if(mHandle)
                {
                    WasmSerial_Close(mHandle);
                    mHandle = 0;
                }
                // No Mutex::Close() for WASM SerialClass. See constructor comment.
                mReadMutex = nullptr;
                mWriteMutex = nullptr;
            }

        public:
            static void SendWasmDeviceArrival(bool connected)
            {
                // WASM cannot observe raw USB insertion before browser permission.
                // Therefore CT_DeviceArrival is emitted at the first reliable point:
                // after the user accepts Chrome's Web Serial request and port.open() succeeds.
                BOSS_TRACE("WCOM CT_DeviceArrival(%s)", connected? "true" : "false");
                for(QWidget* CurWidget : QApplication::topLevelWidgets())
                if(auto CurWindow = qobject_cast<MainWindow*>(CurWidget))
                if(auto CurView = CurWindow->View())
                    CurView->OnDeviceArrivalEvent(connected);
            }
            static void OnWasmDeviceChanged(chars specjson)
            {
                // Keep device-list cache refresh silent. EnumDevice() reads the
                // updated JSON through WasmSerial_GetNames(). NT_Serial keeps
                // the same contract as the Qt SerialPort version: only
                // "error" and "message" are emitted there.
                BOSS_TRACE("WebSerial device-list updated: %s", specjson? specjson : "[]");
            }
            static void OnWasmAttached()
            {
                // Browser permission was granted by AttachOnce(). The port is
                // now visible to EnumDevice(), but it is not opened yet. Treat
                // this as a device-arrival event so the UI refreshes its list.
                SendWasmDeviceArrival(true);
            }
            static void OnWasmConnected(void* self)
            {
                if(auto CurSerial = (SerialClass*) self)
                {
                    CurSerial->mConnected = true;
                    CurSerial->mOpenSucceeded = true;
                    CurSerial->mOpenFinished = true;
                }
            }
            static void OnWasmDisconnected(void* self)
            {
                if(auto CurSerial = (SerialClass*) self)
                {
                    // QSerialPort::close() does not mean USB device removal.
                    // Keep CT_DeviceArrival for AttachOnce()/browser authorization only.
                    CurSerial->mConnected = false;
                }
            }
            static void OnWasmError(void* self, chars message)
            {
                if(auto CurSerial = (SerialClass*) self)
                {
                    CurSerial->mConnected = false;
                    CurSerial->mOpenSucceeded = false;
                    CurSerial->mOpenFinished = true;
                    CurSerial->mOpenError = (message && *message)? message : "unknown";
                }
            }
            static void OnWasmReceived(void* self, bytes data, sint32 size)
            {
                if(auto CurSerial = (SerialClass*) self)
                    CurSerial->OnRead(data, size);
            }

        private:
            void OnErrorOccurred(chars message)
            {
                // Match the QSerialPort implementation contract:
                // BroadcastNotify("error", mPort + ErrorText, NT_Serial)
                // where ErrorText begins with ':' and includes " at <port>".
                const String ErrorText = String::Format(":%s at %s",
                    (message && *message)? message : "unknown", (chars) mPort);
                BOSS_TRACE("Serial communication error occurred (%s)", (chars) ErrorText);
                Platform::BroadcastNotify("error", mPort + ErrorText, NT_Serial);
            }
            void OnRead(bytes data, sint32 size)
            {
                // Match QSerialPort::OnRead(): append incoming bytes to the
                // read stream, compact already consumed bytes first, then emit
                // only NT_Serial/"message" with the port name.
                if(mClosing || !data || size <= 0)
                    return;

                if(0 < mReadFocus)
                {
                    const sint32 CopyLength = mReadStream.Count() - mReadFocus;
                    if(0 < CopyLength)
                        mReadStream.SubtractionSection(0, mReadFocus);
                    else mReadStream.SubtractionAll();
                    mReadFocus = 0;
                }
                Memory::Copy(mReadStream.AtDumpingAdded(size), data, size);

                Platform::BroadcastNotify("message", mPort, NT_Serial);
            }

        public:
            bool IsValid() const
            {
                return mOpenSucceeded;
            }
            bool Connected() const
            {
                return mConnected;
            }
            bool ReadReady()
            {
                return (0 < ReadAvailable());
            }
            sint32 ReadAvailable()
            {
                if(mClosing) return 0;
                return mReadStream.Count() - mReadFocus;
            }
            sint32 ReadData(uint08* data, const sint32 size)
            {
                if(mClosing) return 0;
                sint32 CopySize = Math::Min(size, mReadStream.Count() - mReadFocus);
                if(0 < CopySize)
                {
                    Memory::Copy(data, &mReadStream[mReadFocus], CopySize);
                    mReadFocus += CopySize;
                }
                return CopySize;
            }
            void WriteData(bytes data, const sint32 size)
            {
                if(mClosing || !data || size <= 0) return;
                Memory::Copy(mWriteStream.AtDumpingAdded(size), data, size);
            }
            bool WriteFlush(uint08s* get = nullptr)
            {
                if(mClosing) return false;
                if(0 < mHandle && 0 < mWriteStream.Count())
                {
                    WasmSerial_Write(mHandle, &mWriteStream[0], mWriteStream.Count());
                    WasmSerial_Flush(mHandle);
                }
                if(get) *get = ToReference(mWriteStream);
                else mWriteStream.SubtractionAll();
                return true;
            }

        private:
            String mPort;
            sint32 mHandle;
            bool mConnected;
            bool mClosing;
            bool mOpenFinished;
            bool mOpenSucceeded;
            String mOpenError;
            sint32 mReadFocus;
            id_mutex mReadMutex;
            id_mutex mWriteMutex;
            uint08s mReadStream;
            uint08s mWriteStream;
        };
    #endif

#endif
