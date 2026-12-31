#pragma once
#include <boss.hpp>
#include <element/boss_color.hpp>
#include <element/boss_point.hpp>
#include <element/boss_rect.hpp>
#include <element/boss_vector.hpp>

namespace BOSS
{

enum ProcedureEvent {PE_1SEC, PE_100MSEC, PE_FRAME, PE_Max};
enum UIRole {UIR_Menu = 0x1, UIR_Tool = 0x2, UIR_Both = 0x3};
static UIRole operator|(UIRole a, UIRole b) {return (UIRole) (int(a) | int(b));}
enum UIDirection {UID_Left = 0x1, UID_Top = 0x2, UID_Right = 0x4, UID_Bottom = 0x8, UID_Wherever = 0xF};
static UIDirection operator|(UIDirection a, UIDirection b) {return (UIDirection) (int(a) | int(b));}
enum UILayout {UIL_Vertical, UIL_Horizontal};
enum UIAlign {
    UIA_LeftTop,    UIA_CenterTop,    UIA_RightTop,
    UIA_LeftMiddle, UIA_CenterMiddle, UIA_RightMiddle,
    UIA_LeftBottom, UIA_CenterBottom, UIA_RightBottom};
enum UIFontAlign {
    UIFA_LeftTop,    UIFA_CenterTop,    UIFA_RightTop,    UIFA_JustifyTop,
    UIFA_LeftMiddle, UIFA_CenterMiddle, UIFA_RightMiddle, UIFA_JustifyMiddle,
    UIFA_LeftAscent, UIFA_CenterAscent, UIFA_RightAscent, UIFA_JustifyAscent,
    UIFA_LeftBottom, UIFA_CenterBottom, UIFA_RightBottom, UIFA_JustifyBottom};
enum UIFontElide {UIFE_None, UIFE_Left, UIFE_Center, UIFE_Right};
enum UIStretchForm {UISF_Strong, UISF_Inner, UISF_Outer, UISF_Width, UISF_Height};
enum UIEditType {UIET_String, UIET_Int, UIET_Float};
enum UITestOrder {UITO_ScissorOn, UITO_ScissorOff};
enum UIStack {UIS_PushPop, UIS_Push, UIS_Current, UIS_Pop};
enum MaskRole {MR_SrcOver, MR_DstOver, MR_Clear, MR_Src, MR_Dst, MR_SrcIn, MR_DstIn, MR_SrcOut, MR_DstOut, MR_SrcAtop, MR_DstAtop, MR_Xor, MR_Plus,
    MR_Multiply, MR_Screen, MR_Overlay, MR_Darken, MR_Lighten, MR_ColorDodge, MR_ColorBurn, MR_HardLight, MR_SoftLight, MR_Difference, MR_Exclusion,
    MR_Default = MR_SrcOver};
enum RenderingType {RT_CPU, RT_GPU};
enum ShaderRole {SR_Normal, SR_Nv21, SR_BlurWeak, SR_BlurMedium, SR_BlurStrong, SR_Max};
enum OrientationRole {OR_Normal, OR_CW90, OR_CW180, OR_CW270, OR_Max};
class ZoomState
{
public:
    double scale;
    OrientationRole orientation;
};
typedef Array<ZoomState, datatype_pod_canmemcpy> ZoomStates;
enum CursorRole {CR_Arrow, CR_UpArrow, CR_Cross, CR_Wait, CR_IBeam, CR_Blank,
    CR_SizeVer, CR_SizeHor, CR_SizeBDiag, CR_SizeFDiag, CR_SizeAll,
    CR_PointingHand, CR_OpenHand, CR_ClosedHand, CR_Forbidden, CR_Busy, CR_WhatsThis};
enum DialogShellType {DST_FileOpen, DST_FileSave, DST_Dir};
enum DialogButtonType {DBT_YesNo, DBT_Ok, DBT_OKCancel, DBT_OkCancelIgnore};
enum ConnectStatus {CS_Connecting, CS_Connected, CS_Disconnected};
enum PurchaseType {PT_Consumable, PT_Unlockable};
class ViewClass;
class ViewManager;
typedef void (*ProcedureCB)(payload data);
typedef void (*UserEventCB)(payload data, chars param);
typedef bool (*PassCB)(void* view, payload data);
typedef void (*ThreadCB)(void* data);
typedef uint32 (*ThreadExCB)(void* data);
typedef void (*RequestEventCB)(payload data, chars text);
typedef void (*PurchaseCB)(id_purchase purchase, bool success, chars comment);
typedef sint32 (*SerialDecodeCB)(bytes data, sint32 length, uint08s& outdata, sint32* outtype);
typedef void (*SerialEncodeCB)(bytes data, sint32 length, uint08s& outdata, sint32 type);

/// @brief 크로스플랫폼지원
class Platform
{
public:
    /// @brief 플랫폼초기화(GL뷰)
    /// @param frameless : 프레임보더가 없는 스타일
    /// @param topmost : 항상 최상위에 올려진 스타일
    /// @param bgurl : 배경레이어으로 쓸 URL
    static void InitForGL(bool frameless = false, bool topmost = false, chars bgweb = nullptr);

    /// @brief 플랫폼초기화(MDI뷰)
    /// @param frameless : 프레임보더가 없는 스타일
    /// @param topmost : 항상 최상위에 올려진 스타일
    /// @param bgwidget : 배경레이어으로 쓸 위젯
    /// @param bgurl : 배경레이어으로 쓸 URL
    static void InitForMDI(bool frameless = false, bool topmost = false,
        void* bgwidget = nullptr, chars bgweb = nullptr);

    /// @brief 뷰생성기 설정
    /// @param creator : 뷰생성기
    static void SetViewCreator(View::CreatorCB creator);

    /// @brief 윈도우이름 설정
    /// @param name : 윈도우이름
    static void SetWindowName(chars name);

    /// @brief 메인 창 제목과 아이콘을 설정한다. GUI 스레드에서 호출한다.
    /// @param title : 표시할 전체 창 제목(UTF-8)
    /// @param iconasset : PNG 어셋 경로. nullptr은 아이콘 유지, 빈 문자열은 초기 아이콘 복원
    /// @details 앱 아이콘을 읽지 못하면 초기 아이콘으로 복원한다.
    static void SetWindowIdentity(chars title, chars iconasset);

    /// @brief 현재 화면의 아이콘을 재사용해 메인 창 제목과 아이콘을 설정한다.
    /// @param title : 표시할 전체 창 제목(UTF-8)
    /// @param iconasset : 앱 아이콘의 식별 경로. Windows는 준비된 바로가기 아이콘을 먼저 사용한다.
    /// @param iconbitmap : 앱 목록의 32비트 비트맵. 호출 중에만 유효하며 소유권은 호출자에게 있다.
    static void SetWindowIdentity(chars title, chars iconasset, id_bitmap_read iconbitmap);

    /// @brief 윈도우뷰 설정
    /// @param viewclass : 로드할 뷰클래스(BOSS_DECLARE_VIEW로 선언, nullptr일 경우 _default_view_)
    /// @return 뷰핸들
    static h_view SetWindowView(chars viewclass = nullptr);

    /// @brief 윈도우위치 설정
    /// @param x : 가로위치(px)
    /// @param y : 세로위치(px)
    static void SetWindowPos(sint32 x, sint32 y);

    /// @brief 윈도우사이즈 설정
    /// @param width : 가로길이(px)
    /// @param height : 세로길이(px)
    static void SetWindowSize(sint32 width, sint32 height);

    /// @brief 윈도우영역 설정
    /// @param x : 가로위치(px)
    /// @param y : 세로위치(px)
    /// @param width : 가로길이(px)
    /// @param height : 세로길이(px)
    static void SetWindowRect(sint32 x, sint32 y, sint32 width, sint32 height);

    /// @brief 윈도우영역 얻기
    /// @param normally : 전체화면화된 경우 노멀값을 사용할지의 여부
    /// @return 윈도우영역(px)
    static rect128 GetWindowRect(bool normally = false);

    /// @brief 윈도우보여짐 설정
    /// @param visible : 보여짐여부
    static void SetWindowVisible(bool visible);

    /// @brief 창을 한 번 앞으로 올립니다. 항상 위에 표시하는 설정은 변경하지 않습니다.
    /// @param noActivate : Windows에서 true이면 창을 활성화하지 않고 앞에 배치합니다. 기본값 false이면 기존 플랫폼 동작을 사용합니다.
    static void SetWindowRaise(bool noActivate = false);

    /// @brief 최상위 윈도우스타일 변경
    /// @param enable : 활성여부
    static void SetWindowTopMost(bool enable);

    /// @brief 윈도우핸들 얻기
    /// @return 윈도우핸들(HWND값, 에러는 -1)
    static sint64 GetWindowHandle();

    /// @brief 윈도우웹 URL설정
    /// @param url : 웹으로 윈도우배경을 만들 URL
    static void SetWindowWebUrl(chars url);

    /// @brief 윈도우웹 다시 로드
    static void ReloadWindowWeb();

    /// @brief 윈도우웹 터치이벤트 전달
    /// @param type : 터치타입
    /// @param x : 좌측위치(px)
    /// @param y : 상단위치(px)
    static void SendWindowWebTouchEvent(TouchType type, sint32 x, sint32 y);

    /// @brief 윈도우웹 키이벤트 전달
    /// @param code : 키코드
    /// @param text : 키문자열
    /// @param pressed : 눌려짐 여부
    static void SendWindowWebKeyEvent(sint32 code, chars text, bool pressed);

    /// @brief 윈도우웹 파이썬 인스턴스 시작
    /// @param pid : 파이썬 인스턴스를 매칭하기 위한 ID
    /// @param filename : 파이썬 소스코드 파일경로
    /// @param args : 콤마로 분리된 실행 아규먼트들
    static void SendWindowWebPythonStart(chars pid, chars filename, chars args);

    /// @brief 윈도우웹 파이썬 인스턴스 종료
    /// @param pid : 파이썬 인스턴스를 매칭하기 위한 ID
    static void SendWindowWebPythonStop(chars pid);

    /// @brief 윈도우웹 파이썬 인스턴스 전체 종료
    static void SendWindowWebPythonStopAll();

    /// @brief 윈도우웹 파이썬 함수콜
    /// @param pid : 파이썬 인스턴스를 매칭하기 위한 ID
    /// @param func : 호출할 함수명
    /// @param args : 전달할 인자들(콤마로 분리)
    static void SendWindowWebPythonCall(chars pid, chars func, chars args);

    /// @brief 윈도우웹 자바스크립트함수 호출
    /// @param script : 자바스크립트 소스코드(예시: "func(1, 2);")
    /// @param matchid : 호출결과를 매칭하기 위한 ID
    /// @details : Notify를 통해 결과받음(NT_WindowWeb), topic = JSConsole[level/sourceid/line]:<message>
    static void CallWindowWebJSFunction(chars script, sint32 matchid = 0);

    /// @brief 윈도우 강조하기
    /// @param once : true이면 Windows에서 한 번만 강조합니다. 기본값 false이면 기존 작업 표시줄 알림을 사용합니다.
    static void SetWindowFlash(bool once = false);

    /// @brief 윈도우마스크 설정
    /// @param image : 마스킹할 이미지(nullptr이면 마스킹옵션이 제거됨)
    /// @return 성공여부(윈도우가 frameless스타일이어야 성공)
    static bool SetWindowMask(id_image_read image = nullptr);

    /// @brief 윈도우투명도 설정
    /// @param value : 0~1사이의 불투명도값
    static void SetWindowOpacity(float value);

    /// @brief 프로시저 추가
    /// @param event : 호출시점
    /// @param cb : 콜백함수
    /// @param data : 콜백함수에 전달할 데이터
    /// @return 생성된 프로시저의 ID
    static sint32 AddProcedure(ProcedureEvent event, ProcedureCB cb, payload data = nullptr);

    /// @brief 프로시저 제거
    /// @param id : 제거할 프로시저의 ID
    static void SubProcedure(sint32 id);

    /// @brief 사용자이벤트 리스너 추가
    /// @param event : 이벤트명
    /// @param cb : 콜백함수
    /// @param data : 콜백함수에 전달할 데이터
    static void SetUserEventListener(chars event, UserEventCB cb, payload data = nullptr);

    /// @brief 사용자이벤트 리스너 제거
    /// @param event : 이벤트명
    static void ClearUserEventListener(chars event);

    /// @brief 사용자이벤트 전송
    /// @param event : 이벤트명
    /// @param args : 이벤트인수
    static void SendUserEvent(chars event, chars args = nullptr);

    /// @brief 상태창 설정
    /// @param text : 스트링
    /// @param stack : 스택처리
    static void SetStatusText(chars text, UIStack stack);

    /// @brief 아이콘 생성
    /// @param filepath : 파일경로(png)
    /// @return 아이콘핸들
    static h_icon CreateIcon(chars filepath);

    /// @brief 액션 생성
    /// @param name : 액션이름
    /// @param tip : 툴팁
    /// @param view : 이벤트를 전달할 뷰핸들
    /// @param icon : 지정할 아이콘핸들
    /// @return 액션핸들
    static h_action CreateAction(chars name, chars tip, h_view view, h_icon icon = h_icon::null());

    /// @brief 사이즈정책 생성
    /// @param minwidth : 최소 가로길이(px)
    /// @param minheight : 최소 가로길이(px)
    /// @param maxwidth : 최대 가로길이(px)
    /// @param maxheight : 최대 가로길이(px)
    /// @return 사이즈정책핸들
    static h_policy CreatePolicy(sint32 minwidth, sint32 minheight, sint32 maxwidth = 0xFFFF, sint32 maxheight = 0xFFFF);

    /// @brief 뷰 생성
    /// @param name : 뷰이름
    /// @param width : 가로길이(px)
    /// @param height : 세로길이(px)
    /// @param policy : 사이즈정책핸들
    /// @param viewclass : 로드할 뷰클래스(BOSS_DECLARE_VIEW로 선언, nullptr일 경우 _default_view_)
    /// @param gl : GL모드
    /// @return 뷰핸들
    static h_view CreateView(chars name, sint32 width, sint32 height, h_policy policy, chars viewclass = nullptr, bool gl = false);

    /// @brief 해당 뷰에 변경할 뷰클래스를 지정
    /// @param view : 뷰핸들
    /// @param viewclass : 변경할 뷰클래스(BOSS_DECLARE_VIEW로 선언, nullptr일 경우 _default_view_)
    /// @return 뷰클래스객체
    static void* SetNextViewClass(h_view view, chars viewclass = nullptr);

    /// @brief 해당 뷰에 변경할 뷰오브젝트를 지정
    /// @param view : 뷰핸들
    /// @param viewmanager : 변경할 뷰매니저
    /// @return 변경 성공 여부
    static bool SetNextViewManager(h_view view, View* viewmanager);

    /// @brief 도킹바 생성 및 추가
    /// @param view : 뷰핸들
    /// @param direction : 도킹할 방향
    /// @param directionbase : 도킹이 가능한 모든 방향
    /// @return 도킹바핸들
    static h_dock CreateDock(h_view view, UIDirection direction, UIDirection directionbase = UID_Wherever);

    /// @brief 윈도우에 액션 추가
    /// @param group : 그룹이름
    /// @param action : 액션핸들
    /// @param role : 추가할 곳
    static void AddAction(chars group, h_action action, UIRole role = UIR_Both);

    /// @brief 윈도우에 구분선 추가
    /// @param group : 그룹이름
    /// @param role : 추가할 곳
    static void AddSeparator(chars group, UIRole role = UIR_Both);

    /// @brief 윈도우에 도킹바용 토글 추가
    /// @param group : 그룹이름
    /// @param dock : 도킹바핸들
    /// @param role : 추가할 곳
    static void AddToggle(chars group, h_dock dock, UIRole role = UIR_Both);

    /// @brief 차일드식 윈도우 생성 및 추가
    /// @param view : 뷰핸들
    /// @param icon : 지정할 아이콘핸들
    /// @return 윈도우핸들
    static h_window OpenChildWindow(h_view view, h_icon icon = h_icon::null());

    /// @brief 팝업식 윈도우 생성 및 추가
    /// @param view : 뷰핸들
    /// @param icon : 지정할 아이콘핸들
    /// @return 윈도우핸들
    static h_window OpenPopupWindow(h_view view, h_icon icon = h_icon::null());

    /// @brief 트레이식 윈도우 생성 및 추가
    /// @param view : 뷰핸들
    /// @param icon : 지정할 아이콘핸들
    /// @return 윈도우핸들
    static h_window OpenTrayWindow(h_view view, h_icon icon);

    /// @brief 윈도우 제거
    /// @param window : 윈도우핸들
    static void CloseWindow(h_window window);

    /// @brief 뷰에 알림사항 전달
    /// @param view : 뷰핸들
    /// @param topic : 주제
    /// @param in : 전달할 공유객체
    /// @param needout : 전달받을 공유객체 필요여부
    /// @return 전달받을 공유객체
    static id_cloned_share SendNotify(h_view view, chars topic, id_share in, bool needout = false);

    /// @brief 뷰에 알림사항 전달(다이렉트콜)
    /// @param view : 뷰핸들
    /// @param topic : 주제
    /// @param in : 전달할 공유객체
    static void SendDirectNotify(h_view view, chars topic, id_share in);

    /// @brief 다수의 뷰에 알림사항 방송
    /// @param topic : 주제
    /// @param in : 전달할 공유객체
    /// @param type : 알림타입
    /// @param viewclass : 전달받을 뷰클래스(BOSS_DECLARE_VIEW로 선언, nullptr일 경우 전체 뷰클래스)
    /// @param directly : 다이렉트콜 여부
    static void BroadcastNotify(chars topic, id_share in, NotifyType type = NT_Normal,
        chars viewclass = nullptr, bool directly = false);

    /// @brief 키이벤트를 강제로 발생
    /// @param view : 뷰핸들
    /// @param code : 키이벤트 코드값
    /// @param text : 키이벤트 텍스트
    /// @param pressed : 눌려진 상태여부
    static void SendKeyEvent(h_view view, sint32 code, chars text, bool pressed);

    /// @brief 특정 콜백함수를 모든 뷰에 통과시킴
    /// @param cb : 콜백함수
    /// @param data : 콜백함수에 전달할 데이터
    static void PassAllViews(PassCB cb, payload data);

    /// @brief 모든 뷰의 화면을 갱신
    static void UpdateAllViews();

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 팝업개체지원
    class Popup
    {
    public:
        /// @brief 텍스트 다이얄로그
        /// @param text : 입력(초기값 필요) 및 결과
        /// @param title : 창제목
        /// @param topic : 입력주제
        /// @param ispassword : 패스워드여부
        /// @return 유효성(확인버튼이 아닌 종료는 무효)
        static bool TextDialog(String& text, chars title, chars topic, bool ispassword = false);

        /// @brief 컬러 다이얄로그
        /// @param r : 적색-입력(초기값 필요) 및 결과
        /// @param g : 녹색-입력(초기값 필요) 및 결과
        /// @param b : 청색-입력(초기값 필요) 및 결과
        /// @param a : 알파-입력(초기값 필요) 및 결과
        /// @param title : 창제목
        /// @return 유효성(확인버튼이 아닌 종료는 무효)
        static bool ColorDialog(uint08& r, uint08& g, uint08& b, uint08& a, chars title);

        /// @brief 파일(디렉토리) 다이얄로그
        /// @param type : 종류(파일오픈, 파일저장, 디렉토리)
        /// @param path : 입력(초기값 필요) 및 결과
        /// @param shortpath : 아이템명
        /// @param title : 창제목
        /// @param filters : 파일필터들
        /// @param filterresult : 필터선택결과
        /// @return 유효성(확인버튼이 아닌 종료는 무효)
        static bool FileDialog(DialogShellType type, String& path, String* shortpath, chars title,
            wchars filters = L"All File(*.*)\0*.*\0Text File\0*.txt;*.doc\0", sint32* filterresult = nullptr);

        /// @brief 파일컨텐츠 다이얄로그
        /// @param filters : 파일필터들
        static void FileContentDialog(wchars filters = L"All File(*.*)\0*.*\0C++ File\0*.c;*.cpp;*.cxx;*.h;*.hpp;*.hxx\0");

        /// @brief 메시지 다이얄로그
        /// @param title : 창제목
        /// @param text : 내용
        /// @param type : 버튼타입
        /// @return 버튼결과(0-긍정, 1-부정, 2-무시)
        static sint32 MessageDialog(chars title, chars text, DialogButtonType type = DBT_Ok);

        /// @brief 로컬 HTML 문서를 열도록 요청합니다.
        /// @param path : 열려는 HTML 파일의 절대 경로
        /// @return 열기 요청을 전달하면 true, 지원하지 않거나 요청에 실패하면 false
        static bool OpenLocalDocument(chars path);

        /// @brief 응용프로그램 다이얄로그 열기
        /// @param exepath : 실행파일의 경로
        /// @param args : 전달할 스트링
        /// @param admin : 관리자권한
        /// @param hide : 윈도우창 숨김
        /// @param dirpath : 실행위치
        /// @param getpid : 프로세스ID를 받는 변수
        static void OpenProgramDialog(chars exepath, chars args = nullptr, bool admin = false, bool hide = false, chars dirpath = nullptr, ublock* getpid = nullptr);

        /// @brief 응용프로그램 다이얄로그 닫기
        /// @param pid : 프로세스ID
        static void CloseProgramDialog(ublock pid);

        /// @brief 특정 응용프로그램의 윈도우핸들 찾기
        /// @param titlename : 타이틀명
        /// @return 윈도우핸들(HWND값, 에러는 -1)
        static sint64 FindWindowHandle(chars titlename);

        /// @brief 특정 응용프로그램의 윈도우영역 설정
        /// @param hwnd : 윈도우핸들
        /// @param x : 가로위치(px)
        /// @param y : 세로위치(px)
        /// @param width : 가로길이(px)
        /// @param height : 세로길이(px)
        /// @param repaint : 화면갱신여부
        /// @return 정상실행여부
        static bool MoveWindow(sint64 hwnd, sint32 left, sint32 top, sint32 right, sint32 bottom, bool repaint);

        /// @brief 다수 응용프로그램들의 동시적 윈도우영역 설정
        /// @param windowparams : 윈도우핸들, Left(px), Top(px), Right(px), Bottom(px)의 배열
        /// @return 정상실행여부
        static bool MoveWindowGroup(sint64s windowparams);

        /// @brief 다수 응용프로그램들의 동시적 윈도우영역 설정(캡쳐식)
        /// @param windowparams : 윈도우핸들, Left(px), Top(px), Right(px), Bottom(px)의 배열
        /// @param release : 캡쳐릴리즈 여부
        /// @return 정상실행여부
        static bool MoveWindowGroupCaptured(sint64s windowparams, bool release);

        /// @brief 트래커에 쓰일 폰트지정
        /// @param family : 폰트패밀리명
        /// @param pointsize : 사이즈값
        static void SetTrackerFont(chars family, sint32 pointsize);

        /// @brief 텍스트편집 트래커 열기
        /// @param text : 입력(초기값 필요) 및 결과
        /// @param type : 입력조건
        /// @param l : 좌측위치(px)
        /// @param t : 상단위치(px)
        /// @param r : 우측길이(px)
        /// @param b : 하단길이(px)
        /// @param enter : 종료시 엔터가 눌러졌는지 여부
        /// @return 유효성(Esc로 종료되었다면 무효)
        static bool OpenEditTracker(String& text, UIEditType type, sint32 l, sint32 t, sint32 r, sint32 b, bool* enter = nullptr);

        /// @brief 텍스트선택 트래커 열기
        /// @param textes : 표시될 스트링들
        /// @param l : 좌측위치(px)
        /// @param t : 상단위치(px)
        /// @param r : 우측길이(px)
        /// @param b : 하단길이(px)
        /// @return 선택된 인덱스(Esc로 종료되었다면 -1)
        static sint32 OpenListTracker(Strings textes, sint32 l, sint32 t, sint32 r, sint32 b);

        /// @brief 모든 트래커 닫기
        static void CloseAllTracker();

        /// @brief 열린 트래커 존재여부
        /// @return 존재여부
        static bool HasOpenedTracker();

        /// @brief 툴팁 보여주기
        /// @param text : 표시될 스트링
        static void ShowToolTip(String text);

        /// @brief 툴팁 감추기
        static void HideToolTip();

        /// @brief 스플래시 보여주기
        /// @param filepath : 파일경로(png)
        static void ShowSplash(chars filepath);

        /// @brief 스플래시 감추기
        static void HideSplash();
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 유틸리티지원
    class Utility
    {
    public:
        /// @brief 난수 구하기
        /// @param forcereset : 무조건 랜덤초기화
        /// @return 난수
        static uint32 Random(bool forcereset = false);

        /// @brief 슬립처리
        /// @param ms : 밀리초
        /// @param process_input : 입력처리
        /// @param process_socket : 소켓처리
        /// @param block_event : 이벤트블록처리
        static void Sleep(sint32 ms, bool process_input, bool process_socket, bool block_event);

        /// @brief 프로그램의 최소화
        static void SetMinimize();

        /// @brief 프로그램의 전체화면화
        /// @param available_only : 시작표시줄등을 제외한 유효영역만으로 제한
        /// @param addheight : OpenGL문제등으로 임의조정할 값
        static void SetFullScreen(bool available_only = true, sint32 addheight = 0);

        /// @brief 프로그램의 전체화면화 여부
        static bool IsFullScreen();

        /// @brief 프로그램의 기본윈도우화
        static void SetNormalWindow();

        /// @brief 프로그램의 종료
        static void ExitProgram();

        /// @brief 프로그램의 경로
        /// @param dironly : 실행파일명을 제외한 폴더경로만 받을지의 여부
        /// @return 파일 또는 폴더경로
        static String GetProgramPath(bool dironly = false);

        /// @brief 프로그램에 들어온 인수를 확인
        /// @param i : 인수인덱스
        /// @param getcount : 수량정보
        /// @return i번째에 해당하는 인수스트링(없으면 "")
        static chars GetArgument(sint32 i, sint32* getcount = nullptr);

        /// @brief 실행 인수(-name value) 또는 웹 주소의 쿼리(?name=value)에서 값을 조회
        /// @param name : 조회할 인수 또는 쿼리의 이름(예: "app")
        /// @return 지정한 이름에 해당하는 값(예: "robo", 없으면 빈 문자열)
        static String GetLaunchParameter(chars name);

        /// @brief Android에서 전달된 최신 외부 실행 요청 한 건을 가져온다.
        /// @param appid : 대상 앱 ID. 비어 있으면 사이트의 앱 목록을 연다.
        /// @param siteurl : 앱 목록을 제공하는 사이트의 HTTPS 주소
        /// @return 요청을 가져오면 true. 요청이 없거나 지원하지 않는 플랫폼이면 두 출력값을 유지하고 false를 반환한다.
        static bool TakeAndroidLaunch(String& appid, String& siteurl);

        /// @brief 사이트 아이콘을 읽은 직후 창과 바로가기에서 공유할 아이콘을 준비한다.
        /// @param iconasset : 로드에 성공한 아이콘의 PNG 에셋 경로
        /// @details GUI 스레드에서 호출한다. 창을 변경하거나 바탕화면 바로가기를 만들지 않는다.
        static void PrepareShortcutIcon(chars iconasset);

        /// @brief Windows 바탕화면에 지정한 인수로 현재 프로그램을 실행하는 바로가기를 생성
        /// @param title : 바탕화면에 표시할 바로가기 이름(.lnk 확장자 제외, 예: "TCafe")
        /// @param key : 실행 인수의 이름(앞의 하이픈 제외, 예: "app")
        /// @param value : 실행 인수의 값(예: "tcafe"를 지정하면 -app tcafe로 실행)
        /// @param iconasset : 바로가기 아이콘으로 사용할 PNG 에셋의 경로(예: "image/icon/tcafe.png")
        /// @param extrakey : 함께 저장할 추가 실행 인수의 이름(생략 가능, 예: "url")
        /// @param extravalue : 추가 실행 인수의 값(예: "https://example.com/apps/")
        /// @return 바로가기 생성 또는 갱신 성공여부
        static bool CreateDesktopShortcut(chars title, chars key, chars value, chars iconasset, chars extrakey = nullptr, chars extravalue = nullptr);

        /// @brief 웹 문서의 제목과 바로가기용 아이콘을 설정
        /// @param title : 브라우저 탭에 표시할 제목(예: "TCafe")
        /// @param iconasset : 파비콘과 홈 화면 아이콘용 PNG 어셋 경로. nullptr은 유지, 빈 문자열은 초기 아이콘 복원
        static void SetWebAppIdentity(chars title, chars iconasset);

        /// @brief 현재 웹 페이지의 기준 URL을 조회
        /// @return 쿼리와 프래그먼트를 제외한 URL(예: "https://bonexgoo.github.io/zayapp/", 웹 페이지가 없으면 빈 문자열)
        static String GetThisWebPageUrl();

        /// @brief 쿼리를 포함할 수 있는 완성된 URL을 열기
        /// @param url : 열 URL(예: "https://bonexgoo.github.io/zayapp/?app=robo")
        /// @param target : 웹에서 열 위치("self": 현재 페이지, "tab": 새 탭, "window": 새 창, 네이티브에서는 OS 기본 처리기에 위임)
        /// @return 열기 요청의 성공여부(페이지 로딩 완료 여부와 별개)
        static bool OpenWebPageWithQuery(chars url, chars target = "self");

        /// @brief 웹에서 앱 실행 링크와 바로가기 등록 안내를 대화상자에 표시
        /// @param key : 현재 웹 주소에 설정할 쿼리 이름(예: "app")
        /// @param value : 지정한 쿼리에 넣을 값(예: "tcafe")
        /// @param title : 실행 링크에 표시할 앱 이름(예: "TCafe")
        /// @param help : 대화상자에 표시할 바로가기 등록 안내문
        /// @param openlabel : 앱 실행 링크에 표시할 문구
        /// @param closelabel : 닫기 버튼에 표시할 문구
        /// @param extrakey : 함께 설정할 추가 쿼리의 이름(생략 가능, 예: "url")
        /// @param extravalue : 추가 쿼리의 값(각 값은 URLSearchParams로 개별 인코딩)
        /// @return 안내 대화상자 표시 성공여부
        static bool ShowWebShortcutDialog(chars key, chars value, chars title, chars help, chars openlabel, chars closelabel, chars extrakey = nullptr, chars extravalue = nullptr);

        /// @brief Windows URL스키마에 등록된 실행경로를 확인
        /// @param schema : 콜론을 제외한 URL스키마 이름(예: "zayapp")
        /// @param comparepath : 비교할 경로(지정한 길이까지만 비교, 빈 문자열이면 실행명령의 존재만 확인)
        /// @return 등록된 실행경로가 일치하면 true
        static bool TestUrlSchema(chars schema, chars comparepath);

        /// @brief 현재 Windows 사용자의 URL스키마를 등록하거나 변경된 실행경로를 갱신
        /// @param schema : 콜론을 제외한 URL스키마 이름(예: "zayapp")
        /// @param exepath : 실행파일의 전체 경로(예: GetProgramPath(), nullptr 또는 빈 문자열이면 등록 여부만 확인)
        /// @param forcewrite : 동일한 등록 내용도 다시 기록할지 여부
        /// @return 등록 내용 확인 또는 갱신 성공여부
        static bool BindUrlSchema(chars schema, chars exepath, bool forcewrite = false);

        /// @brief 프로그램을 OS에 확장자연결로 등록
        /// @param extname : 확장자(예: .bmp, .doc, .zip)
        /// @param programid : 프로그램의 ID(예: Paint.Picture)
        /// @param exepath : 레지스트리에 기록할 실행파일의 경로
        /// @return 성공여부
        static bool BindExtProgram(chars extname, chars programid, chars exepath);

        /// @brief BindUrlSchema로 등록한 명령행에서 URL스키마의 인수를 조회
        /// @param schema : 콜론을 제외한 URL스키마 이름(예: "zayapp")
        /// @return "schema:" 또는 "schema://" 뒤의 원본 문자열(디코딩하지 않으며 일치하지 않으면 빈 문자열)
        static chars GetArgumentForUrlSchema(chars schema);

        /// @brief 웹에서 요청한 프로그램의 실행을 해당 문서에 비동기로 통지(Windows Qt6 UI Automation)
        /// @param pageurl : 호출자가 허용한 원본 웹 주소 전체(쿼리 및 프래그먼트 포함)
        /// @param elementid : 실행 확인 전용 입력란의 ID(영문 소문자 접두어_ack_32자리 소문자 16진수)
        /// @param value : 해당 요청에만 유효한 확인값(별도 32자리 소문자 16진수)
        static void SendWebLaunchAck(chars pageurl, chars elementid, chars value);

        /// @brief 위치에 따른 스크린ID 얻기
        /// @param pos : 윈도우좌표계 위치(px)
        /// @return 스크린ID(위치가 어떤 스크린에도 속해있지 않다면 -1)
        static sint32 GetScreenID(const point64& pos);

        /// @brief 스크린수량 얻기
        /// @return 스크린수량
        static sint32 GetScreenCount();

        /// @brief 스크린영역 얻기
        /// @param rect : 스크린영역(px)
        /// @param screenid : 스크린ID(-1일 경우 모든 스크린)
        /// @param available_only : 시작표시줄등을 제외한 유효영역만으로 제한
        static void GetScreenRect(rect128& rect, sint32 screenid = -1, bool available_only = true);

        /// @brief 물리적인 모니터 연결여부
        /// @return 연결여부
        static bool IsScreenConnected();

        /// @brief 스크린샷 이미지 얻기
        /// @param rect : 스크린영역(px)
        /// @return 스크린샷 이미지(nullptr은 실패)
        static id_image_read GetScreenshotImage(const rect128& rect);

        /// @brief 윈도우에 그려진 이미지 얻기
        /// @param rect : 스크린영역(px)
        /// @param blur : 블러수준(필요없으면 0.0f)
        /// @param use_repaint : 재출력방식 사용여부
        /// @return 만든 이미지(nullptr은 실패)
        static id_image_read GetWindowImage(const rect128& rect, float blur = 0.0f, bool use_repaint = true);

        /// @brief 이미지로부터 비트맵 얻기
        /// @param image : 이미지
        /// @param ori : 90도기준 회전상태와 상하반전여부(디폴트는 상하반전)
        /// @return 비트맵(nullptr은 실패)
        static id_bitmap ImageToBitmap(id_image_read image, orientationtype ori = orientationtype_fliped0);

        /// @brief 클립보드에 스트링 보내기
        /// @param text : 보낼 스트링
        static void SendToTextClipboard(chars text);

        /// @brief 클립보드에서 스트링 받기
        /// @return 받은 스트링
        static String RecvFromTextClipboard();

        /// @brief URL로 네트워크요청 보내기
        /// @param url : REST-API식 url요청("https://a.b.com/ask?aa=0&bb=1")
        /// @param cb : 응답이 도착할 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        /// @param postdata : POST 본문(nullptr이면 GET, 빈 문자열이면 빈 POST)
        /// @param rawheader : 추가 헤더정보("name:value", 여러 개는 줄바꿈으로 구분)
        /// @param httpstatus : 응답 HTTP 상태코드(없으면 0), 콜백 완료까지 유효한 주소
        /// @param responsesize : 응답의 실제 바이트 수(종료문자 제외, 실패 시 0), 콜백 완료까지 유효한 주소
        /// @param ignoreSslErrors : true면 이 HTTPS 요청에 한해 인증서 검증 오류를 무시한다(기본 false, 시험용).
        /// @note responsesize를 지정하면 바이너리 응답도 받을 수 있다. 기존 GET 호출은 유지한다.
        /// @note POST 또는 바이너리 요청 실패 시 text는 nullptr이다. 콜백 내에서만 응답 주소가 유효하다.
        /// @note POST는 10초 제한, 리디렉션 및 자동 쿠키 전송/저장 없음
        static void SendRequest(chars url, RequestEventCB cb, payload data = nullptr,
            chars postdata = nullptr, chars rawheader = nullptr, sint32* httpstatus = nullptr, sint32* responsesize = nullptr,
            bool ignoreSslErrors = false);

        /// @brief URL로 인증식 네트워크요청 보내기
        /// @param url : REST-API식 url요청("https://a.b.com/ask?aa=0&bb=1")
        /// @param apikey : 권한이 부여된 키
        /// @param cb : 응답이 도착할 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        static void SendAuthRequest(chars url, chars apikey, RequestEventCB cb, payload data = nullptr);

        /// @brief URL로 이미지를 포함하여 네트워크요청 보내기
        /// @param url : REST-API식 url요청("https://a.b.com/ask?aa=0&bb=1")
        /// @param image : 보낼 이미지
        /// @param cb : 응답이 도착할 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        /// @param rawheader : 추가 헤더정보("apikey:helloworld")
        static void SendImageRequest(chars url, id_image_read image, RequestEventCB cb, payload data = nullptr, chars rawheader = nullptr);

        /// @brief URL로 CSV를 포함하여 네트워크요청 보내기
        /// @param url : REST-API식 url요청("https://a.b.com/ask?aa=0&bb=1")
        /// @param csv : 콤마와 줄바꿈으로 구성된 테이블데이터
        /// @param cb : 응답이 도착할 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        static void SendCsvRequest(chars url, chars csv, RequestEventCB cb, payload data = nullptr);

        /// @brief 시스템폰트 생성
        /// @param data : TTF폰트 데이터
        /// @param size : 데이터의 길이(byte)
        /// @return 폰트패밀리들
        static Strings CreateSystemFont(bytes data, const sint32 size);

        /// @brief 시스템폰트 스타일열거
        /// @param fontfamily : 폰트패밀리
        /// @return 스타일들
        static Strings EnumSystemFontStyles(chars fontfamily);

        /// @brief 모든 시스템폰트 제거
        static void RemoveSystemFontAll();

        /// @brief 커서모양 바꾸기
        /// @param role : 커서모양
        static void SetCursor(CursorRole role);

        /// @brief 커서위치 얻기
        /// @param pos : 윈도우좌표계 커서위치(px)
        static void GetCursorPos(point64& pos);

        /// @brief 커서위치 지정
        /// @param pos : 윈도우좌표계 커서위치(px)
        static void SetCursorPos(point64 pos);

        /// @brief 윈도우내 커서위치 얻기
        /// @param pos : 클라이언트좌표계 커서위치(px)
        /// @return 윈도우의 안쪽인지의 여부
        static bool GetCursorPosInWindow(point64& pos);

        /// @brief OS의 논리적 DPI값 얻기
        /// @return DPI값(96(100%), 120(125%), 144(150%)...)
        static sint32 GetLogicalDpi();

        /// @brief OS의 물리적 DPI값 얻기
        /// @return DPI값(92, 109, 163...)
        static sint32 GetPhysicalDpi();

        /// @brief OS의 GUI배율값의 역수값 얻기
        /// @return GUI배율값(1.0, 1.1, 1.2...)
        static float GetReversedGuiRatio();

        /// @brief OS명칭 얻기
        /// @return OS명칭
        static chars GetOSName();

        /// @brief OS배율 얻기
        /// @return OS배율
        static sint32 GetOSScale();

        /// @brief Windows에서 현재 프로세스 토큰의 관리자 권한 상승 여부를 확인합니다.
        /// @return 관리자 권한으로 실행 중이면 1, 일반 권한이면 0, 조회 실패 또는 미지원 환경이면 -1
        static sint32 GetProgramElevation();

        /// @brief Windows 사용자 계정 컨트롤(UAC)을 통해 현재 실행 파일을 관리자 권한으로 다시 시작합니다.
        /// @param host : 권한 요청을 소유할 현재 프로세스의 창 핸들. 지정하지 않으면 0
        /// @param args : 실행 파일명을 뺀 UTF-8 인자 문자열. nullptr이면 원래 실행 인자를 그대로 사용합니다.
        /// @return 새 프로세스 실행 시 1, 사용자 취소 시 0, 실행 실패 또는 이미 권한이 상승한 경우와 미지원 환경에서는 -1
        /// @note 현재 작업 폴더를 유지하며 기존 프로세스는 호출자가 성공 여부를 확인한 뒤 종료합니다.
        static sint32 RelaunchProgramAsAdmin(sint64 host, chars args = nullptr);

        /// @brief Windows에서 같은 실행 파일의 이전 프로세스가 종료될 때까지 최대 30초 기다립니다.
        /// @param pid : 재실행 전 프로세스의 ID
        /// @return 종료가 확인되었거나 PID가 재사용되었으면 true, 시간 초과, 자기 자신, 조회 실패 또는 미지원 시 false
        /// @note 이전 프로세스의 설정 저장이 끝난 뒤 새 설정을 읽도록 초기화 단계에서 호출합니다.
        static bool WaitForPreviousProgram(sint64 pid);

        /// @brief 현재 실행중인 프로그램들의 정보
        /// @param programs : 프로그램들의 정보를 받을 변수. Windows에서는 같은 프로세스의 직접 소유 창이
        ///     화면에 표시되고 최소화되지 않은 경우에만 해당 창의 핸들을 ownerhandle 필드로 제공합니다.
        ///     owned 필드는 소유 창이 있으면 1, 없으면 0입니다. 소유 창의 표시 상태나 소속 프로세스와 무관합니다.
        /// @param visible_only : 보여지는 프로그램만으로 제한
        /// @return 프로그램들의 수량
        static sint32 EnumPrograms(Context& programs, bool visible_only);

        /// @brief Windows에서 기존 사각형과 클릭 고리를 호스트에 맞춰 정렬합니다. 호스트 순서와 포커스는 바꾸지 않습니다.
        /// @param host : 현재 UI 스레드가 소유한 호스트 창 핸들
        /// @return 표시할 레이어가 없거나 정렬 성공 시 true, 정렬 실패 또는 미지원 시 false
        static bool SyncWindowOutlines(sint64 host);

        /// @brief Windows에서 대상 본창 또는 소유 팝업이 앞에 있을 때 호스트의 전경 활성화를 요청합니다.
        /// @param host : 현재 UI 스레드가 소유한 호스트 창 핸들
        /// @param targetPid : 선택한 대상의 프로세스 ID
        /// @param raise : PrepareProgramWindow에서 대상이 호스트 앞에 있는 것으로 확인한 경우에만 true
        /// @param attempted : SetForegroundWindow를 호출했으면 true입니다. 다른 앱을 사용하거나 마우스 입력 중이면 요청을 보류합니다.
        /// @param target : 선택한 본창 핸들. 지정 시 해당 본창과 그 소유 팝업만 전경 대상으로 허용합니다.
        /// @return SetForegroundWindow가 성공을 반환하면 true. 실제 순서는 PrepareProgramWindow로 재확인한 뒤 필요하면 다시 요청합니다.
        static bool UpdateProgramFrameOrder(sint64 host, sint64 targetPid, bool raise, bool& attempted, sint64 target = 0);

        /// @brief Windows에서 대상 창의 최소화 상태와 표시 순서를 확인하고 필요하면 비동기 복원을 요청합니다.
        /// @param hwnd : EnumPrograms에서 선택한 대상 창 핸들(windowhandle)
        /// @param pid : 선택한 창의 프로세스 ID(processid)
        /// @param identity : 선택한 프로세스의 실행 파일 경로(filepath)
        /// @param host : 표시 순서를 비교할 현재 프로세스의 최상위 창 핸들. 0이면 순서 확인 생략
        /// @param restore : true이면 최소화된 기준 창에 한 번 복원을 요청합니다. 복원 완료는 false로 다시 조회합니다.
        /// @param minimized : 호출 시점에 기준 창이 최소화되어 있었는지 받을 포인터. 복원을 요청해도 true이며 nullptr로 생략 가능
        /// @param above : 기준 창이나 같은 프로세스의 활성 팝업이 host보다 앞이면 true를 받습니다. 최소화 중에는 false이며 nullptr로 생략 가능
        /// @param window : 같은 대상으로 OpenProgramWindow에서 받은 핸들. 0이면 hwnd 자체를 기준으로 확인합니다.
        /// @return 대상 확인과 요청이 성공하면 true, 대상이 바뀌었거나 요청 실패 또는 미지원 환경에서는 false
        static bool PrepareProgramWindow(sint64 hwnd, sint64 pid, chars identity, sint64 host, bool restore, bool* minimized, bool* above, ublock window = 0);

        /// @brief Windows 외부 본창의 왼쪽 위와 표시 순서를 유지하고 클라이언트 크기 변경을 요청합니다.
        /// @param hwnd : EnumPrograms에서 선택한 본창 핸들(windowhandle)
        /// @param pid : 선택한 창의 프로세스 ID(processid)
        /// @param identity : 선택한 프로세스의 실행 파일 경로(filepath)
        /// @param width : 원하는 클라이언트 너비(물리 픽셀)
        /// @param height : 원하는 클라이언트 높이(물리 픽셀)
        /// @return 현재 크기가 일치하거나 요청이 접수되면 true입니다. 최소화, 최대화, 활성 팝업, 미지원 환경 등에서는 false입니다.
        /// @note 대상 앱의 크기 제한이나 비동기 처리로 실제 크기가 달라질 수 있습니다. 새 접근 핸들로 GetProgramBounds를 다시 확인합니다.
        static bool ResizeProgramWindow(sint64 hwnd, sint64 pid, chars identity, sint32 width, sint32 height);

        /// @brief 외부 창에 접근할 핸들을 얻습니다. 핸들의 사용과 해제는 호출한 스레드에서 수행합니다.
        /// @param hwnd : EnumPrograms가 반환한 창 핸들(windowhandle)
        /// @param pid : 대상 창의 프로세스 ID(processid). Android에서는 사용하지 않음
        /// @param identity : 같은 목록 항목의 실행 파일 경로(filepath). Android에서는 대상 패키지명
        /// @param overlay : Windows에서 대상 위에 표시하는 현재 프로세스의 투명 창 핸들. 사용하지 않으면 0이며 Android에서는 무시합니다.
        /// @param followOwner : Windows에서 같은 프로세스의 소유 창을 기준으로 활성 팝업까지 추적할지 여부. 기본값은 지정한 창만 사용
        /// @param virtualMouse : Windows에서 실제 포인터를 옮기지 않고 대상 창에만 메시지를 보냅니다. 실패해도 실제 입력으로 바뀌지 않습니다.
        /// @return CloseProgramWindow로 해제할 핸들. 대상 확인에 실패하면 0
        static ublock OpenProgramWindow(sint64 hwnd, sint64 pid, chars identity, sint64 overlay = 0, bool followOwner = false, bool virtualMouse = false);

        /// @brief 외부 창의 접근 핸들을 해제합니다. 대상 프로그램은 계속 실행됩니다.
        /// @param window : OpenProgramWindow에서 반환한 핸들
        static void CloseProgramWindow(ublock window);

        /// @brief 대상 창을 다시 확인하고 화면에서 클라이언트 영역이 차지하는 위치를 구합니다.
        /// @param window : OpenProgramWindow에서 반환한 핸들
        /// @param rect : 성공 시 화면 좌표로 받는 영역(물리 픽셀 단위, 오른쪽과 아래쪽 경계 제외)
        /// @param overlay : 투명 창의 클라이언트 영역을 받을 포인터(화면 물리 픽셀 좌표). 해당 창이 없으면 빈 영역이며 nullptr로 생략 가능
        /// @param popup : 소유 창 추적 시 활성 팝업의 클라이언트 화면 좌표(물리 픽셀)를 받습니다. 팝업이 없으면 빈 영역, nullptr로 생략 가능
        /// @param closed : Windows에서 기준 창이 소멸했거나 핸들이 재사용되었거나 프로세스가 종료된 경우 true를 받습니다.
        ///     팝업만 닫힌 경우, 확인할 수 없는 경우 및 미지원 환경에서는 false이며 nullptr로 생략 가능
        /// @param popupDepth : Windows에서 기준 창부터 활성 팝업까지의 소유 관계 깊이를 받습니다. 직속 팝업은 1, 그 안의 팝업은 2 이상입니다.
        ///     기준 창, 조회 실패 또는 미지원 환경에서는 0이며 nullptr로 생략 가능
        /// @param minimized : Windows에서 원래 프로세스와 스레드의 기준 창이 최소화된 상태이면 true를 받습니다.
        ///     팝업이나 덮개 창만 최소화된 경우, 상태를 확인할 수 없는 경우 및 미지원 환경에서는 false이며 nullptr로 생략 가능
        /// @param maximized : Windows에서 핸들을 연 뒤 같은 기준 창이 새로 최대화되거나 전체 화면 또는 덮개보다 크게 확대되면 true입니다.
        ///     크기 변경으로 함수가 false를 반환할 때도 확인할 수 있습니다. 팝업, 단순 이동, 미지원 환경은 false이며 nullptr로 생략 가능합니다.
        /// @note 추적 중에는 매 캡처 전에 호출합니다. rect는 본창이고 이후 캡처와 입력 좌표는 현재 활성 창을 기준으로 합니다.
        ///     Windows에서 소유 창 추적 중에는 본창과 덮개 창의 크기가 그대로이면 이동한 좌표를 갱신합니다.
        ///     이때 이전 캡처의 입력 권한이 해제되므로 화면을 다시 캡처한 후 입력해야 합니다.
        /// @return 영역을 얻으면 true, 창이 최소화되거나 허용 범위를 벗어났거나 유효하지 않으면 false
        static bool GetProgramBounds(ublock window, rect128& rect, rect128* overlay = nullptr, rect128* popup = nullptr, bool* closed = nullptr, sint32* popupDepth = nullptr, bool* minimized = nullptr, bool* maximized = nullptr);

        /// @brief 입력을 받지 않는 사각형과 타원 외곽선을 독립된 레이어에 표시하거나 지웁니다. 창을 소유한 스레드에서 호출합니다.
        /// @param hwnd : 현재 프로세스의 최상위 창 핸들. 창이 이동하거나 크기가 바뀌면 다시 호출합니다.
        /// @param rects : 클라이언트 왼쪽 위 기준의 물리 픽셀 영역 배열(오른쪽과 아래쪽 경계 제외). 지울 때는 nullptr 가능
        /// @param colors : 각 외곽선의 색상 배열(0xAARRGGBB, 알파 곱셈 전). 지울 때는 nullptr 가능
        /// @param count : 두 배열의 원소 수. 0이면 ellipse로 선택한 레이어만 지웁니다.
        /// @param thickness : 각 영역 안쪽으로 그릴 선의 두께(물리 픽셀, 1 이상). 지울 때는 무시합니다.
        /// @param ellipse : true이면 각 영역에 내접한 타원, false이면 사각형 레이어를 선택합니다.
        /// @note Windows에서는 두 레이어가 호스트 바로 위에 표시됩니다. 창 순서만 바뀐 경우 SyncWindowOutlines로 정렬합니다. 효과가 끝나면 ellipse를 true로 두고 count를 0으로 지정해 지웁니다.
        /// @param captureExcluded : Windows에서 선택한 레이어의 캡처 제외가 확인되면 true를 받습니다. 지우거나 미지원 환경에서는 false이며 nullptr로 생략 가능
        /// @return 표시 또는 지우기에 성공하면 true, 잘못된 인자나 미지원 환경에서는 false
        static bool SetWindowOutlines(sint64 hwnd, const rect128* rects, const uint32* colors, sint32 count, sint32 thickness, bool ellipse = false, bool* captureExcluded = nullptr);

        /// @brief 이 핸들의 최근 캡처 경로와 입력 대상을 읽습니다. 입력 권한이나 창 선택을 바꾸지 않습니다.
        /// @param window : 같은 작업 스레드에서 OpenProgramWindow로 연 핸들
        /// @param hwnd : Windows에서 캡처를 시도한 본창 또는 소유 팝업 HWND. 없으면 0
        /// @param lastInput : 최근 캡처 후 마우스를 누른 지점의 대상 HWND. 전달 전에는 0, 생략 가능
        /// @return window(창 DC), window-print(대상 자체 렌더링), desktop(화면), layered(합성), layered-popup(팝업 합성), android, none 또는 unavailable
        static chars GetProgramCaptureInfo(ublock window, sint64& hwnd, sint64* lastInput = nullptr);

        /// @brief 대상 창의 클라이언트 영역을 캡처합니다. K1QC에서는 전체 영역을 사용합니다.
        /// @note Android는 접근성 서비스에서 읽은 컨트롤의 위치와 상태를 RGB 이미지로 표현합니다.
        /// @param window : OpenProgramWindow에서 반환한 핸들
        /// @param rgb : 캡처 결과를 받을 RGB 바이트 배열(왼쪽 위부터 행 단위, 픽셀당 3바이트, 행 패딩 없음)
        /// @param width : 캡처한 이미지의 너비를 받을 변수(픽셀)
        /// @param height : 캡처한 이미지의 높이를 받을 변수(픽셀)
        /// @param mask : 기존 호출부 호환용 비율(0~50%). K1QC는 항상 0을 전달합니다.
        /// @param reason : 실패 원인을 받을 선택 인자. 성공하면 nullptr, 실패하면 해제할 필요 없는 코드 문자열
        /// @note switch(팝업 또는 창 순서 전환 중), invalid(인자), target(창 변경), protected(보호), hidden(숨김), overlay:N/9(투명 창이 입력을 받은 표본 수), covered(다른 창 가림),
        ///       visibility(가시성 확인 실패), stopped(중지), copy(픽셀 복사 실패), virtual-copy(가상 입력 대상의 직접 캡처 실패), uniform(단색), unavailable(사용 불가)
        /// @note Windows에서 uniform으로 실패한 경우에만 검증과 가림을 마친 단색 RGB가 남을 수 있습니다. 진단용이며 입력에 사용할 수 없습니다.
        /// @return 캡처에 성공하면 true, 실패하면 false
        static bool CaptureProgramWindow(ublock window, uint08s& rgb, sint32& width, sint32& height, sint32 mask, chars* reason = nullptr);

        /// @brief 가상 포인터를 현재 프로세스의 투명한 최상단 레이어로 표시합니다. 창 소유 스레드에서 호출합니다.
        /// @param host : 포인터를 소유할 현재 앱의 창 핸들
        /// @param x : 포인터 끝의 절대 화면 X좌표(물리 픽셀)
        /// @param y : 포인터 끝의 절대 화면 Y좌표(물리 픽셀)
        /// @param height : 20~96 물리 픽셀. 0이면 레이어 해제
        /// @param pressed : 누르는 동안 강조 표시할지 여부
        /// @param captureExcluded : 운영체제의 캡처 제외 설정을 확인한 경우 true
        /// @return 표시 또는 해제에 성공하면 true
        static bool SetVirtualPointer(sint64 host, sint32 x, sint32 y, sint32 height, bool pressed, bool* captureExcluded = nullptr);

        /// @brief 검증한 대상에 Windows 실제 또는 가상 마우스 입력, Android 접근성 입력을 전달합니다.
        /// @param window : OpenProgramWindow로 연 접근 핸들. 한 번의 입력에 최근 캡처 하나를 사용합니다.
        /// @param kind : 0은 왼쪽 클릭 또는 탭, 1은 드래그 또는 스와이프
        /// @param x : 클라이언트 캡처의 왼쪽 위를 기준으로 한 시작 X좌표(물리 픽셀)
        /// @param y : 클라이언트 캡처의 왼쪽 위를 기준으로 한 시작 Y좌표(물리 픽셀)
        /// @param x2 : 드래그 종료 X좌표(물리 픽셀, 클릭 시 무시)
        /// @param y2 : 드래그 종료 Y좌표(물리 픽셀, 클릭 시 무시)
        /// @param stop : 중단 여부를 반환하는 콜백. Windows에서 이동과 누름 도중에도 호출합니다. nullptr로 생략 가능
        /// @param data : stop 호출 시 전달하는 사용자 데이터. nullptr로 생략 가능
        /// @param beforeDown : Windows에서 캡처 확인 후 누르기를 시도하기 전에 중단되면 true를 받습니다. 전송을 시도했거나 미지원 환경이면 false이며 nullptr로 생략 가능
        /// @param pointer : 가상 입력 시 data, 절대 화면 X와 Y, 누름 상태를 전달할 표시 콜백
        /// @note Windows에서 왼쪽 버튼을 누른 직후 기준 창이 닫히거나 최소화되어도 버튼 해제까지 전송하면 클릭 성공으로 처리합니다.
        /// @return 입력을 전송하면 true, 대상 변경, 중단 또는 전송 실패 시 false
        static bool SendProgramGesture(ublock window, sint32 kind, sint32 x, sint32 y, sint32 x2, sint32 y2, bool (*stop)(payload) = nullptr, payload data = nullptr, bool* beforeDown = nullptr, void (*pointer)(payload, sint32, sint32, bool) = nullptr);

        /// @brief Windows 가상마우스에서 한 입력칸을 위해 잠시 대상을 활성화하고, 클릭과 문자 처리가 끝나면 호출 앱의 덮개 창으로 복귀합니다.
        /// @param window 덮개 창과 가상마우스를 지정한 OpenProgramWindow 핸들. 최근 검증된 캡처 한 장을 소비합니다.
        /// @param x 마지막 캡처의 입력칸 X좌표(클라이언트 물리 픽셀)
        /// @param y 마지막 캡처의 입력칸 Y좌표(클라이언트 물리 픽셀)
        /// @param text 제어 문자가 없는 한 줄의 UTF-8 문자열(1~128바이트)
        /// @param stop 입력 중단 여부를 확인하는 콜백
        /// @param data 중단 및 포인터 콜백용 데이터
        /// @param pointer 가상 포인터의 절대 물리 픽셀 좌표와 누름 상태를 전달할 콜백
        /// @note 작업 스레드에서만 호출합니다. 다른 앱이 전경을 차지하면 중단합니다. 실제 포인터와 클립보드를 사용하지 않으며 Enter를 보내지 않습니다.
        /// @return 문자 메시지와 복귀가 모두 확인되면 true. 실패 시 일부 문자가 이미 전달됐을 수 있으므로 재전송하지 않습니다.
        static bool SendProgramFocusedText(ublock window, sint32 x, sint32 y, chars text, bool (*stop)(payload) = nullptr, payload data = nullptr, void (*pointer)(payload, sint32, sint32, bool) = nullptr);

        /// @brief Windows에서 검증된 클릭 직후 같은 대상에 한 줄의 텍스트를 한 번 입력합니다.
        /// @param window 직전에 SendProgramGesture로 클릭한 대상의 접근 핸들
        /// @param text 제어 문자를 포함하지 않는 UTF-8 문자열 (1~128바이트)
        /// @param stop 중단을 요청하면 true를 반환하는 콜백
        /// @param data stop 호출 시 전달할 사용자 데이터
        /// @note 가상마우스 핸들은 검증한 대상에만 WM_CHAR를 전송합니다. 실제 키보드 입력으로 전환하지 않습니다.
        /// @note 클립보드를 사용하지 않으며 Enter를 보내지 않습니다. 실패해도 일부 입력됐을 수 있어 재시도하지 마세요.
        /// @return 전체 키 이벤트를 전송하면 true, 대상이나 포커스 변경, 중단, 미지원 또는 전송 실패 시 false
        static bool SendProgramText(ublock window, chars text, bool (*stop)(payload) = nullptr, payload data = nullptr);

        /// @brief 전용 작업 스레드에서 Esc 단축키를 등록하거나 해제합니다. Windows 전용입니다.
        /// @param enable : true로 등록한 후 같은 작업 스레드에서 false로 해제합니다.
        /// @return 등록 또는 해제에 성공하면 true, 단축키 충돌이나 미지원 환경이면 false
        static bool SetProgramBreakMonitor(bool enable);

        /// @brief Windows의 Esc, Pause, Break 키 상태 또는 Android 세션의 중단 여부를 확인합니다.
        /// @return 중단해야 하면 true. Esc 감시 등록 중에는 중단 상태를 해제할 때까지 유지합니다.
        static bool IsProgramBreak();

        /// @brief 최근 캡처 영역에 있는 컨트롤의 이름, 경계와 입력 가능 여부를 조회합니다.
        /// @param window : OpenProgramWindow에서 반환한 핸들
        /// @return 캡처 이미지 기준 좌표를 포함하는 JSON 배열 문자열. 미지원 시 빈 배열, 조회 실패 시 빈 문자열
        static String GetProgramControls(ublock window);

        /// @brief 디바이스ID 얻기
        /// @return 디바이스ID
        static chars GetDeviceID();

        /// @brief 프로세스ID 얻기
        /// @return 프로세스ID
        static sint64 GetProcessID();

        /// @brief 지역별 언어명칭(ko, en-GB등) 얻기
        /// @return 언어명칭
        static chars GetLocaleBCP47();

        /// @brief 콜백함수(ThreadCB)를 스레드방식으로 실행
        /// @param cb : 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        /// @param priority : 우선순위
        static void Threading(ThreadCB cb, payload data, prioritytype priority);

        /// @brief 콜백함수(ThreadExCB)를 스레드방식으로 실행
        /// @param cb : 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        /// @param priority : 우선순위
        /// @return 스레드핸들
        static void* ThreadingEx(ThreadExCB cb, payload data, prioritytype priority);

        /// @brief 소속된 스레드ID 구하기
        /// @return 스레드ID
        static uint64 CurrentThreadID();

        /// @brief 최적의 스레드수 구하기
        /// @return 스레드수량
        static uint32 IdealThreadCount();

        /// @brief 현재시간 구하기
        /// @return 현재시간(ms)
        static uint64 CurrentTimeMsec();

        /// @brief OS의 가용메모리현황
        /// @param totalbytes : 전체 메모리양(바이트단위)
        /// @return 사용 가능한 메모리양(바이트단위)
        static sint64 CurrentAvailableMemory(sint64* totalbytes = nullptr);

        /// @brief 디스크의 가용공간현황
        /// @param drivecode : 드라이브코드(1~26)
        /// @param totalbytes : 전체 디스크양(바이트단위)
        /// @return 사용 가능한 디스크양(바이트단위)
        static sint64 CurrentAvailableDisk(sint32 drivecode, sint64* totalbytes = nullptr);

        /// @brief CPU의 트래픽현황
        /// @return CPU의 실시간 사용률
        static float CurrentTrafficCPU();

        /// @brief 마지막 핫키를 반환(비워짐)
        /// @return 가상키값(저장된 키값이 없으면 -1)
        static sint32 LastHotKey();

        /// @brief 문자화 가능한 가상키여부
        /// @param virtualkey : 가상키값
        /// @return 문자화 가능여부
        static bool IsWordableKey(sint32 virtualkey);

        /// @brief RTC모듈에서 시간정보 얻기(리눅스용이며 그 외엔 OS시계)
        /// @param devicepath : RTC모듈의 경로정보
        /// @param sec : 1분미만의 초(0 ~ 59)
        /// @param min : 1시간미만의 분(0 ~ 59)
        /// @param hour : 1일미만의 시간(0 ~ 23)
        /// @param day : 1개월미만의 일수(1 ~ 31)
        /// @param month : 1년미만의 개월수(1 ~ 12)
        /// @param year : 연도(2014, 2015, 2016, ...)
        /// @param weekday : 요일정보(1 ~ 7, 월요일 ~ 일요일)
        /// @return 밧데리 상태정보
        static chars GetTimeRTC(chars devicepath = "/dev/rtc0",
            sint32* sec = nullptr, sint32* min = nullptr, sint32* hour = nullptr, sint32* day = nullptr,
            sint32* month = nullptr, sint32* year = nullptr, sint32* weekday = nullptr);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 클록지원
    class Clock
    {
    public:
        /// @brief 클럭의 기준시각변경
        /// @param timestring : 변경할 시간("yyyy-MM-dd HH:mm:ss")
        static void SetBaseTime(chars timestring);

        /// @brief 임의시간으로 클럭생성
        /// @param year : 연도(2014, 2015, 2016, ...)
        /// @param month : 1년미만의 개월수(1 ~ 12)
        /// @param day : 1개월미만의 일수(1 ~ 31)
        /// @param hour : 1일미만의 시간(0 ~ 23)
        /// @param min : 1시간미만의 분(0 ~ 59)
        /// @param sec : 1분미만의 초(0 ~ 59)
        /// @param nsec : 1초미만의 나노초(0 ~ 999,999,999)
        /// @return 생성된 클럭
        static id_clock Create(sint32 year, sint32 month, sint32 day, sint32 hour, sint32 min, sint32 sec, sint64 nsec);

        /// @brief 윈도우타임으로 클럭생성
        /// @param msec : 밀리초기준 윈도우타임
        /// @return 생성된 클럭
        static id_clock CreateAsWindowTime(uint64 msec);

        /// @brief 현재시간으로 클럭생성
        /// @return 생성된 클럭
        static id_clock CreateAsCurrent();

        /// @brief 해당 클럭을 복사
        /// @param clock : 복사할 클럭
        /// @return 생성된 클럭
        static id_clock CreateAsClone(id_clock_read clock);

        /// @brief 클럭해제
        /// @param clock : 해제할 클럭
        static void Release(id_clock clock);

        /// @brief 클럭간 거리구하기
        /// @param from : 기준 클럭
        /// @param to : 목표 클럭
        /// @return 거리시간(ns)
        static sint64 GetPeriodNsec(id_clock_read from, id_clock_read to);

        /// @brief 클럭에 시간더하기
        /// @param dest : 대상 클럭
        /// @param nsec : 더하는 시간(ns)
        static void AddNsec(id_clock dest, sint64 nsec);

        /// @brief 클럭의 시간구하기
        /// @param clock : 대상 클럭
        /// @return 현재시간(ms)
        static uint64 GetMsec(id_clock clock);

        /// @brief UTC표준시에서 로컬시간까지의 거리
        /// @return 로컬시간까지의 거리(ms)
        static sint64 GetLocalMsecFromUTC();

        /// @brief 클럭의 세부정보
        /// @param clock : 대상 클럭
        /// @param nsec : 1초미만의 나노초(0 ~ 999,999,999)
        /// @param sec : 1분미만의 초(0 ~ 59)
        /// @param min : 1시간미만의 분(0 ~ 59)
        /// @param hour : 1일미만의 시간(0 ~ 23)
        /// @param day : 1개월미만의 일수(1 ~ 31)
        /// @param month : 1년미만의 개월수(1 ~ 12)
        /// @param year : 연도(2014, 2015, 2016, ...)
        /// @param weekday : 요일정보(1 ~ 7, 월요일 ~ 일요일)
        static void GetDetail(id_clock clock, sint64* nsec, sint32* sec = nullptr, sint32* min = nullptr, sint32* hour = nullptr,
            sint32* day = nullptr, sint32* month = nullptr, sint32* year = nullptr, sint32* weekday = nullptr);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 옵션지원
    class Option
    {
    public:
        /// @brief 옵션플래그 설정하기
        /// @param name : 플래그명
        /// @param flag : 플래그값
        static void SetFlag(chars name, bool flag);

        /// @brief 옵션플래그 얻어오기
        /// @param name : 플래그명
        /// @return 플래그값(디폴트값은 false)
        static bool GetFlag(chars name);

        /// @brief 옵션플래그 리스팅
        /// @return 존재하는 모든 플래그명들
        static Strings GetFlagNames();

        /// @brief 옵션텍스트 설정하기
        /// @param name : 텍스트명
        /// @param text : 텍스트값
        static void SetText(chars name, chars text);

        /// @brief 옵션텍스트 얻어오기
        /// @param name : 텍스트명
        /// @return 텍스트값(디폴트값은 "")
        static chars GetText(chars name);

        /// @brief 옵션텍스트 리스팅
        /// @return 존재하는 모든 텍스트명들
        static Strings GetTextNames();

        /// @brief 옵션페이로드 설정하기
        /// @param name : 페이로드명
        /// @param data : 데이터주소
        static void SetPayload(chars name, payload data);

        /// @brief 옵션페이로드 얻어오기
        /// @param name : 페이로드명
        /// @return 데이터주소(디폴트값은 nullptr)
        static payload GetPayload(chars name);

        /// @brief 옵션페이로드 리스팅
        /// @return 존재하는 모든 페이로드명들
        static Strings GetPayloadNames();
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 그래픽스지원
    class Graphics
    {
    public:
        /// @brief 메인 뷰 렌더링 방식 변경 (Qt6, UI 스레드)
        /// @details 기본값은 RT_CPU. 다음 프레임의 시작에서 마지막 요청을 적용합니다.
        static void SetRenderingType(RenderingType type);

        /// @brief 랜더링품질지정
        /// @param smooth : SmoothPixmapTransform여부
        /// @param antialiasing : Antialiasing여부
        static void SetRenderHint(bool smooth, bool antialiasing);

        /// @brief 절단면지정
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        static void SetScissor(double x, double y, double w, double h);

        /// @brief 컬러지정
        /// @param r : 적색값
        /// @param g : 녹색값
        /// @param b : 청색값
        /// @param a : 알파값
        static void SetColor(uint08 r, uint08 g, uint08 b, uint08 a);

        /// @brief 마스크지정
        /// @param role : 마스크방식
        static void SetMask(MaskRole role);

        /// @brief 쉐이더지정
        /// @param role : 쉐이더방식
        static void SetShader(ShaderRole role);

        /// @brief 폰트지정
        /// @param name : 폰트명
        /// @param height : 폰트의 높이픽셀
        /// @param spacing : 폰트의 너비비율(1.0)
        static void SetFont(chars name, float height, float spacing);

        /// @brief 프리타입식 폰트지정(BOSS_NEED_ADDON_FREETYPE가 1일때 가능)
        /// @param nickname : 프리타입 Create시 작성한 nickname
        /// @param height : 세로길이(px)
        /// @see AddOn::FreeType::Create
        static void SetFontForFreeType(chars nickname, sint32 height);

        /// @brief 줌지정
        /// @param scale : 크기값
        /// @param orientation : 출력방향
        static void SetZoom(double scale, OrientationRole orientation = OR_Normal);

        /// @brief 현재 출력 장치의 논리 픽셀당 실제 픽셀 수(활성 장치가 없으면 1)
        static double GetDevicePixelRatio();

        /// @brief 사각영역 지우기
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        static void EraseRect(float x, float y, float w, float h);

        /// @brief 라운드식 사각영역 지우기
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param r : 반지름길이(px)
        static void EraseRoundRect(float x, float y, float w, float h, sint32 r);

        /// @brief 사각형 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        static void FillRect(float x, float y, float w, float h);

        /// @brief 지정한 FBO핸들로 사각형 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param color : 컬러링값
        /// @param fbo : 출력될 프레임버퍼의 FBO핸들(화면출력시 0)
        static void FillRectToFBO(float x, float y, float w, float h, Color color = Color::White, uint32 fbo = 0);

        /// @brief 타원 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        static void FillCircle(float x, float y, float w, float h);

        /// @brief 폴리곤 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param p : 꼭지점들(px)
        static void FillPolygon(float x, float y, Points p);

        /// @brief 베지어 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param p : 꼭지점들(px)
        /// @param curve : 커브율
        static void FillBezier(float x, float y, Points p, float curve);

        /// @brief 사각라인 출력(FillRect출력영역 바깥으로 두께만큼)
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param thick : 두께(px)
        static void DrawRect(float x, float y, float w, float h, float thick);

        /// @brief 라인 출력
        /// @param begin : 시작점(px)
        /// @param end : 끝점(px)
        /// @param thick : 두께(px)
        static void DrawLine(const Point& begin, const Point& end, float thick);

        /// @brief 타원라인 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param thick : 두께(px)
        static void DrawCircle(float x, float y, float w, float h, float thick);

        /// @brief 베지어라인 출력
        /// @param begin : 시작점(px)
        /// @param end : 끝점(px)
        /// @param thick : 두께(px)
        static void DrawBezier(const Vector& begin, const Vector& end, float thick);

        /// @brief 폴리라인 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param p : 꼭지점들(px)
        /// @param thick : 두께(px)
        /// @param ring : 도형의 닫힘여부
        static void DrawPolyLine(float x, float y, Points p, float thick, bool ring = false);

        /// @brief 폴리베지어 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param p : 꼭지점들(px)
        /// @param thick : 두께(px)
        /// @param showfirst : 첫선 보임여부
        /// @param showlast : 끝선 보임여부
        static void DrawPolyBezier(float x, float y, Points p, float thick, bool showfirst, bool showlast);

        /// @brief 링베지어 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param p : 꼭지점들(px)
        /// @param thick : 두께(px)
        /// @param curve : 커브율
        static void DrawRingBezier(float x, float y, Points p, float thick, float curve = 0.2);

        /// @brief 지정한 FBO핸들로 텍스처 출력
        /// @param texture : 출력할 텍스처
        /// @param tx : 텍스처의 좌측위치(px)
        /// @param ty : 텍스처의 상단위치(px)
        /// @param tw : 텍스처의 가로길이(px)
        /// @param th : 텍스처의 세로길이(px)
        /// @param ori : 출력할 방식(90도기준 회전상태와 상하반전여부)
        /// @param antialiasing : 계단현상 보간처리 적용여부
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param color : 컬러링값
        /// @param fbo : 출력될 프레임버퍼의 FBO핸들(화면출력시 0)
        static void DrawTextureToFBO(id_texture_read texture, float tx, float ty, float tw, float th, orientationtype ori, bool antialiasing, float x, float y, float w, float h, Color color = Color::White, uint32 fbo = 0);

        /// @brief 이미지 생성
        /// @param bitmap : 비트맵
        /// @param mirrored : 상하반전여부
        /// @return 생성된 이미지
        static id_image CreateImage(id_bitmap_read bitmap, bool mirrored);

        /// @brief 이미지 가로길이 얻기
        /// @param image : 이미지
        /// @return 이미지 가로길이
        static sint32 GetImageWidth(id_image_read image);

        /// @brief 이미지 세로길이 얻기
        /// @param image : 이미지
        /// @return 이미지 세로길이
        static sint32 GetImageHeight(id_image_read image);

        /// @brief 이미지 삭제
        /// @param image : 이미지
        static void RemoveImage(id_image image);

        /// @brief 이미지루틴 생성
        /// @param bitmap : 비트맵
        /// @param coloring : 컬러링 색상
        /// @param resizing_width : 리사이징용 가로길이(px)
        /// @param resizing_height : 리사이징용 세로길이(px)
        /// @return 이미지루틴
        static id_image_routine CreateImageRoutine(id_bitmap_read bitmap, sint32 resizing_width = -1, sint32 resizing_height = -1, const Color coloring = Color::ColoringDefault);

        /// @brief 이미지루틴 빌드의 한계시간을 업데이트
        /// @param msec : 현재시간부터 앞으로 기다릴 밀리초시간
        /// @see BuildImageRoutineOnce
        static void UpdateImageRoutineTimeout(uint64 msec);

        /// @brief 이미지루틴에 빌드를 가하여 이미지 생성
        /// @param routine : 비트맵
        /// @param use_timeout : 타임아웃의 사용여부
        /// @return 생성된 이미지(실패시 nullptr)
        /// @see UpdateImageRoutineTimeout
        static id_image_read BuildImageRoutineOnce(id_image_routine routine, bool use_timeout);

        /// @brief 이미지루틴 삭제
        /// @param routine : 이미지루틴
        static void RemoveImageRoutine(id_image_routine routine);

        /// @brief 이미지 출력
        /// @param image : 출력할 이미지
        /// @param ix : 이미지의 좌측위치(px)
        /// @param iy : 이미지의 상단위치(px)
        /// @param iw : 이미지의 가로길이(px)
        /// @param ih : 이미지의 세로길이(px)
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param degree : 이미지의 회전값(360˚기준)
        /// @param opacity : 불투명도값
        static void DrawImage(id_image_read image, float ix, float iy, float iw, float ih, float x, float y, float w, float h, float degree = 0.0f, float opacity = 1.0f);

        /// @brief 지정한 FBO핸들로 폴리곤영역식 이미지 출력
        /// @param image : 출력할 이미지
        /// @param ips : 이미지의 꼭지점들(uv값, x는 0~1, y는 0~1)
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param ps : 꼭지점들(px)
        /// @param colors : 컬러링값들(multiply블랜드값)
        /// @param fbo : 출력될 프레임버퍼의 FBO핸들(화면출력시 0)
        static void DrawPolyImageToFBO(id_image_read image, const Point (&ips)[3], float x, float y, const Point (&ps)[3], const Color (&colors)[3], uint32 fbo = 0);

        /// @brief 지정한 FBO핸들로 회전시킨 이미지 출력
        /// @param image : 출력할 이미지
        /// @param ox : 이미지의 회전중심(px)
        /// @param oy : 이미지의 회전중심(px)
        /// @param degree : 이미지의 회전값(360˚기준)
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param color : 컬러링값
        /// @param fbo : 출력될 프레임버퍼의 FBO핸들(화면출력시 0)
        static void DrawRotatedImageToFBO(id_image_read image, float ox, float oy, float degree, float x, float y, Color color = Color::White, uint32 fbo = 0);

        /// @brief 문자열 출력
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param string : 문자열
        /// @param count : 문자열의 길이(char단위)
        /// @param align : 정렬
        /// @param elide : 생략기호(...) 방향
        /// @return 실제로 생략이 되었는지의 여부
        static bool DrawString(float x, float y, float w, float h, chars string, sint32 count = -1, UIFontAlign align = UIFA_CenterMiddle, UIFontElide elide = UIFE_None);

        /// @brief 문자열 출력(UTF16)
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param string : 문자열
        /// @param count : 문자열의 길이(wchar단위)
        /// @param align : 정렬
        /// @param elide : 생략기호(...) 방향
        /// @return 실제로 생략이 되었는지의 여부
        static bool DrawStringW(float x, float y, float w, float h, wchars string, sint32 count = -1, UIFontAlign align = UIFA_CenterMiddle, UIFontElide elide = UIFE_None);

        /// @brief 특정 가로길이 공간에 잘려진 문자열 수량얻기
        /// @param byword : 단어단위 적용여부
        /// @param clipping_width : 자를 가로길이(px)
        /// @param string : 문자열
        /// @param count : 문자열의 길이(char단위)
        /// @return 잘린 문자열의 수량
        static sint32 GetLengthOfString(bool byword, sint32 clipping_width, chars string, sint32 count = -1);

        /// @brief 특정 가로길이 공간에 잘려진 문자열 수량얻기(UTF16)
        /// @param byword : 단어단위 적용여부
        /// @param clipping_width : 자를 가로길이(px)
        /// @param string : 문자열
        /// @param count : 문자열의 길이(wchar단위)
        /// @return 잘린 문자열의 수량
        static sint32 GetLengthOfStringW(bool byword, sint32 clipping_width, wchars string, sint32 count = -1);

        /// @brief 폰트의 가로길이 얻기
        /// @param string : 문자열
        /// @param count : 문자열의 길이(char단위)
        /// @return 가로길이(px)
        static sint32 GetStringWidth(chars string, sint32 count = -1);

        /// @brief 폰트의 가로길이 얻기(UTF16)
        /// @param string : 문자열
        /// @param count : 문자열의 길이(wchar단위)
        /// @return 가로길이(px)
        static sint32 GetStringWidthW(wchars string, sint32 count = -1);

        /// @brief 프리타입전용 폰트의 가로길이 얻기(그래픽스상황 관계없음)
        /// @param nickname : 프리타입 Create시 작성한 nickname
        /// @param height : 세로길이(px)
        /// @param string : 문자열
        /// @param count : 문자열의 길이(char단위)
        /// @return 가로길이(px)
        static sint32 GetFreeTypeStringWidth(chars nickname, sint32 height, chars string, sint32 count = -1);

        /// @brief 폰트의 세로길이 얻기
        /// @return 세로길이(px)
        static sint32 GetStringHeight();

        /// @brief 폰트의 Ascent위치 얻기
        /// @return Ascent위치(px)
        static sint32 GetStringAscent();

        /// @brief GL드로잉 시작
        static bool BeginGL();

        /// @brief GL드로잉 끝
        static void EndGL();

        /// @brief 텍스처 생성
        /// @param nv21 : NV21타입인지의 여부
        /// @param bitmapcache : 비트맵생성용 캐시를 보관해둘지의 여부
        /// @param width : 가로길이(px)
        /// @param height : 세로길이(px)
        /// @param bits : 초기화할 비트맵 Bits데이터
        /// @return 생성된 텍스쳐
        static id_texture CreateTexture(bool nv21, bool bitmapcache, sint32 width, sint32 height, const void* bits = nullptr);

        /// @brief 텍스처 복제
        /// @param texture : 텍스처
        /// @return 복제된 텍스쳐
        static id_texture CloneTexture(id_texture texture);

        /// @brief 텍스처의 NV21타입 여부
        /// @param texture : 텍스처
        /// @return NV21타입인지의 여부
        static bool IsTextureNV21(id_texture_read texture);

        /// @brief 텍스처의 핸들 얻기(OpenGL의 텍스처ID)
        /// @param texture : 텍스처
        /// @param i : 텍스처순번
        /// @return 텍스처 핸들
        static uint32 GetTextureID(id_texture_read texture, sint32 i = 0);

        /// @brief 텍스처 가로길이 얻기
        /// @param texture : 텍스처
        /// @return 텍스처 가로길이
        static sint32 GetTextureWidth(id_texture_read texture);

        /// @brief 텍스처 세로길이 얻기
        /// @param texture : 텍스처
        /// @return 텍스처 세로길이
        static sint32 GetTextureHeight(id_texture_read texture);

        /// @brief 텍스처 삭제
        /// @param texture : 삭제할 텍스처
        static void RemoveTexture(id_texture texture);

        /// @brief 텍스처에서 비트맵 생성하기(GL방식)
        /// @param texture : 텍스처
        /// @return 텍스처 비트맵(nullptr은 실패)
        static id_bitmap CreateBitmapFromTextureGL(id_texture_read texture);

        /// @brief 텍스처에서 비트맵 생성하기(Copy방식)
        /// @param texture : 텍스처
        /// @return 텍스처 비트맵(nullptr은 실패)
        static id_bitmap CreateBitmapFromTextureFast(id_texture texture);

        /// @brief 서피스(FBO) 생성
        /// @param width : 가로길이(px)
        /// @param height : 세로길이(px)
        /// @return 생성된 서피스
        static id_surface CreateSurface(sint32 width, sint32 height);

        /// @brief 서피스의 FBO핸들 얻기(OpenGL의 FBO핸들)
        /// @param surface : 서피스
        /// @return 서피스 FBO핸들
        static uint32 GetSurfaceFBO(id_surface_read surface);

        /// @brief 서피스 가로길이 얻기
        /// @param surface : 서피스
        /// @return 서피스 가로길이
        static sint32 GetSurfaceWidth(id_surface_read surface);

        /// @brief 서피스 세로길이 얻기
        /// @param surface : 서피스
        /// @return 서피스 세로길이
        static sint32 GetSurfaceHeight(id_surface_read surface);

        /// @brief 서피스 삭제
        /// @param surface : 삭제할 서피스
        static void RemoveSurface(id_surface surface);

        /// @brief 현재 그래픽스에 서피스를 연동
        /// @param surface : 해당 서피스
        static void BindSurface(id_surface surface);

        /// @brief 현재 그래픽스에서 서피스의 연동을 해제
        /// @param surface : 해당 서피스
        static void UnbindSurface(id_surface surface);

        /// @brief 현재 그래픽스에 서피스 출력
        /// @param surface : 출력할 서피스
        /// @param sx : 서피스의 좌측위치(px)
        /// @param sy : 서피스의 상단위치(px)
        /// @param sw : 서피스의 가로길이(px)
        /// @param sh : 서피스의 세로길이(px)
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        static void DrawSurface(id_surface_read surface, float sx, float sy, float sw, float sh, float x, float y, float w, float h);

        /// @brief 지정한 FBO핸들로 서피스 출력(서피스에서 서피스로 가능)
        /// @param surface : 출력할 서피스
        /// @param sx : 서피스의 좌측위치(px)
        /// @param sy : 서피스의 상단위치(px)
        /// @param sw : 서피스의 가로길이(px)
        /// @param sh : 서피스의 세로길이(px)
        /// @param ori : 출력할 방식(90도기준 회전상태와 상하반전여부)
        /// @param antialiasing : 계단현상 보간처리 적용여부
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param color : 컬러링값
        /// @param fbo : 출력될 프레임버퍼의 FBO핸들(화면출력시 0)
        /// @see GetSurfaceFBO
        static void DrawSurfaceToFBO(id_surface_read surface, float sx, float sy, float sw, float sh, orientationtype ori, bool antialiasing, float x, float y, float w, float h, Color color = Color::White, uint32 fbo = 0);

        /// @brief 서피스에서 이미지 얻기
        /// @param surface : 해당 서피스
        /// @return 서피스 이미지(nullptr은 실패)
        static id_image_read GetImageFromSurface(id_surface_read surface);

        /// @brief 서피스에서 비트맵 얻기
        /// @param surface : 해당 서피스
        /// @param ori : 90도기준 회전상태와 상하반전여부(디폴트는 상하반전)
        /// @return 서피스 비트맵(nullptr은 실패)
        static id_bitmap_read GetBitmapFromSurface(id_surface_read surface, orientationtype ori = orientationtype_fliped0);

        /// @brief 정적 배경과 픽셀별 깊이를 보관할 장면 생성(미지원 플랫폼은 nullptr)
        /// @details 뷰의 렌더링 스레드에서 생성하고 사용합니다. 첫 사용 전에 ResetDepthScene을 호출합니다.
        static id_depthscene CreateDepthScene();

        /// @brief 깊이 장면 삭제(nullptr 허용)
        static void RemoveDepthScene(id_depthscene scene);

        /// @brief 장면의 화면 영역을 지정하고 정적 색상, 깊이, 반투명층을 초기화
        /// @details 등록할 이미지와 캐릭터는 이 시점의 이미지 보간 설정을 함께 사용합니다.
        /// @param viewportPx 출력 장치의 물리 픽셀 영역 [l,r) x [t,b). 줌과 기기 배율이 이미 반영된 좌표
        /// @return 성공 여부. 실패하면 기존 장면을 유지합니다.
        static bool ResetDepthScene(id_depthscene scene, const rect128& viewportPx);

        /// @brief 정적 이미지를 뒤에서 앞으로 등록. 출력 배율의 알파로 가림과 반투명층을 기록합니다.
        /// @param staticOrder 0 이상의 비감소 순번. 같은 순번 안에서는 호출 순서로 합성합니다.
        /// @param src 원본 이미지의 픽셀 영역. dst는 뷰포트 좌상단 기준 최종 출력 픽셀 영역입니다.
        /// @param opacity 원본 알파에 곱할 불투명도(0~1)
        /// @return 등록 성공 여부. 화면 밖으로 완전히 잘린 이미지는 성공으로 처리합니다.
        static bool AddDepthSceneImage(id_depthscene scene, sint32 staticOrder, id_image_read image,
            const rect128f& src, const rect128f& dst, float opacity = 1.0f);

        /// @brief 현재 캔버스의 클립 안에서 정적 배경을 지정한 화면 위치에 1:1로 합성
        static void DrawDepthScene(id_depthscene_read scene);

        /// @brief 캐릭터 이미지를 현재 캔버스에 합성. 캐릭터끼리는 뒤에서 앞으로 호출합니다.
        /// @param afterStatic 이 순번까지의 정적 이미지 앞에 그립니다. -1이면 모든 정적 이미지 뒤입니다.
        /// @details src, dst, opacity는 AddDepthSceneImage와 동일합니다. 배경 출력 후에 호출합니다.
        static void DrawDepthSceneSprite(id_depthscene_read scene, sint32 afterStatic, id_image_read image,
            const rect128f& src, const rect128f& dst, float opacity = 1.0f);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 애니메이션지원
    class Animate
    {
    public:
        /// @brief 파일로 Lottie애니메이션 열기
        /// @param filename : 파일명
        /// @param use_cache : 캐시사용여부
        /// @return 애니메이션ID
        /// @see Close
        static id_animate OpenForLottieFile(chars filename, bool use_cache = false);

        /// @brief Json로 Lottie애니메이션 열기
        /// @param jsontext : JSON데이터
        /// @param cachekey : 캐시를 위한 키(없으면 캐시안함)
        /// @return 애니메이션ID
        /// @see Close
        static id_animate OpenForLottieJson(chars jsontext, chars cachekey = nullptr);

        /// @brief 파일로 동영상애니메이션 열기
        /// @param filename : 파일명
        /// @return 애니메이션ID
        /// @see Close
        static id_animate OpenForMovieFile(chars filename);

        /// @brief 데이터로 PNG애니메이션 열기
        /// @param data : PNG데이터
        /// @param size : 데이터 크기(byte)
        /// @return 애니메이션ID
        /// @see Close
        static id_animate OpenForAPngForData(bytes data, sint32 size);

        /// @brief 파일로 PNG애니메이션 열기
        /// @param filename : 파일명
        /// @return 애니메이션ID
        /// @see Close
        static id_animate OpenForAPngForFile(chars filename);

        /// @brief URL로 PNG애니메이션 열기(비동기 로딩)
        /// @param url : PNG파일의 URL
        /// @return 애니메이션ID(로딩 시작 성공시)
        /// @see Close
        static id_animate OpenForAPngForUrl(chars url);

        /// @brief 애니메이션 닫기
        /// @param animate : 애니메이션ID
        /// @see OpenForLottie
        static void Close(id_animate animate);

        /// @brief 애니메이션 가로크기
        /// @param animate : 애니메이션ID
        /// @see 가로크기
        static sint32 GetWidth(id_animate animate);

        /// @brief 애니메이션 세로크기
        /// @param animate : 애니메이션ID
        /// @see 세로크기
        static sint32 GetHeight(id_animate animate);

        /// @brief 애니메이션 프레임수
        /// @param animate : 애니메이션ID
        /// @see 프레임수
        static sint32 GetFrameCount(id_animate animate);

        /// @brief 애니메이션 포커싱
        /// @param animate : 애니메이션ID
        /// @param sec : 포커싱할 시간(초)
        /// @param loop : 루프여부
        /// @return 전체 애니메이션 시간(초)
        static float Seek(id_animate animate, float sec, bool loop);

        /// @brief 애니메이션 넘김
        /// @param animate : 애니메이션ID
        /// @param loop : 루프여부
        /// @return 넘긴후 프레임번호
        static sint32 Next(id_animate animate, bool loop);

        /// @brief 애니메이션 출력
        /// @param animate : 애니메이션ID
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        /// @param w : 가로길이(px)
        /// @param h : 세로길이(px)
        /// @param degree : 회전값(360˚기준)
        static void Draw(id_animate animate, float x, float y, float width, float height, float degree);

        /// @brief 현재 합성된 애니메이션 프레임 이미지 얻기(Qt6 APNG 지원)
        /// @return 애니메이션이 소유한 이미지. 다음 GetImage 또는 Close까지 유효하며, 로딩 중이거나 미지원이면 nullptr
        static id_image_read GetImage(id_animate animate);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 파일지원
    class File
    {
    public:
        typedef void (*SearchCB)(chars itemname, payload data);

        /// @brief 현재 이동저장장치를 CT_StorageMounted로 알려줌
        static void EnumStorage();

        /// @brief 파일존재여부 얻기
        /// @param filename : 파일명
        /// @return 파일존재여부
        static bool Exist(chars filename);

        /// @brief 폴더존재여부 얻기
        /// @param dirname : 폴더명
        /// @return 폴더존재여부
        static bool ExistForDir(chars dirname);

        /// @brief 파일열기(읽기전용)
        /// @param filename : 파일명
        /// @return 파일ID
        /// @see Close
        static id_file_read OpenForRead(chars filename);

        /// @brief 파일열기(쓰기전용)
        /// @param filename : 파일명
        /// @param autocreatedir : 중간폴더가 없을 경우 자동으로 생성
        /// @return 파일ID
        /// @see Close
        static id_file OpenForWrite(chars filename, bool autocreatedir = false);

        /// @brief 파일닫기
        /// @param file : 파일ID
        /// @see OpenForRead, OpenForWrite
        static void Close(id_file_read file);

        /// @brief 파일사이즈 얻기
        /// @param file : 파일ID
        /// @return 파일사이즈
        static const sint32 Size(id_file_read file);

        /// @brief 파일읽기
        /// @param file : 파일ID
        /// @param data : 저장할 데이터
        /// @param size : 데이터의 길이(byte)
        /// @return 읽은 파일사이즈
        /// @see OpenForRead
        static const sint32 Read(id_file_read file, uint08* data, const sint32 size);

        /// @brief 파일에서 한줄읽기
        /// @param file : 파일ID
        /// @param text : 저장할 텍스트
        /// @param size : 텍스트의 길이(byte, 널문자포함)
        /// @return 읽은 파일사이즈
        /// @see OpenForRead
        static const sint32 ReadLine(id_file_read file, char* text, const sint32 size);

        /// @brief 파일쓰기
        /// @param file : 파일ID
        /// @param data : 불러올 데이터
        /// @param size : 데이터의 길이(byte)
        /// @return 쓴 파일사이즈
        /// @see OpenForWrite
        static const sint32 Write(id_file file, bytes data, const sint32 size);

        /// @brief 파일위치지정(SEEK_SET)
        /// @param file : 파일ID
        /// @param focus : 위치할 곳(byte)
        /// @see OpenForRead, OpenForWrite, Focus
        static void Seek(id_file_read file, const sint32 focus);

        /// @brief 파일포커스
        /// @param file : 파일ID
        /// @see Seek
        static const sint32 Focus(id_file_read file);

        /// @brief 대상폴더내 파일/폴더 검색
        /// @param dirname : 대상폴더명
        /// @param cb : 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        /// @param needfullpath : 콜백함수에 풀패스를 전달할지의 여부
        /// @param fileonly : 파일만 검색할지의 여부
        /// @return 검색된 수량
        static sint32 Search(chars dirname, SearchCB cb, payload data, bool needfullpath, bool fileonly = false);

        /// @brief 아이템의 속성값 조사
        /// @param itemname : 아이템명(파일 또는 폴더)
        /// @param size : 파일사이즈 얻기
        /// @param ctime : 파일생성시간 얻기
        /// @param atime : 파일접근시간 얻기
        /// @param mtime : 파일수정시간 얻기
        /// @return 속성값
        static sint32 GetAttributes(wchars itemname, uint64* size = nullptr, uint64* ctime = nullptr, uint64* atime = nullptr, uint64* mtime = nullptr);

        /// @brief 아이템의 속성값에 숨김설정
        /// @param itemname : 아이템명(파일 또는 폴더)
        static void SetAttributeHidden(wchars itemname);

        /// @brief 아이템의 풀패스명 조사
        /// @param itemname : 아이템명(파일 또는 폴더)
        /// @return 풀패스명
        static WString GetFullPath(wchars itemname);

        /// @brief 아이템의 폴더명 조사
        /// @param itemname : 아이템명(파일 또는 폴더)
        /// @param badslash : 잘못된 슬래시기호
        /// @param goodslash : 정상적인 슬래시기호
        /// @return 폴더명
        static WString GetDirName(wchars itemname, wchar_t badslash = L'\\', wchar_t goodslash = L'/');

        /// @brief 아이템의 단축명 조사
        /// @param itemname : 아이템명(파일 또는 폴더)
        /// @return 단축명
        static WString GetShortName(wchars itemname);

        /// @brief 아이템의 확장자명 조사
        /// @param itemname : 아이템명(파일 또는 폴더)
        /// @return 확장자명
        static WString GetExtensionName(wchars itemname);

        /// @brief 작업드라이브 코드명얻기
        /// @return 코드명(1~26)
        static sint32 GetDriveCode();

        /// @brief 아이템 존재확인
        /// @param itemname : 확인할 아이템명(파일 또는 폴더)
        /// @return 성공여부
        static bool CanAccess(wchars itemname);

        /// @brief 아이템 쓰기확인
        /// @param itemname : 확인할 아이템명(파일 또는 폴더)
        /// @return 성공여부
        static bool CanWritable(wchars itemname);

        /// @brief 아이템 삭제
        /// @param itemname : 삭제할 아이템명(파일 또는 폴더)
        /// @param autoremovedir : 중간폴더가 빈폴더가 되어 필요없을 경우 자동으로 삭제
        /// @return 성공여부
        static bool Remove(wchars itemname, bool autoremovedir = false);

        /// @brief 아이템 이름변경
        /// @param existing_itemname : 변경될 아이템명(파일 또는 폴더)
        /// @param new_itemname : 변경할 아이템명(파일 또는 폴더)
        /// @return 성공여부
        static bool Rename(wchars existing_itemname, wchars new_itemname);

        /// @brief 신규아이템 이름생성
        /// @param format : 아이템명 포맷(부여될 자리는 X로 표식)
        /// @param length : format의 길이
        /// @return 성공여부
        static bool Tempname(char* format, sint32 length);

        /// @brief 폴더 생성
        /// @param dirname : 생성할 폴더명
        /// @param autocreatedir : 중간폴더가 없을 경우 자동으로 생성
        /// @return 성공여부
        static bool CreateDir(wchars dirname, bool autocreatedir = false);

        /// @brief 폴더 삭제
        /// @param dirname : 삭제할 폴더명
        /// @param autoremovedir : 중간폴더가 빈폴더가 되어 필요없을 경우 자동으로 삭제
        /// @return 성공여부
        static bool RemoveDir(wchars dirname, bool autoremovedir = false);

        /// @brief FD타입 파일열기
        /// @param filename : 파일명
        /// @param writable : 쓰기가 가능
        /// @param append : 파일끝에 추가
        /// @param exclusive : 기존 파일이 없을때만 가능
        /// @param truncate : 파일사이즈를 0으로 초기화
        /// @return 파일FD
        /// @see FDClose
        static sint32 FDOpen(wchars filename, bool writable, bool append, bool exclusive, bool truncate);

        /// @brief FD타입 파일닫기
        /// @param fd : 파일FD
        /// @return 성공여부
        /// @see FDOpen
        static bool FDClose(sint32 fd);

        /// @brief boss_file으로 FD타입 파일열기
        /// @param file : boss_file객체
        /// @return 파일FD
        /// @see FDClose, FDToFile
        static sint32 FDFromFile(boss_file file);

        /// @brief FD타입으로 boss_file열기
        /// @param fd : 파일FD
        /// @return boss_file객체
        /// @see FDFromFile
        static boss_file FDToFile(sint32 fd);

        /// @brief FD타입 파일읽기
        /// @param fd : 파일FD
        /// @param data : 읽어올 데이터
        /// @param size : 데이터의 길이
        /// @return 실제로 읽어온 길이
        static sint64 FDRead(sint32 fd, void* data, sint64 size);

        /// @brief FD타입 파일쓰기
        /// @param fd : 파일FD
        /// @param data : 쓸 데이터
        /// @param size : 데이터의 길이
        /// @return 실제로 쓴 길이
        static sint64 FDWrite(sint32 fd, const void* data, sint64 size);

        /// @brief FD타입 포커싱
        /// @param fd : 파일FD
        /// @param offset : origin으로부터의 상대위치
        /// @param origin : 0-파일시작, 1-마지막포커스, 2-파일끝
        /// @return 마지막포커스
        static sint64 FDSeek(sint32 fd, sint64 offset, sint32 origin);

        /// @brief FD타입 리사이징
        /// @param fd : 파일FD
        /// @param size : 변경할 파일사이즈
        /// @return 성공여부
        static bool FDResize(sint32 fd, sint64 size);

        /// @brief FD타입 메모리매핑 설정
        /// @param file : boss_file객체
        /// @param offset : 매핑할 시작위치
        /// @param size : 매핑할 사이즈
        /// @param readonly : 읽기전용
        /// @return 매핑된 메모리주소
        /// @see FDUnmap
        static void* FDMap(boss_file file, sint64 offset, sint64 size, bool readonly);

        /// @brief FD타입 메모리매핑 해제
        /// @param map : 매핑된 메모리주소
        /// @return 성공여부
        /// @see FDMap
        static bool FDUnmap(const void* map);

        /// @brief FD타입 속성조사
        /// @param fd : 파일FD
        /// @param size : 파일사이즈
        /// @param ctime : 생성시간
        /// @param atime : 접근시간
        /// @param mtime : 수정시간
        /// @return 파일속성값
        static uint32 FDAttributes(sint32 fd, uint64* size = nullptr, uint64* ctime = nullptr, uint64* atime = nullptr, uint64* mtime = nullptr);

        /// @brief 원본(읽기전용) 어셋폴더 경로재정의
        /// @param dirname : 재정의할 폴더명
        static void ResetAssetsRoot(chars dirname);

        /// @brief 사본(읽기/쓰기) 어셋폴더 경로재정의
        /// @param dirname : 재정의할 폴더명
        static void ResetAssetsRemRoot(chars dirname);

        /// @brief 원본(읽기전용) 어셋폴더 경로얻기
        /// @return 경로
        static const String RootForAssets();

        /// @brief 사본(읽기/쓰기) 어셋폴더 경로얻기
        /// @return 경로
        static const String RootForAssetsRem();

        /// @brief 데이터전용(읽기/쓰기) 어셋폴더 경로얻기
        /// @return 경로
        static const String RootForData();

        /// @brief 바탕화면 경로얻기
        /// @return 경로
        static const String RootForDesktop();

        /// @brief 스타트업 경로얻기
        /// @return 경로
        static const String RootForStartup();

        /// @brief 도큐먼트 경로얻기
        /// @return 경로
        static const String RootForDocuments();
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 사운드지원
    class Sound
    {
    public:
        /// @brief Windows에서 메모리의 PCM WAV를 한 번 재생하고 재생이 끝날 때까지 기다립니다.
        /// @param data : 44바이트 기본 헤더를 포함한 8비트 또는 16비트 모노·스테레오 WAV 버퍼. 함수가 반환될 때까지 유지합니다.
        /// @param size : 헤더를 포함한 전체 버퍼 크기(바이트)
        /// @return 재생 성공 시 true, 형식 오류나 재생 실패 또는 미지원 플랫폼에서는 false
        static bool PlayWave(bytes data, sint32 size);

        /// @brief 사운드장치 리스팅
        /// @param spec : json형태로 사운드장치들의 스펙을 받음(선택사항)
        /// @return 존재하는 모든 사운드장치이름
        static Strings GetAllNames(String* spec = nullptr);

        /// @brief 버퍼방식 사운드열기
        /// @param data : 읽어올 데이터
        /// @param size : 데이터의 길이
        /// @param loop : 루프방식여부
        /// @return 사운드ID
        /// @see Close
        static id_sound OpenForData(bytes data, sint32 size, bool loop = false);

        /// @brief 파일방식 사운드열기
        /// @param filename : 파일명
        /// @param loop : 루프방식여부
        /// @return 사운드ID
        /// @see Close
        static id_sound OpenForFile(chars filename, bool loop = false);

        /// @brief Url방식 사운드열기
        /// @param url : Url명
        /// @param loop : 루프방식여부
        /// @return 사운드ID
        /// @see Close
        static id_sound OpenForUrl(chars url, bool loop = false);

        /// @brief 스트림방식 사운드열기
        /// @param channel : 채널수(1, 2)
        /// @param sample_rate : 초당 샘플링양(8000, 44100)
        /// @param sample_size : 비트수(8, 16)
        /// @return 사운드ID
        /// @see Close
        static id_sound OpenForStream(sint32 channel, sint32 sample_rate, sint32 sample_size);

        /// @brief 사운드닫기
        /// @param sound : 사운드ID
        /// @see Open
        static void Close(id_sound sound);

        /// @brief 장치지정
        /// @param sound : 사운드ID
        /// @param deviceindex : 장치인덱스
        static void SetDevice(id_sound sound, sint32 deviceindex);

        /// @brief 볼륨지정
        /// @param sound : 사운드ID
        /// @param volume : 볼륨크기(0.0f~1.0f)
        /// @param apply_msec : 적용시간(밀리초)
        static void SetVolume(id_sound sound, float volume, sint32 apply_msec = 0);

        /// @brief 볼륨변화량 적용
        /// @param sound : 사운드ID
        /// @return 변화량이 더 있으면 true
        static bool ApplyVolumeOnce(id_sound sound);

        /// @brief 사운드출력
        /// @param sound : 사운드ID
        /// @param volume_rate : 전체볼륨에 곱해질 배수값(0.0f~1.0f, 그 이상도 가능)
        static void Play(id_sound sound);

        /// @brief 사운드중단
        /// @param sound : 사운드ID
        static void Stop(id_sound sound);

        /// @brief 사운드가 현재 플레이중인지 조사
        /// @param sound : 사운드ID
        /// @return 플레이여부
        static bool NowPlaying(id_sound sound);

        /// @brief 스트림방식을 위한 사운드입력
        /// @param sound : 사운드ID
        /// @param raw : 저수준 사운드데이터
        /// @param size : raw데이터의 길이
        /// @param timeout : 타임아웃
        /// @return 입력 실패시 -1, 성공시 현재 볼륨값(0~100, 그 이상도 가능)
        static sint32 AddStreamForPlay(id_sound sound, bytes raw, sint32 size, sint32 timeout = 3000);

        /// @brief 현재 플레이되고 있는 사운드중단
        static void StopAll();

        /// @brief 현재 플레이되고 있는 사운드일시정지
        static void PauseAll();

        /// @brief 현재 일시정지되고 있는 사운드재개
        static void ResumeAll();
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 소켓지원
    class Socket
    {
    public:
        /// @brief 소켓열기(TCP)
        /// @return 소켓ID
        /// @see Close
        static id_socket OpenForTCP();

        /// @brief 소켓열기(UDP)
        /// @return 소켓ID
        /// @see Close
        static id_socket OpenForUDP();

        /// @brief 소켓열기(WS)
        /// @param use_wss : WSS여부
        /// @param message_mode : 메시지 단위 수신여부(false는 기존 바이트스트림 방식)
        /// @note 메시지 모드는 현재 Qt6에서 지원하며 RecvAvailable로 폴링(공용 수신 Notify 미발생)
        /// @return 소켓ID(미지원시 nullptr)
        /// @see Close
        static id_socket OpenForWS(bool use_wss, bool message_mode = false);

        /// @brief 소켓닫기
        /// @param socket : 소켓ID
        /// @param timeout : 타임아웃
        /// @return 성공여부
        /// @see OpenForTcp, OpenForUdp
        static bool Close(id_socket socket, sint32 timeout = 3000);

        /// @brief 서버와 연결
        /// @param socket : 소켓ID
        /// @param domain : 도메인명(IP가능)
        /// @param port : 포트번호(WS/WSS의 경우 0과 전체 URL을 domain에 지정 가능)
        /// @param timeout : 타임아웃
        /// @return 성공여부
        /// @see Disconnect
        static bool Connect(id_socket socket, chars domain, uint16 port, sint32 timeout = 3000);

        /// @brief 서버와 연결(비동기식)
        /// @param socket : 소켓ID
        /// @param domain : 도메인명(IP가능)
        /// @param port : 포트번호(WS/WSS의 경우 0과 전체 URL을 domain에 지정 가능)
        /// @see IsConnected, Disconnect
        static void ConnectAsync(id_socket socket, chars domain, uint16 port);

        /// @brief 서버와의 연결상태
        /// @param socket : 소켓ID
        /// @return 연결여부
        /// @see ConnectAsync
        static bool IsConnected(id_socket socket);

        /// @brief 서버와 연결해제
        /// @param socket : 소켓ID
        /// @param timeout : 타임아웃
        /// @return 성공여부
        /// @see Connect
        static bool Disconnect(id_socket socket, sint32 timeout = 3000);

        /// @brief UDP서비스개시
        /// @param socket : 소켓ID
        /// @param port : 포트번호
        /// @param timeout : 타임아웃
        /// @return 성공여부
        /// @see OpenForUdp, Close
        static bool BindForUdp(id_socket socket, uint16 port, sint32 timeout = 3000);

        /// @brief 대기중인 읽기용 버퍼조사
        /// @param socket : 소켓ID
        /// @return 읽을 수 있는 길이(연결실패시 -1)
        /// @note WS 메시지 모드: 첫 메시지의 남은 길이, 0은 대기, -2는 수신큐 초과
        ///       빈 메시지는 바이트 데이터가 없으므로 수신버퍼에 넣지 않음
        /// @see Recv
        static sint32 RecvAvailable(id_socket socket);

        /// @brief 소켓읽기
        /// @param socket : 소켓ID
        /// @param data : 읽어올 데이터
        /// @param size : 데이터의 길이
        /// @param timeout : 타임아웃
        /// @param ip_udp : UDP소켓일 경우, 접속자의 IP
        /// @param ip_port : UDP소켓일 경우, 접속자의 포트번호
        /// @param utf8 : WS 메시지 모드일 경우 텍스트 메시지인지의 여부(그 외 false)
        /// @return 실제로 읽어온 길이(연결실패시 -1)
        /// @note WS 메시지 모드는 논블로킹이며 한 메시지의 경계를 넘지 않음(큐 초과시 -2)
        /// @see RecvAvailable
        static sint32 Recv(id_socket socket, uint08* data, sint32 size, sint32 timeout = 3000, ip4address* ip_udp = nullptr, uint16* port_udp = nullptr, bool* utf8 = nullptr);

        /// @brief 소켓쓰기
        /// @param socket : 소켓ID
        /// @param data : 쓸 데이터
        /// @param size : 데이터의 길이
        /// @param timeout : 타임아웃
        /// @param utf8 : 데이터가 UTF8텍스트인지의 여부(웹소켓에 필요)
        /// @return 실제로 쓴 길이(연결실패시 -1)
        static sint32 Send(id_socket socket, bytes data, sint32 size, sint32 timeout = 3000, bool utf8 = false);

        /// @brief gethostbyname 기능제공
        /// @param name : 호스트명
        /// @return hostent구조체
        static void* GetHostByName(chars name);

        /// @brief getservbyname 기능제공
        /// @param name : 서비스명
        /// @param proto : 프로토콜명
        /// @return servent구조체
        static void* GetServByName(chars name, chars proto);

        /// @brief 자신의 내부IP주소 얻기
        /// @param ip6 : IP6주소
        /// @return IP4주소
        static ip4address GetLocalAddress(ip6address* ip6 = nullptr);

        /// @brief 자신의 외부IP주소 얻기
        /// @param ipservice : IP를 알려주는 사이트
        /// @return IP4주소
        static ip4address GetPublicAddress(chars ipservice = "https://api.ipify.org");

        /// @brief 해당 Wifi에 연결하기
        /// @param ssid : Wifi의 ID
        /// @param password : 보안 Wifi의 경우 비밀번호
        /// @return 연결 수행여부
        static bool ConnectWifi(chars ssid, chars password = nullptr);

        /// @brief Wifi를 연결해제하기
        /// @return 연결해제 수행여부
        static bool DisconnectWifi();
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 서버지원
    class Server
    {
    public:
        /// @brief 서버ID 할당
        /// @param sizefield : 사이즈필드 사용여부
        /// @return 서버ID(nullptr은 실패)
        /// @see Release, Listen
        static id_server CreateTCP(bool sizefield);

        /// @brief 서버ID 할당
        /// @param name : 핸드셰이킹에 필요한 서버이름
        /// @param use_wss : WSS여부 (아직 개발중...)
        /// @return 서버ID(nullptr은 실패)
        /// @see Release, Listen
        static id_server CreateWS(chars name, bool use_wss);

        /// @brief 서버ID 반환
        /// @param server : 서버ID
        /// @see CreateTCP, CreateWS
        static void Release(id_server server);

        /// @brief 서비스개시
        /// @param server : 서버ID
        /// @param port : 포트번호
        /// @return 성공여부
        /// @see Create, Release
        static bool Listen(id_server server, uint16 port);

        /// @brief 수신된 패킷확인 및 포커싱
        /// @param server : 서버ID
        /// @return 수신여부
        /// @see GetPacketType, GetPacketPeerID, GetPacketBuffer
        static bool TryNextPacket(id_server server);

        /// @brief 포커싱된 패킷종류 반환
        /// @param server : 서버ID
        /// @return 패킷종류
        /// @see TryNextPacket
        static packettype GetPacketType(id_server server);

        /// @brief 포커싱된 패킷의 송신자ID 반환
        /// @param server : 서버ID
        /// @return 송신자ID
        /// @see TryNextPacket
        static sint32 GetPacketPeerID(id_server server);

        /// @brief 포커싱된 패킷버퍼 반환
        /// @param server : 서버ID
        /// @param getsize : 버퍼의 길이를 요청
        /// @return 패킷버퍼
        /// @see TryNextPacket
        static bytes GetPacketBuffer(id_server server, sint32* getsize = nullptr);

        /// @brief 특정 송신자에게 데이터전달
        /// @param server : 서버ID
        /// @param peerid : 송신자ID
        /// @param buffer : 데이터버퍼
        /// @param buffersize : 버퍼의 길이
        /// @param utf8 : 데이터가 UTF8텍스트인지의 여부(웹소켓에 필요)
        /// @return 성공여부
        static bool SendToPeer(id_server server, sint32 peerid, const void* buffer, sint32 buffersize, bool utf8 = false);

        /// @brief 특정 송신자를 접속해제
        /// @param server : 서버ID
        /// @param peerid : 송신자ID
        /// @return 성공여부
        static bool KickPeer(id_server server, sint32 peerid);

        /// @brief 특정 송신자의 정보를 반환
        /// @param server : 서버ID
        /// @param peerid : 송신자ID
        /// @param ip4 : IP4주소를 요청
        /// @param ip6 : IP6주소를 요청
        /// @param port : 포트번호를 요청
        /// @return 성공여부
        static bool GetPeerInfo(id_server server, sint32 peerid, ip4address* ip4 = nullptr, ip6address* ip6 = nullptr, uint16* port = nullptr);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 프로세스간 1:1통신지원
    class Pipe
    {
    public:
        enum EventType {Connected, Disconnected, Received};
        typedef void (*EventCB)(EventType type, payload data);

        /// @brief 파이프 열기
        /// @param name : 파이프명칭
        /// @param cb : 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        /// @return 파이프ID(nullptr은 실패)
        /// @see Close
        static id_pipe Open(chars name, EventCB cb = nullptr, payload data = nullptr);

        /// @brief 파이프 닫기
        /// @param pipe : 파이프ID
        /// @see Open
        static void Close(id_pipe pipe);

        /// @brief 서버인지의 여부
        /// @param pipe : 파이프ID
        /// @see 서버이면 true
        static bool IsServer(id_pipe pipe);

        /// @brief 연결상태 조사
        /// @param pipe : 파이프ID
        /// @return 연결상태
        /// @see Open, Close
        static ConnectStatus Status(id_pipe pipe);

        /// @brief 수신된 사이즈 조사
        /// @param pipe : 파이프ID
        /// @return 수신된 사이즈(0~N)
        /// @see Recv
        static sint32 RecvAvailable(id_pipe pipe);

        /// @brief 데이터수신
        /// @param pipe : 파이프ID
        /// @param data : 수신할 데이터버퍼
        /// @param size : 데이터버퍼의 사이즈
        /// @return 수신한 데이터의 사이즈(0~N)
        /// @see RecvAvailable
        static sint32 Recv(id_pipe pipe, uint08* data, sint32 size);

        /// @brief Json수신
        /// @param pipe : 파이프ID
        /// @return Json객체(없으면 nullptr)
        /// @see SendJson
        static const Context* RecvJson(id_pipe pipe);

        /// @brief 데이터송신
        /// @param pipe : 파이프ID
        /// @param data : 송신할 데이터
        /// @param size : 데이터의 사이즈
        /// @return 송신성공여부
        /// @see Recv
        static bool Send(id_pipe pipe, bytes data, sint32 size);

        /// @brief Json송신
        /// @param pipe : 파이프ID
        /// @param json : 송신할 Json객체
        /// @return 송신성공여부
        /// @see RecvJson
        static bool SendJson(id_pipe pipe, const String& json);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 웹지원
    class Web
    {
    public:
        typedef void (*EventCB)(payload data, chars type, chars param);

        /// @brief 웹핸들 할당
        /// @param url : 로드할 웹주소
        /// @param width : 웹페이지 가로길이(px)
        /// @param height : 웹페이지 세로길이(px)
        /// @param clearcookies : 쿠키제거여부
        /// @param cb : 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        /// @return 웹핸들
        /// @see Release
        static h_web Create(chars url, sint32 width, sint32 height, bool clearcookies, EventCB cb = nullptr, payload data = nullptr);

        /// @brief 웹핸들 반환
        /// @param web : 웹핸들
        /// @see Create
        static void Release(h_web web);

        /// @brief 웹페이지 리로드
        /// @param web : 해당 웹핸들
        /// @param url : 로드할 웹주소
        static void Reload(h_web web, chars url);

        /// @brief 현재 로딩상황
        /// @param web : 해당 웹핸들
        /// @param rate : 로딩진척도(0.0 ~ 1.0)
        /// @return 로딩중인지의 여부
        static bool NowLoading(h_web web, float* rate = nullptr);

        /// @brief 웹페이지 리사이징
        /// @param web : 해당 웹핸들
        /// @param width : 웹페이지 가로길이(px)
        /// @param height : 웹페이지 세로길이(px)
        /// @return 리사이징 실시여부
        static bool Resize(h_web web, sint32 width, sint32 height);

        /// @brief 웹페이지에 터치이벤트 전달
        /// @param web : 해당 웹핸들
        /// @param type : 터치타입
        /// @param x : 좌측위치(px)
        /// @param y : 상단위치(px)
        static void SendTouchEvent(h_web web, TouchType type, sint32 x, sint32 y);

        /// @brief 웹페이지에 키이벤트 전달
        /// @param web : 해당 웹핸들
        /// @param code : 키코드
        /// @param text : 키문자열
        /// @param pressed : 눌려짐 여부
        static void SendKeyEvent(h_web web, sint32 code, chars text, bool pressed);

        /// @brief 웹페이지의 자바스크립트함수 호출
        /// @param web : 해당 웹핸들
        /// @param script : 자바스크립트 소스코드(예시: "func(1, 2);")
        /// @param matchid : 호출결과를 매칭하기 위한 ID(Create의 EventCB를 통해 결과받음)
        /// @see Create
        static void CallJSFunction(h_web web, chars script, sint32 matchid = 0);

        /// @brief 웹페이지 텍스처 얻기
        /// @param web : 해당 웹핸들
        /// @return 웹페이지 텍스처(nullptr은 실패)
        static id_texture_read GetPageTexture(h_web web);

        /// @brief 웹페이지 이미지 얻기
        /// @param web : 해당 웹핸들
        /// @return 웹페이지 이미지(nullptr은 실패)
        static id_image_read GetPageImage(h_web web);

        /// @brief 웹페이지 비트맵 얻기
        /// @param web : 해당 웹핸들
        /// @param ori : 90도기준 회전상태와 상하반전여부(디폴트는 상하반전)
        /// @return 웹페이지 비트맵(nullptr은 실패)
        static id_bitmap_read GetPageBitmap(h_web web, orientationtype ori = orientationtype_fliped0);

        /// @brief 네이티브형 웹핸들 할당
        /// @param url : 로드할 웹주소
        /// @param clearcookies : 쿠키제거여부
        /// @param cb : 콜백함수
        /// @param data : 콜백함수에 전달할 데이터
        /// @return 네이티브형 웹핸들
        /// @see ReleaseNative
        static h_web_native CreateNative(chars url, bool clearcookies, EventCB cb = nullptr, payload data = nullptr);

        /// @brief 네이티브형 웹핸들 반환
        /// @param web_native : 네이티브형 웹핸들
        /// @see CreateNative
        static void ReleaseNative(h_web_native web_native);

        /// @brief 네이티브형 웹페이지 리로드
        /// @param web_native : 해당 네이티브형 웹핸들
        /// @param url : 로드할 웹주소
        static void ReloadNative(h_web_native web_native, chars url);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 인앱상품지원
    class Purchase
    {
    public:
        /// @brief 인앱상품 연결
        /// @param name : 앱스토어에 등록한 인앱상품명
        /// @param type : 인앱상품의 종류
        /// @return 구매ID(nullptr은 실패)
        /// @see Close
        static id_purchase Open(chars name, PurchaseType type);

        /// @brief 인앱상품 연결해제
        /// @param purchase : 구매ID
        /// @see Open
        static void Close(id_purchase purchase);

        /// @brief 이전에 구매한 적이 있는지 여부
        /// @param purchase : 구매ID
        /// @return 이전 구매여부
        static bool IsPurchased(id_purchase purchase);

        /// @brief 구매하기
        /// @param purchase : 구매ID
        /// @param cb : 구매결과를 전달받을 콜백함수
        /// @return 상품을 찾지 못한 경우 false
        static bool Purchasing(id_purchase purchase, PurchaseCB cb = nullptr);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 블루투스(BT/BLE)지원
    class Bluetooth
    {
    public:
        /// @brief 블루투스장치 탐색시작
        static void SearchingDeviceBegin();

        /// @brief 블루투스장치 탐색종료
        static void SearchingDeviceEnd();

        /// @brief 블루투스서비스 탐색시작
        /// @param deviceaddress : 장치주소("00:1A:7D:DA:71:0A", nullptr가능, SearchingDevice없이 Service연결시 "DESKTOP-A/00:1A:7D:DA:71:0A")
        /// @param uuidfilters : UUID필터들(생략가능)
        static void SearchingServiceBegin(chars deviceaddress = nullptr, Strings uuidfilters = Strings());

        /// @brief 블루투스서비스 탐색종료
        static void SearchingServiceEnd();

        /// @brief 서버역할로 블루투스ID 생성
        /// @param service : 서비스이름
        /// @param uuid : 블루투스Uuid
        /// @param ble : BLE타입
        /// @return 블루투스ID(nullptr은 실패)
        /// @see Release
        static id_bluetooth CreateServer(chars service, chars uuid, bool ble);

        /// @brief 클라이언트역할로 블루투스ID 생성
        /// @param uuid : 연결할 서버의 블루투스Uuid
        /// @return 블루투스ID(nullptr은 실패)
        /// @see Release
        static id_bluetooth CreateClient(chars uuid);

        /// @brief 블루투스ID 반환
        /// @param bluetooth : 블루투스ID
        /// @see CreateServer, CreateClient
        static void Release(id_bluetooth bluetooth);

        /// @brief 접속상황
        /// @param bluetooth : 블루투스ID
        /// @return 접속여부
        static bool Connected(id_bluetooth bluetooth);

        /// @brief 현재 읽기스트림의 사이즈얻기
        /// @param bluetooth : 블루투스ID
        /// @return 대기중인 읽기스트림의 바이트길이
        static sint32 ReadAvailable(id_bluetooth bluetooth);

        /// @brief 읽기스트림에서 읽기
        /// @param bluetooth : 블루투스ID
        /// @param data : 데이터를 받을 공간
        /// @param size : data의 크기(바이트단위)
        /// @return 읽은 크기(바이트단위, 에러시 -1)
        static sint32 Read(id_bluetooth bluetooth, uint08* data, const sint32 size);

        /// @brief 쓰기스트림에 쓰기
        /// @param bluetooth : 블루투스ID
        /// @param data : 보낼 데이터
        /// @param size : data의 크기(바이트단위)
        /// @return 성공여부
        static bool Write(id_bluetooth bluetooth, bytes data, const sint32 size);

        ////////////////////////////////////////////////////////////////////////////////
        /// @brief 블루투스컨텐츠지원
        class Content
        {
        public:
            /// @brief 파일창방식 뮤직컨텐츠출력
            static void MusicPlayWithSelector();

            /// @brief 뮤직컨텐츠중단
            static void MusicStop();

            /// @brief 볼륨조절
            /// @param value : 볼륨값(0.0 ~ 1.0)
            static void SetVolume(float value);
        };
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 시리얼통신지원
    class Serial
    {
    public:
        #define BOSS_SERIAL_ERROR_DISCONNECTED (-0x10000) // 접속해제, 해제사유코드
        #define BOSS_SERIAL_ERROR_BROKEN_FORMAT (-0x20000) // 파싱포맷의 문법오류<포맷스트링내 위치> (휴먼에러)
        #define BOSS_SERIAL_ERROR_SHORT_STREAM (-0x30000) // 읽기시 확보된 스트림부족<처리못한 가변인수의 순번> (휴먼에러)

        /// @brief 시리얼포트이름 리스팅
        /// @param spec : json형태로 시리얼포트들의 스펙을 받음(선택사항)
        /// @return 존재하는 모든 시리얼포트이름
        static Strings GetAllNames(String* spec = nullptr);

        /// @brief 시리얼포트 1개 추가(WASM전용)
        static void AttachOnce();

        /// @brief 시리얼통신ID 할당
        /// @param name : 시리얼포트이름(없으면 첫번째 시리얼포트찾음)
        /// @param baudrate : 통신속도(디폴트는 -1)
        /// @param dec : 읽기시 
        /// @param enc :
        /// @return 시리얼통신ID(nullptr은 실패)
        /// @see Close
        static id_serial Open(chars name = "", sint32 baudrate = -1,
            SerialDecodeCB dec = nullptr, SerialEncodeCB enc = nullptr);

        /// @brief 시리얼통신ID 반환
        /// @param serial : 시리얼통신ID
        /// @see Open
        static void Close(id_serial serial);

        /// @brief 현재 접속상황
        /// @param serial : 시리얼통신ID
        /// @return 접속여부
        static bool Connected(id_serial serial);

        /// @brief 읽기스트림으로 청크단위 수신하기(등록된 디코더가 없다면 불특정길이)
        /// @param serial : 시리얼통신ID
        /// @param gettype : 디코더에 의해 부여된 패킷타입ID
        /// @return 수신여부
        static bool ReadReady(id_serial serial, sint32* gettype = nullptr);

        /// @brief 현재 읽기스트림의 사이즈얻기
        /// @param serial : 시리얼통신ID
        /// @return 대기중인 읽기스트림의 바이트길이(에러시, BOSS_SERIAL_ERROR계열)
        static sint32 ReadAvailable(id_serial serial);

        /// @brief 읽기스트림에서 파싱포맷에 의해 읽기
        /// @param serial : 시리얼통신ID
        /// @param format : 파싱포맷(ex: "[be] #4 / #2 #1 #4:s2 [le] #4:skip, #1=n #n:str", 빈칸/콤마/슬래시등은 주석)
        /// @param ... : 포맷으로부터 입력받을 가변인수들(ex: &a, &b, &c)
        /// @return 읽은후 남은 읽기스트림의 바이트길이(에러시, BOSS_SERIAL_ERROR계열)
        static sint32 Read(id_serial serial, chars format, ...);

        /// @brief 쓰기스트림에 파싱포맷에 의해 쓰기
        /// @param serial : 시리얼통신ID
        /// @param format : 파싱포맷(ex: "[be] #4=12 #2=0x00 #1 #4:s2 [le] #1:s4 #n:str", 빈칸/콤마/슬래시등은 주석)
        /// @param ... : 포맷으로 출력할 가변인수들(ex: a, b, c)
        /// @return 모여진 쓰기스트림의 바이트길이(에러시, BOSS_SERIAL_ERROR계열)
        static sint32 Write(id_serial serial, chars format, ...);

        /// @brief 읽기스트림에서 읽기
        /// @param serial : 시리얼통신ID
        /// @param data : 데이터를 받을 공간
        /// @param size : data의 크기(바이트단위)
        /// @return 읽은 크기(바이트단위, 에러시 -1)
        static sint32 ReadData(id_serial serial, uint08* data, const sint32 size);

        /// @brief 쓰기스트림에 쓰기
        /// @param serial : 시리얼통신ID
        /// @param data : 보낼 데이터
        /// @param size : data의 크기(바이트단위)
        /// @return 성공여부
        static bool WriteData(id_serial serial, bytes data, const sint32 size);

        /// @brief 쓰기스트림을 송신하기
        /// @param serial : 시리얼통신ID
        /// @param type : 인코더에 전달될 패킷타입ID
        static void WriteFlush(id_serial serial, sint32 type = 0);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 카메라지원
    class Camera
    {
    public:
        /// @brief 카메라이름 리스팅
        /// @param spec : json형태로 카메라들의 스펙을 받음(선택사항)
        /// @return 존재하는 모든 카메라이름
        static Strings GetAllNames(String* spec = nullptr);

        /// @brief 카메라ID 할당
        /// @param name : 카메라이름(없으면 첫번째 카메라를 찾음)
        /// @param width : 가로해상도(-1이면 최대사이즈를 찾음)
        /// @param height : 세로해상도(-1이면 최대사이즈를 찾음)
        /// @return 카메라ID(nullptr은 실패)
        /// @see Close
        static id_camera Open(chars name = "", sint32 width = -1, sint32 height = -1);

        /// @brief 카메라ID 반환
        /// @param camera : 카메라ID
        /// @see Open
        static void Close(id_camera camera);

        /// @brief 카메라ID 복제
        /// @param camera : 카메라ID
        /// @return 복제된 카메라ID(nullptr은 실패)
        /// @see Open
        static id_camera Clone(id_camera camera);

        /// @brief 촬영하기
        /// @param camera : 카메라ID
        /// @param preview : 프리뷰식 촬영여부(해상도가 낮지만 촬영속도는 빠름)
        /// @param needstop : 캡쳐직후 촬영을 중지할 여부
        static void Capture(id_camera camera, bool preview, bool needstop);

        /// @brief 마지막 촬영된 텍스처 복제
        /// @param camera : 카메라ID
        /// @param bitmapcache : 비트맵생성용 캐시를 보관해둘지의 여부
        /// @return 복제된 텍스처(nullptr은 실패)
        static id_texture CloneCapturedTexture(id_camera camera, bool bitmapcache);

        /// @brief 마지막 촬영된 이미지 얻기
        /// @param camera : 카메라ID
        /// @param maxwidth : 가로길이 최대값
        /// @param maxheight : 세로길이 최대값
        /// @param rotate : 회전각도
        /// @return 촬영된 이미지(nullptr은 실패)
        static id_image_read LastCapturedImage(id_camera camera, sint32 maxwidth = -1, sint32 maxheight = -1, sint32 rotate = 0);

        /// @brief 마지막 촬영된 비트맵 얻기
        /// @param camera : 카메라ID
        /// @param ori : 90도기준 회전상태와 상하반전여부(디폴트는 상하반전)
        /// @return 촬영된 비트맵(nullptr은 실패)
        static id_bitmap_read LastCapturedBitmap(id_camera camera, orientationtype ori = orientationtype_fliped0);

        /// @brief 마지막 촬영된 이미지크기 얻기
        /// @param camera : 카메라ID
        /// @return 촬영된 이미지크기
        static size64 LastCapturedSize(id_camera camera);

        /// @brief 마지막 촬영된 시간 얻기
        /// @param camera : 카메라ID
        /// @param avgmsec : 평균촬영간격
        /// @return 촬영된 시간
        static uint64 LastCapturedTimeMsec(id_camera camera, sint32* avgmsec = nullptr);

        /// @brief 픽쳐방식으로 얻어온 총 촬영횟수
        /// @param camera : 카메라ID
        /// @return 촬영횟수
        static sint32 TotalPictureShotCount(id_camera camera);

        /// @brief 프리뷰방식으로 얻어온 총 촬영횟수
        /// @param camera : 카메라ID
        /// @return 촬영횟수
        static sint32 TotalPreviewShotCount(id_camera camera);
    };

    ////////////////////////////////////////////////////////////////////////////////
    /// @brief 마이크지원
    class Microphone
    {
    public:
        /// @brief 마이크이름 리스팅
        /// @param spec : json형태로 마이크들의 스펙을 받음(선택사항)
        /// @return 존재하는 모든 마이크이름
        static Strings GetAllNames(String* spec = nullptr);

        /// @brief 마이크ID 할당
        /// @param name : 마이크이름(없으면 첫번째 마이크를 찾음)
        /// @param maxcount : 사운드큐의 최대크기
        /// @return 마이크ID(nullptr은 실패)
        /// @see Close
        static id_microphone Open(chars name = "", sint32 samplerate = 48000, sint32 channelcount = 2, sint32 maxqueue = 4);

        /// @brief 마이크ID 반환
        /// @param microphone : 마이크ID
        /// @see Open
        static void Close(id_microphone microphone);

        /// @brief BitRate정보 얻기
        /// @param microphone : 마이크ID
        /// @return BitRate정보
        static sint32 GetBitRate(id_microphone microphone);

        /// @brief Channel정보 얻기
        /// @param microphone : 마이크ID
        /// @return Channel정보
        static sint32 GetChannel(id_microphone microphone);

        /// @brief SampleRate정보 얻기
        /// @param microphone : 마이크ID
        /// @return SampleRate정보
        static sint32 GetSampleRate(id_microphone microphone);

        /// @brief 적재된 사운드확인 및 포커싱
        /// @param microphone : 마이크ID
        /// @return 적재된 사운드 존재시 true
        static bool TryNextSound(id_microphone microphone);

        /// @brief 포커싱된 사운드데이터 반환
        /// @param microphone : 마이크ID
        /// @param count : 사운드데이터의 전체수량(채널수 * 코드량)
        /// @param channel : 사운드데이터의 채널수
        /// @param timems : 사운드데이터 발생시각
        /// @return 사운드데이터(-1 ~ 1)
        /// @see TryNextSound
        static const float* GetSoundData(id_microphone microphone, sint32* count = nullptr, sint32* channel = nullptr, uint64* timems = nullptr);
    };
};

class Calc
{
public:
    static sint32 XAlignCode(UIAlign align);
    static sint32 YAlignCode(UIAlign align);
    static Point AlignedPoint(UIAlign align, float w, float h, float dx, float dy);
    static Rect AlignedRect(UIAlign align, float w, float h, float dw, float dh);
};

}
