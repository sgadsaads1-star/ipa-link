// Theft4-AR: Arabic UI for the Theft4 (GTA IV) iOS launcher.
// Swaps the English launcher strings for Arabic right before UIKit shows them.
// Only text on screen changes: the app's own logic keeps its English strings.
// Plain C over the Objective-C runtime, so it builds without the iOS SDK.
// GPL-3.0, like Theft4 itself.
#include <stddef.h>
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
extern void *malloc(size_t);
extern void free(void *);

#include "table.h"

#define M(ret, ...) ((ret (*)(__VA_ARGS__))objc_msgSend)
#define CALL(o, ret, ...) ((ret (*)(__VA_ARGS__))(o))

static Class NSStringC;
static SEL s_utf8, s_str, s_isKind, s_objFor, s_setObj;
static id exact, cache;

static id ns(const char *c) { return objc_retain(M(id, Class, SEL, const char *)(NSStringC, s_str, c)); }

// ---- printf-template matching --------------------------------------------
// Pattern: literal UTF-8 with \x01 standing for one argument. Captures are
// recorded as (start, len) pairs; matching is lazy with backtracking.
// Each captured argument is itself translated (exact entry or template), so
// "STEP 2 OF 2 · 40% to check files" comes out fully Arabic.
#define MAXCAP 8
struct caps { const char *s[MAXCAP]; int n[MAXCAP]; };

static bool glob(const char *p, const char *s, int k, struct caps *c) {
    for (;;) {
        if (*p == 1) {
            if (k >= MAXCAP) return false;
            for (const char *e = s;; e++) {
                c->s[k] = s; c->n[k] = (int)(e - s);
                if (e > s && glob(p + 1, e, k + 1, c)) return true;  // arguments are never empty
                if (!*e) return false;
            }
        }
        if (*p != *s) return false;
        if (!*p) return true;
        p++; s++;
    }
}

static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }

// Same bytes as s[0..n) ?
static bool eqn(const char *a, const char *s, int n) {
    for (int i = 0; i < n; i++) if (a[i] != s[i]) return false;
    return !a[n];
}

// Translates s[0..n) into out (NUL-terminated); returns bytes written or -1 for "no translation".
static int tr_c(const char *s, int n, char *out, int cap, int depth) {
    for (int i = 0; AR_EXACT[2 * i]; i++)
        if (AR_EXACT[2 * i][0] == s[0] && eqn(AR_EXACT[2 * i], s, n)) {
            const char *v = AR_EXACT[2 * i + 1]; int m = slen(v);
            if (m >= cap) return -1;
            for (int j = 0; j <= m; j++) out[j] = v[j];
            return m;
        }
    if (depth > 2 || n > 2000) return -1;
    char tmp[2048];
    for (int j = 0; j < n; j++) tmp[j] = s[j];
    tmp[n] = 0;
    for (int i = 0; AR_FMT[2 * i]; i++) {
        const char *p = AR_FMT[2 * i];
        struct caps c;
        if (*p != 1 && *p != tmp[0]) continue;
        if (!glob(p, tmp, 0, &c)) continue;
        int o = 0, k = 0;
        for (const char *t = AR_FMT[2 * i + 1]; *t; t++) {
            if (*t == 1) {
                int w = tr_c(c.s[k], c.n[k], out + o, cap - o, depth + 1);
                if (w < 0) {
                    if (o + c.n[k] >= cap) return -1;
                    for (int j = 0; j < c.n[k]; j++) out[o + j] = c.s[k][j];
                    w = c.n[k];
                }
                o += w; k++;
            } else {
                if (o + 1 >= cap) return -1;
                out[o++] = *t;
            }
        }
        out[o] = 0;
        return o;
    }
    return -1;
}

// Arabic version of an NSString, or the same object when there is nothing to do.
static id tr(id s) {
    if (!s || !exact) return s;
    if (!M(bool, id, SEL, Class)(s, s_isKind, NSStringC)) return s;
    id e = M(id, id, SEL, id)(exact, s_objFor, s);
    if (e) return e;
    e = M(id, id, SEL, id)(cache, s_objFor, s);
    if (e) return e;
    const char *u = M(const char *, id, SEL)(s, s_utf8);
    if (!u || !*u) return s;
    int n = slen(u);
    if (n > 2000) return s;
    char *buf = malloc(8192);
    if (!buf) return s;
    id r = 0;
    if (tr_c(u, n, buf, 8192, 1) >= 0) r = ns(buf);
    free(buf);
    if (r) { M(void, id, SEL, id, id)(cache, s_setObj, r, s); return r; }
    return s;
}

// ---- hooks -----------------------------------------------------------------
static IMP o_lbl, o_btn, o_cfg, o_seg, o_segInit, o_alert, o_alertAct, o_action;

static void hk_lbl(id self, SEL c, id t) { CALL(o_lbl, void, id, SEL, id)(self, c, tr(t)); }
static void hk_btn(id self, SEL c, id t, unsigned long st) { CALL(o_btn, void, id, SEL, id, unsigned long)(self, c, tr(t), st); }
static void hk_cfg(id self, SEL c, id t) { CALL(o_cfg, void, id, SEL, id)(self, c, tr(t)); }
static void hk_seg(id self, SEL c, id t, unsigned long i) { CALL(o_seg, void, id, SEL, id, unsigned long)(self, c, tr(t), i); }
static id hk_segInit(id self, SEL c, id items) {
    id r = CALL(o_segInit, id, id, SEL, id)(self, c, items);
    if (!r) return r;
    unsigned long n = M(unsigned long, id, SEL)(r, sel_registerName("numberOfSegments"));
    SEL get = sel_registerName("titleForSegmentAtIndex:"), set = sel_registerName("setTitle:forSegmentAtIndex:");
    for (unsigned long i = 0; i < n; i++) {
        id t = M(id, id, SEL, unsigned long)(r, get, i);
        if (t) M(void, id, SEL, id, unsigned long)(r, set, t, i);   // goes through hk_seg
    }
    return r;
}
static id hk_alert(id self, SEL c, id t, id m, long st) { return CALL(o_alert, id, id, SEL, id, id, long)(self, c, tr(t), tr(m), st); }
static id hk_alertAct(id self, SEL c, id t, long st, id h) { return CALL(o_alertAct, id, id, SEL, id, long, id)(self, c, tr(t), st, h); }
static id hk_action(id self, SEL c, id t, id img, id ident, id h) { return CALL(o_action, id, id, SEL, id, id, id, id)(self, c, tr(t), img, ident, h); }

static void hook(Class cls, const char *sel, IMP repl, IMP *orig) {
    if (!cls) return;
    Method m = class_getInstanceMethod(cls, sel_registerName(sel));
    if (m) *orig = method_setImplementation(m, repl);
}

__attribute__((constructor)) static void theft4_ar_init(void) {
    NSStringC = objc_getClass("NSString");
    Class D = objc_getClass("NSMutableDictionary");
    if (!NSStringC || !D) return;
    s_utf8 = sel_registerName("UTF8String");
    s_str = sel_registerName("stringWithUTF8String:");
    s_isKind = sel_registerName("isKindOfClass:");
    s_objFor = sel_registerName("objectForKey:");
    s_setObj = sel_registerName("setObject:forKey:");
    SEL dict = sel_registerName("dictionary");
    cache = objc_retain(M(id, Class, SEL)(D, dict));
    id ex = objc_retain(M(id, Class, SEL)(D, dict));
    for (int i = 0; AR_EXACT[2 * i]; i++)
        M(void, id, SEL, id, id)(ex, s_setObj, ns(AR_EXACT[2 * i + 1]), ns(AR_EXACT[2 * i]));
    exact = ex;

    Class alert = objc_getClass("UIAlertController"), act = objc_getClass("UIAlertAction"), uia = objc_getClass("UIAction");
    hook(objc_getClass("UILabel"), "setText:", (IMP)hk_lbl, &o_lbl);
    hook(objc_getClass("UIButton"), "setTitle:forState:", (IMP)hk_btn, &o_btn);
    hook(objc_getClass("UIButtonConfiguration"), "setTitle:", (IMP)hk_cfg, &o_cfg);
    hook(objc_getClass("UISegmentedControl"), "setTitle:forSegmentAtIndex:", (IMP)hk_seg, &o_seg);
    hook(objc_getClass("UISegmentedControl"), "initWithItems:", (IMP)hk_segInit, &o_segInit);
    if (alert) hook(object_getClass((id)alert), "alertControllerWithTitle:message:preferredStyle:", (IMP)hk_alert, &o_alert);
    if (act) hook(object_getClass((id)act), "actionWithTitle:style:handler:", (IMP)hk_alertAct, &o_alertAct);
    if (uia) hook(object_getClass((id)uia), "actionWithTitle:image:identifier:handler:", (IMP)hk_action, &o_action);
}
