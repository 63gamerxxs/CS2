// Android entry point: EGL window, multitouch, back key, AAudio output. No Java code in the app.
#include <EGL/egl.h>
#include <android_native_app_glue.h>
#include <android/window.h>
#include <aaudio/AAudio.h>
#include <ctime>
#include <memory>
#include <unistd.h>
#include "app.h"

namespace {
struct Host {
    App app; android_app* android = nullptr; EGLDisplay display = EGL_NO_DISPLAY; EGLConfig config = nullptr; EGLContext context = EGL_NO_CONTEXT; EGLSurface surface = EGL_NO_SURFACE;
    AAudioStream* stream = nullptr; bool focused = false;
};

aaudio_data_callback_result_t feed(AAudioStream*, void* user, void* data, int32_t frames) {
    static_cast<Audio*>(user)->mix(static_cast<float*>(data), frames); return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
// shortcut: the stream is reopened on focus, so unplugging headphones mid-match stays silent until then; add an error callback if that matters.
void sound(Host& h, bool on) {
    if (h.stream) { AAudioStream_requestStop(h.stream); AAudioStream_close(h.stream); h.stream = nullptr; }
    if (!on) return;
    AAudioStreamBuilder* b; if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return;
    AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT); AAudioStreamBuilder_setChannelCount(b, 2); AAudioStreamBuilder_setSampleRate(b, Audio::RATE);
    AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY); AAudioStreamBuilder_setDataCallback(b, feed, &h.app.audio);
    if (AAudioStreamBuilder_openStream(b, &h.stream) == AAUDIO_OK) AAudioStream_requestStart(h.stream); else h.stream = nullptr;
    AAudioStreamBuilder_delete(b);
}

void dropSurface(Host& h) {
    if (h.surface == EGL_NO_SURFACE) return;
    eglMakeCurrent(h.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT); eglDestroySurface(h.display, h.surface); h.surface = EGL_NO_SURFACE;
}
void makeSurface(Host& h) {
    if (!h.android->window) return;
    if (h.display == EGL_NO_DISPLAY) {
        h.display = eglGetDisplay(EGL_DEFAULT_DISPLAY); eglInitialize(h.display, 0, 0);
        const EGLint want[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_NONE};
        EGLint n; eglChooseConfig(h.display, want, &h.config, 1, &n);
    }
    dropSurface(h);
    h.surface = eglCreateWindowSurface(h.display, h.config, h.android->window, 0);
    bool fresh = h.context == EGL_NO_CONTEXT;
    if (fresh) { const EGLint v[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE}; h.context = eglCreateContext(h.display, h.config, EGL_NO_CONTEXT, v); }
    if (!eglMakeCurrent(h.display, h.surface, h.surface, h.context)) { dropSurface(h); return; }
    if (fresh) h.app.graphics();
}

void command(android_app* a, int32_t cmd) {
    Host& h = *static_cast<Host*>(a->userData);
    if (cmd == APP_CMD_INIT_WINDOW) makeSurface(h);
    else if (cmd == APP_CMD_TERM_WINDOW) dropSurface(h);
    else if (cmd == APP_CMD_GAINED_FOCUS) { h.focused = true; sound(h, true); }
    else if (cmd == APP_CMD_LOST_FOCUS || cmd == APP_CMD_PAUSE) { h.focused = false; h.app.pauseIfPlaying(); sound(h, false); }
}

int32_t input(android_app* a, AInputEvent* e) {
    Host& h = *static_cast<Host*>(a->userData);
    if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY) {
        if (AKeyEvent_getKeyCode(e) != AKEYCODE_BACK) return 0;
        if (AKeyEvent_getAction(e) == AKEY_EVENT_ACTION_UP) h.app.back();
        return 1;
    }
    if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION) return 0;
    int action = AMotionEvent_getAction(e), kind = action & AMOTION_EVENT_ACTION_MASK;
    size_t index = (action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT, count = AMotionEvent_getPointerCount(e);
    auto send = [&](size_t i, int what) { h.app.touch(AMotionEvent_getPointerId(e, i), what, AMotionEvent_getX(e, i), AMotionEvent_getY(e, i)); };
    if (kind == AMOTION_EVENT_ACTION_DOWN || kind == AMOTION_EVENT_ACTION_POINTER_DOWN) send(index, App::DOWN);
    else if (kind == AMOTION_EVENT_ACTION_UP || kind == AMOTION_EVENT_ACTION_POINTER_UP) send(index, App::UP);
    else if (kind == AMOTION_EVENT_ACTION_MOVE) for (size_t i = 0; i < count; i++) send(i, App::MOVE);
    else if (kind == AMOTION_EVENT_ACTION_CANCEL) h.app.release();
    return 1;
}

// Hides the system bars. Runs on the UI thread, where the window may be touched.
void (*glueFocus)(ANativeActivity*, int) = nullptr;
void immersive(ANativeActivity* act, int focused) {
    if (glueFocus) glueFocus(act, focused);
    if (!focused) return;
    JNIEnv* env = act->env;
    jclass activity = env->GetObjectClass(act->clazz);
    jobject window = env->CallObjectMethod(act->clazz, env->GetMethodID(activity, "getWindow", "()Landroid/view/Window;"));
    jobject view = env->CallObjectMethod(window, env->GetMethodID(env->GetObjectClass(window), "getDecorView", "()Landroid/view/View;"));
    env->CallVoidMethod(view, env->GetMethodID(env->GetObjectClass(view), "setSystemUiVisibility", "(I)V"), 0x1706);   // immersive sticky, no status or navigation bar
    if (env->ExceptionCheck()) env->ExceptionClear();
}

double seconds() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
}

void android_main(android_app* android) {
    auto host = std::make_unique<Host>(); Host& h = *host; h.android = android;
    android->userData = &h; android->onAppCmd = command; android->onInputEvent = input;
    glueFocus = android->activity->callbacks->onWindowFocusChanged; android->activity->callbacks->onWindowFocusChanged = immersive;
    ANativeActivity_setWindowFlags(android->activity, AWINDOW_FLAG_KEEP_SCREEN_ON | AWINDOW_FLAG_FULLSCREEN, 0);
    gfx::asset = [am = android->activity->assetManager](const char* n) {
        std::vector<uint8_t> d;
        if (AAsset* a = AAssetManager_open(am, n, AASSET_MODE_BUFFER)) { d.resize(AAsset_getLength(a)); if (AAsset_read(a, d.data(), d.size()) != (int)d.size()) d.clear(); AAsset_close(a); }
        return d;
    };
    h.app.init(android->activity->internalDataPath);
    double last = seconds();
    while (true) {
        int events; android_poll_source* source; bool drawing = h.focused && h.surface != EGL_NO_SURFACE;
        while (ALooper_pollOnce(drawing ? 0 : -1, nullptr, &events, reinterpret_cast<void**>(&source)) >= 0) {
            if (source) source->process(android, source);
            if (android->destroyRequested) { sound(h, false); dropSurface(h); if (h.context != EGL_NO_CONTEXT) eglDestroyContext(h.display, h.context); return; }
            drawing = h.focused && h.surface != EGL_NO_SURFACE;
            if (drawing) break;
        }
        if (!drawing) { last = seconds(); continue; }
        static const double caps[] = {30, 60, 90, 120};
        double wait = 1 / caps[(int)h.app.set("fps_cap")] - (seconds() - last); if (wait > .002) usleep((useconds_t)((wait - .001) * 1e6));
        double now = seconds(); EGLint w, ht; eglQuerySurface(h.display, h.surface, EGL_WIDTH, &w); eglQuerySurface(h.display, h.surface, EGL_HEIGHT, &ht);
        h.app.frame((float)(now - last), w, ht); last = now;
        if (!eglSwapBuffers(h.display, h.surface) && eglGetError() == EGL_CONTEXT_LOST) { dropSurface(h); eglDestroyContext(h.display, h.context); h.context = EGL_NO_CONTEXT; makeSurface(h); }
        if (h.app.quit) { h.app.quit = false; ANativeActivity_finish(android->activity); }
    }
}
