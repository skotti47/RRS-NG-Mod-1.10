// Run only as a separate test process. Intentional synthetic exception to
// exercise crash-report handling, not the renderer or the installed game.
#include "crash-handler.h"
#ifdef _WIN32
#include <windows.h>
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    setup_crash_handler(argv[1]);
    RaiseException(EXCEPTION_INT_DIVIDE_BY_ZERO, 0, 0, nullptr);
    return 3;
}
#else
int main() { return 77; }
#endif