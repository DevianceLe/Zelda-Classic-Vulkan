// zplayer on Android: the quests the user adds, between the Java side
// (ZPlayerActivity, QuestImport) and the player. See zcport/android_quests.h.
//
// Written from scratch for zcport.

#if defined(__ANDROID__)

#include "zcport/android_quests.h"

#include <SDL3/SDL.h>
#include <dirent.h>
#include <jni.h>

#include <mutex>
#include <string>

namespace
{

std::mutex g_mutex;             // the Java UI thread writes, the game thread reads
std::string g_last;             // the quest added last
bool g_new = false;             // ... and the file window hasn't seen it

bool copy_out(const std::string &s, char *path, int size)
{
    if(s.empty() || (int)s.size() >= size)
        return false;
    SDL_strlcpy(path, s.c_str(), (size_t)size);
    return true;
}

} // namespace

bool zcport_android_pick_quests()
{
    JNIEnv *env = (JNIEnv *)SDL_GetAndroidJNIEnv();
    jobject activity = (jobject)SDL_GetAndroidActivity();   // a local reference
    if(!env || !activity)
        return false;
    bool ok = false;
    jclass cls = env->GetObjectClass(activity);
    jmethodID pick = env->GetStaticMethodID(cls, "pickQuests", "()Z");
    if(pick)
        ok = env->CallStaticBooleanMethod(cls, pick) == JNI_TRUE;
    if(env->ExceptionCheck())
    {
        env->ExceptionDescribe();
        env->ExceptionClear();
        ok = false;
    }
    env->DeleteLocalRef(cls);
    env->DeleteLocalRef(activity);
    return ok;
}

bool zcport_android_take_added(char *path, int size)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if(!g_new)
        return false;
    g_new = false;
    return copy_out(g_last, path, size);
}

bool zcport_android_start_path(char *path, int size)
{
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        if(copy_out(g_last, path, size))
            return true;
    }
    bool any = false;
    if(DIR *d = opendir(ZCPORT_ANDROID_QUEST_DIR))
    {
        while(struct dirent *e = readdir(d))
            any = any || e->d_name[0] != '.';
        closedir(d);
    }
    return any && copy_out(ZCPORT_ANDROID_QUEST_DIR "/", path, size);
}

extern "C" JNIEXPORT void JNICALL
Java_com_deviance_zcvulkan_ZPlayerActivity_nativeQuestAdded(JNIEnv *env, jclass, jstring path)
{
    // As bytes in real UTF-8: JNI's own conversion writes characters past U+FFFF its own way.
    jclass str = env->FindClass("java/lang/String");
    jmethodID get = str ? env->GetMethodID(str, "getBytes", "(Ljava/lang/String;)[B") : NULL;
    jstring utf8 = get ? env->NewStringUTF("UTF-8") : NULL;
    jbyteArray bytes = utf8 && path ? (jbyteArray)env->CallObjectMethod(path, get, utf8) : NULL;
    if(!bytes || env->ExceptionCheck())
    {
        env->ExceptionClear();
        return;
    }
    std::string s((size_t)env->GetArrayLength(bytes), 0);
    if(!s.empty())
        env->GetByteArrayRegion(bytes, 0, (jsize)s.size(), (jbyte *)&s[0]);
    SDL_Log("zplayer: quest added: %s", s.c_str());
    std::lock_guard<std::mutex> lock(g_mutex);
    g_last = s;
    g_new = true;
}

#endif // __ANDROID__
