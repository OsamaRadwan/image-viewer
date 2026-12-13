#pragma once
#include "decode.hpp"
#include <windows.h>
#include <atomic>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <optional>
#include <utility>

namespace iv {

constexpr UINT imageReady = WM_APP+1;
constexpr UINT folderReady = WM_APP+2;
constexpr UINT neighborReady = WM_APP+3;
constexpr UINT lowMemory = WM_APP+4;

enum class Kind { open, refit, detail, frame, clear };
struct Job {
    Request request;
    Kind kind{Kind::open};
};
struct Result {
    Image image;
    Kind kind{};
};
struct Listing {
    std::vector<std::wstring> names;
    int index{-1};
};

Listing scan(const std::wstring& path, const std::atomic<uint64_t>& current, uint64_t ticket);

// Single-slot mailboxes bound both queues, even if key repeat runs ahead of
// the decoder or if the UI is blocked inside a system dialog.
template<class Input, class Output> class Worker {
    HWND hwnd{};
    UINT message{};
    std::mutex lock;
    std::condition_variable wake;
    std::optional<Input> request;
    std::optional<Output> result;
    std::atomic<uint64_t> serial{};
    bool exiting{};
    std::thread thread;
public:
    ~Worker() { stop(); }
    void stop() {
        if (!thread.joinable()) return;
        {
            std::lock_guard guard(lock);
            ++serial;
            exiting=true;
        }
        wake.notify_one();
        thread.join();
    }
    template<class Body> void start(HWND window, UINT signal, Body body) {
        hwnd=window; message=signal;
        thread=std::thread([this,body]{
            CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            body(*this);
            CoUninitialize();
        });
    }
    void cancel() {
        std::lock_guard guard(lock);
        ++serial;
        request.reset();
        result.reset();
    }
    void submit(Input work) {
        {
            std::lock_guard guard(lock);
            ++serial;
            request=std::move(work);
            result.reset();
        }
        wake.notify_one();
    }
    std::optional<Output> take() {
        std::lock_guard guard(lock);
        return std::exchange(result,std::nullopt);
    }
    template<class Work> void run(Work work) {
        for (;;) {
            std::unique_lock guard(lock);
            wake.wait(guard,[&] {return exiting||request.has_value();});
            if (exiting) return;
            auto input=std::move(*request);
            request.reset();
            uint64_t ticket=serial;
            guard.unlock();
            auto output=work(input,serial,ticket);
            guard.lock();
            if (serial!=ticket) continue;
            result=std::move(output);
            PostMessageW(hwnd,message,0,0);
        }
    }
};

using Images = Worker<Job,Result>;
using Folders = Worker<std::wstring,Listing>;
void decodeLoop(Images& worker);
void folderLoop(Folders& worker);
} // namespace iv
