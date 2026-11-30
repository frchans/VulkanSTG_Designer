#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_EXPORT_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_EXPORT_HPP_

// Export/import decoration for the public vstg_toolchains API.
//
// The library builds as a static library by default.  When built with
// BUILD_SHARED_LIBS=ON and the consumer is on Windows, VSTG_TOOLCHAINS_API
// expands to __declspec(dllexport/dllimport); everywhere else it is empty.
#if defined(_WIN32) && defined(VSTG_TOOLCHAINS_SHARED)
#if defined(VSTG_TOOLCHAINS_BUILDING_LIBRARY)
#define VSTG_TOOLCHAINS_API __declspec(dllexport)
#else
#define VSTG_TOOLCHAINS_API __declspec(dllimport)
#endif
#else
#define VSTG_TOOLCHAINS_API
#endif

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_EXPORT_HPP_
