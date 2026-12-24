#include "coopresenha.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
extern "C" void djui_notification_create(const char* title, const char* sender,
                                      const char* preview, const char* context);
#include "pc/utils/json.hpp"
#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#endif

using nlohmann::json;
namespace {
std::mutex sMutex;
std::thread sWorker;
bool sRunning=false, sConnected=false;
std::string sStatus="Ponte CoopResenha desligada.";
std::deque<std::array<std::string,4>> sQueue;
#if defined(_WIN32)
constexpr unsigned short kPort=47654;
SOCKET sListenSocket=INVALID_SOCKET;

std::string lower(std::string value) {
    std::transform(value.begin(),value.end(),value.begin(),[](unsigned char c){return (char)std::tolower(c);});
    return value;
}

void sendReply(SOCKET client,int status,const char* reason,const std::string& body,
               const std::string& allowedOrigin) {
    std::string header="HTTP/1.1 "+std::to_string(status)+" "+reason+"\r\n";
    if (!allowedOrigin.empty()) {
        header+="Access-Control-Allow-Origin: "+allowedOrigin+"\r\n";
        header+="Vary: Origin\r\n";
        header+="Access-Control-Allow-Methods: POST, OPTIONS\r\n";
        header+="Access-Control-Allow-Headers: Content-Type\r\n";
        header+="Access-Control-Allow-Private-Network: true\r\n";
        header+="Access-Control-Max-Age: 600\r\n";
    }
    header+="Content-Type: application/json\r\n";
    header+="Cache-Control: no-store\r\n";
    header+="Connection: close\r\n";
    header+="Content-Length: "+std::to_string(body.size())+"\r\n\r\n";
    header+=body;
    size_t sent=0;
    while (sent<header.size()) {
        int count=send(client,header.data()+sent,(int)(header.size()-sent),0);
        if (count<=0) { break; }
        sent+=(size_t)count;
    }
}

void acceptNotification(const std::string& body) {
    json data=json::parse(body,nullptr,false);
    if(data.is_discarded()||!data.is_object()) return;
    auto get=[&](const char* key)->std::string {
        if(!data.contains(key)||!data[key].is_string()) return "";
        std::string value=data[key].get<std::string>();
        if(value.size()>240) value.resize(240);
        return value;
    };
    std::string sender=get("sender"), preview=get("preview"), room=get("room");
    if(sender.empty()||preview.empty()) return;
    if(room.empty()) room="Conversa";
    std::array<std::string,4> item={
        "CoopResenha · "+room,
        sender,
        preview,
        "Nova mensagem · "+room
    };
    std::lock_guard<std::mutex> lock(sMutex);
    // Never replace an already queued notification.
    if(sQueue.size()<128) sQueue.push_back(std::move(item));
}

void handleClient(SOCKET client) {
    std::string request;
    char buffer[4096];
    size_t headerEnd=std::string::npos;
    size_t contentLength=0;
    while(request.size()<16384) {
        int count=recv(client,buffer,sizeof(buffer),0);
        if(count<=0) break;
        request.append(buffer,(size_t)count);
        if(headerEnd==std::string::npos) {
            headerEnd=request.find("\r\n\r\n");
            if(headerEnd!=std::string::npos) {
                std::string rawHeaders=request.substr(0,headerEnd);
                std::string headers=lower(rawHeaders);
                size_t at=headers.find("\r\ncontent-length:");
                if(at!=std::string::npos) {
                    at+=17;
                    while(at<headers.size()&&(headers[at]==' '||headers[at]=='\t')) ++at;
                    contentLength=(size_t)std::strtoul(headers.c_str()+at,nullptr,10);
                }
            }
        }
        if(headerEnd!=std::string::npos&&request.size()>=headerEnd+4+contentLength) break;
    }

    const size_t lineEnd=request.find("\r\n");
    const std::string firstLine=lineEnd==std::string::npos?request:request.substr(0,lineEnd);
    std::string origin;
    if(headerEnd!=std::string::npos) {
        const std::string rawHeaders=request.substr(0,headerEnd);
        const std::string headers=lower(rawHeaders);
        size_t originAt=headers.find("\r\norigin:");
        if(originAt!=std::string::npos) {
            size_t valueAt=originAt+9;
            while(valueAt<rawHeaders.size()&&(rawHeaders[valueAt]==' '||rawHeaders[valueAt]=='\t')) ++valueAt;
            size_t valueEnd=rawHeaders.find("\r\n",valueAt);
            origin=rawHeaders.substr(valueAt,valueEnd==std::string::npos?std::string::npos:valueEnd-valueAt);
        }
    }
    const bool allowedOrigin=lower(origin)=="https://rikcat012359.github.io";

    if(firstLine.rfind("OPTIONS ",0)==0) {
        if(allowedOrigin) sendReply(client,204,"No Content","",origin);
        else sendReply(client,403,"Forbidden","{\"received\":false}","");
    } else if(firstLine.rfind("POST /coopresenha/notification ",0)==0&&headerEnd!=std::string::npos) {
        if(!allowedOrigin) {
            sendReply(client,403,"Forbidden","{\"received\":false}","");
        } else if(contentLength>4096 || request.size()<headerEnd+4+contentLength) {
            sendReply(client,413,"Payload Too Large","{\"received\":false}",origin);
        } else {
            std::string body=request.substr(headerEnd+4,contentLength);
            acceptNotification(body);
            sendReply(client,200,"OK","{\"received\":true}",origin);
        }
    } else {
        sendReply(client,404,"Not Found","{\"received\":false}","");
    }
}

void serverLoop() {
    for(;;) {
        SOCKET server;
        {
            std::lock_guard<std::mutex> lock(sMutex);
            if(!sRunning) break;
            server=sListenSocket;
        }
        SOCKET client=accept(server,nullptr,nullptr);
        if(client==INVALID_SOCKET) {
            std::lock_guard<std::mutex> lock(sMutex);
            if(!sRunning) break;
            continue;
        }
        DWORD timeout=2500;
        setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof(timeout));
        handleClient(client);
        closesocket(client);
    }
}
#endif
} // namespace

extern "C" void coopresenha_init(void) {
#if defined(_WIN32)
    std::lock_guard<std::mutex> lock(sMutex);
    if(sRunning) return;
    WSADATA data;
    if(WSAStartup(MAKEWORD(2,2),&data)!=0) {
        sStatus="Não foi possível iniciar a ponte local do CoopResenha.";
        sConnected=false;
        return;
    }
    SOCKET server=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(server==INVALID_SOCKET) {
        WSACleanup(); sStatus="Não foi possível criar a ponte local."; sConnected=false; return;
    }
    sockaddr_in address{};
    address.sin_family=AF_INET;
    address.sin_port=htons(kPort);
    address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    BOOL reuse=TRUE;
    setsockopt(server,SOL_SOCKET,SO_REUSEADDR,(const char*)&reuse,sizeof(reuse));
    if(bind(server,(sockaddr*)&address,sizeof(address))==SOCKET_ERROR||listen(server,8)==SOCKET_ERROR) {
        closesocket(server); WSACleanup();
        sStatus="A porta local 47654 já está em uso.";
        sConnected=false;
        return;
    }
    sListenSocket=server; sRunning=true; sConnected=true;
    sStatus="Ponte local ativa · 127.0.0.1:47654";
    sWorker=std::thread(serverLoop);
#else
    std::lock_guard<std::mutex> lock(sMutex);
    sStatus="A ponte CoopResenha está disponível no build Windows.";
    sConnected=false;
#endif
}

extern "C" void coopresenha_shutdown(void) {
#if defined(_WIN32)
    SOCKET server=INVALID_SOCKET;
    {
        std::lock_guard<std::mutex> lock(sMutex);
        if(!sRunning) return;
        sRunning=false; sConnected=false;
        server=sListenSocket; sListenSocket=INVALID_SOCKET;
        sStatus="Ponte CoopResenha desligada.";
    }
    if(server!=INVALID_SOCKET) {
        shutdown(server,SD_BOTH);
        closesocket(server);
    }
    if(sWorker.joinable()) sWorker.join();
    {
        std::lock_guard<std::mutex> lock(sMutex);
        sQueue.clear();
    }
    WSACleanup();
#else
    std::lock_guard<std::mutex> lock(sMutex);
    sQueue.clear();
    sConnected=false;
#endif
}

extern "C" void coopresenha_disconnect(void) {
    coopresenha_shutdown();
}

extern "C" bool coopresenha_is_connected(void) {
    std::lock_guard<std::mutex> lock(sMutex);
    return sConnected;
}

extern "C" const char* coopresenha_get_status(void) {
    static thread_local std::string copy;
    std::lock_guard<std::mutex> lock(sMutex);
    copy=sStatus;
    return copy.c_str();
}

extern "C" void coopresenha_update(void) {
    for(int i=0;i<8;++i) {
        std::array<std::string,4> item;
        {
            std::lock_guard<std::mutex> lock(sMutex);
            if(sQueue.empty()) break;
            item=std::move(sQueue.front());
            sQueue.pop_front();
        }
        djui_notification_create(item[0].c_str(),item[1].c_str(),item[2].c_str(),item[3].c_str());
    }
}
