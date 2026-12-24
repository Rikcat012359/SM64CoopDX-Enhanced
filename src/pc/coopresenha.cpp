#include "coopresenha.h"
#include <string>
#include <mutex>
#include <deque>
#include "pc/djui/djui_popup.h"
namespace { std::mutex sMutex; std::string sStatus = "Desconectado do CoopResenha."; bool sConnected = false; }
extern "C" void coopresenha_init(void) {}
extern "C" void coopresenha_shutdown(void) {}
extern "C" void coopresenha_begin_login(const char* username, const char* password) { (void)username; (void)password; }
extern "C" void coopresenha_disconnect(void) { std::lock_guard<std::mutex> lock(sMutex); sConnected=false; sStatus="Desconectado do CoopResenha."; }
extern "C" bool coopresenha_is_connected(void) { std::lock_guard<std::mutex> lock(sMutex); return sConnected; }
extern "C" const char* coopresenha_get_status(void) { static thread_local std::string copy; std::lock_guard<std::mutex> lock(sMutex); copy=sStatus; return copy.c_str(); }
extern "C" void coopresenha_update(void) {}

// CoopResenha client implementation follows.
