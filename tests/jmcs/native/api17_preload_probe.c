/* Optional API17 emulator probe. It exercises only the project-owned callback
 * harness with synthetic descriptors. It is not a JMCS hook or receiver ABI. */
#include <unistd.h>

extern int32_t cl_native_info_test_entry(void);

__attribute__((constructor))
static void run_companion_startup(void) {
    static const char pass[] = "CL_INFO_COMPANION_INIT_PASS\n";
    static const char fail[] = "CL_INFO_COMPANION_INIT_FAIL\n";
    const char *message = cl_native_info_test_entry() == 0 ? pass : fail;
    size_t left = message == pass ? sizeof(pass) - 1 : sizeof(fail) - 1;
    while (left) {
        ssize_t written = write(STDOUT_FILENO, message, left);
        if (written <= 0) return;
        message += written;
        left -= (size_t)written;
    }
}
