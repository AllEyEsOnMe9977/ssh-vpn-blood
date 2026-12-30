// Thin, stateless, thread-safe Win32 OS shim for Minimal SSH VPN (Blood v0.0.26).
// Zero third-party dependencies: links only built-in Windows OS libraries:
// advapi32, crypt32, wininet, winhttp, normaliz, kernel32, user32, shell32.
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
#include <winhttp.h>
_Static_assert(INTERNET_SCHEME_HTTPS == 2, "winhttp.h INTERNET_SCHEME_HTTPS must be 2 (never include wininet.h here)");
#include <winnls.h>
#include <shellapi.h>
#include <dpapi.h>
#include <sddl.h>
#include <aclapi.h>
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

int32_t vpn_winhttp_get_direct(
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

    wchar_t *wurl = utf8_to_wide_alloc(url, url_len);
    wchar_t *wua = utf8_to_wide_alloc(user_agent, user_agent_len);
    if (!wurl || !wua) {
        free(wurl);
        free(wua);
        return -ERROR_OUTOFMEMORY;
    }

    wchar_t host_buf[512] = {0};
    wchar_t path_buf[2048] = {0};
    wchar_t extra_buf[1024] = {0};
    URL_COMPONENTS uc;
    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host_buf;
    uc.dwHostNameLength = (DWORD)(sizeof(host_buf) / sizeof(wchar_t));
    uc.lpszUrlPath = path_buf;
    uc.dwUrlPathLength = (DWORD)(sizeof(path_buf) / sizeof(wchar_t));
    uc.lpszExtraInfo = extra_buf;
    uc.dwExtraInfoLength = (DWORD)(sizeof(extra_buf) / sizeof(wchar_t));

    if (!WinHttpCrackUrl(wurl, 0u, 0u, &uc)) {
        DWORD err = GetLastError();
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

    #ifdef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
    hSession = WinHttpOpen(wua, WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0u);
    #endif
    if (!hSession) {
        hSession = WinHttpOpen(wua, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0u);
    }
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

    const wchar_t *accept_hdr = L"Accept: application/vnd.github+json\r\n";
    WinHttpAddRequestHeaders(hRequest, accept_hdr, (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);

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
    free(wurl);
    free(wua);
    return rc;
}

int32_t vpn_open_folder(const uint8_t *path_utf8, uint64_t path_len) {
    wchar_t *wpath = utf8_to_wide_alloc(path_utf8, path_len);
    if (!wpath) return -ERROR_OUTOFMEMORY;
    HINSTANCE res = ShellExecuteW(NULL, L"open", wpath, NULL, NULL, SW_SHOWNORMAL);
    free(wpath);
    return ((INT_PTR)res > 32) ? 0 : -1;
}

int32_t vpn_open_url(const uint8_t *url_utf8, uint64_t url_len) {
    if (!url_utf8 || url_len < 9u || url_len > 2048u) {
        return -ERROR_INVALID_PARAMETER;
    }
    if (memcmp(url_utf8, "https://", 8u) != 0) {
        return -ERROR_INVALID_PARAMETER;
    }
    wchar_t *wurl = utf8_to_wide_alloc(url_utf8, url_len);
    if (!wurl) return -ERROR_OUTOFMEMORY;
    HINSTANCE res = ShellExecuteW(NULL, L"open", wurl, NULL, NULL, SW_SHOWNORMAL);
    free(wurl);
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

// ---------------------------------------------------------------------------
// DPAPI Secret Protection (current-user scope, CRYPTPROTECT_UI_FORBIDDEN)
// ---------------------------------------------------------------------------

static const uint8_t g_dpapi_entropy[] = "MinimalSshVpn.DPAPI.v1";

int32_t vpn_dpapi_protect(
    const uint8_t *plain, uint64_t plain_len,
    uint8_t *out_buf, uint64_t out_cap,
    uint64_t *out_len
) {
    if (!out_buf || !out_len) return -1;
    *out_len = 0u;
    if (plain_len > 65536u) return -ERROR_INVALID_PARAMETER;
    if (plain_len > 0u && !plain) return -ERROR_INVALID_PARAMETER;

    DATA_BLOB in_blob;
    in_blob.cbData = (DWORD)plain_len;
    in_blob.pbData = (BYTE *)(plain_len > 0u ? plain : (const uint8_t *)"");

    DATA_BLOB ent_blob;
    ent_blob.cbData = (DWORD)(sizeof(g_dpapi_entropy) - 1u);
    ent_blob.pbData = (BYTE *)g_dpapi_entropy;

    DATA_BLOB out_blob;
    memset(&out_blob, 0, sizeof(out_blob));

    if (!CryptProtectData(
            &in_blob,
            L"Minimal SSH VPN",
            &ent_blob,
            NULL,
            NULL,
            CRYPTPROTECT_UI_FORBIDDEN,
            &out_blob)) {
        return neg_err((LONG)GetLastError());
    }

    int32_t rc = 0;
    if ((uint64_t)out_blob.cbData > out_cap) {
        rc = -3;
    } else {
        if (out_blob.cbData > 0u) {
            memcpy(out_buf, out_blob.pbData, out_blob.cbData);
        }
        *out_len = (uint64_t)out_blob.cbData;
    }
    if (out_blob.pbData) {
        LocalFree(out_blob.pbData);
    }
    return rc;
}

int32_t vpn_dpapi_unprotect(
    const uint8_t *cipher, uint64_t cipher_len,
    uint8_t *out_buf, uint64_t out_cap,
    uint64_t *out_len
) {
    if (!out_buf || !out_len) return -1;
    *out_len = 0u;
    if (!cipher || cipher_len == 0u || cipher_len > 131072u) return -ERROR_INVALID_PARAMETER;

    DATA_BLOB in_blob;
    in_blob.cbData = (DWORD)cipher_len;
    in_blob.pbData = (BYTE *)cipher;

    DATA_BLOB ent_blob;
    ent_blob.cbData = (DWORD)(sizeof(g_dpapi_entropy) - 1u);
    ent_blob.pbData = (BYTE *)g_dpapi_entropy;

    DATA_BLOB out_blob;
    memset(&out_blob, 0, sizeof(out_blob));

    if (!CryptUnprotectData(
            &in_blob,
            NULL,
            &ent_blob,
            NULL,
            NULL,
            CRYPTPROTECT_UI_FORBIDDEN,
            &out_blob)) {
        return neg_err((LONG)GetLastError());
    }

    int32_t rc = 0;
    if ((uint64_t)out_blob.cbData > out_cap) {
        rc = -3;
    } else {
        if (out_blob.cbData > 0u) {
            memcpy(out_buf, out_blob.pbData, out_blob.cbData);
        }
        *out_len = (uint64_t)out_blob.cbData;
    }
    if (out_blob.pbData) {
        SecureZeroMemory(out_blob.pbData, out_blob.cbData);
        LocalFree(out_blob.pbData);
    }
    return rc;
}

// ---------------------------------------------------------------------------
// Owner-Only File/Dir ACL Hardening
// ---------------------------------------------------------------------------

int32_t vpn_restrict_path_owner_only(const uint8_t *path_utf8, uint64_t path_len) {
    if (!path_utf8 || path_len == 0u) return -ERROR_INVALID_PARAMETER;
    wchar_t *wpath = utf8_to_wide_alloc(path_utf8, path_len);
    if (!wpath) return -ERROR_OUTOFMEMORY;

    HANDLE hTok = NULL;
    TOKEN_USER *tu = NULL;
    LPWSTR sid_str = NULL;
    PSECURITY_DESCRIPTOR sd = NULL;
    int32_t rc = 0;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hTok)) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }

    DWORD needed = 0u;
    GetTokenInformation(hTok, TokenUser, NULL, 0u, &needed);
    if (needed == 0u) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }
    tu = (TOKEN_USER *)malloc(needed);
    if (!tu) {
        rc = -ERROR_OUTOFMEMORY;
        goto cleanup;
    }
    if (!GetTokenInformation(hTok, TokenUser, tu, needed, &needed)) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }
    if (!ConvertSidToStringSidW(tu->User.Sid, &sid_str)) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }

    size_t sddl_cap = wcslen(sid_str) + 64u;
    wchar_t *sddl = (wchar_t *)calloc(sddl_cap, sizeof(wchar_t));
    if (!sddl) {
        rc = -ERROR_OUTOFMEMORY;
        goto cleanup;
    }
    wcscpy_s(sddl, sddl_cap, L"D:P(A;OICI;FA;;;");
    wcscat_s(sddl, sddl_cap, sid_str);
    wcscat_s(sddl, sddl_cap, L")(A;OICI;FA;;;SY)");

    BOOL ok_sd = ConvertStringSecurityDescriptorToSecurityDescriptorW(
        sddl, SDDL_REVISION_1, &sd, NULL);
    free(sddl);
    if (!ok_sd) {
        rc = neg_err((LONG)GetLastError());
        goto cleanup;
    }

    BOOL dacl_present = FALSE;
    BOOL dacl_defaulted = FALSE;
    PACL dacl = NULL;
    if (!GetSecurityDescriptorDacl(sd, &dacl_present, &dacl, &dacl_defaulted) || !dacl_present) {
        rc = -ERROR_INVALID_SECURITY_DESCR;
        goto cleanup;
    }

    DWORD err = SetNamedSecurityInfoW(
        wpath,
        SE_FILE_OBJECT,
        DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
        NULL,
        NULL,
        dacl,
        NULL
    );
    rc = (err == ERROR_SUCCESS) ? 0 : neg_err((LONG)err);

cleanup:
    if (sd) LocalFree(sd);
    if (sid_str) LocalFree(sid_str);
    if (tu) free(tu);
    if (hTok) CloseHandle(hTok);
    free(wpath);
    return rc;
}

// ---------------------------------------------------------------------------
// Clipboard Write (UTF-16)
// ---------------------------------------------------------------------------

int32_t vpn_clipboard_set_text(const uint8_t *text_utf8, uint64_t text_len) {
    wchar_t *wtext = utf8_to_wide_alloc(text_utf8, text_len);
    if (!wtext) return -ERROR_OUTOFMEMORY;

    size_t bytes = (wcslen(wtext) + 1u) * sizeof(wchar_t);
    HGLOBAL hmem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!hmem) {
        free(wtext);
        return -ERROR_OUTOFMEMORY;
    }
    void *dst = GlobalLock(hmem);
    if (!dst) {
        GlobalFree(hmem);
        free(wtext);
        return -ERROR_OUTOFMEMORY;
    }
    memcpy(dst, wtext, bytes);
    GlobalUnlock(hmem);
    free(wtext);

    if (!OpenClipboard(NULL)) {
        DWORD err = GetLastError();
        GlobalFree(hmem);
        return neg_err((LONG)err);
    }
    EmptyClipboard();
    if (!SetClipboardData(CF_UNICODETEXT, hmem)) {
        DWORD err = GetLastError();
        CloseClipboard();
        GlobalFree(hmem);
        return neg_err((LONG)err);
    }
    CloseClipboard();
    return 0;
}

// ---------------------------------------------------------------------------
// Single-Instance Guard, Window Activation & System Tray (Shell_NotifyIconW)
// ---------------------------------------------------------------------------

#define TRAY_CLASS_NAME L"MinimalSshVpnTrayClass"
#define TRAY_CALLBACK_MSG (WM_APP + 101)
#define TRAY_ICON_UID 1u

#define TRAY_ACT_NONE           0u
#define TRAY_ACT_RESTORE        1u
#define TRAY_ACT_TOGGLE_CONNECT 2u
#define TRAY_ACT_TEST_IP        3u
#define TRAY_ACT_COPY_PROXY     4u
#define TRAY_ACT_OPEN_LOGS      5u
#define TRAY_ACT_EXIT           6u

#define IDM_RESTORE    1001u
#define IDM_TOGGLE     1002u
#define IDM_TEST_IP    1003u
#define IDM_COPY_PROXY 1004u
#define IDM_OPEN_LOGS  1005u
#define IDM_EXIT       1006u

#define TRAY_QUEUE_CAP 16u

static HANDLE g_single_mutex = NULL;
static UINT g_msg_restore = 0u;
static UINT g_msg_taskbar_created = 0u;
static HWND g_tray_hwnd = NULL;
static HICON g_tray_icon = NULL;
static BOOL g_tray_icon_owned = FALSE;
static BOOL g_tray_active = FALSE;
static BOOL g_tray_class_reg = FALSE;
static uint32_t g_tray_state = 0u;
static uint32_t g_tray_lang_fa = 0u;
static wchar_t g_tray_tip[128] = {0};

static uint32_t g_tray_actions[TRAY_QUEUE_CAP] = {0};
static uint32_t g_tray_head = 0u;
static uint32_t g_tray_tail = 0u;
static ULONGLONG g_tray_last_click_restore_ms = 0u;

static void ensure_custom_msgs(void) {
    if (g_msg_restore == 0u) {
        g_msg_restore = RegisterWindowMessageW(L"MinimalSshVpn.RestoreWindow.v1");
    }
    if (g_msg_taskbar_created == 0u) {
        g_msg_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    }
}

static void tray_push_action(uint32_t act) {
    if (act == TRAY_ACT_RESTORE && g_tray_head != g_tray_tail) {
        uint32_t prev = (g_tray_tail + TRAY_QUEUE_CAP - 1u) % TRAY_QUEUE_CAP;
        if (g_tray_actions[prev] == TRAY_ACT_RESTORE) {
            return;
        }
    }
    uint32_t next = (g_tray_tail + 1u) % TRAY_QUEUE_CAP;
    if (next == g_tray_head) {
        // Drop oldest if queue is full.
        g_tray_head = (g_tray_head + 1u) % TRAY_QUEUE_CAP;
    }
    g_tray_actions[g_tray_tail] = act;
    g_tray_tail = next;
}

static uint32_t tray_pop_action(void) {
    if (g_tray_head == g_tray_tail) return TRAY_ACT_NONE;
    uint32_t act = g_tray_actions[g_tray_head];
    g_tray_head = (g_tray_head + 1u) % TRAY_QUEUE_CAP;
    return act;
}

static void copy_tip_wide(const uint8_t *utf8, uint64_t len) {
    wchar_t *w = utf8_to_wide_alloc(utf8, len);
    if (!w) return;
    wcsncpy_s(g_tray_tip, 128u, w, _TRUNCATE);
    free(w);
}

static void tray_add_icon_internal(void) {
    if (!g_tray_hwnd) return;
    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_tray_hwnd;
    nid.uID = TRAY_ICON_UID;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = TRAY_CALLBACK_MSG;
    nid.hIcon = g_tray_icon;
    wcsncpy_s(nid.szTip, 128u, g_tray_tip, _TRUNCATE);
    Shell_NotifyIconW(NIM_ADD, &nid);
}

static void tray_show_context_menu(HWND hwnd) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    const BOOL fa = (g_tray_lang_fa != 0u);
    const wchar_t *restore_lbl = fa ? L"نمایش Minimal SSH VPN" : L"Show Minimal SSH VPN";
    const wchar_t *toggle_lbl = fa ? L"اتصال" : L"Connect";
    if (g_tray_state == 2u) {
        toggle_lbl = fa ? L"قطع اتصال" : L"Disconnect";
    } else if (g_tray_state == 1u) {
        toggle_lbl = fa ? L"لغو اتصال" : L"Cancel Connecting";
    }
    const wchar_t *test_lbl = fa ? L"تست آی‌پی VPN" : L"Test VPN IP";
    const wchar_t *copy_lbl = fa ? L"کپی آدرس پروکسی" : L"Copy Proxy Address";
    const wchar_t *logs_lbl = fa ? L"باز کردن پوشه گزارش‌ها" : L"Open Logs Folder";
    const wchar_t *exit_lbl = fa ? L"خروج" : L"Exit";

    AppendMenuW(menu, MF_STRING, IDM_RESTORE, restore_lbl);
    SetMenuDefaultItem(menu, IDM_RESTORE, FALSE);
    AppendMenuW(menu, MF_SEPARATOR, 0u, NULL);
    AppendMenuW(menu, MF_STRING, IDM_TOGGLE, toggle_lbl);

    UINT conn_flags = MF_STRING | ((g_tray_state == 2u) ? 0u : MF_GRAYED);
    AppendMenuW(menu, conn_flags, IDM_TEST_IP, test_lbl);
    AppendMenuW(menu, conn_flags, IDM_COPY_PROXY, copy_lbl);
    AppendMenuW(menu, MF_STRING, IDM_OPEN_LOGS, logs_lbl);
    AppendMenuW(menu, MF_SEPARATOR, 0u, NULL);
    AppendMenuW(menu, MF_STRING, IDM_EXIT, exit_lbl);

    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hwnd);
    UINT cmd = (UINT)TrackPopupMenuEx(
        menu,
        TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
        pt.x, pt.y, hwnd, NULL
    );
    PostMessageW(hwnd, WM_NULL, 0u, 0);
    DestroyMenu(menu);

    switch (cmd) {
        case IDM_RESTORE:    tray_push_action(TRAY_ACT_RESTORE); break;
        case IDM_TOGGLE:     tray_push_action(TRAY_ACT_TOGGLE_CONNECT); break;
        case IDM_TEST_IP:    tray_push_action(TRAY_ACT_TEST_IP); break;
        case IDM_COPY_PROXY: tray_push_action(TRAY_ACT_COPY_PROXY); break;
        case IDM_OPEN_LOGS:  tray_push_action(TRAY_ACT_OPEN_LOGS); break;
        case IDM_EXIT:       tray_push_action(TRAY_ACT_EXIT); break;
        default: break;
    }
}

static LRESULT CALLBACK tray_wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (g_msg_taskbar_created != 0u && msg == g_msg_taskbar_created) {
        if (g_tray_active) {
            tray_add_icon_internal();
        }
        return 0;
    }
    if (g_msg_restore != 0u && msg == g_msg_restore) {
        tray_push_action(TRAY_ACT_RESTORE);
        return 0;
    }
    if (msg == TRAY_CALLBACK_MSG) {
        UINT ev = (UINT)LOWORD(lparam);
        if (ev == WM_LBUTTONUP || ev == WM_LBUTTONDBLCLK) {
            ULONGLONG now = GetTickCount64();
            if (g_tray_last_click_restore_ms == 0u || (now - g_tray_last_click_restore_ms) >= 350u) {
                g_tray_last_click_restore_ms = now;
                tray_push_action(TRAY_ACT_RESTORE);
            }
            return 0;
        }
        if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) {
            tray_show_context_menu(hwnd);
            return 0;
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

int32_t vpn_single_instance_acquire(void) {
    ensure_custom_msgs();
    if (g_single_mutex) {
        return 0;
    }
    HANDLE h = CreateMutexW(NULL, FALSE, L"Local\\MinimalSshVpn.Gui.SingleInstance");
    if (!h) {
        return neg_err((LONG)GetLastError());
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(h);
        HWND existing = FindWindowW(TRAY_CLASS_NAME, NULL);
        if (existing && g_msg_restore != 0u) {
            PostMessageW(existing, g_msg_restore, 0u, 0);
        }
        return 1;
    }
    g_single_mutex = h;
    return 0;
}

void vpn_single_instance_release(void) {
    if (g_single_mutex) {
        CloseHandle(g_single_mutex);
        g_single_mutex = NULL;
    }
}

int32_t vpn_activate_window(const uint8_t *title_utf8, uint64_t title_len) {
    wchar_t *wtitle = utf8_to_wide_alloc(title_utf8, title_len);
    if (!wtitle) return -ERROR_OUTOFMEMORY;
    FindWinCtx ctx;
    ctx.pid = GetCurrentProcessId();
    ctx.title = wtitle;
    ctx.found = NULL;
    EnumWindows(enum_find_own_window, (LPARAM)&ctx);
    free(wtitle);
    if (!ctx.found) return -ERROR_FILE_NOT_FOUND;

    if (IsIconic(ctx.found) || !IsWindowVisible(ctx.found)) {
        ShowWindow(ctx.found, SW_RESTORE);
    } else {
        ShowWindow(ctx.found, SW_SHOW);
    }
    SetForegroundWindow(ctx.found);
    return 0;
}

int32_t vpn_tray_init(const uint8_t *tooltip_utf8, uint64_t tooltip_len) {
    ensure_custom_msgs();
    if (g_tray_active) {
        copy_tip_wide(tooltip_utf8, tooltip_len);
        return 0;
    }

    HINSTANCE hInst = GetModuleHandleW(NULL);
    if (!g_tray_class_reg) {
        WNDCLASSEXW wc;
        memset(&wc, 0, sizeof(wc));
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = tray_wnd_proc;
        wc.hInstance = hInst;
        wc.lpszClassName = TRAY_CLASS_NAME;
        if (RegisterClassExW(&wc) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
            return neg_err((LONG)GetLastError());
        }
        g_tray_class_reg = TRUE;
    }

    g_tray_hwnd = CreateWindowExW(
        0u,
        TRAY_CLASS_NAME,
        L"Minimal SSH VPN Tray",
        WS_OVERLAPPED,
        0, 0, 0, 0,
        NULL, NULL, hInst, NULL
    );
    if (!g_tray_hwnd) {
        return neg_err((LONG)GetLastError());
    }

    // Load embedded small icon from exe; fallback to ExtractIconExW, then generic app icon.
    int cx = GetSystemMetrics(SM_CXSMICON);
    int cy = GetSystemMetrics(SM_CYSMICON);
    g_tray_icon = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(1), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR);
    g_tray_icon_owned = (g_tray_icon != NULL);
    if (!g_tray_icon) {
        wchar_t exe_path[MAX_PATH] = {0};
        if (GetModuleFileNameW(NULL, exe_path, MAX_PATH) > 0u) {
            HICON small_ico = NULL;
            if (ExtractIconExW(exe_path, 0, NULL, &small_ico, 1u) > 0u && small_ico) {
                g_tray_icon = small_ico;
                g_tray_icon_owned = TRUE;
            }
        }
    }
    if (!g_tray_icon) {
        g_tray_icon = LoadIconW(NULL, IDI_APPLICATION);
        g_tray_icon_owned = FALSE;
    }

    copy_tip_wide(tooltip_utf8, tooltip_len);
    g_tray_head = 0u;
    g_tray_tail = 0u;
    g_tray_state = 0u;
    g_tray_last_click_restore_ms = 0u;

    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_tray_hwnd;
    nid.uID = TRAY_ICON_UID;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = TRAY_CALLBACK_MSG;
    nid.hIcon = g_tray_icon;
    wcsncpy_s(nid.szTip, 128u, g_tray_tip, _TRUNCATE);

    if (!Shell_NotifyIconW(NIM_ADD, &nid)) {
        DWORD err = GetLastError();
        if (g_tray_icon_owned && g_tray_icon) {
            DestroyIcon(g_tray_icon);
        }
        g_tray_icon = NULL;
        g_tray_icon_owned = FALSE;
        DestroyWindow(g_tray_hwnd);
        g_tray_hwnd = NULL;
        return neg_err((LONG)err);
    }

    g_tray_active = TRUE;
    return 0;
}

int32_t vpn_tray_update(uint32_t state, const uint8_t *tooltip_utf8, uint64_t tooltip_len) {
    g_tray_state = state;
    copy_tip_wide(tooltip_utf8, tooltip_len);
    if (!g_tray_active || !g_tray_hwnd) return -1;

    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_tray_hwnd;
    nid.uID = TRAY_ICON_UID;
    nid.uFlags = NIF_TIP;
    wcsncpy_s(nid.szTip, 128u, g_tray_tip, _TRUNCATE);
    return Shell_NotifyIconW(NIM_MODIFY, &nid) ? 0 : -1;
}

int32_t vpn_tray_set_lang(uint32_t is_persian) {
    g_tray_lang_fa = (is_persian != 0u) ? 1u : 0u;
    return 0;
}

int32_t vpn_tray_balloon(
    const uint8_t *title_utf8, uint64_t title_len,
    const uint8_t *body_utf8, uint64_t body_len
) {
    if (!g_tray_active || !g_tray_hwnd) return -1;
    wchar_t *wt = utf8_to_wide_alloc(title_utf8, title_len);
    wchar_t *wb = utf8_to_wide_alloc(body_utf8, body_len);
    if (!wt || !wb) {
        free(wt);
        free(wb);
        return -ERROR_OUTOFMEMORY;
    }

    NOTIFYICONDATAW nid;
    memset(&nid, 0, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = g_tray_hwnd;
    nid.uID = TRAY_ICON_UID;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
    wcsncpy_s(nid.szInfoTitle, 64u, wt, _TRUNCATE);
    wcsncpy_s(nid.szInfo, 256u, wb, _TRUNCATE);
    free(wt);
    free(wb);
    return Shell_NotifyIconW(NIM_MODIFY, &nid) ? 0 : -1;
}

uint32_t vpn_tray_poll_action(void) {
    if (!g_tray_hwnd) return TRAY_ACT_NONE;
    MSG msg;
    while (PeekMessageW(&msg, g_tray_hwnd, 0u, 0u, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return tray_pop_action();
}

void vpn_tray_destroy(void) {
    if (g_tray_active && g_tray_hwnd) {
        NOTIFYICONDATAW nid;
        memset(&nid, 0, sizeof(nid));
        nid.cbSize = sizeof(nid);
        nid.hWnd = g_tray_hwnd;
        nid.uID = TRAY_ICON_UID;
        Shell_NotifyIconW(NIM_DELETE, &nid);
    }
    g_tray_active = FALSE;
    if (g_tray_hwnd) {
        DestroyWindow(g_tray_hwnd);
        g_tray_hwnd = NULL;
    }
    if (g_tray_icon_owned && g_tray_icon) {
        DestroyIcon(g_tray_icon);
    }
    g_tray_icon = NULL;
    g_tray_icon_owned = FALSE;
    g_tray_head = 0u;
    g_tray_tail = 0u;
    g_tray_state = 0u;
    g_tray_last_click_restore_ms = 0u;
}
