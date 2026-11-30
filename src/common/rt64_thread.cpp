//
// RT64
//

#include "rt64_thread.h"

#include <cassert>
#include <thread>

#if defined(_WIN64)
#   include <Windows.h>
#   include "utf8conv/utf8conv.h"
#elif defined(__linux__) || defined(__ORBIS__)
#   include <pthread.h>
#endif

namespace RT64 {
#   if defined(__ORBIS__)
    // T3.3: Orbis scheduling calls, declared with asm labels on purpose. The
    // bundle's libkernel.h is reachable from this TU and declares
    // scePthreadSetaffinity() with an EMPTY parameter list (unusable in C++), so a
    // plain declaration would conflict. Same technique as ps4_game/ps4_shims.cpp.
    extern "C" int rt64_sce_pthread_setprio(pthread_t, int) __asm__("scePthreadSetprio");
    extern "C" int rt64_sce_pthread_setaffinity(pthread_t, uint64_t) __asm__("scePthreadSetaffinity");
#   endif
#   if defined(_WIN32)
    static int toWindowsPriority(Thread::Priority priority) {
        switch (priority) {
        case Thread::Priority::Idle:
            return THREAD_PRIORITY_IDLE;
        case Thread::Priority::Lowest:
            return THREAD_PRIORITY_LOWEST;
        case Thread::Priority::Low:
            return THREAD_PRIORITY_BELOW_NORMAL;
        case Thread::Priority::Normal:
            return THREAD_PRIORITY_NORMAL;
        case Thread::Priority::High:
            return THREAD_PRIORITY_ABOVE_NORMAL;
        case Thread::Priority::Highest:
            return THREAD_PRIORITY_HIGHEST;
        default:
            assert(false && "Unknown thread priority.");
            return THREAD_PRIORITY_NORMAL;
        }
    }
#   endif

    // Thread

    void Thread::setCurrentThreadName(const std::string &str) {
#   if defined(_WIN32)
        std::wstring nameWide = win32::Utf8ToUtf16(str);
        SetThreadDescription(GetCurrentThread(), nameWide.c_str());
#   elif defined(__linux__) || defined(__ORBIS__)
        pthread_setname_np(pthread_self(), str.c_str());
#   elif defined(__APPLE__)
        pthread_setname_np(str.c_str());
#   else
        static_assert(false, "Unimplemented");
#   endif
    }

    void Thread::setCurrentThreadPriority(Priority priority) {
#   if defined(_WIN32)
        SetThreadPriority(GetCurrentThread(), toWindowsPriority(priority));
#   elif defined(__ORBIS__)
        // T3.3: the Orbis kernel ranks 256 (highest) .. 767 (lowest) and starts
        // new threads at 700. Same mapping as the Conker-PS4 patch. The shader
        // compilers (Idle/Lowest) get the lowest priority AND are pinned to cores
        // 4-6 (mask 0x70) so they never steal the game's cores — the cause of the
        // Conker v00.05 low frame rate. Everything else keeps its inherited mask.
        //
        // Declared at file scope above (asm label): the SDK header's
        // scePthreadSetaffinity() has an empty parameter list and cannot be used.
        int nativePriority = 700;
        uint64_t affinity = 0x7F;
        bool pinCompilers = false;
        switch (priority) {
        case Priority::Idle:
        case Priority::Lowest:
            nativePriority = 767;
            affinity = 0x70;      // cores 4-6 only
            pinCompilers = true;
            break;
        case Priority::Low:
            nativePriority = 720;
            break;
        case Priority::Normal:
            nativePriority = 700;
            break;
        case Priority::High:
            nativePriority = 660;
            break;
        case Priority::Highest:
            nativePriority = 640;
            break;
        }

        (void)rt64_sce_pthread_setprio(pthread_self(), nativePriority);
        if (pinCompilers) {
            (void)rt64_sce_pthread_setaffinity(pthread_self(), affinity);
        }
#   elif defined(__linux__) || defined(__APPLE__)
        // On Linux, thread priorities can't be changed under the default scheduler policy (SCHED_OTHER) and the other policies
        // that are available without root privileges are lower priority. Instead you can set the thread's "nice" value, which ranges
        // from -20 to 19 (lower being higher priority). However, by strict POSIX spec "nice" is meant to be per-process instead of
        // per-thread. Therefore to avoid issues in case Linux is modified to match the spec in the future, this function does nothing.
        (void)priority;
#   else
        static_assert(false, "Unimplemented");
#   endif
    }

    void Thread::sleepMilliseconds(uint32_t millis) {
#   if defined(_WIN32)
        // The implementations of std::chrono::sleep_until and sleep_for were affected by changing the system clock backwards in older versions
        // of Microsoft's STL. This was fixed as of Visual Studio 2022 17.9, but to be safe RT64 uses Win32 Sleep directly.
        Sleep(millis);
#   else
        std::this_thread::sleep_for(std::chrono::milliseconds(millis));
#   endif
    }
};
