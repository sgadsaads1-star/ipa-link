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
// The port downloads its game data with a default URLSession, which iOS pauses
// once the app leaves the screen. For the GameImportController's session only,
// swap in a background configuration so nsurlsessiond keeps downloading, and
// post a local notification when the file is done.
static IMP o_session, o_finish;
static int bg_count;
static bool notif_ready;

static bool is_import_controller(id obj) {
    if (!obj) return false;
    const char *n = class_getName(object_getClass(obj));
    for (const char *p = n; p && *p; p++)
        if (!strncmp_(p, "GameImportController", 20)) return true;
    return false;
}

struct blk_desc { unsigned long reserved, size; };
struct blk { void *isa; int flags, reserved; void *invoke; struct blk_desc *desc; };
static void auth_done(void *b, bool granted, id err) { (void)b; (void)granted; (void)err; }
static struct blk_desc auth_desc = { 0, sizeof(struct blk) };
static struct blk auth_block = { _NSConcreteGlobalBlock, 1 << 28, 0, (void *)auth_done, &auth_desc };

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

static id hk_session(id self, SEL c, id config, id delegate, id queue) {
    Class CFG = objc_getClass("NSURLSessionConfiguration");
    if (CFG && is_import_controller(delegate)) {
        char ident[64] = "com.dedsec.mafia2.gamedata";
        if (bg_count++) { int n = bg_count, i = 26; ident[i++] = '.'; char t[8]; int k = 0;
            while (n && k < 7) { t[k++] = '0' + n % 10; n /= 10; } while (k) ident[i++] = t[--k]; ident[i] = 0; }
        id bg = M(id, Class, SEL, id)(CFG, sel_registerName("backgroundSessionConfigurationWithIdentifier:"), ns(ident));
        if (bg) {
            M(void, id, SEL, bool)(bg, sel_registerName("setSessionSendsLaunchEvents:"), true);
            M(void, id, SEL, bool)(bg, sel_registerName("setDiscretionary:"), false);
            M(void, id, SEL, bool)(bg, sel_registerName("setAllowsCellularAccess:"), true);
            config = bg;
        }
        id center = notif_center();
        if (center) M(void, id, SEL, unsigned long, void *)(center,
            sel_registerName("requestAuthorizationWithOptions:completionHandler:"), 6, &auth_block);
    }
    return CALL(o_session, id, id, SEL, id, id, id)(self, c, config, delegate, queue);
}

static void hk_finish(id self, SEL c, id session, id task, id url) {
    CALL(o_finish, void, id, SEL, id, id, id)(self, c, session, task, url);
    notify("Mafia II", "اكتمل تحميل بيانات اللعبة ✅ افتح اللعبة حتى يكمل فك الضغط");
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
    if (sess) hook(object_getClass((id)sess), "sessionWithConfiguration:delegate:delegateQueue:", (IMP)hk_session, &o_session);
    Class gic = objc_getClass("_TtC7MafiaII20GameImportController");
    if (!gic) gic = objc_getClass("MafiaII.GameImportController");
    hook(gic, "URLSession:downloadTask:didFinishDownloadingToURL:", (IMP)hk_finish, &o_finish);
}
