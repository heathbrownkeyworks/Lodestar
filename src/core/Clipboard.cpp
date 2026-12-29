#include "core/Clipboard.h"

#include <Windows.h>

namespace Lodestar::Core::Clipboard
{
    std::string ReadText()
    {
        if (!OpenClipboard(nullptr)) {
            return {};
        }
        std::string result;
        if (HANDLE data = GetClipboardData(CF_UNICODETEXT)) {
            if (const auto* wide = static_cast<const wchar_t*>(GlobalLock(data))) {
                const int needed = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
                if (needed > 1) {
                    result.resize(static_cast<std::size_t>(needed - 1));
                    WideCharToMultiByte(CP_UTF8, 0, wide, -1, result.data(), needed, nullptr, nullptr);
                }
                GlobalUnlock(data);
            }
        }
        CloseClipboard();
        return result;
    }

    bool WriteText(std::string_view a_text)
    {
        if (!OpenClipboard(nullptr)) {
            return false;
        }
        EmptyClipboard();
        const int needed = MultiByteToWideChar(CP_UTF8, 0, a_text.data(), static_cast<int>(a_text.size()), nullptr, 0);
        if (needed <= 0) {
            CloseClipboard();
            return false;
        }
        HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, static_cast<std::size_t>(needed + 1) * sizeof(wchar_t));
        if (!mem) {
            CloseClipboard();
            return false;
        }
        if (auto* wide = static_cast<wchar_t*>(GlobalLock(mem))) {
            MultiByteToWideChar(CP_UTF8, 0, a_text.data(), static_cast<int>(a_text.size()), wide, needed);
            wide[needed] = L'\0';
            GlobalUnlock(mem);
            SetClipboardData(CF_UNICODETEXT, mem);
        } else {
            GlobalFree(mem);
        }
        CloseClipboard();
        return true;
    }
}
