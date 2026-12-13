#include "delete_dialog.hpp"
#include "recycle.hpp"

namespace iv {
namespace {
constexpr wchar_t settingsKey[]=L"Software\\ImageViewer.Native";
constexpr wchar_t skipValue[]=L"SkipDeleteConfirmation";

} // namespace

bool App::skipsDeletePrompt() {
    // Only an explicit opt-out suppresses the dialog. Re-read on each action
    // so a preference change in another viewer window takes effect immediately.
    DWORD value=0, bytes=sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER,settingsKey,skipValue,RRF_RT_REG_DWORD,
                        nullptr,&value,&bytes)==ERROR_SUCCESS && value==1;
}

void App::setSkipDeletePrompt(bool skip) {
    DWORD value=skip?1:0;
    if (RegSetKeyValueW(HKEY_CURRENT_USER,settingsKey,skipValue,REG_DWORD,&value,sizeof(value))!=ERROR_SUCCESS) {
        TaskDialog(hwnd,nullptr,L"Image Viewer",L"Couldn’t save the delete preference",
            skip ? L"Your picture was moved. The viewer will ask again next time."
                 : L"The confirmation is still off. Windows couldn’t save the change.",
            TDCBF_OK_BUTTON,nullptr,nullptr);
    }
}

void App::askToRecycle() {
    if (!canRecycle()) return;
    const auto original=path;
    const auto id=image.fileId;
    bool resume=playing;
    if (resume) {
        pauseClock();
        playing=false;
        labels();
    }
    BOOL remember=FALSE;
    bool confirmed=skipsDeletePrompt() || confirmRecycle(*this,original,remember);
    if (path!=original || image.fileId!=id || !canRecycle()) return;
    if (confirmed) {
        auto status=recyclePhoto(original,image);
        if (status==RecycleStatus::moved) {
            if (remember) setSkipDeletePrompt(true);
            afterRecycle();
            return;
        }
        if (status!=RecycleStatus::canceled) {
            const wchar_t* reason=status==RecycleStatus::changed ?
                L"The file has changed since you opened it. Reopen it to check the new picture." :
                L"Windows could not move this file to the Recycle Bin. Check that the file is still here and the drive supports recycling.";
            TaskDialog(hwnd,nullptr,L"Image Viewer",L"Couldn’t move the picture",reason,TDCBF_OK_BUTTON,nullptr,nullptr);
        }
    }
    if (resume && animated()) {
        playing=true; labels(); resumeClock();
    }
    mouseActivity();
}

void App::afterRecycle() {
    if (listing.index<0 || listing.index>=int(listing.names.size())) return;
    SetFocus(hwnd);
    clearCopyFeedback();
    dropNeighbor();
    KillTimer(hwnd,animationTimer);
    KillTimer(hwnd,resizeTimer);
    images.cancel();
    folders.cancel();
    surface={};
    listing.names.erase(listing.names.begin()+listing.index);
    if (!listing.names.empty()) {
        direction=listing.index==int(listing.names.size())?-1:1;
        if (direction<0) --listing.index;
        open(folder(path)+listing.names[listing.index],false);
    } else {
        // There is no next file to replace a decoder holding animation bytes.
        images.submit({{},Kind::clear});
        path.clear();
        listing={};
        image={}; detail.reset(); upcoming.reset();
        pendingSteps=turns=0;
        playing=loading=showLoading=preview=false;
        detailPending=refitPending=awaitingFrame=frameDue=false;
        view.reset(0,0,1);
        SetWindowTextW(hwnd,L"Image Viewer");
        layout();
    }
    mouseActivity();
}
} // namespace iv
