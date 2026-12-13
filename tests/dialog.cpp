// The test executable runs the production action with stand-ins for the popup,
// user settings, and shell. No picture moves and no user preference changes.
#include "delete_dialog.hpp"
#include "recycle.hpp"
#include <cwchar>

int deletePrompts=0, invalidPrompts=0, recycleAttempts=0;
int dialogChoice=IDCANCEL;
BOOL checkSkip=FALSE;
bool cancelShell=false;
static std::optional<DWORD> stored;

static bool testPrompt(const iv::App& app,const std::wstring& path,BOOL& remember) {
    ++deletePrompts;
    if (path!=app.path || iv::filename(path)!=L"Photo2.png" || remember) ++invalidPrompts;
    remember=checkSkip;
    return dialogChoice==IDYES;
}
static LONG testRead(HKEY root,LPCWSTR key,LPCWSTR name,DWORD flags,LPDWORD,void* out,LPDWORD size) {
    if (root!=HKEY_CURRENT_USER || wcscmp(key,L"Software\\ImageViewer.Native") ||
        wcscmp(name,L"SkipDeleteConfirmation") || flags!=RRF_RT_REG_DWORD || *size!=sizeof(DWORD))
        ++invalidPrompts;
    if (!stored) return ERROR_FILE_NOT_FOUND;
    *static_cast<DWORD*>(out)=*stored;
    return ERROR_SUCCESS;
}
static LONG testWrite(HKEY root,LPCWSTR key,LPCWSTR name,DWORD type,const void* value,DWORD size) {
    if (root!=HKEY_CURRENT_USER || wcscmp(key,L"Software\\ImageViewer.Native") ||
        wcscmp(name,L"SkipDeleteConfirmation") || type!=REG_DWORD || size!=sizeof(DWORD))
        ++invalidPrompts;
    stored=*static_cast<const DWORD*>(value);
    return ERROR_SUCCESS;
}
static iv::RecycleStatus testRecycle(const std::wstring&,const iv::Image&) {
    ++recycleAttempts;
    return cancelShell ? iv::RecycleStatus::canceled : iv::RecycleStatus::moved;
}

#define RegGetValueW testRead
#define RegSetKeyValueW testWrite
#define confirmRecycle testPrompt
#define recyclePhoto testRecycle
#include "../src/delete_action.cpp"
#undef recyclePhoto
#undef confirmRecycle
#undef RegSetKeyValueW
#undef RegGetValueW
