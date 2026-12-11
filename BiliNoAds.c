#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <stdlib.h>

typedef void *id;
typedef void *Class;
typedef void *SEL;
typedef void *Method;
typedef void (*IMP)(void);
typedef signed char BOOL;

extern Class objc_getClass(const char *name);
extern Class object_getClass(id object);
extern const char *class_getName(Class cls);
extern int objc_getClassList(Class *buffer, int bufferCount);
extern SEL sel_registerName(const char *str);
extern Method class_getInstanceMethod(Class cls, SEL name);
extern IMP method_getImplementation(Method method);
extern const char *method_getTypeEncoding(Method method);
extern IMP method_setImplementation(Method method, IMP imp);
extern BOOL class_addMethod(Class cls, SEL name, IMP imp, const char *types);
extern void objc_msgSend(void);

#define MSG0(ret, obj, sel) ((ret (*)(id, SEL))objc_msgSend)((id)(obj), sel_registerName(sel))
#define MSG1(ret, obj, sel, t1, a1) ((ret (*)(id, SEL, t1))objc_msgSend)((id)(obj), sel_registerName(sel), a1)
#define MSG2(ret, obj, sel, t1, a1, t2, a2) ((ret (*)(id, SEL, t1, t2))objc_msgSend)((id)(obj), sel_registerName(sel), a1, a2)
#define MSG3(ret, obj, sel, t1, a1, t2, a2, t3, a3) ((ret (*)(id, SEL, t1, t2, t3))objc_msgSend)((id)(obj), sel_registerName(sel), a1, a2, a3)

static void log_line(const char *message) {
    char path[1024];
    const char *home = getenv("HOME");
    if (home && *home) snprintf(path, sizeof(path), "%s/Documents/BiliNoAds.log", home);
    else snprintf(path, sizeof(path), "/tmp/BiliNoAds.log");
    FILE *f = fopen(path, "a");
    if (!f) f = fopen("/tmp/BiliNoAds.log", "a");
    if (!f) return;
    time_t now = time(NULL);
    fprintf(f, "%lld %s\n", (long long)now, message);
    fclose(f);
}

static id nsstr(const char *s) {
    Class cls = objc_getClass("NSString");
    return cls ? MSG1(id, cls, "stringWithUTF8String:", const char *, s) : NULL;
}

static bool is_kind(id obj, const char *className) {
    if (!obj) return false;
    Class cls = objc_getClass(className);
    return cls && MSG1(BOOL, obj, "isKindOfClass:", Class, cls);
}

static id dict_value(id dict, const char *key) {
    return MSG1(id, dict, "objectForKey:", id, nsstr(key));
}

static bool object_bool(id obj) {
    if (!obj || !MSG1(BOOL, obj, "respondsToSelector:", SEL, sel_registerName("boolValue"))) return false;
    return MSG0(BOOL, obj, "boolValue") != 0;
}

static long long object_integer(id obj) {
    if (!obj || !MSG1(BOOL, obj, "respondsToSelector:", SEL, sel_registerName("longLongValue"))) return 0;
    return MSG0(long long, obj, "longLongValue");
}

static bool object_has_text(id obj) {
    if (!obj || !is_kind(obj, "NSString")) return false;
    const char *s = MSG0(const char *, obj, "UTF8String");
    return s && *s;
}

static bool object_is_meaningful(id obj) {
    if (!obj || is_kind(obj, "NSNull")) return false;
    if (is_kind(obj, "NSString")) return object_has_text(obj);
    if (is_kind(obj, "NSDictionary") || is_kind(obj, "NSArray")) {
        return MSG0(unsigned long, obj, "count") > 0;
    }
    return true;
}

static bool string_contains(id obj, const char *needle) {
    if (!object_has_text(obj)) return false;
    const char *s = MSG0(const char *, obj, "UTF8String");
    return s && strstr(s, needle) != NULL;
}

static bool dictionary_is_ad(id dict) {
    if (!dict || !is_kind(dict, "NSDictionary")) return false;

    if (object_bool(dict_value(dict, "is_ad")) ||
        object_bool(dict_value(dict, "isAd")) ||
        object_bool(dict_value(dict, "is_ad_loc")) ||
        object_bool(dict_value(dict, "isAdLoc"))) return true;

    if (object_is_meaningful(dict_value(dict, "ad_info")) ||
        object_is_meaningful(dict_value(dict, "adInfo"))) return true;

    long long creative = object_integer(dict_value(dict, "creative_id"));
    if (!creative) creative = object_integer(dict_value(dict, "creativeId"));
    long long resource = object_integer(dict_value(dict, "resource_id"));
    if (!resource) resource = object_integer(dict_value(dict, "resourceId"));
    bool callback = object_has_text(dict_value(dict, "ad_cb")) ||
                    object_has_text(dict_value(dict, "adCb")) ||
                    object_has_text(dict_value(dict, "cm_mark"));
    if ((creative > 0 || resource > 0) && callback) return true;

    id cover = dict_value(dict, "cover");
    if (!cover) cover = dict_value(dict, "image");
    if (!cover) cover = dict_value(dict, "pic");
    if (string_contains(cover, "/bfs/sycp/") && (creative > 0 || resource > 0 || callback)) return true;

    return false;
}

static id sanitize_json(id obj, int depth) {
    if (!obj || depth > 24) return obj;

    if (is_kind(obj, "NSArray")) {
        unsigned long count = MSG0(unsigned long, obj, "count");
        Class mutableArray = objc_getClass("NSMutableArray");
        id out = MSG1(id, mutableArray, "arrayWithCapacity:", unsigned long, count);
        bool changed = false;
        for (unsigned long i = 0; i < count; i++) {
            id item = MSG1(id, obj, "objectAtIndex:", unsigned long, i);
            if (dictionary_is_ad(item)) {
                changed = true;
                continue;
            }
            id cleaned = sanitize_json(item, depth + 1);
            if (cleaned != item) changed = true;
            if (cleaned) MSG1(void, out, "addObject:", id, cleaned);
        }
        if (changed) {
            log_line("filtered advertising object from JSON array");
            return out;
        }
        return obj;
    }

    if (is_kind(obj, "NSDictionary")) {
        id keys = MSG0(id, obj, "allKeys");
        unsigned long count = MSG0(unsigned long, keys, "count");
        id out = NULL;
        for (unsigned long i = 0; i < count; i++) {
            id key = MSG1(id, keys, "objectAtIndex:", unsigned long, i);
            id value = MSG1(id, obj, "objectForKey:", id, key);
            id cleaned = sanitize_json(value, depth + 1);
            if (cleaned != value) {
                if (!out) out = MSG0(id, obj, "mutableCopy");
                MSG2(void, out, "setObject:forKey:", id, cleaned, id, key);
            }
        }
        return out ? out : obj;
    }
    return obj;
}

typedef id (*JSONDataIMP)(id, SEL, id, unsigned long, id *);
typedef id (*JSONStreamIMP)(id, SEL, id, unsigned long, id *);
static JSONDataIMP original_json_data;
static JSONStreamIMP original_json_stream;

static id replacement_json_data(id self, SEL cmd, id data, unsigned long options, id *error) {
    id result = original_json_data(self, cmd, data, options, error);
    return sanitize_json(result, 0);
}

static id replacement_json_stream(id self, SEL cmd, id stream, unsigned long options, id *error) {
    id result = original_json_stream(self, cmd, stream, options, error);
    return sanitize_json(result, 0);
}

static void hook_json(void) {
    Class cls = objc_getClass("NSJSONSerialization");
    if (!cls) return;
    Class meta = object_getClass(cls);
    Method m = class_getInstanceMethod(meta, sel_registerName("JSONObjectWithData:options:error:"));
    if (m) original_json_data = (JSONDataIMP)method_setImplementation(m, (IMP)replacement_json_data);
    m = class_getInstanceMethod(meta, sel_registerName("JSONObjectWithStream:options:error:"));
    if (m) original_json_stream = (JSONStreamIMP)method_setImplementation(m, (IMP)replacement_json_stream);
    log_line("JSON advertising filter installed");
}

typedef void (*LifecycleIMP)(id, SEL, BOOL);
typedef struct {
    Class cls;
    SEL selector;
    LifecycleIMP original;
} SplashHook;
static SplashHook splash_hooks[32];
static int splash_hook_count;

static LifecycleIMP splash_original(id self, SEL selector) {
    Class current = object_getClass(self);
    for (int i = 0; i < splash_hook_count; i++) {
        if (splash_hooks[i].selector == selector && splash_hooks[i].cls == current) return splash_hooks[i].original;
    }
    for (int i = 0; i < splash_hook_count; i++) {
        if (splash_hooks[i].selector == selector && MSG1(BOOL, self, "isKindOfClass:", Class, splash_hooks[i].cls)) return splash_hooks[i].original;
    }
    return NULL;
}

static void hide_splash_controller(id self) {
    id view = MSG0(id, self, "view");
    if (view) {
        MSG1(void, view, "setHidden:", BOOL, 1);
        MSG1(void, view, "setUserInteractionEnabled:", BOOL, 0);
    }
    if (MSG1(BOOL, self, "respondsToSelector:", SEL, sel_registerName("dismissViewControllerAnimated:completion:"))) {
        MSG2(void, self, "dismissViewControllerAnimated:completion:", BOOL, 0, id, NULL);
    }
    log_line("suppressed business splash controller");
}

static void replacement_view_will_appear(id self, SEL cmd, BOOL animated) {
    hide_splash_controller(self);
    LifecycleIMP original = splash_original(self, cmd);
    if (original) original(self, cmd, animated);
    hide_splash_controller(self);
}

static void replacement_view_did_appear(id self, SEL cmd, BOOL animated) {
    LifecycleIMP original = splash_original(self, cmd);
    if (original) original(self, cmd, animated);
    hide_splash_controller(self);
}

static void add_splash_hook(Class cls, const char *selectorName, IMP replacement) {
    if (!cls || splash_hook_count >= 32) return;
    SEL selector = sel_registerName(selectorName);
    Method inherited = class_getInstanceMethod(cls, selector);
    if (!inherited) return;
    IMP original = method_getImplementation(inherited);
    const char *types = method_getTypeEncoding(inherited);
    if (!class_addMethod(cls, selector, replacement, types)) {
        Method own = class_getInstanceMethod(cls, selector);
        original = method_setImplementation(own, replacement);
    }
    splash_hooks[splash_hook_count++] = (SplashHook){cls, selector, (LifecycleIMP)original};
}

static void hook_splash_controllers(void) {
    int count = objc_getClassList(NULL, 0);
    if (count <= 0 || count > 100000) return;
    Class classes[count];
    count = objc_getClassList(classes, count);
    for (int i = 0; i < count; i++) {
        const char *name = class_getName(classes[i]);
        if (!name) continue;
        if (strstr(name, "BusinessSplashViewController") ||
            strstr(name, "BusinessSplashLiveViewController") ||
            strstr(name, "BusinessSecondViewController")) {
            add_splash_hook(classes[i], "viewWillAppear:", (IMP)replacement_view_will_appear);
            add_splash_hook(classes[i], "viewDidAppear:", (IMP)replacement_view_did_appear);
        }
    }
    log_line(splash_hook_count ? "business splash hooks installed" : "no splash controller was loaded yet");
}

typedef BOOL (*FileExistsIMP)(id, SEL, id);
typedef BOOL (*FileExistsDirIMP)(id, SEL, id, BOOL *);
typedef id (*ContentsIMP)(id, SEL, id);
static FileExistsIMP original_file_exists;
static FileExistsDirIMP original_file_exists_dir;
static ContentsIMP original_contents;

static bool splash_resource_path(id path) {
    if (!is_kind(path, "NSString")) return false;
    const char *p = MSG0(const char *, path, "UTF8String");
    return p && (strstr(p, "/Documents/Resource/") ||
                 strstr(p, "/Documents/com.bilibili.bbad/topview/"));
}

static BOOL replacement_file_exists(id self, SEL cmd, id path) {
    if (splash_resource_path(path)) return 0;
    return original_file_exists(self, cmd, path);
}

static BOOL replacement_file_exists_dir(id self, SEL cmd, id path, BOOL *isDirectory) {
    if (splash_resource_path(path)) {
        if (isDirectory) *isDirectory = 0;
        return 0;
    }
    return original_file_exists_dir(self, cmd, path, isDirectory);
}

static id replacement_contents(id self, SEL cmd, id path) {
    if (splash_resource_path(path)) return NULL;
    return original_contents(self, cmd, path);
}

static void hook_splash_files(void) {
    Class cls = objc_getClass("NSFileManager");
    Method m = class_getInstanceMethod(cls, sel_registerName("fileExistsAtPath:"));
    if (m) original_file_exists = (FileExistsIMP)method_setImplementation(m, (IMP)replacement_file_exists);
    m = class_getInstanceMethod(cls, sel_registerName("fileExistsAtPath:isDirectory:"));
    if (m) original_file_exists_dir = (FileExistsDirIMP)method_setImplementation(m, (IMP)replacement_file_exists_dir);
    m = class_getInstanceMethod(cls, sel_registerName("contentsAtPath:"));
    if (m) original_contents = (ContentsIMP)method_setImplementation(m, (IMP)replacement_contents);
    log_line("splash cache read filter installed");
}

__attribute__((constructor))
static void bili_no_ads_init(void) {
    log_line("BiliNoAds 0.1.1 loaded for tv.danmaku.bilibilihd");
    hook_json();
    hook_splash_files();
    hook_splash_controllers();
}
