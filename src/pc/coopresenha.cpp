#include "coopresenha.h"

#include <windows.h>
#include <string>
#include <vector>
#include "pc/gfx/gfx_sdl.h"

namespace {
constexpr int kToggleHotkeyId = 0x4352;
constexpr UINT kToggleModifiers = MOD_CONTROL | MOD_SHIFT;
constexpr UINT kToggleKey = VK_F10;

HANDLE sProcessHandle = nullptr;
DWORD sProcessId = 0;
HWND sParentWindow = nullptr;
HWND sAppWindow = nullptr;
WNDPROC sPreviousWndProc = nullptr;
bool sHotkeyRegistered = false;
bool sVisible = false;
bool sEmbedded = false;
std::string sStatus = "Cliente CoopResenha integrado pronto.";
RECT sLastClientRect = { 0, 0, 0, 0 };

std::wstring getGameDirectory() {
    std::vector<wchar_t> path(32768, L'\0');
    DWORD length = GetModuleFileNameW(nullptr, path.data(), (DWORD)path.size());
    if (length == 0 || length >= path.size()) {
        return L"";
    }

    std::wstring result(path.data(), length);
    const size_t separator = result.find_last_of(L"\\/");
    if (separator == std::wstring::npos) {
        return L"";
    }
    result.resize(separator);
    return result;
}

std::wstring getCompanionExecutable() {
    const std::wstring directory = getGameDirectory();
    if (directory.empty()) {
        return L"";
    }
    return directory + L"\\CoopResenha\\CoopResenha.exe";
}

struct WindowSearch {
    DWORD processId;
    HWND window;
};

BOOL CALLBACK findCompanionWindow(HWND window, LPARAM parameter) {
    auto* search = reinterpret_cast<WindowSearch*>(parameter);
    DWORD processId = 0;
    GetWindowThreadProcessId(window, &processId);
    if (processId != search->processId || !IsWindowVisible(window)) {
        return TRUE;
    }

    wchar_t title[256] = {};
    GetWindowTextW(window, title, (int)(sizeof(title) / sizeof(title[0])));
    if (wcsstr(title, L"CoopResenha") == nullptr) {
        return TRUE;
    }

    search->window = window;
    return FALSE;
}

HWND findCompanionWindow() {
    if (sProcessId == 0) {
        return nullptr;
    }

    WindowSearch search = { sProcessId, nullptr };
    EnumWindows(findCompanionWindow, reinterpret_cast<LPARAM>(&search));
    return search.window;
}

void setCompanionVisible(bool visible) {
    sVisible = visible;
    if (!sAppWindow || !IsWindow(sAppWindow)) {
        return;
    }

    if (!visible) {
        ShowWindow(sAppWindow, SW_HIDE);
        if (sParentWindow && IsWindow(sParentWindow)) {
            SetForegroundWindow(sParentWindow);
            SetFocus(sParentWindow);
        }
        sStatus = "CoopResenha oculto. Ctrl+Shift+F10 para reabrir.";
        return;
    }

    if (sParentWindow && IsWindow(sParentWindow) && !IsIconic(sParentWindow)) {
        RECT client = {};
        GetClientRect(sParentWindow, &client);
        SetWindowPos(sAppWindow, HWND_TOP, 0, 0,
                     client.right - client.left, client.bottom - client.top,
                     SWP_NOOWNERZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
    ShowWindow(sAppWindow, SW_SHOW);
    SetForegroundWindow(sParentWindow);
    SetFocus(sAppWindow);
    sStatus = "CoopResenha aberto no jogo. Ctrl+Shift+F10 para ocultar.";
}

LRESULT CALLBACK coopresenhaParentWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_HOTKEY && wParam == kToggleHotkeyId) {
        if (sAppWindow && IsWindow(sAppWindow)) {
            setCompanionVisible(!sVisible);
        }
        return 0;
    }
    return sPreviousWndProc
        ? CallWindowProcW(sPreviousWndProc, window, message, wParam, lParam)
        : DefWindowProcW(window, message, wParam, lParam);
}

void removeParentHook() {
    if (sParentWindow && IsWindow(sParentWindow)) {
        if (sHotkeyRegistered) {
            UnregisterHotKey(sParentWindow, kToggleHotkeyId);
        }
        if (sPreviousWndProc) {
            SetWindowLongPtrW(sParentWindow, GWLP_WNDPROC,
                              reinterpret_cast<LONG_PTR>(sPreviousWndProc));
        }
    }
    sHotkeyRegistered = false;
    sPreviousWndProc = nullptr;
    sParentWindow = nullptr;
}

bool installParentHook(HWND parent) {
    if (!parent || !IsWindow(parent)) {
        return false;
    }

    sParentWindow = parent;
    SetLastError(0);
    sPreviousWndProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(parent, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(coopresenhaParentWindowProc)));
    if (!sPreviousWndProc && GetLastError() != 0) {
        sParentWindow = nullptr;
        return false;
    }

    sHotkeyRegistered = RegisterHotKey(parent, kToggleHotkeyId,
                                        kToggleModifiers, kToggleKey) != 0;
    return true;
}

bool embedCompanionWindow(HWND window) {
    if (!window || !sParentWindow || !IsWindow(window) || !IsWindow(sParentWindow)) {
        return false;
    }

    LONG_PTR style = GetWindowLongPtrW(window, GWL_STYLE);
    style &= ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX |
               WS_MAXIMIZEBOX | WS_SYSMENU);
    style |= WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
    SetWindowLongPtrW(window, GWL_STYLE, style);

    LONG_PTR extendedStyle = GetWindowLongPtrW(window, GWL_EXSTYLE);
    extendedStyle &= ~WS_EX_APPWINDOW;
    SetWindowLongPtrW(window, GWL_EXSTYLE, extendedStyle);

    SetLastError(0);
    SetParent(window, sParentWindow);
    if (GetLastError() != 0) {
        return false;
    }

    sAppWindow = window;
    sEmbedded = true;
    sLastClientRect = { 0, 0, 0, 0 };
    setCompanionVisible(true);
    return true;
}

void releaseProcessHandles() {
    sAppWindow = nullptr;
    sEmbedded = false;
    if (sProcessHandle) {
        CloseHandle(sProcessHandle);
        sProcessHandle = nullptr;
    }
    sProcessId = 0;
    removeParentHook();
}

void updateCompanionBounds() {
    if (!sAppWindow || !IsWindow(sAppWindow) ||
        !sParentWindow || !IsWindow(sParentWindow)) {
        return;
    }

    if (IsIconic(sParentWindow)) {
        if (IsWindowVisible(sAppWindow)) {
            ShowWindow(sAppWindow, SW_HIDE);
        }
        return;
    }

    RECT client = {};
    GetClientRect(sParentWindow, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;
    if (width <= 0 || height <= 0) {
        return;
    }

    if (client.left != sLastClientRect.left || client.top != sLastClientRect.top ||
        client.right != sLastClientRect.right || client.bottom != sLastClientRect.bottom) {
        SetWindowPos(sAppWindow, HWND_TOP, 0, 0, width, height,
                     SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        sLastClientRect = client;
    }

    if (sVisible && !IsWindowVisible(sAppWindow)) {
        ShowWindow(sAppWindow, SW_SHOW);
    } else if (!sVisible && IsWindowVisible(sAppWindow)) {
        ShowWindow(sAppWindow, SW_HIDE);
    }
}
} // namespace

extern "C" void coopresenha_init(void) {
    const std::wstring executable = getCompanionExecutable();
    if (executable.empty() || GetFileAttributesW(executable.c_str()) == INVALID_FILE_ATTRIBUTES) {
        sStatus = "Cliente não encontrado. Extraia a pasta CoopResenha ao lado do sm64coopdx.exe.";
        return;
    }
    sStatus = "Cliente CoopResenha integrado pronto para abrir.";
}

extern "C" void coopresenha_open(void) {
    if (sProcessHandle && WaitForSingleObject(sProcessHandle, 0) == WAIT_TIMEOUT) {
        if (sAppWindow && IsWindow(sAppWindow)) {
            setCompanionVisible(true);
        } else {
            sVisible = true;
            sStatus = "Abrindo CoopResenha...";
        }
        return;
    }

    if (sProcessHandle) {
        releaseProcessHandles();
    }

    HWND parent = GetForegroundWindow();
    if (!parent || !IsWindow(parent)) {
        sStatus = "Não foi possível localizar a janela do jogo.";
        return;
    }
    if (!installParentHook(parent)) {
        sStatus = "Não foi possível preparar a integração com a janela do jogo.";
        return;
    }

    const std::wstring executable = getCompanionExecutable();
    if (executable.empty() || GetFileAttributesW(executable.c_str()) == INVALID_FILE_ATTRIBUTES) {
        removeParentHook();
        sStatus = "Cliente não encontrado. Reextraia o pacote completo do Enhanced.";
        return;
    }

    const size_t quoteLength = executable.size() + 3;
    std::vector<wchar_t> command(quoteLength, L'\0');
    swprintf(command.data(), command.size(), L"\"%ls\"", executable.c_str());

    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_SHOWNORMAL;
    PROCESS_INFORMATION process = {};

    const std::wstring directory = executable.substr(0, executable.find_last_of(L"\\/"));
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
                        CREATE_NEW_PROCESS_GROUP, nullptr, directory.c_str(),
                        &startup, &process)) {
        const DWORD error = GetLastError();
        removeParentHook();
        sStatus = "Falha ao iniciar CoopResenha (Windows " + std::to_string(error) + ").";
        return;
    }

    sProcessHandle = process.hProcess;
    sProcessId = process.dwProcessId;
    CloseHandle(process.hThread);
    sVisible = true;
    sStatus = "Abrindo CoopResenha dentro do Enhanced...";
}

extern "C" void coopresenha_close(void) {
    sVisible = false;
    if (sAppWindow && IsWindow(sAppWindow)) {
        PostMessageW(sAppWindow, WM_CLOSE, 0, 0);
        sStatus = "Fechando CoopResenha...";
        return;
    }

    if (sProcessHandle && WaitForSingleObject(sProcessHandle, 0) == WAIT_TIMEOUT) {
        TerminateProcess(sProcessHandle, 0);
        WaitForSingleObject(sProcessHandle, 1500);
    }
    if (sProcessHandle) {
        releaseProcessHandles();
    } else {
        removeParentHook();
        sStatus = "CoopResenha fechado.";
    }
}

extern "C" void coopresenha_disconnect(void) {
    coopresenha_close();
}

extern "C" bool coopresenha_is_connected(void) {
    return sProcessHandle && WaitForSingleObject(sProcessHandle, 0) == WAIT_TIMEOUT &&
           sAppWindow && IsWindow(sAppWindow);
}

extern "C" const char* coopresenha_get_status(void) {
    return sStatus.c_str();
}

extern "C" void coopresenha_update(void) {
    if (!sProcessHandle) {
        return;
    }

    if (WaitForSingleObject(sProcessHandle, 0) == WAIT_OBJECT_0) {
        releaseProcessHandles();
        sStatus = "CoopResenha foi fechado.";
        return;
    }

    if (!sAppWindow || !IsWindow(sAppWindow)) {
        HWND companion = findCompanionWindow();
        if (companion) {
            if (!embedCompanionWindow(companion)) {
                sStatus = "Não foi possível incorporar a janela do CoopResenha ao jogo.";
                PostMessageW(companion, WM_CLOSE, 0, 0);
                return;
            }
            sStatus = sHotkeyRegistered
                ? "CoopResenha integrado. Ctrl+Shift+F10 mostra ou oculta o chat."
                : "CoopResenha integrado. Use Alt+F4 para fechar o chat.";
        }
        return;
    }

    updateCompanionBounds();
}

extern "C" void coopresenha_shutdown(void) {
    if (sAppWindow && IsWindow(sAppWindow)) {
        PostMessageW(sAppWindow, WM_CLOSE, 0, 0);
    } else if (sProcessHandle && WaitForSingleObject(sProcessHandle, 0) == WAIT_TIMEOUT) {
        TerminateProcess(sProcessHandle, 0);
    }

    if (sProcessHandle) {
        if (WaitForSingleObject(sProcessHandle, 2000) == WAIT_TIMEOUT) {
            TerminateProcess(sProcessHandle, 0);
            WaitForSingleObject(sProcessHandle, 1000);
        }
        releaseProcessHandles();
    } else {
        removeParentHook();
    }
    sStatus = "Cliente CoopResenha encerrado.";
}
