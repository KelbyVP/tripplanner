#pragma once

// A qFatal() in an MSVC debug build reaches _CrtDbgReport, which opens a modal
// dialog. Qt does this for a missing platform plugin, among other faults. No Qt
// environment variable turns that dialog off, and a modal dialog stops an
// automated gate until a person clicks it.
//
// This header routes every CRT report to stderr before main() runs. The process
// then prints the fault and exits with a non-zero code. Include it first in
// every test translation unit. It compiles to nothing outside MSVC debug.

#if defined(_MSC_VER) && defined(_DEBUG)

#include <crtdbg.h>
#include <stdlib.h>

namespace {

/// Sends CRT error, assert, and warning reports to stderr instead of a dialog.
struct TpCrtReportToStderr
{
    TpCrtReportToStderr()
    {
        const int reports[] = {_CRT_WARN, _CRT_ERROR, _CRT_ASSERT};
        for (int report : reports) {
            _CrtSetReportMode(report, _CRTDBG_MODE_FILE);
            _CrtSetReportFile(report, _CRTDBG_FILE_STDERR);
        }
        // Stop the CRT and Windows Error Reporting from adding their own boxes.
        _set_error_mode(_OUT_TO_STDERR);
        _set_abort_behavior(_WRITE_ABORT_MSG, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    }
};

// A namespace-scope object runs its constructor before main().
[[maybe_unused]] const TpCrtReportToStderr tpCrtReportToStderr;

} // namespace

#endif // _MSC_VER && _DEBUG
