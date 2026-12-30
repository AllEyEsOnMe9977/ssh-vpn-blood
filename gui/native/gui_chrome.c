// Thin Win32 titlebar bridge for Minimal SSH VPN GUI.
// Calls Blood pkg/ui's `blood_win_set_titlebar` so custom titlebar controls
// (Language toggle and Minimize-to-Tray button next to the native Minimize button)
// stay clickable (HTCLIENT) while the rest of the 36pt titlebar remains draggable (HTCAPTION).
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
#include <stdint.h>
#include <stdlib.h>

extern uint32_t blood_win_set_titlebar(
    void *hwnd,
    float height_pt,
    uint32_t flags,
    const float *client_rects_xywh,
    uint32_t rect_count
);

typedef struct GuiFindCtx {
    DWORD pid;
    const wchar_t *title;
    HWND found;
} GuiFindCtx;

static BOOL CALLBACK gui_enum_own_window(HWND hwnd, LPARAM lparam) {
    GuiFindCtx *ctx = (GuiFindCtx *)lparam;
    DWORD wpid = 0u;
    GetWindowThreadProcessId(hwnd, &wpid);
    if (wpid != ctx->pid) return TRUE;
    wchar_t buf[256] = {0};
    int n = GetWindowTextW(hwnd, buf, (int)(sizeof(buf) / sizeof(wchar_t)));
    if (n > 0 && wcscmp(buf, ctx->title) == 0) {
        ctx->found = hwnd;
        return FALSE;
    }
    return TRUE;
}

static wchar_t *gui_utf8_to_wide(const uint8_t *src, uint64_t len) {
    if (len == 0u) {
        return (wchar_t *)calloc(1u, sizeof(wchar_t));
    }
    if (!src || len > 4096u) return NULL;
    int need = MultiByteToWideChar(CP_UTF8, 0u, (const char *)src, (int)len, NULL, 0);
    if (need <= 0) return NULL;
    wchar_t *w = (wchar_t *)malloc((size_t)(need + 1) * sizeof(wchar_t));
    if (!w) return NULL;
    int wrote = MultiByteToWideChar(CP_UTF8, 0u, (const char *)src, (int)len, w, need);
    if (wrote <= 0) {
        free(w);
        return NULL;
    }
    w[wrote] = L'\0';
    return w;
}

int32_t vpn_gui_set_titlebar(
    const uint8_t *title_utf8, uint64_t title_len,
    float height_pt,
    uint32_t flags,
    const float *rects, uint64_t rect_floats
) {
    wchar_t *wtitle = gui_utf8_to_wide(title_utf8, title_len);
    if (!wtitle) return -1;

    GuiFindCtx ctx;
    ctx.pid = GetCurrentProcessId();
    ctx.title = wtitle;
    ctx.found = NULL;
    EnumWindows(gui_enum_own_window, (LPARAM)&ctx);
    free(wtitle);
    if (!ctx.found) return -2;

    uint32_t rect_count = (uint32_t)(rect_floats / 4u);
    uint32_t ok = blood_win_set_titlebar(
        (void *)ctx.found,
        height_pt,
        flags,
        rect_count > 0u ? rects : NULL,
        rect_count
    );
    return ok ? 0 : -3;
}
