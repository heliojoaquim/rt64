//
// RT64
//

#pragma once

#include "rhi/rt64_render_interface.h"
#ifdef _WIN32
#include <Windows.h>
#elif defined(__APPLE__)
#include "apple/rt64_apple.h"
#endif

#if !defined(__ORBIS__)
#include "SDL.h"
#include "SDL_events.h"
#include "SDL_system.h"
#include "SDL_syswm.h"
#include "SDL_video.h"

// Remove macros defined by x11 from a header included by SDL_syswm.h.
#undef None
#undef Status
#undef LockMask
#undef ControlMask
#undef Success
#undef Always
#endif

namespace RT64 {
    struct ApplicationWindow {
        static ApplicationWindow *HookedApplicationWindow;

        struct Listener {
            virtual bool usesWindowMessageFilter() = 0;

#       if !defined(__ORBIS__)
            // Return true if the listener should accept and handle the message.
            // Return false otherwise for the default message handler to take over.
            virtual bool sdlEventFilter(SDL_Event *event) = 0;
#       endif

#       ifdef _WIN32
            virtual bool windowMessageFilter(unsigned int message, WPARAM wParam, LPARAM lParam) = 0;
#       endif
        };

        RenderWindow windowHandle = {};
#if defined(__APPLE__)
        std::unique_ptr<CocoaWindow> windowWrapper;
#endif
        Listener *listener;
        uint32_t refreshRate = 0;
        bool fullScreen = false;
        bool lastMaximizedState = false;
        int32_t windowLeft = INT32_MAX;
        int32_t windowTop = INT32_MAX;
#   if defined(__ORBIS__)
        // No SDL on the console: the surface is headless and there is no event filter.
        void *sdlWindow = nullptr;
        void *sdlEventFilterStored = nullptr;
#   else
        SDL_Window *sdlWindow = nullptr;
        SDL_EventFilter sdlEventFilterStored = nullptr;
#   endif
        void *sdlEventFilterUserdata = nullptr;
        bool sdlEventFilterInstalled = false;

#   ifdef _WIN32
        HHOOK windowHook = nullptr;
        HMENU windowMenu = nullptr;
        RECT lastWindowRect = {};
#   endif

        ApplicationWindow();
        ~ApplicationWindow();
        void setup(RenderWindow window, Listener *listener, uint32_t threadId);
        void setup(const char *windowTitle, Listener *listener);
        void setFullScreen(bool newFullScreen);
        void makeResizable();
        void detectRefreshRate();
        uint32_t getRefreshRate() const;
        bool detectWindowMoved();
#   if !defined(__ORBIS__)
        void sdlCheckFilterInstallation();
        static int sdlEventFilter(void *userdata, SDL_Event *event);
#   endif

#   ifdef _WIN32
        void windowMessage(UINT message, WPARAM wParam, LPARAM lParam);
        static LRESULT windowHookCallback(int nCode, WPARAM wParam, LPARAM lParam);
#   endif
    };
};
