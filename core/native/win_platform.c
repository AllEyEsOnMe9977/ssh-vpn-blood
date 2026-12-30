// Thin, stateless, thread-safe Win32 OS shim for Minimal SSH VPN (Blood v0.0.26).
// Zero third-party dependencies: links only built-in Windows OS libraries:
// advapi32, wininet, winhttp, normaliz, kernel32, user32.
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
#include <winhttp.h>
#include <winnls.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "win_platform.h"

// Convert UTF-8 byte slice to newly allocated NUL-terminated UTF-16 string.
static wchar_t *utf8_to_wide_alloc(const uint8_t *src, uint64_t len) {
    if (len == 0u) {
        wchar_t *empty = (wchar_t *)calloc(1u, sizeof(wchar_t));
        return empty;
    }
    if (!src || len > 1048576u) {
        return NULL;
    }
    int need = MultiByteToWideChar(CP_UTF8, 0u, (const char *)src, (int)len, NULL, 0);
    if (need <= 0) {
        return NULL;
    }
    wchar_t *w = (wchar_t *)malloc((size_t)(need + 1) * sizeof(wchar_t));
    if (!w) {
        return NULL;
    }
    int wrote = MultiByteToWideChar(CP_UTF8, 0u, (const char *)src, (int)len, w, need);
    if (wrote <= 0) {
        free(w);
        return NULL;
    }
    w[wrote] = L'\0';
    return w;
}

// Convert UTF-16 string (length wchar_count, without NUL) to caller UTF-8 buffer.
static int32_t wide_to_utf8_buf(
    const wchar_t *src, int wchar_count,
    uint8_t *out_buf, uint64_t out_cap,
    uint64_t *out_len
) {
    if (!out_len) return -1;
    *out_len = 0u;
    if (wchar_count <= 0) return 0;
    if (!src || !out_buf || out_cap == 0u) return -2;
    int need = WideCharToMultiByte(CP_UTF8, 0u, src, wchar_count, NULL, 0, NULL, NULL);
    if (need <= 0) return -(int32_t)GetLastError();
    if ((uint64_t)need > out_cap) return -3;
    int wrote = WideCharToMultiByte(CP_UTF8, 0u, src, wchar_count, (char *)out_buf, (int)out_cap, NULL, NULL);
    if (wrote <= 0) return -(int32_t)GetLastError();
    *out_len = (uint64_t)wrote;
    return 0;
}

static int32_t neg_err(LONG err) {
    if (err <= 0) return -1;
    return -(int32_t)err;
}

int32_t vpn_reg_query_dword(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len,
    uint32_t *out_val,
    uint32_t *out_exists
) {
    if (!out_val || !out_exists) return -1;
    *out_val = 0u;
    *out_exists = 0u;

    wchar_t *wsub = utf8_to_wide_alloc(subkey, subkey_len);
    wchar_t *wname = utf8_to_wide_alloc(name, name_len);
    if (!wsub || !wname) {
        free(wsub);
        free(wname);
        return -ERROR_OUTOFMEMORY;
    }

    HKEY hkey = NULL;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, wsub, 0u, KEY_READ, &hkey);
    if (rc != ERROR_SUCCESS) {
        free(wsub);
        free(wname);
        if (rc == ERROR_FILE_NOT_FOUND) return 0;
        return neg_err(rc);
    }

    DWORD val = 0u;
    DWORD type = 0u;
    DWORD size = sizeof(DWORD);
    rc = RegQueryValueExW(hkey, wname, NULL, &type, (LPBYTE)&val, &size);
    RegCloseKey(hkey);
    free(wsub);
    free(wname);

    if (rc == ERROR_FILE_NOT_FOUND) {
        return 0;
    }
    if (rc != ERROR_SUCCESS) {
        return neg_err(rc);
    }
    if (type != REG_DWORD || size < sizeof(DWORD)) {
        return -ERROR_INVALID_DATATYPE;
    }
    *out_val = (uint32_t)val;
    *out_exists = 1u;
    return 0;
}

int32_t vpn_reg_query_sz(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len,
    uint8_t *out_buf, uint64_t out_cap,
    uint64_t *out_len,
    uint32_t *out_type,
    uint32_t *out_exists
) {
    if (!out_len || !out_type || !out_exists) return -1;
    *out_len = 0u;
    *out_type = 0u;
    *out_exists = 0u;

    wchar_t *wsub = utf8_to_wide_alloc(subkey, subkey_len);
    wchar_t *wname = utf8_to_wide_alloc(name, name_len);
    if (!wsub || !wname) {
        free(wsub);
        free(wname);
        return -ERROR_OUTOFMEMORY;
    }

    HKEY hkey = NULL;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, wsub, 0u, KEY_READ, &hkey);
    if (rc != ERROR_SUCCESS) {
        free(wsub);
        free(wname);
        if (rc == ERROR_FILE_NOT_FOUND) return 0;
        return neg_err(rc);
    }

    DWORD type = 0u;
    DWORD size = 0u;
    rc = RegQueryValueExW(hkey, wname, NULL, &type, NULL, &size);
    if (rc == ERROR_FILE_NOT_FOUND) {
        RegCloseKey(hkey);
        free(wsub);
        free(wname);
        return 0;
    }
    if (rc != ERROR_SUCCESS) {
        RegCloseKey(hkey);
        free(wsub);
        free(wname);
        return neg_err(rc);
    }
    if (type != REG_SZ && type != REG_EXPAND_SZ) {
        RegCloseKey(hkey);
        free(wsub);
        free(wname);
        return -ERROR_INVALID_DATATYPE;
    }

    DWORD alloc_bytes = size + sizeof(wchar_t);
    wchar_t *wbuf = (wchar_t *)calloc(1u, (size_t)alloc_bytes);
    if (!wbuf) {
        RegCloseKey(hkey);
        free(wsub);
        free(wname);
        return -ERROR_OUTOFMEMORY;
    }
    rc = RegQueryValueExW(hkey, wname, NULL, &type, (LPBYTE)wbuf, &size);
    RegCloseKey(hkey);
    free(wsub);
    free(wname);
    if (rc != ERROR_SUCCESS) {
        free(wbuf);
        return neg_err(rc);
    }

    // Ensure NUL termination and strip trailing NULs from character count.
    size_t wcount = size / sizeof(wchar_t);
    wbuf[wcount] = L'\0';
    while (wcount > 0u && wbuf[wcount - 1u] == L'\0') {
        wcount--;
    }

    int32_t conv = wide_to_utf8_buf(wbuf, (int)wcount, out_buf, out_cap, out_len);
    free(wbuf);
    if (conv != 0) return conv;
    *out_type = (uint32_t)type;
    *out_exists = 1u;
    return 0;
}

int32_t vpn_reg_set_dword(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len,
    uint32_t val
) {
    wchar_t *wsub = utf8_to_wide_alloc(subkey, subkey_len);
    wchar_t *wname = utf8_to_wide_alloc(name, name_len);
    if (!wsub || !wname) {
        free(wsub);
        free(wname);
        return -ERROR_OUTOFMEMORY;
    }

    HKEY hkey = NULL;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, wsub, 0u, KEY_SET_VALUE, &hkey);
    if (rc != ERROR_SUCCESS) {
        free(wsub);
        free(wname);
        return neg_err(rc);
    }

    DWORD dval = (DWORD)val;
    rc = RegSetValueExW(hkey, wname, 0u, REG_DWORD, (const BYTE *)&dval, sizeof(DWORD));
    RegCloseKey(hkey);
    free(wsub);
    free(wname);
    return rc == ERROR_SUCCESS ? 0 : neg_err(rc);
}

int32_t vpn_reg_set_sz(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len,
    uint32_t reg_type,
    const uint8_t *val, uint64_t val_len
) {
    DWORD rtype = (reg_type == REG_EXPAND_SZ) ? REG_EXPAND_SZ : REG_SZ;
    wchar_t *wsub = utf8_to_wide_alloc(subkey, subkey_len);
    wchar_t *wname = utf8_to_wide_alloc(name, name_len);
    wchar_t *wval = utf8_to_wide_alloc(val, val_len);
    if (!wsub || !wname || !wval) {
        free(wsub);
        free(wname);
        free(wval);
        return -ERROR_OUTOFMEMORY;
    }

    HKEY hkey = NULL;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, wsub, 0u, KEY_SET_VALUE, &hkey);
    if (rc != ERROR_SUCCESS) {
        free(wsub);
        free(wname);
        free(wval);
        return neg_err(rc);
    }

    size_t byte_len = (wcslen(wval) + 1u) * sizeof(wchar_t);
    rc = RegSetValueExW(hkey, wname, 0u, rtype, (const BYTE *)wval, (DWORD)byte_len);
    RegCloseKey(hkey);
    free(wsub);
    free(wname);
    free(wval);
    return rc == ERROR_SUCCESS ? 0 : neg_err(rc);
}

int32_t vpn_reg_delete_value(
    const uint8_t *subkey, uint64_t subkey_len,
    const uint8_t *name, uint64_t name_len
) {
    wchar_t *wsub = utf8_to_wide_alloc(subkey, subkey_len);
    wchar_t *wname = utf8_to_wide_alloc(name, name_len);
    if (!wsub || !wname) {
        free(wsub);
        free(wname);
        return -ERROR_OUTOFMEMORY;
    }

    HKEY hkey = NULL;
    LONG rc = RegOpenKeyExW(HKEY_CURRENT_USER, wsub, 0u, KEY_SET_VALUE, &hkey);
    if (rc != ERROR_SUCCESS) {
        free(wsub);
        free(wname);
        if (rc == ERROR_FILE_NOT_FOUND) return 0;
        return neg_err(rc);
    }

    rc = RegDeleteValueW(hkey, wname);
    RegCloseKey(hkey);
    free(wsub);
    free(wname);
    if (rc == ERROR_FILE_NOT_FOUND) return 0;
    return rc == ERROR_SUCCESS ? 0 : neg_err(rc);
}

int32_t vpn_notify_proxy_change(void) {
    BOOL a = InternetSetOptionW(NULL, INTERNET_OPTION_SETTINGS_CHANGED, NULL, 0u);
    BOOL b = InternetSetOptionW(NULL, INTERNET_OPTION_REFRESH, NULL, 0u);
    return (a && b) ? 0 : -1;
}

int32_t vpn_winhttp_get_via_proxy(
    const uint8_t *proxy_hp, uint64_t proxy_hp_len,
    const uint8_t *url, uint64_t url_len,
    const uint8_t *user_agent, uint64_t user_agent_len,
    uint32_t timeout_ms,
    uint8_t *out_buf, uint64_t out_cap,
    uint64_t *out_len,
    uint32_t *out_status
) {
    if (!out_buf || !out_len || !out_status || out_cap == 0u) return -1;
    *out_len = 0u;
    *out_status = 0u;

    wchar_t *wproxy_hp = utf8_to_wide_alloc(proxy_hp, proxy_hp_len);
    wchar_t *wurl = utf8_to_wide_alloc(url, url_len);
    wchar_t *wua = utf8_to_wide_alloc(user_agent, user_agent_len);
    if (!wproxy_hp || !wurl || !wua) {
        free(wproxy_hp);
        free(wurl);
        free(wua);
        return -ERROR_OUTOFMEMORY;
    }

    wchar_t host_buf[512] = {0};
    wchar_t path_buf[2048] = {0};
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host_buf;
    uc.dwHostNameLength = (DWORD)(sizeof(host_buf) / sizeof(wchar_t));
    uc.lpszUrlPath = path_buf;
    uc.dwUrlPathLength = (DWORD)(sizeof(path_buf) / sizeof(wchar_t));
    wchar_t extra_buf[1024] = {0};
    uc.lpszExtraInfo = extra_buf;
    uc.dwExtraInfoLength = (DWORD)(sizeof(extra_buf) / sizeof(wchar_t));

    if (!WinHttpCrackUrl(wurl, 0u, 0u, &uc)) {
        DWORD err = GetLastError();
        free(wproxy_hp);
        free(wurl);
        free(wua);
        return neg_err((LONG)err);
    }

    if (uc.dwHostNameLength < (sizeof(host_buf) / sizeof(wchar_t))) {
        host_buf[uc.dwHostNameLength] = L'\0';
    }
    INTERNET_PORT port = uc.nPort;
    if (port == 0u) {
        port = (uc.nScheme == INTERNET_SCHEME_HTTPS)
            ? INTERNET_DEFAULT_HTTPS_PORT
            : INTERNET_DEFAULT_HTTP_PORT;
    }

    size_t full_path_cap = wcslen(path_buf) + wcslen(extra_buf) + 4u;
    wchar_t *wfull_path = (wchar_t *)calloc(full_path_cap, sizeof(wchar_t));
    if (!wfull_path) {
        free(wproxy_hp);
        free(wurl);
        free(wua);
        return -ERROR_OUTOFMEMORY;
    }
    if (path_buf[0] == L'\0') {
        wcscpy_s(wfull_path, full_path_cap, L"/");
    } else {
        wcscpy_s(wfull_path, full_path_cap, path_buf);
    }
    if (extra_buf[0] != L'\0') {
        wcscat_s(wfull_path, full_path_cap, extra_buf);
    }

    HINTERNET hSession = NULL;
    HINTERNET hConnect = NULL;
    HINTERNET hRequest = NULL;
    int32_t rc = 0;

    // Pass bare "host:port" to WinHttpOpen (it rejects multi-protocol "http=...;https=..." strings).
    hSession = WinHttpOpen(wua, WINHTTP_ACCESS_TYPE_NAMED_PROXY, wproxy_hp, WINHTTP_NO_PROXY_BYPASS, 0u);
    if (!hSession) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }

    #ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
    DWORD tls_flags = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    if (!WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls_flags, sizeof(tls_flags))) {
        tls_flags = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
        WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls_flags, sizeof(tls_flags));
    }
    #else
    DWORD tls_flags = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
    WinHttpSetOption(hSession, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls_flags, sizeof(tls_flags));
    #endif

    int tmo = timeout_ms == 0u ? 10000 : (int)timeout_ms;
    WinHttpSetTimeouts(hSession, tmo, tmo, tmo, tmo);

    hConnect = WinHttpConnect(hSession, host_buf, port, 0u);
    if (!hConnect) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }

    DWORD flags = (uc.nScheme == INTERNET_SCHEME_HTTPS) ? WINHTTP_FLAG_SECURE : 0u;
    hRequest = WinHttpOpenRequest(hConnect, L"GET", wfull_path, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
    if (!hRequest) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }

    DWORD disable_ka = WINHTTP_DISABLE_KEEP_ALIVE;
    WinHttpSetOption(hRequest, WINHTTP_OPTION_DISABLE_FEATURE, &disable_ka, sizeof(disable_ka));

    if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0u, WINHTTP_NO_REQUEST_DATA, 0u, 0u, 0u)) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }
    if (!WinHttpReceiveResponse(hRequest, NULL)) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }

    DWORD status = 0u;
    DWORD status_size = sizeof(status);
    if (WinHttpQueryHeaders(
            hRequest,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &status,
            &status_size,
            WINHTTP_NO_HEADER_INDEX)) {
        *out_status = (uint32_t)status;
    }

    uint64_t total = 0u;
    for (;;) {
        DWORD avail = 0u;
        if (!WinHttpQueryDataAvailable(hRequest, &avail)) {
            rc = neg_err((LONG)GetLastError());
            goto cleanup;
        }
        if (avail == 0u) break;
        if (total >= out_cap) break;
        DWORD to_read = avail;
        if ((uint64_t)to_read > out_cap - total) {
            to_read = (DWORD)(out_cap - total);
        }
        DWORD read_n = 0u;
        if (!WinHttpReadData(hRequest, out_buf + total, to_read, &read_n)) {
            rc = neg_err((LONG)GetLastError());
            goto cleanup;
        }
        if (read_n == 0u) break;
        total += (uint64_t)read_n;
    }
    *out_len = total;
    rc = 0;

cleanup:
    if (hRequest) WinHttpCloseHandle(hRequest);
    if (hConnect) WinHttpCloseHandle(hConnect);
    if (hSession) WinHttpCloseHandle(hSession);
    free(wfull_path);
    free(wproxy_hp);
    free(wurl);
    free(wua);
    return rc;
}

void vpn_local_hms(uint32_t *out_h, uint32_t *out_m, uint32_t *out_s) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    if (out_h) *out_h = (uint32_t)st.wHour;
    if (out_m) *out_m = (uint32_t)st.wMinute;
    if (out_s) *out_s = (uint32_t)st.wSecond;
}

void vpn_local_datetime(
    uint32_t *out_y, uint32_t *out_mo, uint32_t *out_d,
    uint32_t *out_h, uint32_t *out_mi, uint32_t *out_s
) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    if (out_y) *out_y = (uint32_t)st.wYear;
    if (out_mo) *out_mo = (uint32_t)st.wMonth;
    if (out_d) *out_d = (uint32_t)st.wDay;
    if (out_h) *out_h = (uint32_t)st.wHour;
    if (out_mi) *out_mi = (uint32_t)st.wMinute;
    if (out_s) *out_s = (uint32_t)st.wSecond;
}

int32_t vpn_open_folder(const uint8_t *path_utf8, uint64_t path_len) {
    wchar_t *wpath = utf8_to_wide_alloc(path_utf8, path_len);
    if (!wpath) return -ERROR_OUTOFMEMORY;
    HINSTANCE res = ShellExecuteW(NULL, L"open", wpath, NULL, NULL, SW_SHOWNORMAL);
    free(wpath);
    return ((INT_PTR)res > 32) ? 0 : -1;
}

int32_t vpn_idn_to_ascii(
    const uint8_t *in_utf8, uint64_t in_len,
    uint8_t *out_buf, uint64_t out_cap,
    uint64_t *out_len
) {
    if (!out_len) return -1;
    *out_len = 0u;
    if (in_len == 0u) return 0;
    wchar_t *win = utf8_to_wide_alloc(in_utf8, in_len);
    if (!win) return -ERROR_OUTOFMEMORY;

    int win_len = (int)wcslen(win);
    int need = IdnToAscii(0u, win, win_len, NULL, 0);
    if (need <= 0) {
        DWORD err = GetLastError();
        free(win);
        return neg_err((LONG)err);
    }
    wchar_t *wout = (wchar_t *)calloc((size_t)(need + 1), sizeof(wchar_t));
    if (!wout) {
        free(win);
        return -ERROR_OUTOFMEMORY;
    }
    int wrote = IdnToAscii(0u, win, win_len, wout, need);
    free(win);
    if (wrote <= 0) {
        DWORD err = GetLastError();
        free(wout);
        return neg_err((LONG)err);
    }
    int32_t conv = wide_to_utf8_buf(wout, wrote, out_buf, out_cap, out_len);
    free(wout);
    return conv;
}

int32_t vpn_write_stdout_raw(const uint8_t *buf, uint64_t len) {
    if (len == 0u) return 0;
    if (!buf) return -1;
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!hOut || hOut == INVALID_HANDLE_VALUE) {
        return -ERROR_INVALID_HANDLE;
    }
    uint64_t written_total = 0u;
    while (written_total < len) {
        uint64_t rem = len - written_total;
        DWORD chunk = rem > 65536u ? 65536u : (DWORD)rem;
        DWORD wrote = 0u;
        if (!WriteFile(hOut, buf + written_total, chunk, &wrote, NULL)) {
            return neg_err((LONG)GetLastError());
        }
        if (wrote == 0u) break;
        written_total += (uint64_t)wrote;
    }
    return 0;
}

typedef struct FindWinCtx {
    DWORD pid;
    const wchar_t *title;
    HWND found;
} FindWinCtx;

static BOOL CALLBACK enum_find_own_window(HWND hwnd, LPARAM lparam) {
    FindWinCtx *ctx = (FindWinCtx *)lparam;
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

int32_t vpn_lock_window_fixed(const uint8_t *title_utf8, uint64_t title_len) {
    wchar_t *wtitle = utf8_to_wide_alloc(title_utf8, title_len);
    if (!wtitle) return -ERROR_OUTOFMEMORY;
    FindWinCtx ctx;
    ctx.pid = GetCurrentProcessId();
    ctx.title = wtitle;
    ctx.found = NULL;
    EnumWindows(enum_find_own_window, (LPARAM)&ctx);
    free(wtitle);
    if (!ctx.found) return -ERROR_FILE_NOT_FOUND;

    LONG_PTR style = GetWindowLongPtrW(ctx.found, GWL_STYLE);
    LONG_PTR next = style & ~(LONG_PTR)(WS_THICKFRAME | WS_MAXIMIZEBOX);
    if (next != style) {
        SetWindowLongPtrW(ctx.found, GWL_STYLE, next);
        SetWindowPos(ctx.found, NULL, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    return 0;
}
