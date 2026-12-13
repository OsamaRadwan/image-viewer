#include "update.hpp"
#include <windows.h>
#include <winhttp.h>

namespace iv::update {
namespace {
struct InternetHandle {
    HINTERNET value;
    explicit InternetHandle(HINTERNET h):value(h) {}
    InternetHandle(const InternetHandle&)=delete;
    ~InternetHandle() { if (value) WinHttpCloseHandle(value); }
};

// WinHTTP can deliver its last callback after cancellation. Give the request
// ownership of its read buffer and event until HANDLE_CLOSING is delivered.
struct Transfer {
    HANDLE event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    std::array<unsigned char,65536> buffer;
    std::atomic<DWORD> status{},length{};
    ~Transfer() { if (event) CloseHandle(event); }

    static void CALLBACK notify(HINTERNET,DWORD_PTR context,DWORD reason,void*,DWORD size) {
        auto transfer=reinterpret_cast<Transfer*>(context);
        if (!transfer) return;
        if (reason==WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) {
            delete transfer;
        } else if (reason==WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE ||
                   reason==WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE ||
                   reason==WINHTTP_CALLBACK_STATUS_READ_COMPLETE ||
                   reason==WINHTTP_CALLBACK_STATUS_REQUEST_ERROR) {
            transfer->length=size;
            transfer->status=reason;
            SetEvent(transfer->event);
        }
    }

    bool wait(Ticket ticket,ULONGLONG deadline,DWORD expected) const {
        while (!ticket.cancelled() && GetTickCount64()<deadline) {
            auto result=WaitForSingleObject(event,50);
            if (result==WAIT_OBJECT_0) return !ticket.cancelled() && status==expected;
            if (result!=WAIT_TIMEOUT) break;
        }
        return false;
    }
};
}

State download(Ticket ticket,const std::wstring& name,size_t limit,Bytes& data) {
    if (ticket.cancelled()) return State::cancelled;
    if (name.empty() || name.find_first_not_of(L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.-")
                       !=std::wstring::npos || name.find(L"..")!=std::wstring::npos) return State::invalid;
    data.clear();
    const auto deadline=GetTickCount64()+(limit>1024*1024?900000:45000);
    auto failure=[&]{return ticket.cancelled()?State::cancelled:State::connection;};
    InternetHandle session(WinHttpOpen(L"ImageViewer/Windows",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,WINHTTP_FLAG_ASYNC));
    if (!session.value || !WinHttpSetTimeouts(session.value,8000,12000,15000,30000)) return failure();
    InternetHandle connection(WinHttpConnect(session.value,L"raw.githubusercontent.com",INTERNET_DEFAULT_HTTPS_PORT,0));
    if (!connection.value) return failure();
    auto path=L"/OsamaRadwan/image-viewer/main/"+name;
    InternetHandle request(WinHttpOpenRequest(connection.value,L"GET",path.c_str(),nullptr,WINHTTP_NO_REFERER,
                                              WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH));
    if (!request.value) return failure();
    DWORD disable=WINHTTP_DISABLE_AUTHENTICATION|WINHTTP_DISABLE_COOKIES|WINHTTP_DISABLE_REDIRECTS;
    if (!WinHttpSetOption(request.value,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof(disable))) return failure();
    auto owned=std::make_unique<Transfer>();
    DWORD_PTR context=reinterpret_cast<DWORD_PTR>(owned.get());
    constexpr DWORD events=WINHTTP_CALLBACK_FLAG_HANDLES|WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE|
        WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE|WINHTTP_CALLBACK_FLAG_READ_COMPLETE|WINHTTP_CALLBACK_FLAG_REQUEST_ERROR;
    if (!owned->event || !WinHttpSetOption(request.value,WINHTTP_OPTION_CONTEXT_VALUE,&context,sizeof(context)) ||
        WinHttpSetStatusCallback(request.value,Transfer::notify,events,0)==WINHTTP_INVALID_STATUS_CALLBACK)
        return failure();
    auto transfer=owned.release();
    if (!WinHttpSendRequest(request.value,L"Cache-Control: no-cache\r\n",DWORD(-1),WINHTTP_NO_REQUEST_DATA,0,0,context) ||
        !transfer->wait(ticket,deadline,WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE) ||
        !WinHttpReceiveResponse(request.value,nullptr) ||
        !transfer->wait(ticket,deadline,WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE)) return failure();
    auto number=[&](DWORD header,DWORD& value) {
        DWORD n=sizeof(value);
        return WinHttpQueryHeaders(request.value,header|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&value,&n,nullptr);
    };
    DWORD status{},size{};
    if (!number(WINHTTP_QUERY_STATUS_CODE,status) || status!=200) return failure();
    bool sized=number(WINHTTP_QUERY_CONTENT_LENGTH,size);
    if (sized && (size==0 || size>limit)) return State::invalid;
    if (sized) data.reserve(size);
    for (;;) {
        if (ticket.cancelled()) return State::cancelled;
        if (!WinHttpReadData(request.value,transfer->buffer.data(),DWORD(transfer->buffer.size()),nullptr) ||
            !transfer->wait(ticket,deadline,WINHTTP_CALLBACK_STATUS_READ_COMPLETE)) return failure();
        DWORD n=transfer->length;
        if (!n) break;
        if (n>transfer->buffer.size() || n>limit-data.size()) return State::invalid;
        data.insert(data.end(),transfer->buffer.begin(),transfer->buffer.begin()+n);
    }
    return data.empty() || (sized && data.size()!=size)?State::invalid:State::ready;
}
} // namespace iv::update
