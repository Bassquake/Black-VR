// The options menu's update check: BlackActivity asks GitHub and shows the answer in a dialog of its own, or on
// the headset hands the newer release's tag over for the title screen
#include <atomic>
#include <mutex>
#include <string>

#include <jni.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_system.h>

namespace host {

// a method of the activity; any thread, SDL attaches it to the VM. a missing method leaves an exception pending,
// which aborts the app at the next JNI call unless cleared
template <typename F>
static void WithActivity(const char* name, const char* sig, F&& call) {
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    if (!env || !activity) return;
    jclass cls = env->GetObjectClass(activity);
    jmethodID m = env->GetMethodID(cls, name, sig);
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (m) call(env, activity, m);
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
}

void CheckForUpdates() {
    WithActivity("checkForUpdates", "()V", [](JNIEnv* env, jobject a, jmethodID m) { env->CallVoidMethod(a, m); });
}

// asked once, then kept here: the menu reads it every frame
static std::atomic<int> g_startup{-1};

bool StartupCheck() {
    int v = g_startup.load();
    if (v < 0) {
        v = 1;
        WithActivity("isStartupCheckEnabled", "()Z",
                     [&](JNIEnv* env, jobject a, jmethodID m) { v = env->CallBooleanMethod(a, m) ? 1 : 0; });
        g_startup = v;
    }
    return v != 0;
}

void SetStartupCheck(bool on) {
    g_startup = on ? 1 : 0;
    WithActivity("setStartupCheckEnabled", "(Z)V",
                 [&](JNIEnv* env, jobject a, jmethodID m) { env->CallVoidMethod(a, m, jboolean(on)); });
}

// the headset: a newer release's tag, which the title screen's watermark shows (fps_counter.cpp) as the
// activity's dialog would be drawn behind the immersive view, unseen
static std::mutex g_update_lock;
static std::string g_update;
// the headset's Check for Updates, for its row: 0 not asked, 1 asking, 2 none newer, 3 GitHub not reached;
// a newer release found (g_update) outranks them
static std::atomic<int> g_check{0};

std::string AvailableUpdate() {
    std::lock_guard lock(g_update_lock);
    return g_update;
}

int UpdateCheckState() { return g_check.load(); }

// the installed version (the APK's versionName), asked of the activity once: the options' UPDATES heading shows it
std::string AppVersion() {
    static std::mutex lock;
    static std::string version;
    static bool asked = false;
    std::lock_guard guard(lock);
    if (!asked) {
        asked = true;
        WithActivity("installedVersionName", "()Ljava/lang/String;", [](JNIEnv* env, jobject a, jmethodID m) {
            auto s = static_cast<jstring>(env->CallObjectMethod(a, m));
            if (!s) return;
            if (const char* c = env->GetStringUTFChars(s, nullptr)) {
                version = c;
                env->ReleaseStringUTFChars(s, c);
            }
            env->DeleteLocalRef(s);
        });
    }
    return version;
}

}  // namespace host

extern "C" JNIEXPORT void JNICALL Java_com_bassquake_black_BlackActivity_nativeUpdateCheck(JNIEnv*, jclass, jint state) {
    host::g_check = int(state);
}

extern "C" JNIEXPORT void JNICALL Java_com_bassquake_black_BlackActivity_nativeUpdateAvailable(JNIEnv* env, jclass,
                                                                                               jstring tag) {
    const char* s = tag ? env->GetStringUTFChars(tag, nullptr) : nullptr;
    std::lock_guard lock(host::g_update_lock);
    host::g_update = s ? s : "";
    if (s) env->ReleaseStringUTFChars(tag, s);
}
