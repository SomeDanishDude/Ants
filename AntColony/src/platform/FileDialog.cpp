#include "platform/FileDialog.h"

#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>
#include <shobjidl.h>

namespace ant::dialog {

namespace {

const COMDLG_FILTERSPEC kFilters[] = {{L"Ant Colony save (*.antsave)", L"*.antsave"}, {L"All files (*.*)", L"*.*"}};

template <class T>
struct Com {
    T* p = nullptr;
    ~Com() { if (p) p->Release(); }
    T* operator->() const { return p; }
};

void startInDownloads(IFileDialog* d) {
    PWSTR path = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Downloads, 0, nullptr, &path))) {
        Com<IShellItem> folder;
        if (SUCCEEDED(SHCreateItemFromParsingName(path, nullptr, IID_PPV_ARGS(&folder.p)))) d->SetDefaultFolder(folder.p);
        CoTaskMemFree(path);
    }
}

std::optional<std::filesystem::path> result(IFileDialog* d) {
    Com<IShellItem> item;
    if (FAILED(d->GetResult(&item.p))) return std::nullopt;
    PWSTR path = nullptr;
    if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) return std::nullopt;
    std::filesystem::path out(path);
    CoTaskMemFree(path);
    return out;
}

} // namespace

std::optional<std::filesystem::path> openSave(sf::WindowHandle owner) {
    Com<IFileOpenDialog> d;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d.p)))) return std::nullopt;
    d->SetFileTypes(UINT(std::size(kFilters)), kFilters);
    d->SetTitle(L"Import an Ant Colony save");
    startInDownloads(d.p);
    if (FAILED(d->Show(reinterpret_cast<HWND>(owner)))) return std::nullopt;
    return result(d.p);
}

std::optional<std::filesystem::path> saveAs(sf::WindowHandle owner, const std::wstring& defaultName) {
    Com<IFileSaveDialog> d;
    if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d.p)))) return std::nullopt;
    d->SetFileTypes(UINT(std::size(kFilters)), kFilters);
    d->SetDefaultExtension(L"antsave");
    d->SetFileName(defaultName.c_str());
    d->SetTitle(L"Export save file");
    startInDownloads(d.p);
    if (FAILED(d->Show(reinterpret_cast<HWND>(owner)))) return std::nullopt;
    return result(d.p);
}

} // namespace ant::dialog
