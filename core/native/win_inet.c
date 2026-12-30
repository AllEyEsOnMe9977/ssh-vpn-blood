// Minimal WinINet shim isolated in its own translation unit so <wininet.h>'s
// INTERNET_SCHEME enum (HTTPS = 4) never collides with <winhttp.h>'s macro (HTTPS = 2).
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif

#include <windows.h>
#include <wininet.h>
#include <stdint.h>

#include "win_platform.h"

int32_t vpn_notify_proxy_change(void) {
    BOOL a = InternetSetOptionW(NULL, INTERNET_OPTION_SETTINGS_CHANGED, NULL, 0u);
    BOOL b = InternetSetOptionW(NULL, INTERNET_OPTION_REFRESH, NULL, 0u);
    return (a && b) ? 0 : -1;
}
