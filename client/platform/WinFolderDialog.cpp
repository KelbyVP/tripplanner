#include "WinFolderDialog.h"

#ifdef Q_OS_WIN
#include <shlobj.h>
#include <shobjidl.h>
#endif

QString nativeWinFolderPick()
{
#ifdef Q_OS_WIN
    IFileOpenDialog *dlg = nullptr;
    const HRESULT created = CoCreateInstance(CLSID_FileOpenDialog, nullptr,
                                             CLSCTX_INPROC_SERVER,
                                             IID_PPV_ARGS(&dlg));
    if (FAILED(created) || !dlg)
        return {};
    DWORD opts = 0;
    dlg->GetOptions(&opts);
    dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    QString folder;
    if (SUCCEEDED(dlg->Show(nullptr))) {
        IShellItem *item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path) {
                folder = QString::fromWCharArray(path);
                CoTaskMemFree(path);
            }
            item->Release();
        }
    }
    dlg->Release();
    return folder;
#else
    return {};
#endif
}
