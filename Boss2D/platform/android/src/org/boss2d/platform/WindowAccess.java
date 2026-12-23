package org.boss2d.platform;

import android.accessibilityservice.AccessibilityService;
import android.accessibilityservice.GestureDescription;
import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.graphics.*;
import android.os.*;
import android.view.*;
import android.view.accessibility.*;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebView;
import android.widget.*;
import java.io.*;
import java.lang.ref.WeakReference;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.util.*;
import java.util.concurrent.*;
import org.json.*;

/**
 * User-enabled, local access to one selected split-screen window.
 * No event recording, display capture, networking or unattended session start.
 * Keep the service in the same process as the host Activity.
 */
public final class WindowAccess extends AccessibilityService {
    private static final Handler UI=new Handler(Looper.getMainLooper());
    private static volatile WindowAccess service;
    private static volatile WeakReference<Activity> host=new WeakReference<>(null);
    private static volatile boolean visible;
    private static volatile Class<?> hostType;
    private static volatile Session active;
    private static volatile Target selected;
    private static Application app;
    private static int sequence;
    private static final int MAX_PIXELS=8_000_000, MAX_NODES=256;

    private static void require(boolean ok,String message) {
        if(!ok) throw new IllegalStateException(message);
    }
    private static long now(){return SystemClock.elapsedRealtime();}
    private static boolean valid(Activity a) {
        return a!=null && a==host.get() && visible && !a.isDestroyed() && !a.isFinishing();
    }
    private static String utf8(byte[] bytes) {
        require(bytes!=null && bytes.length<=16384,"문자열 길이가 잘못되었습니다");
        String value=new String(bytes,StandardCharsets.UTF_8);
        require(value.indexOf('\0')<0 && Arrays.equals(bytes,value.getBytes(StandardCharsets.UTF_8)),"문자열 형식이 잘못되었습니다");
        return value;
    }
    public static synchronized void initialize(Activity activity) {
        if(activity==null || activity.isFinishing() || activity.isDestroyed()) return;
        if(app==null) {
            app=activity.getApplication();
            app.registerActivityLifecycleCallbacks(new ActivityLifecycleCallbacks());
        }
        if(activity!=host.get()) {
            revoke();
            host=new WeakReference<>(activity);
            hostType=activity.getClass();
            visible=true;
        }
    }
    private static final class ActivityLifecycleCallbacks implements Application.ActivityLifecycleCallbacks {
        public void onActivityStarted(Activity a){
            if(a.getClass()==hostType) {initialize(a);visible=true;}
        }
        public void onActivityStopped(Activity a){if(a==host.get()){visible=false;revoke();}}
        public void onActivityDestroyed(Activity a){if(a==host.get()){visible=false;revoke();host.clear();}}
        public void onActivityCreated(Activity a,Bundle b){}
        public void onActivitySaveInstanceState(Activity a,Bundle b){}
        public void onActivityResumed(Activity a){}
        public void onActivityPaused(Activity a){}
    }
    @Override protected void onServiceConnected(){service=this;}
    @Override public void onAccessibilityEvent(AccessibilityEvent event){} // Never consume event text.
    @Override public void onInterrupt(){if(service==this) revoke();}
    private void disconnect(){if(service==this){service=null;revoke();}}
    @Override public boolean onUnbind(Intent intent){disconnect();return super.onUnbind(intent);}
    @Override public void onDestroy(){disconnect();super.onDestroy();}

    private static void notice(Activity a,String message) {
        UI.post(()->{if(valid(a)) Toast.makeText(a,message,Toast.LENGTH_LONG).show();});
    }
    private static boolean available(){return Build.VERSION.SDK_INT>=30 && service!=null;}
    private static synchronized void revoke() {
        if(active!=null) active.stop();
        selected=null;
    }

    private static boolean below(File root,File file) throws IOException {
        return root!=null && file.getPath().startsWith(root.getCanonicalPath()+File.separator);
    }
    // Only the generated map directly inside an app's K1QC directory needs scripts.
    private static boolean programFolder(File dir) throws IOException {
        if(dir==null || !dir.getName().matches("[A-Za-z0-9_]+(?:\\.[A-Za-z0-9_]+)*")
                || !dir.equals(dir.getCanonicalFile()) || !dir.isDirectory()) return false;
        File files=app.getFilesDir(), external=app.getExternalFilesDir(null);
        return (files!=null && new File(files.getCanonicalFile(),"ZayApp/k1qc").equals(dir.getParentFile()))
                || (external!=null && new File(external.getCanonicalFile(),"ZayApp/k1qc").equals(dir.getParentFile()));
    }
    private static final String RUN_ID="[A-Za-z0-9_-]{1,128}";
    private static final String SCREEN_PNG="S[0-9]{3}\\.png";
    public static void openLocalHtml(byte[] pathData) {
        String path=utf8(pathData);
        if(path.startsWith("Q:/")) path=path.substring(2);
        Activity activity=host.get();
        require(activity!=null && !activity.isDestroyed() && !activity.isFinishing() && app!=null
                && path.startsWith("/") && path.endsWith(".html"),"로컬 문서 경로 오류");
        try {
            File document=new File(path);
            require(document.equals(document.getCanonicalFile())
                    && (below(app.getFilesDir(),document) || below(app.getExternalFilesDir(null),document))
                    && document.isFile(),"로컬 문서 접근 오류");
            long size=document.length();
            require(size<=16*1024*1024L,"로컬 문서 크기 오류");
            File folder=document.getParentFile();
            boolean map="flowmap.html".equals(document.getName()) && programFolder(folder);
            boolean report="report.html".equals(document.getName());
            boolean linkToMap=report && folder.getName().matches(RUN_ID) && programFolder(folder.getParentFile());
            String html;
            try(InputStream stream=Files.newInputStream(document.toPath(),LinkOption.NOFOLLOW_LINKS)) {
                byte[] content=new byte[(int)size];
                new DataInputStream(stream).readFully(content);
                html=new String(content,StandardCharsets.UTF_8);
            }
            activity.runOnUiThread(()->{
                if(activity.isDestroyed() || activity.isFinishing()) return;
                WebView view=new WebView(activity);
                view.getSettings().setAllowFileAccess(false);
                view.getSettings().setAllowContentAccess(false);
                view.getSettings().setBlockNetworkLoads(true);
                view.getSettings().setJavaScriptCanOpenWindowsAutomatically(false);
                view.getSettings().setJavaScriptEnabled(map);
                // 문서마다 가상 주소를 분리해 이름이 같은 이전 보고서의 그림을 재사용하지 않는다.
                final String base="https://"+UUID.randomUUID()+".invalid/";
                view.setWebViewClient(new android.webkit.WebViewClient(){
                    @Override public boolean shouldOverrideUrlLoading(WebView web,WebResourceRequest req){
                        // Keep the report script-free. A tapped ../flowmap.html opens
                        // a fresh viewer after checking the same program's file again.
                        if(linkToMap && req.isForMainFrame() && req.hasGesture()
                                && "GET".equals(req.getMethod()) && (base+"flowmap.html").equals(req.getUrl().toString())) {
                            File target=new File(folder.getParentFile(),"flowmap.html");
                            try { openLocalHtml(target.getPath().getBytes(StandardCharsets.UTF_8)); }
                            catch(RuntimeException e) { notice(activity,"플로우맵을 열 수 없습니다."); }
                        }
                        return true;
                    }
                    @Override public WebResourceResponse shouldInterceptRequest(WebView web,WebResourceRequest req){
                        String url=req.getUrl().toString();
                        if((map || report) && !req.isForMainFrame() && "GET".equals(req.getMethod()) && url.startsWith(base)) {
                            String name=url.substring(base.length());
                            if(name.matches(map ? RUN_ID+"/"+SCREEN_PNG : SCREEN_PNG)) {
                                File image=new File(folder,name);
                                try {
                                    if(image.equals(image.getCanonicalFile()) && image.isFile())
                                        return new WebResourceResponse("image/png",null,200,"OK",
                                                Collections.singletonMap("Cache-Control","no-store"),
                                                Files.newInputStream(image.toPath(),LinkOption.NOFOLLOW_LINKS));
                                } catch(IOException | SecurityException | UnsupportedOperationException ignored) {}
                            }
                        }
                        // null을 반환하면 WebView가 주소를 직접 열 수 있으므로 미허용 요청은 여기서 끝낸다.
                        return new WebResourceResponse("text/plain","utf-8",404,"Not Found",Collections.emptyMap(),null);
                    }
                });
                view.loadDataWithBaseURL(base+(map ? "flowmap.html" : "report.html"),html,"text/html","utf-8",null);
                AlertDialog dlg=new AlertDialog.Builder(activity).setView(view).setPositiveButton("닫기",null).create();
                dlg.setOnDismissListener(v->view.destroy());
                dlg.show();
            });
        } catch(IOException e){throw new IllegalStateException("문서를 열 수 없습니다");}
    }

    private static final class Target {
        final WindowAccess owner;
        final String pkg;
        final int id;
        final Rect rect;
        Target(WindowAccess s,String name,int window,Rect area){owner=s;pkg=name;id=window;rect=area;}
    }
    private static final class Pane {
        final Target target;
        final AccessibilityNodeInfo root;
        Pane(Target t,AccessibilityNodeInfo n){target=t;root=n;}
    }
    private static boolean sensitive(String value) {
        String name=value.toLowerCase(Locale.ROOT);
        for(String term:new String[]{"bank","pay","wallet","finance","password","authenticator","credential",
                "permissioncontroller","packageinstaller","은행","뱅크","증권","페이","결제","비밀번호","송금","인증번호"})
            if(name.contains(term)) return true;
        return false;
    }
    private static void eligible(String pkg) {
        String error="일반 테스트 앱 하나만 나란히 여세요.";
        require(pkg.matches("[A-Za-z][A-Za-z0-9_]*(\\.[A-Za-z0-9_]+)+") && !pkg.startsWith("com.android.")
                && !pkg.startsWith("com.google.android.") && !sensitive(pkg),error);
        PackageManager pm=app.getPackageManager();
        try {
            ApplicationInfo info=pm.getApplicationInfo(pkg,0);
            require(info.enabled && (info.flags&(ApplicationInfo.FLAG_SYSTEM|ApplicationInfo.FLAG_UPDATED_SYSTEM_APP))==0
                    && pm.getLaunchIntentForPackage(pkg)!=null && !sensitive(info.loadLabel(pm).toString()),error);
        } catch(PackageManager.NameNotFoundException ex){throw new IllegalStateException(error);}
    }
    @SuppressWarnings("deprecation")
    private static void release(AccessibilityNodeInfo node) {
        if(node!=null && Build.VERSION.SDK_INT<33) node.recycle();
    }
    private static boolean overlaps(Region region,Rect area) {
        return !region.quickReject(area) && new Region(region).op(area,Region.Op.INTERSECT);
    }
    // Inspect only the foreground display. Do not enumerate installed apps or open a target.
    @SuppressWarnings("deprecation")
    private static Pane inspect(Target expected) {
        Activity a=host.get();
        WindowAccess s=service;
        require(Build.VERSION.SDK_INT>=30 && s!=null && valid(a) && a.isInMultiWindowMode()
                && a.getDisplay()!=null && a.getDisplay().getDisplayId()==Display.DEFAULT_DISPLAY
                && a.getSystemService(PowerManager.class).isInteractive()
                && !a.getSystemService(KeyguardManager.class).isKeyguardLocked(),"잠금 해제 후 두 앱을 분할 화면으로 여세요.");
        List<AccessibilityWindowInfo> windows=s.getWindows();
        AccessibilityWindowInfo external=null,local=null;
        AccessibilityNodeInfo root=null;
        String pkg=null;
        Rect area=new Rect(),ours=new Rect();
        try {
            for(AccessibilityWindowInfo window:windows) {
                int type=window.getType();
                require(type!=AccessibilityWindowInfo.TYPE_INPUT_METHOD,"화면 키보드를 닫으세요.");
                if(type!=AccessibilityWindowInfo.TYPE_APPLICATION) {
                    require(!window.isFocused(),"시스템 창을 닫으세요.");
                    continue;
                }
                require(!window.isInPictureInPictureMode(),"작은 화면을 닫으세요.");
                AccessibilityNodeInfo node=window.getRoot();
                try {
                    require(node!=null && node.isVisibleToUser() && node.getPackageName()!=null,"앱의 화면 정보를 확인할 수 없습니다.");
                    String name=node.getPackageName().toString();
                    if(name.equals(a.getPackageName())) {
                        require(local==null,"테스트 창의 팝업을 닫으세요.");
                        local=window;
                        local.getBoundsInScreen(ours);
                    } else {
                        require(external==null,"테스트 앱 하나만 열고 팝업을 닫으세요.");
                        external=window;
                        external.getBoundsInScreen(area);
                        pkg=name;
                        root=node;
                        node=null;
                    }
                } finally {release(node);}
            }
            require(local!=null && external!=null && (local.isFocused() || external.isFocused())
                    && !Rect.intersects(ours,area),"두 앱을 나란히 열고 다시 시도하세요.");
            WindowMetrics metrics=a.getWindowManager().getMaximumWindowMetrics();
            Rect display=metrics.getBounds(),usable=new Rect(display);
            usable.inset(metrics.getWindowInsets().getInsetsIgnoringVisibility(
                    WindowInsets.Type.systemBars()|WindowInsets.Type.displayCutout()));
            require(display.contains(area) && area.intersect(usable) && ours.intersect(usable),"창 위치를 확인하세요.");
            int edge=Math.max(4,Math.round(8*a.getResources().getDisplayMetrics().density));
            area.inset(edge,edge);
            ours.inset(edge,edge);
            require(!ours.isEmpty() && area.width()>=128 && area.width()<=16384 && area.height()>=128
                    && area.height()<=16384 && (long)area.width()*area.height()<=MAX_PIXELS,"테스트 영역 크기를 조정하세요.");
            for(AccessibilityWindowInfo win:windows) {
                if(win==local || win==external) continue;
                Region region=new Region();
                win.getRegionInScreen(region);
                require((win.getLayer()<=external.getLayer() || !overlaps(region,area))
                        && (win.getLayer()<=local.getLayer() || !overlaps(region,ours)),"화면을 덮은 창을 닫으세요.");
            }
            if(expected==null) eligible(pkg);
            else require(expected.owner==s && expected.pkg.equals(pkg) && expected.id==external.getId()
                    && expected.rect.equals(area),"선택한 대상 창이 변경되었습니다.");
            require(s==service && valid(a),"접근성 서비스 또는 호스트가 종료되었습니다.");
            Pane pane=new Pane(expected!=null?expected:new Target(s,pkg,external.getId(),area),root);
            root=null;
            return pane;
        } finally {
            release(root);
            if(Build.VERSION.SDK_INT<33) for(AccessibilityWindowInfo window:windows) window.recycle();
        }
    }
    public static byte[] targetName() {
        Activity a=host.get();
        if(!valid(a) || active!=null) return new byte[0];
        if(!available()) return new byte[0];
        try {
            Pane p=inspect(null);
            release(p.root);
            synchronized(WindowAccess.class) {
                if(active!=null || !valid(a) || p.target.owner!=service) return new byte[0];
                selected=p.target;
            }
            return p.target.pkg.getBytes(StandardCharsets.UTF_8);
        } catch(RuntimeException e) {
            selected=null;
            notice(a,e instanceof IllegalStateException?e.getMessage():"대상 창을 확인할 수 없습니다.");
            return new byte[0];
        }
    }
    private static boolean await(CountDownLatch latch) {
        try {return latch.await(1500,TimeUnit.MILLISECONDS);}
        catch(InterruptedException e){Thread.currentThread().interrupt();return false;}
    }
    private static final class Session {
        final Target target;
        final int token;
        final long expires=now()+30*60_000;
        volatile boolean cancelled;
        Snapshot captured;
        boolean listed;
        Session(Target t,int id){target=t;token=id;}
        void stop() {cancelled=true;}
    }
    public static boolean stopped() {
        Session s=active;
        if(s==null) return false;
        if(s.target.owner!=service || !valid(host.get()) || now()>=s.expires) s.stop();
        return s.cancelled;
    }
    private static Session check(int token) {
        Session s=active;
        require(s!=null && s.token==token && !stopped() && active==s,"테스트가 종료되었습니다.");
        return s;
    }
    // Call from a worker only after the user selects the listed package and presses Play.
    public static int begin(byte[] identity) {
        if(Looper.myLooper()==Looper.getMainLooper()) return 0;
        Session s;
        synchronized(WindowAccess.class) {
            Target t=selected;
            if(t==null || t.owner!=service || active!=null || !valid(host.get())
                    || !t.pkg.equals(utf8(identity)) || sequence==Integer.MAX_VALUE) return 0;
            active=s=new Session(t,++sequence);
        }
        try {
            release(inspect(s.target).root);
            return check(s.token).token;
        } catch(RuntimeException e){end(s.token);return 0;}
    }
    public static synchronized void end(int token) {
        if(active!=null && active.token==token){active.stop();active=null;}
    }
    public static int[] bounds(int token) {
        Session s=check(token);
        release(inspect(s.target).root);
        Rect r=check(token).target.rect;
        return new int[]{r.left,r.top,r.right,r.bottom};
    }
    // Local navigation only. Neither free-form text nor field values cross the JNI boundary.
    private static final Set<String> NAVIGATION=new HashSet<>(Arrays.asList(
            "홈","목록","목록 보기","상세","상세 보기","메뉴","처음으로","뒤로 가기","뒤로","이전 페이지","다음 페이지",
            "home","list","details","menu","back","navigate up","previous page","next page"));
    private static final Set<String> LISTS=new HashSet<>(Arrays.asList(
            "android.widget.ScrollView","android.widget.ListView","androidx.recyclerview.widget.RecyclerView"));
    private static final class Node {
        static final int TAP=1, FORWARD=2, BACKWARD=4;
        final Rect box;
        final String label;
        final int flags;
        Node(Rect area,String name,int actions){box=area;label=name;flags=actions;}
        boolean same(Node b){return flags==b.flags && box.equals(b.box) && label.equals(b.label);}
        boolean matches(int kind,int x,int y,int x2,int y2) {
            if(x!=x2 || x!=box.centerX()) return false;
            int center=box.centerY(),delta=box.height()/4;
            if(kind==0) return (flags&TAP)!=0 && y==center && y==y2;
            if(kind!=1 || delta<24) return false;
            return ((flags&FORWARD)!=0 && y==center+delta && y2==center-delta)
                    || ((flags&BACKWARD)!=0 && y==center-delta && y2==center+delta);
        }
    }
    private static String label(CharSequence value) {
        require(value==null || value.length()<=128,"긴 설명이 포함된 컨트롤입니다.");
        String name=value==null?"":value.toString().trim();
        String lower=name.toLowerCase(Locale.ROOT);
        require(!sensitive(lower) && !lower.contains("로그인") && !lower.contains("login")
                && !lower.contains("sign in") && !lower.contains("checkout"),"민감한 화면에서는 입력할 수 없습니다.");
        return name;
    }
    private static final class Snapshot {
        final ArrayList<Node> nodes=new ArrayList<>();
        final int mask;
        final long created=now();
        int shape=1,visibleCount;
        Snapshot(int percent){mask=percent;}
        void read(Target t,AccessibilityNodeInfo n,Rect allowed) {
            require(!n.isPassword() && !(n.isFocused() && n.isEditable())
                    && (Build.VERSION.SDK_INT<34 || !n.isAccessibilityDataSensitive()),"민감한 정보가 있는 화면입니다.");
            if(!n.isVisibleToUser()) return;
            require(t.pkg.contentEquals(String.valueOf(n.getPackageName())) && n.getWindowId()==t.id,
                    "다른 앱의 컨트롤이 포함되어 있습니다.");
            Rect b=new Rect();
            n.getBoundsInScreen(b);
            if(!Rect.intersects(allowed,b) || n.isEditable()) return;
            String type=String.valueOf(n.getClassName());
            int flags=0;
            String name="";
            if(n.isEnabled() && n.isClickable() && !n.isCheckable() && !n.isSelected() && !n.isLongClickable()
                    && allowed.contains(b) && b.width()>=16 && b.height()>=16) {
                String text=label(n.getText()),description=label(n.getContentDescription());
                String candidate=text.isEmpty()?description:text;
                if((description.isEmpty() || text.isEmpty() || description.equalsIgnoreCase(text))
                        && NAVIGATION.contains(candidate.toLowerCase(Locale.ROOT))) {
                    name=candidate;
                    flags=Node.TAP;
                }
            } else if(n.isEnabled() && n.isScrollable() && !n.isClickable() && LISTS.contains(type)) {
                if(n.getActionList().contains(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_FORWARD)) flags|=Node.FORWARD;
                if(n.getActionList().contains(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_BACKWARD)) flags|=Node.BACKWARD;
            }
            b.intersect(allowed);
            b.offset(-t.rect.left,-t.rect.top);
            AccessibilityNodeInfo.CollectionItemInfo item=n.getCollectionItemInfo();
            shape=31*shape+Objects.hash(type,b,flags,name,n.isSelected(),n.isEnabled(),item==null?-1:item.getRowIndex());
            ++visibleCount;
            if(flags!=0 && b.width()>=16 && (flags==Node.TAP || b.height()>=96)) {
                require(nodes.size()<MAX_NODES,"컨트롤이 너무 많습니다.");
                nodes.add(new Node(b,name,flags));
            }
        }
        boolean same(Snapshot b) {
            if(shape!=b.shape || visibleCount!=b.visibleCount || nodes.size()!=b.nodes.size()) return false;
            for(int i=0;i<nodes.size();++i) if(!nodes.get(i).same(b.nodes.get(i))) return false;
            return true;
        }
        // Encode a structural map in the platform's RGB format. The first visible
        // strip identifies the layout. Remaining rectangles show usable controls.
        byte[] map(int width,int height) {
            ByteBuffer buffer=ByteBuffer.allocate(8+width*height*3).order(ByteOrder.nativeOrder());
            buffer.putInt(width).putInt(height);
            byte[] bytes=buffer.array();
            for(Node node:nodes) {
                Rect b=node.box;
                byte color=(byte)((node.flags&Node.TAP)!=0?210:80+node.flags*12);
                for(int y=b.top;y<b.bottom;++y)
                    Arrays.fill(bytes,8+(y*width+b.left)*3,8+(y*width+b.right)*3,color);
            }
            int top=height*mask/100;
            for(int y=top;y<top+(height-top)/8;++y)
                for(int bit=0;bit<32;++bit) {
                    byte value=(byte)(((shape>>>bit)&1)==0?24:242);
                    Arrays.fill(bytes,8+(y*width+bit*width/32)*3,8+(y*width+(bit+1)*width/32)*3,value);
                }
            return bytes;
        }
    }
    private static Snapshot scan(Session s,int mask) {
        require(mask>=0 && mask<=50,"영역 설정 오류");
        Rect allowed=new Rect(s.target.rect);
        allowed.top+=allowed.height()*mask/100;
        Snapshot snap=new Snapshot(mask);
        ArrayDeque<AccessibilityNodeInfo> pending=new ArrayDeque<>();
        // A fresh tree prevents dispatch to a cached control after a transition.
        if(Build.VERSION.SDK_INT>=33) s.target.owner.clearCache();
        pending.add(inspect(s.target).root);
        int budget=1024;
        try {
            while(!pending.isEmpty()) {
                check(s.token);
                AccessibilityNodeInfo n=pending.removeFirst();
                try {
                    if(Build.VERSION.SDK_INT<33 && (n.isClickable() || n.isScrollable()))
                        require(n.refresh(),"컨트롤을 다시 확인할 수 없습니다.");
                    snap.read(s.target,n,allowed);
                    int count=n.getChildCount();
                    require(count<=budget,"화면 구조가 너무 복잡합니다.");
                    budget-=count;
                    for(int i=0;i<count;++i) {
                        AccessibilityNodeInfo child=n.getChild(i);
                        require(child!=null,"화면 구조가 변경되었습니다.");
                        pending.addLast(child);
                    }
                } finally {release(n);}
            }
            require(snap.visibleCount>1 || !snap.nodes.isEmpty(),"접근 가능한 컨트롤이 없습니다.");
            return snap;
        } finally {while(!pending.isEmpty()) release(pending.removeFirst());}
    }
    public static byte[] capture(int token,int mask) {
        Session s=check(token);
        synchronized(s) {
            s.captured=null;
            s.listed=false;
            Snapshot snapshot=scan(s,mask);
            byte[] map=snapshot.map(s.target.rect.width(),s.target.rect.height());
            release(inspect(s.target).root);
            check(token);
            s.captured=snapshot;
            return map;
        }
    }
    public static byte[] nodeData(int token) throws JSONException {
        Session s=check(token);
        synchronized(s) {
            require(s.captured!=null,"화면을 먼저 확인하세요.");
            JSONArray data=new JSONArray();
            for(Node n:s.captured.nodes) {
                Rect b=n.box;
                data.put(new JSONObject().put("label",n.label).put("left",b.left).put("top",b.top)
                        .put("right",b.right).put("bottom",b.bottom).put("clickable",(n.flags&Node.TAP)!=0)
                        .put("scrollForward",(n.flags&Node.FORWARD)!=0).put("scrollBackward",(n.flags&Node.BACKWARD)!=0));
            }
            s.listed=true;
            return data.toString().getBytes(StandardCharsets.UTF_8);
        }
    }
    // A controller can request one exact gesture on a recently enumerated control.
    // This method never selects the next gesture and never waits on Android's UI thread.
    public static void perform(int token,int kind,int x,int y,int x2,int y2) {
        require(Looper.myLooper()!=Looper.getMainLooper(),"작업 스레드가 필요합니다.");
        Session s=check(token);
        synchronized(s) {
            Snapshot before=s.captured;
            s.captured=null;
            require(before!=null && s.listed,"화면과 컨트롤을 먼저 확인하세요.");
            s.listed=false;
            int matches=0;
            for(Node node:before.nodes) if(node.matches(kind,x,y,x2,y2)) ++matches;
            require(matches==1,"확인한 단일 컨트롤에만 입력할 수 있습니다.");
            require(before.same(scan(s,before.mask)),"입력 직전에 화면이 변경되었습니다.");
            Rect r=s.target.rect;
            Path path=new Path();
            path.moveTo(r.left+x,r.top+y);
            if(kind==1) path.lineTo(r.left+x2,r.top+y2);
            GestureDescription gesture=new GestureDescription.Builder()
                    .addStroke(new GestureDescription.StrokeDescription(path,0,kind==1?180:60)).build();
            CountDownLatch complete=new CountDownLatch(1);
            boolean[] success={false};
            GestureResultCallback callback=new GestureResultCallback(){
                @Override public void onCompleted(GestureDescription g){success[0]=true;complete.countDown();}
                @Override public void onCancelled(GestureDescription g){complete.countDown();}
            };
            release(inspect(s.target).root);
            require(now()-before.created<=2000,"입력 직전 확인 시간이 만료되었습니다.");
            check(token);
            if(!s.target.owner.dispatchGesture(gesture,callback,UI) || !await(complete) || !success[0]) {
                s.stop();
                throw new IllegalStateException("입력이 취소되었거나 대상이 응답하지 않습니다.");
            }
            check(token);
        }
    }
}
