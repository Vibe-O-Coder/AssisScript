/* Trusted Win32 input adapter. The system supplies preedit and candidates.
   Only complete, confirmed UTF-16 results cross the AssisScript boundary. */
static int64_t ime_focus(Window *w, RECT *area) {
    if (!w->text_input || !w->access || w->text_document <= 0) return 0;
    Access *access = w->access;
    for (int64_t i = 1; i < access->count; i++) {
        const int64_t *row = access->words + i * 8;
        if (edit_role(row[0]) && (row[1] & 7) == 2 && access_rect(w, row, area))
            return access->document;
    }
    return 0;
}

static void ime_start(Window *w) {
    if (w->ime_projection < 0) return;
    RECT area;
    w->ime_projection = ime_focus(w, &area);
    if (!w->ime_projection) return;
    HIMC context = ImmGetContext(w->hwnd);
    if (!context) return;
    COMPOSITIONFORM placement = {0};
    placement.dwStyle = CFS_POINT;
    placement.ptCurrentPos.x = area.left;
    placement.ptCurrentPos.y = area.top;
    ImmSetCompositionWindow(context, &placement);
    ImmReleaseContext(w->hwnd, context);
}

static void ime_invalidate(Window *w) {
    const int composing = w->ime_projection > 0;
    w->ime_projection = 0;
    w->ime_delivered = 0;
    SecureZeroMemory(w->ime_results, sizeof(w->ime_results));
    unsigned kept = 0;
    for (unsigned i = 0; i < w->count; i++)
        if (w->events[i].kind != 15) w->events[kept++] = w->events[i];
    w->count = kept;
    if (composing && w->hwnd) {
        HIMC context = ImmGetContext(w->hwnd);
        if (context) {
            w->ime_projection = -1;
            ImmNotifyIME(context, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
            w->ime_projection = 0;
            ImmReleaseContext(w->hwnd, context);
        }
    }
}

static int32_t ime_queue_result(Window *w, const WCHAR *units, int64_t count) {
    if (!w->ime_enabled || w->ime_projection <= 0 || !w->access ||
        w->ime_projection != w->access->document || w->text_document <= 0) return -2;
    if (!units || count < 1) return -1;
    if (count > IME_BYTES) return -4;
    ImeResult *result = NULL;
    for (unsigned i = 0; i < IME_RESULTS; i++) {
        if (!w->ime_results[i].request) {result = &w->ime_results[i]; break;}
    }
    if (!result) return -4;
    int size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, units, (int)count,
        (char *)result->text, sizeof(result->text), NULL, NULL);
    if (!size) return GetLastError() == ERROR_INSUFFICIENT_BUFFER ? -4 : -1;
    unsigned queued = w->count;
    enqueue(w, 15, size, w->text_document);
    if (w->failure || w->count == queued) return -6;
    result->request = w->request;
    result->projection = w->ime_projection;
    result->size = size;
    return 0;
}

static void ime_receive(Window *w) {
    if (w->ime_projection <= 0) return;
    HIMC context = ImmGetContext(w->hwnd);
    if (!context) return;
    WCHAR units[IME_BYTES];
    LONG length = ImmGetCompositionStringW(context, GCS_RESULTSTR, NULL, 0);
    if (length > 0 && length <= (LONG)sizeof(units) && length % sizeof(WCHAR) == 0 &&
        ImmGetCompositionStringW(context, GCS_RESULTSTR, units, (DWORD)length) == length)
        ime_queue_result(w, units, length / sizeof(WCHAR));
    ImmReleaseContext(w->hwnd, context);
    /* A continuous composition may start again on the same projection. The
       next STARTCOMPOSITION refreshes its focus and placement. */
    w->ime_projection = 0;
    w->high_surrogate = 0;
}

int32_t assisp_ime_events(int64_t token, int32_t enabled) {
    Window *w = NULL; int code = access_window(token, &w);
    if (code) return code;
    if (enabled != 0 && enabled != 1) return -1;
    if (enabled && (!w->text_input || w->text_document <= 0)) return -2;
    if (!enabled) ime_invalidate(w);
    w->ime_enabled = enabled;
    return 0;
}

int32_t assisp_ime_result(int64_t token, int64_t document, int64_t request,
        uint8_t *output, int64_t capacity) {
    Window *w = NULL; int code = access_window(token, &w);
    if (code) return code;
    if (!output || capacity < 1 || capacity > IME_BYTES) return -1;
    if (!w->ime_enabled || !w->access || document <= 0 || document != w->text_document ||
        request <= 0 || request != w->ime_delivered) return -2;
    for (unsigned i = 0; i < IME_RESULTS; i++) {
        ImeResult *result = &w->ime_results[i];
        if (result->request != request || result->projection != w->access->document) continue;
        if (result->size > capacity) return -4;
        int size = result->size;
        memcpy(output, result->text, (size_t)size);
        SecureZeroMemory(result, sizeof(*result));
        w->ime_delivered = 0;
        return size;
    }
    return -2;
}

#ifdef ASSISP_TESTING
ASSISP_API int32_t assisp_test_ime_start(int64_t token) {
    Window *w = NULL; int code = access_window(token, &w);
    if (code) return code;
    if (!w->ime_enabled) return -2;
    ime_start(w);
    return w->ime_projection > 0 ? 0 : -2;
}

ASSISP_API int32_t assisp_test_ime_submit(int64_t token, const WCHAR *units, int64_t count) {
    Window *w = NULL; int code = access_window(token, &w);
    if (code) return code;
    code = ime_queue_result(w, units, count);
    w->ime_projection = 0;
    return code;
}
#endif
