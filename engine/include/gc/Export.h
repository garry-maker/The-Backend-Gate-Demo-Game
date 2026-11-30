#pragma once

#if defined(GARRYCAT_STATIC_LIB)
    #define GARRYCAT_API
#elif defined(_WIN32)
    #if defined(GARRYCAT_BUILD_DLL)
        #define GARRYCAT_API __declspec(dllexport)
    #else
        #define GARRYCAT_API __declspec(dllimport)
    #endif
#else
    #define GARRYCAT_API
#endif