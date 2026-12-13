#pragma once
#include "workers.hpp"
#include "clipboard.hpp"
#include <commctrl.h>
#include <array>
#include <string>

namespace iv {

enum Action {
    none, openMain, retry, openBar, copyImage, trash, previous, next, play, minus, plus, fit, actual,
    fullscreen, settingsHome, more, openMenu, rotate, details, background, reveal, restorePrompt, settings, shortcuts,
    count
};
enum Timer : UINT_PTR { idleTimer=1, animationTimer, resizeTimer, loadingTimer, prefetchTimer, copyTimer };
struct Button {
    HWND window{};
    const wchar_t* name{};
    const wchar_t* tip{};
    const wchar_t* glyph{};
    const wchar_t* label{};
    const wchar_t* key{};
    bool hot{}, compact{};
};

struct Theme {
    COLORREF canvas, bar, edge, hover, press, text, secondary, muted,
             accent, ink, selected, menu, error;
    bool contrast{};
};

struct Fonts {
    HFONT normal{}, medium{}, small{}, title{}, symbol{}, large{};
    void release();
};
struct App {
    HWND hwnd{}, tooltip{}, zoomText{}, positionText{}, statusText{};
    std::array<Button,Action::count> buttons{};
    Theme theme{};
    Fonts fonts{};
    UINT dpi{96};
    int width{},height{},barTop{},centerY{};
    RECT menuRect{},zoomRect{},positionRect{};
    std::vector<int> dividers;
    bool full{}, hidden{}, menu{}, keyboard{}, solid{}, dragging{}, minimized{}, playing{}, reduced{};
    bool loading{}, showLoading{}, needScan{}, awaitingFrame{}, frameDue{}, detailPending{}, refitPending{};
    WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
    DWORD savedStyle{};
    POINT dragPoint{}, lastMouse{-1,-1};
    ULONGLONG deadline{};
    UINT remaining{};
    int pendingSteps{}, turns{};
    std::wstring path;
    Listing listing;
    Images images, neighbor;
    Copies copies;
    bool copyStarted{},copying{},copied{};
    Folders folders;
    bool prefetchStarted{}, prefetching{}, folderStarted{};
    int direction{1};
    std::wstring neighborPath;
    std::optional<Image> prepared;
    HANDLE pressure{}, waitHandle{};
    int neighborWidth{},neighborHeight{};
    Image image;
    std::optional<Image> detail, upcoming;
    Rect requested{};
    View view;
    Pixels surface;
    bool dirty{true};
    bool preview{}, offerRestore{};

    int px(int v) const { return MulDiv(v,int(dpi),96); }
    bool empty() const { return path.empty(); }
    bool ready() const { return !image.pixels.data.empty() && !loading; }
    bool animated() const { return ready() && image.duration>0; }
    bool running() const { return animated() && playing && !minimized; }
    bool failed() const { return !loading && image.error!=Error::none; }
    bool toolbar() const { return (!empty() || full) && !hidden; }
    HWND button(Action id) const {return buttons[id].window;}
    void initialize();
    void appearance();
    void layout();
    void refresh();
    void labels();
    void paint();
    void paintContent(HDC dc, RECT invalidated);
    void drawButton(const DRAWITEMSTRUCT& draw);
    void setMenu(bool visible);
    void focusStep(int direction);
    void mouseActivity();
    void hideBar();
    void toggleFull();
    void choose();
    void showSettings();
    void copyPicture();
    void gotCopy();
    void clearCopyFeedback();
    bool canRecycle() const { return !loading && image.identified && listing.index>=0; }
    static bool skipsDeletePrompt();
    void setSkipDeletePrompt(bool skip);
    void askToRecycle();
    void afterRecycle();
    void open(std::wstring name, bool newFolder=true);
    void step(int by);
    void gotFolder();
    void scheduleNeighbor();
    void prepareNeighbor();
    void dropNeighbor();
    void gotNeighbor();
    bool useNeighbor(const std::wstring& file);
    void display(Image incoming);
    void gotImage();
    void pauseClock();
    void resumeClock();
    void tick();
    void changeView();
    void sharpen();
    void startRefit();
    void zoomBy(double factor, int x, int y);
    void command(Action id);
    bool key(WPARAM key);
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);
};

} // namespace iv
