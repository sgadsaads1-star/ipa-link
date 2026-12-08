// MafiaII-AR: Arabic UI for the Mafia II iOS port launcher.
// Swaps the Russian launcher strings for Arabic right before UIKit shows them.
// Plain C over the Objective-C runtime, so it builds without the iOS SDK.
#include <stddef.h>  /* freestanding */

#include <stdbool.h>


typedef struct objc_object *id;
typedef struct objc_class *Class;
typedef struct objc_selector *SEL;
typedef struct objc_method *Method;
typedef void (*IMP)(void);

extern Class objc_getClass(const char *);
extern Class object_getClass(id);
extern SEL sel_registerName(const char *);
extern Method class_getInstanceMethod(Class, SEL);
extern IMP method_setImplementation(Method, IMP);
extern void objc_msgSend(void);
extern id objc_retain(id);
extern const char *class_getName(Class);
extern void *dlopen(const char *, int);
extern void *_NSConcreteGlobalBlock[];

#include "table.h"
#define M(ret, ...) ((ret (*)(__VA_ARGS__))objc_msgSend)
static int strncmp_(const char *a, const char *b, int n) {
    for (int i = 0; i < n; i++) { if (a[i] != b[i]) return 1; if (!a[i]) return 1; } return 0; }   // static const char *const AR_TABLE[] = { ru, ar, ru, ar, ..., 0 };

#define MSG(ret, ...) ((ret (*)(__VA_ARGS__))objc_msgSend)

static Class NSStringC, NSMutableDictC;
static SEL s_utf8, s_str, s_repl, s_isKind, s_objFor, s_setObj, s_dict;
static id cache, exact;
static id keys[512], vals[512];
static int nkeys;

static bool has_cyrillic(const char *p) {
    for (; p && *p; p++) if (((unsigned char)*p == 0xD0 || (unsigned char)*p == 0xD1)) return true;
    return false;
}

static id ns(const char *c) {
    return objc_retain(MSG(id, Class, SEL, const char *)(NSStringC, s_str, c));
}

// Returns the Arabic version of an NSString, or the same object if nothing to do.
static id tr(id s) {
    if (!s || !nkeys) return s;
    if (!MSG(bool, id, SEL, Class)(s, s_isKind, NSStringC)) return s;
    const char *u = MSG(const char *, id, SEL)(s, s_utf8);
    if (!has_cyrillic(u)) {
        id e = exact ? M(id, id, SEL, id)(exact, s_objFor, s) : 0;
        return e ? e : s;
    }
    id hit = MSG(id, id, SEL, id)(cache, s_objFor, s);
    if (hit) return hit;
    id out = s;
    for (int i = 0; i < nkeys; i++)   // table is sorted longest first
        out = MSG(id, id, SEL, id, id)(out, s_repl, keys[i], vals[i]);
    MSG(void, id, SEL, id, id)(cache, s_setObj, out, s);
    return out;
}

// --- hooks -------------------------------------------------------------
static IMP o_lblText, o_btnTitle, o_layerStr, o_attrInit, o_attrInit2, o_mattrInit, o_mattrInit2,
           o_alert, o_alertAct, o_action, o_vcTitle;

#undef MSG
#define CALL(o, ret, ...) ((ret (*)(__VA_ARGS__))(o))

static void hk_lblText(id self, SEL c, id t) { CALL(o_lblText, void, id, SEL, id)(self, c, tr(t)); }
static void hk_btnTitle(id self, SEL c, id t, unsigned long st) { CALL(o_btnTitle, void, id, SEL, id, unsigned long)(self, c, tr(t), st); }
static void hk_layerStr(id self, SEL c, id t) { CALL(o_layerStr, void, id, SEL, id)(self, c, tr(t)); }
static id hk_attrInit(id self, SEL c, id t, id a) { return CALL(o_attrInit, id, id, SEL, id, id)(self, c, tr(t), a); }
static id hk_attrInit2(id self, SEL c, id t) { return CALL(o_attrInit2, id, id, SEL, id)(self, c, tr(t)); }
static id hk_mattrInit(id self, SEL c, id t, id a) { return CALL(o_mattrInit, id, id, SEL, id, id)(self, c, tr(t), a); }
static id hk_mattrInit2(id self, SEL c, id t) { return CALL(o_mattrInit2, id, id, SEL, id)(self, c, tr(t)); }
static id hk_alert(id self, SEL c, id t, id m, long st) { return CALL(o_alert, id, id, SEL, id, id, long)(self, c, tr(t), tr(m), st); }
static id hk_alertAct(id self, SEL c, id t, long st, id h) { return CALL(o_alertAct, id, id, SEL, id, long, id)(self, c, tr(t), st, h); }
static id hk_action(id self, SEL c, id t, id img, id ident, id h) { return CALL(o_action, id, id, SEL, id, id, id, id)(self, c, tr(t), img, ident, h); }
static void hk_vcTitle(id self, SEL c, id t) { CALL(o_vcTitle, void, id, SEL, id)(self, c, tr(t)); }


// --- background download ----------------------------------------------
// While the app is on screen the port's own (fast) default URLSession downloads.
// When the app leaves the screen the running task is cancelled with resume data
// and continued in a background URLSession (nsurlsessiond keeps it going); when
// the app comes back it moves back the same way. The cancels we cause are hidden
// from the port so it does not show an error. A notification says when it is done.
static IMP o_session, o_finish, o_write, o_complete, o_cancelDl, o_invalidate;
static id g_ctrl, g_queue, g_fg, g_bg, g_task;
static id g_moved[8]; static int g_moved_n;
static bool g_internal, notif_ready;
static unsigned long g_bgid;

static bool is_import_controller(id obj) {
    if (!obj) return false;
    const char *n = class_getName(object_getClass(obj));
    for (const char *p = n; p && *p; p++)
        if (!strncmp_(p, "GameImportController", 20)) return true;
    return false;
}

struct blk_desc { unsigned long reserved, size; };
struct blk { void *isa; int flags, reserved; void *invoke; struct blk_desc *desc; };
static struct blk_desc g_desc = { 0, sizeof(struct blk) };
#define GLOBAL_BLOCK(name, fn) static struct blk name = { _NSConcreteGlobalBlock, 1 << 28, 0, (void *)fn, &g_desc }

static void auth_done(void *b, bool granted, id err) { (void)b; (void)granted; (void)err; }
GLOBAL_BLOCK(auth_block, auth_done);

static id notif_center(void) {
    if (!notif_ready) {
        dlopen("/System/Library/Frameworks/UserNotifications.framework/UserNotifications", 2);
        notif_ready = true;
    }
    Class c = objc_getClass("UNUserNotificationCenter");
    return c ? M(id, Class, SEL)(c, sel_registerName("currentNotificationCenter")) : 0;
}

static void notify(const char *title, const char *body) {
    id center = notif_center();
    Class C = objc_getClass("UNMutableNotificationContent"), R = objc_getClass("UNNotificationRequest"),
          S = objc_getClass("UNNotificationSound");
    if (!center || !C || !R) return;
    id content = M(id, Class, SEL)(C, sel_registerName("new"));
    M(void, id, SEL, id)(content, sel_registerName("setTitle:"), ns(title));
    M(void, id, SEL, id)(content, sel_registerName("setBody:"), ns(body));
    if (S) M(void, id, SEL, id)(content, sel_registerName("setSound:"), M(id, Class, SEL)(S, sel_registerName("defaultSound")));
    id req = M(id, Class, SEL, id, id, id)(R, sel_registerName("requestWithIdentifier:content:trigger:"),
                                          ns("mafia2.gamedata.done"), content, 0);
    M(void, id, SEL, id, id)(center, sel_registerName("addNotificationRequest:withCompletionHandler:"), req, 0);
}

static id app(void) {
    Class A = objc_getClass("UIApplication");
    return A ? M(id, Class, SEL)(A, sel_registerName("sharedApplication")) : 0;
}

static void remember_moved(id t) { g_moved[g_moved_n++ & 7] = objc_retain(t); }
static bool was_moved(id t) { for (int i = 0; i < 8; i++) if (g_moved[i] == t) return true; return false; }

static id bg_session(void) {
    if (g_bg) return g_bg;
    Class CFG = objc_getClass("NSURLSessionConfiguration"), S = objc_getClass("NSURLSession");
    if (!CFG || !S || !g_ctrl) return 0;
    id cfg = M(id, Class, SEL, id)(CFG, sel_registerName("backgroundSessionConfigurationWithIdentifier:"),
                                   ns("com.dedsec.mafia2.gamedata"));
    if (!cfg) return 0;
    M(void, id, SEL, bool)(cfg, sel_registerName("setSessionSendsLaunchEvents:"), true);
    M(void, id, SEL, bool)(cfg, sel_registerName("setDiscretionary:"), false);
    M(void, id, SEL, bool)(cfg, sel_registerName("setAllowsCellularAccess:"), true);
    g_internal = true;
    g_bg = objc_retain(M(id, Class, SEL, id, id, id)(S, sel_registerName("sessionWithConfiguration:delegate:delegateQueue:"),
                                                     cfg, g_ctrl, g_queue));
    g_internal = false;
    return g_bg;
}

// Continue the cancelled transfer in `session` (resume data if the server gave any).
static void continue_in(id session, id data, id old) {
    if (!session) return;
    id t = 0;
    if (data) t = M(id, id, SEL, id)(session, sel_registerName("downloadTaskWithResumeData:"), data);
    if (!t && old) {
        id req = M(id, id, SEL)(old, sel_registerName("originalRequest"));
        if (req) t = M(id, id, SEL, id)(session, sel_registerName("downloadTaskWithRequest:"), req);
    }
    if (t) { g_task = objc_retain(t); M(void, id, SEL)(t, sel_registerName("resume")); }
}

static id g_leaving;  // task being moved
static void to_bg_done(void *b, id data) {
    (void)b; continue_in(bg_session(), data, g_leaving);
    id a = app(); if (a && g_bgid) M(void, id, SEL, unsigned long)(a, sel_registerName("endBackgroundTask:"), g_bgid);
    g_bgid = 0;
}
static void to_fg_done(void *b, id data) { (void)b; continue_in(g_fg, data, g_leaving); }
GLOBAL_BLOCK(to_bg_block, to_bg_done);
GLOBAL_BLOCK(to_fg_block, to_fg_done);

static bool running(id t) { return t && M(long, id, SEL)(t, sel_registerName("state")) == 0; }

static bool g_in_bg;   // g_task belongs to g_bg
static void on_background(void *b, id note) {
    (void)b; (void)note;
    if (!running(g_task) || g_in_bg || !g_ctrl) return;
    id a = app();
    if (a) g_bgid = M(unsigned long, id, SEL, id)(a, sel_registerName("beginBackgroundTaskWithExpirationHandler:"), 0);
    g_leaving = g_task; remember_moved(g_task); g_in_bg = true;
    M(void, id, SEL, void *)(g_task, sel_registerName("cancelByProducingResumeData:"), &to_bg_block);
}
static void on_foreground(void *b, id note) {
    (void)b; (void)note;
    if (!running(g_task) || !g_in_bg || !g_fg) return;
    g_leaving = g_task; remember_moved(g_task); g_in_bg = false;
    M(void, id, SEL, void *)(g_task, sel_registerName("cancelByProducingResumeData:"), &to_fg_block);
}
GLOBAL_BLOCK(bg_obs, on_background);
GLOBAL_BLOCK(fg_obs, on_foreground);

static void observe_app(void) {
    static bool done; if (done) return; done = true;
    Class NC = objc_getClass("NSNotificationCenter");
    if (!NC) return;
    id c = M(id, Class, SEL)(NC, sel_registerName("defaultCenter"));
    SEL add = sel_registerName("addObserverForName:object:queue:usingBlock:");
    M(id, id, SEL, id, id, id, void *)(c, add, ns("UIApplicationDidEnterBackgroundNotification"), 0, 0, &bg_obs);
    M(id, id, SEL, id, id, id, void *)(c, add, ns("UIApplicationWillEnterForegroundNotification"), 0, 0, &fg_obs);
}

static id hk_session(id self, SEL c, id config, id delegate, id queue) {
    id s = CALL(o_session, id, id, SEL, id, id, id)(self, c, config, delegate, queue);
    if (!g_internal && is_import_controller(delegate)) {
        g_ctrl = delegate; g_queue = queue ? objc_retain(queue) : 0; g_fg = objc_retain(s);
        g_task = 0; g_in_bg = false;
        observe_app();
        id center = notif_center();
        if (center) M(void, id, SEL, unsigned long, void *)(center,
            sel_registerName("requestAuthorizationWithOptions:completionHandler:"), 6, &auth_block);
    }
    return s;
}

static void hk_write(id self, SEL c, id session, id task, long long a, long long b2, long long t) {
    if (!g_task || g_task != task) { if (!was_moved(task)) g_task = objc_retain(task); }
    g_in_bg = (session == g_bg && g_bg);
    CALL(o_write, void, id, SEL, id, id, long long, long long, long long)(self, c, session, task, a, b2, t);
}

static void hk_complete(id self, SEL c, id session, id task, id error) {
    if (error && was_moved(task)) return;   // our own move between sessions
    CALL(o_complete, void, id, SEL, id, id, id)(self, c, session, task, error);
}

static void hk_finish(id self, SEL c, id session, id task, id url) {
    CALL(o_finish, void, id, SEL, id, id, id)(self, c, session, task, url);
    g_task = 0;
    notify("Mafia II", "اكتمل تحميل بيانات اللعبة ✅ افتح اللعبة حتى يكمل فك الضغط");
}

static void hk_cancelDl(id self, SEL c) {
    if (g_task && g_in_bg) M(void, id, SEL)(g_task, sel_registerName("cancel"));
    g_task = 0; g_in_bg = false;
    CALL(o_cancelDl, void, id, SEL)(self, c);
}

static void hk_invalidate(id self, SEL c) {
    if (self == g_fg) g_fg = 0;
    if (self == g_bg) g_bg = 0;
    CALL(o_invalidate, void, id, SEL)(self, c);
}


// --- IPA Strong channel mark ---------------------------------------------
// launcher-mark.png (@3x) from the app bundle, semi-transparent in the lower-right
// corner, over the menu video / drawn city but under the launcher's menu.
static IMP o_launchLoad;
struct rect { double x, y, w, h; };
struct size { double w, h; };
static void hk_launchLoad(id self, SEL c) {
    CALL(o_launchLoad, void, id, SEL)(self, c);
    Class B = objc_getClass("NSBundle"), I = objc_getClass("UIImage"), IV = objc_getClass("UIImageView");
    if (!B || !I || !IV) return;
    id bundle = M(id, Class, SEL)(B, sel_registerName("mainBundle"));
    id path = M(id, id, SEL, id, id)(bundle, sel_registerName("pathForResource:ofType:"), ns("launcher-mark"), ns("png"));
    if (!path) return;
    id img = M(id, Class, SEL, id)(I, sel_registerName("imageWithContentsOfFile:"), path);
    if (!img) return;
    struct size px = M(struct size, id, SEL)(img, sel_registerName("size"));
    double w = px.w / 3, h = px.h / 3;
    id view = M(id, id, SEL)(self, sel_registerName("view"));
    struct rect b = M(struct rect, id, SEL)(view, sel_registerName("bounds"));
    id iv = M(id, id, SEL, id)(M(id, Class, SEL)(IV, sel_registerName("alloc")), sel_registerName("initWithImage:"), img);
    struct rect f = { b.w - w - 44, b.h - h - 52, w, h };
    M(void, id, SEL, struct rect)(iv, sel_registerName("setFrame:"), f);
    M(void, id, SEL, unsigned long)(iv, sel_registerName("setAutoresizingMask:"), 1 | 8);   // stays in the corner
    M(void, id, SEL, long)(iv, sel_registerName("setContentMode:"), 1);                  // aspect fit
    M(void, id, SEL, double)(iv, sel_registerName("setAlpha:"), 0.55);
    M(void, id, SEL, bool)(iv, sel_registerName("setUserInteractionEnabled:"), false);
    id subs = M(id, id, SEL)(view, sel_registerName("subviews"));
    unsigned long n = M(unsigned long, id, SEL)(subs, sel_registerName("count"));
    id anchor = 0;
    for (unsigned long i = 0; i < n; i++) {
        id v = M(id, id, SEL, unsigned long)(subs, sel_registerName("objectAtIndex:"), i);
        const char *cn = class_getName(object_getClass(v));
        for (const char *p = cn; *p; p++)
            if (!strncmp_(p, "MenuVideoView", 13) || !strncmp_(p, "LauncherCity", 12)) { anchor = v; break; }
    }
    if (anchor) M(void, id, SEL, id, id)(view, sel_registerName("insertSubview:aboveSubview:"), iv, anchor);
    else M(void, id, SEL, id)(view, sel_registerName("addSubview:"), iv);
}

static void hook(Class cls, const char *sel, IMP repl, IMP *orig) {
    if (!cls) return;
    Method m = class_getInstanceMethod(cls, sel_registerName(sel));
    if (m) *orig = method_setImplementation(m, repl);
}

__attribute__((constructor)) static void mafia_ar_init(void) {
    NSStringC = objc_getClass("NSString");
    NSMutableDictC = objc_getClass("NSMutableDictionary");
    if (!NSStringC || !NSMutableDictC) return;
    s_utf8 = sel_registerName("UTF8String");
    s_str = sel_registerName("stringWithUTF8String:");
    s_repl = sel_registerName("stringByReplacingOccurrencesOfString:withString:");
    s_isKind = sel_registerName("isKindOfClass:");
    s_objFor = sel_registerName("objectForKey:");
    s_setObj = sel_registerName("setObject:forKey:");
    s_dict = sel_registerName("dictionary");
    cache = objc_retain(M(id, Class, SEL)(NSMutableDictC, s_dict));
    for (int i = 0; AR_TABLE[2 * i] && i < 512; i++) {
        keys[i] = ns(AR_TABLE[2 * i]);
        vals[i] = ns(AR_TABLE[2 * i + 1]);
        nkeys = i + 1;
    }
    exact = objc_retain(M(id, Class, SEL)(NSMutableDictC, s_dict));
    for (int i = 0; AR_EXACT[2 * i]; i++)
        M(void, id, SEL, id, id)(exact, s_setObj, ns(AR_EXACT[2 * i + 1]), ns(AR_EXACT[2 * i]));
    Class lbl = objc_getClass("UILabel"), btn = objc_getClass("UIButton"), layer = objc_getClass("CATextLayer");
    Class ca = objc_getClass("NSConcreteAttributedString"), cma = objc_getClass("NSConcreteMutableAttributedString");
    Class alert = objc_getClass("UIAlertController"), act = objc_getClass("UIAlertAction"), uia = objc_getClass("UIAction");
    Class vc = objc_getClass("UIViewController");
    hook(lbl, "setText:", (IMP)hk_lblText, &o_lblText);
    hook(btn, "setTitle:forState:", (IMP)hk_btnTitle, &o_btnTitle);
    hook(layer, "setString:", (IMP)hk_layerStr, &o_layerStr);
    hook(ca, "initWithString:attributes:", (IMP)hk_attrInit, &o_attrInit);
    hook(ca, "initWithString:", (IMP)hk_attrInit2, &o_attrInit2);
    hook(cma, "initWithString:attributes:", (IMP)hk_mattrInit, &o_mattrInit);
    hook(cma, "initWithString:", (IMP)hk_mattrInit2, &o_mattrInit2);
    if (alert) hook(object_getClass((id)alert), "alertControllerWithTitle:message:preferredStyle:", (IMP)hk_alert, &o_alert);
    if (act) hook(object_getClass((id)act), "actionWithTitle:style:handler:", (IMP)hk_alertAct, &o_alertAct);
    if (uia) hook(object_getClass((id)uia), "actionWithTitle:image:identifier:handler:", (IMP)hk_action, &o_action);
    hook(vc, "setTitle:", (IMP)hk_vcTitle, &o_vcTitle);
    Class sess = objc_getClass("NSURLSession");
    if (sess) {
        hook(object_getClass((id)sess), "sessionWithConfiguration:delegate:delegateQueue:", (IMP)hk_session, &o_session);
        hook(sess, "invalidateAndCancel", (IMP)hk_invalidate, &o_invalidate);
    }
    Class lc = objc_getClass("_TtC7MafiaII18LauncherController");
    if (!lc) lc = objc_getClass("MafiaII.LauncherController");
    hook(lc, "viewDidLoad", (IMP)hk_launchLoad, &o_launchLoad);
    Class gic = objc_getClass("_TtC7MafiaII20GameImportController");
    if (!gic) gic = objc_getClass("MafiaII.GameImportController");
    hook(gic, "URLSession:downloadTask:didFinishDownloadingToURL:", (IMP)hk_finish, &o_finish);
    hook(gic, "URLSession:downloadTask:didWriteData:totalBytesWritten:totalBytesExpectedToWrite:", (IMP)hk_write, &o_write);
    hook(gic, "URLSession:task:didCompleteWithError:", (IMP)hk_complete, &o_complete);
    hook(gic, "cancelDownload", (IMP)hk_cancelDl, &o_cancelDl);
}
