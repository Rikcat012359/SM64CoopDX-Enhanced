#include "coopresenha.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cctype>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include "pc/djui/djui_popup.h"
#include "pc/utils/json.hpp"
#if defined(_WIN32)
#include <windows.h>
#include <wininet.h>
#endif

using nlohmann::json;
namespace {
constexpr const char* kFirebaseProject = "coopresenha-1aee8";
std::mutex sMutex;
std::condition_variable sWake;
std::thread sWorker;
bool sRunning=false, sConnected=false, sLoginRequested=false, sDisconnectRequested=false;
std::string sStatus="Desconectado do CoopResenha.", sPendingUser, sPendingPassword;
std::deque<std::array<std::string,4>> sQueue;

void setStatus(const std::string& status, bool connected) {
    std::lock_guard<std::mutex> lock(sMutex);
    sStatus=status; sConnected=connected;
}

#if defined(_WIN32)
const std::string firebaseKey() {
    // Public Firebase web API key from the CoopResenha Firebase project.
    const std::string encoded="QUl6YVN5QWw0TTBMTHczWlYwWVBYWlEzWnlBVjVHRHQzdEpiTTlZ";
    static const char table[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out; int val=0, bits=-8;
    for(unsigned char c:encoded) {
        const char* p=strchr(table,c); if(!p) continue;
        val=(val<<6)+(int)(p-table); bits+=6;
        if(bits>=0) { out.push_back(char((val>>bits)&0xFF)); bits-=8; }
    }
    return out;
}

struct HttpResult { DWORD status=0; std::string body,error; };
HttpResult httpsRequest(const char* host,const char* method,const std::string& path,
                        const std::string& body,const std::string& token,
                        const char* contentType="application/json") {
    HttpResult r;
    HINTERNET session=InternetOpenA("SM64CoopDX-Enhanced",INTERNET_OPEN_TYPE_PRECONFIG,nullptr,nullptr,0);
    if(!session) { r.error="Não foi possível iniciar HTTPS."; return r; }
    DWORD timeout=10000;
    InternetSetOptionA(session,INTERNET_OPTION_CONNECT_TIMEOUT,&timeout,sizeof(timeout));
    InternetSetOptionA(session,INTERNET_OPTION_SEND_TIMEOUT,&timeout,sizeof(timeout));
    InternetSetOptionA(session,INTERNET_OPTION_RECEIVE_TIMEOUT,&timeout,sizeof(timeout));
    HINTERNET connection=InternetConnectA(session,host,INTERNET_DEFAULT_HTTPS_PORT,nullptr,nullptr,INTERNET_SERVICE_HTTP,0,0);
    if(!connection) { r.error="Não foi possível conectar ao CoopResenha."; InternetCloseHandle(session); return r; }
    const char* accept[]={"application/json","*/*",nullptr};
    HINTERNET request=HttpOpenRequestA(connection,method,path.c_str(),nullptr,nullptr,accept,
        INTERNET_FLAG_SECURE|INTERNET_FLAG_RELOAD|INTERNET_FLAG_NO_CACHE_WRITE,0);
    if(!request) { r.error="Não foi possível preparar HTTPS."; InternetCloseHandle(connection); InternetCloseHandle(session); return r; }
    std::string headers=std::string("Content-Type: ")+contentType+"\r\n";
    if(!token.empty()) headers+="Authorization: Bearer "+token+"\r\n";
    if(!HttpSendRequestA(request,headers.c_str(),(DWORD)headers.size(),body.empty()?nullptr:(LPVOID)body.data(),(DWORD)body.size())) {
        r.error="Falha ao enviar solicitação HTTPS.";
    } else {
        DWORD size=sizeof(r.status);
        HttpQueryInfoA(request,HTTP_QUERY_STATUS_CODE|HTTP_QUERY_FLAG_NUMBER,&r.status,&size,nullptr);
        char buffer[4096]; DWORD bytes=0;
        while(InternetReadFile(request,buffer,sizeof(buffer),&bytes)&&bytes>0) {
            r.body.append(buffer,bytes); bytes=0;
            if(r.body.size()>2*1024*1024) { r.error="Resposta do servidor excedeu o limite."; break; }
        }
    }
    InternetCloseHandle(request); InternetCloseHandle(connection); InternetCloseHandle(session);
    return r;
}
#endif
} // namespace

extern "C" void coopresenha_init(void) {}
extern "C" void coopresenha_shutdown(void) {}
extern "C" void coopresenha_begin_login(const char* username,const char* password) { (void)username;(void)password; }
extern "C" void coopresenha_disconnect(void) { setStatus("Desconectado do CoopResenha.",false); }
extern "C" bool coopresenha_is_connected(void) { std::lock_guard<std::mutex> lock(sMutex); return sConnected; }
extern "C" const char* coopresenha_get_status(void) { static thread_local std::string copy; std::lock_guard<std::mutex> lock(sMutex); copy=sStatus; return copy.c_str(); }
extern "C" void coopresenha_update(void) {}
