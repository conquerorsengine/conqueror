// Android entry point (NativeActivity): on first start the game files inside the APK are extracted to the app's data folder,
// the working directory is set there and the desktop player runs unchanged.
#ifdef __ANDROID__

#include "Platform/Android/AndroidPlatform.h"

#include <android/log.h>
#include <android_native_app_glue.h>
#include <jni.h>

#include <cstdio>
#include <cstring>

#include <sys/stat.h>
#include <unistd.h>

#include <cstdlib>
#include <string>

int CQ_RuntimeMain(int argc, char** argv);

// The start of the activity, on the app's UI thread: the glue code starts the game's thread (android_main), then the activity's events become ours
extern "C" void GlueOnCreate(ANativeActivity* activity, void* savedState, size_t savedStateSize);
extern "C" __attribute__((visibility("default"))) void ANativeActivity_onCreate(ANativeActivity* activity, void* savedState, size_t savedStateSize)
{
    GlueOnCreate(activity, savedState, savedStateSize);
    Conqueror::Android::TakeActivity(activity);
}

namespace
{
    // Conqueror Player (264): a .cqspace arriving through "Open" (file manager, downloads, sharing) is copied from the ContentResolver into
    // the cache; returns the path of the copied package (empty if it is not a package)
    std::string CopyOpenedPackage(android_app* app, const std::string& cacheDir)
    {
        JNIEnv* env = nullptr;
        JavaVM* vm = app->activity->vm;
        if (vm->AttachCurrentThread(&env, nullptr) != JNI_OK || !env)
            return {};
        std::string result;
        jobject activity = app->activity->clazz;
        jclass activityClass = env->GetObjectClass(activity);
        jobject intent = env->CallObjectMethod(activity, env->GetMethodID(activityClass, "getIntent", "()Landroid/content/Intent;"));
        jobject uri = intent ? env->CallObjectMethod(intent, env->GetMethodID(env->GetObjectClass(intent), "getData", "()Landroid/net/Uri;")) : nullptr;
        if (uri)
        {
            jobject resolver = env->CallObjectMethod(activity, env->GetMethodID(activityClass, "getContentResolver", "()Landroid/content/ContentResolver;"));
            jobject in = env->CallObjectMethod(resolver, env->GetMethodID(env->GetObjectClass(resolver), "openInputStream",
                                                                           "(Landroid/net/Uri;)Ljava/io/InputStream;"), uri);
            if (env->ExceptionCheck())
            {
                env->ExceptionClear();
                in = nullptr;
            }
            if (in)
            {
                jclass inClass = env->GetObjectClass(in);
                jmethodID read = env->GetMethodID(inClass, "read", "([B)I");
                jbyteArray buffer = env->NewByteArray(1 << 16);
                const std::string dest = cacheDir + "/opened.cqspace";
                FILE* out = std::fopen(dest.c_str(), "wb");
                char header[4] = {};
                size_t total = 0;
                while (out)
                {
                    const jint n = env->CallIntMethod(in, read, buffer);
                    if (env->ExceptionCheck()) { env->ExceptionClear(); break; }
                    if (n < 0)
                        break;
                    jbyte chunk[1 << 16];
                    env->GetByteArrayRegion(buffer, 0, n, chunk);
                    if (total < 4)
                        std::memcpy(header + total, chunk, (size_t)std::min<jint>(n, (jint)(4 - total)));
                    std::fwrite(chunk, 1, (size_t)n, out);
                    total += (size_t)n;
                }
                if (out)
                    std::fclose(out);
                env->CallVoidMethod(in, env->GetMethodID(inClass, "close", "()V"));
                if (env->ExceptionCheck())
                    env->ExceptionClear();
                // Container format: AssetBundle ("CQAB" header)
                if (total > 4 && std::memcmp(header, "CQAB", 4) == 0)
                    result = dest;
                else
                    __android_log_print(ANDROID_LOG_ERROR, "Conqueror", "The opened file is not a Conqueror game (.cqspace)");
            }
        }
        vm->DetachCurrentThread();
        return result;
    }
}

void android_main(android_app* app)
{
    Conqueror::Android::SetApp(app);

    // The app's writable folders: the engine's POSIX paths (PlayerPrefs, log, shader cache, temporary
    // files) look at HOME / XDG / TMPDIR; NativeActivity does not define them
    const std::string files = Conqueror::Android::FilesDirectory();
    const std::string cache = files.substr(0, files.find_last_of('/')) + "/cache";
    mkdir(cache.c_str(), 0700);
    setenv("HOME", files.c_str(), 1);
    setenv("XDG_DATA_HOME", files.c_str(), 1);
    setenv("XDG_CONFIG_HOME", files.c_str(), 1);
    setenv("XDG_CACHE_HOME", cache.c_str(), 1);
    setenv("TMPDIR", cache.c_str(), 1);

    // Conqueror Player: a .cqspace game opened from outside
    const std::string opened = CopyOpenedPackage(app, cache);
    const std::string game = files + "/game";
    if (!opened.empty())
    {
        std::string program = "conqueror";
        std::string package = opened;
        char* argv[] = { program.data(), package.data(), nullptr };
        chdir(files.c_str());
        CQ_RuntimeMain(2, argv);
        ANativeActivity_finish(app->activity);
        std::exit(0);
    }
    if (!Conqueror::Android::ExtractAssets(game))
        __android_log_print(ANDROID_LOG_ERROR, "Conqueror", "Game files could not be extracted to %s", game.c_str());
    if (chdir(game.c_str()) != 0)
        __android_log_print(ANDROID_LOG_ERROR, "Conqueror", "chdir(%s) failed", game.c_str());

    std::string program = "conqueror";
    std::string project = game;
    char* argv[] = { program.data(), project.data(), nullptr };
    CQ_RuntimeMain(2, argv);

    // The game closed: finish the activity and end the process (if Android reuses the process the engine's static state
    // does not start clean)
    ANativeActivity_finish(app->activity);
    std::exit(0);
}

#endif
