/* Final operation in the Windows test oracles. Strict handle checking can
   terminate the process when a handle was correctly left in its parent. */
static int probe_inherited_handle(HANDLE candidate) {
    const HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD count = 0, flags = 0;
    unsigned char value = 0xa5;
    if (!WriteFile(output, &value, 1, &count, NULL) || count != 1) return 8;
    value = GetHandleInformation(candidate, &flags) ? 1 : 0;
#ifdef ASSIS_TEST_HANDLE_DENIAL_EXIT
    if (!value) ExitProcess(EXCEPTION_INVALID_HANDLE);
#endif
    if (!WriteFile(output, &value, 1, &count, NULL) || count != 1) return 8;
    return 0;
}
