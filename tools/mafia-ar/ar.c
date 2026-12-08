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

#include "table.h"   // static const char *const AR_TABLE[] = { ru, ar, ru, ar, ..., 0 };

#define MSG(ret, ...) ((ret (*)(__VA_ARGS__))objc_msgSend)

static Class NSStringC, NSMutableDictC;
static SEL s_utf8, s_str, s_repl, s_isKind, s_objFor, s_setObj, s_dict;
static id cache;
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
    if (!has_cyrillic(u)) return s;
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
#define M(ret, ...) ((ret (*)(__VA_ARGS__))objc_msgSend)
    cache = objc_retain(M(id, Class, SEL)(NSMutableDictC, s_dict));
    for (int i = 0; AR_TABLE[2 * i] && i < 512; i++) {
        keys[i] = ns(AR_TABLE[2 * i]);
        vals[i] = ns(AR_TABLE[2 * i + 1]);
        nkeys = i + 1;
    }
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
}
