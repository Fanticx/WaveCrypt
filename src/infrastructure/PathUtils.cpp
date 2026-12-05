#include "infrastructure/PathUtils.h"

#include <algorithm>
#include <cwctype>

namespace infrastructure {

std::wstring lowerExtension(const std::wstring& path) {
    const size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos) return {};

    const size_t separator = path.find_last_of(L"\\/");
    if (separator != std::wstring::npos && dot < separator) return {};

    std::wstring extension = path.substr(dot);
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return extension;
}

bool hasExtension(const std::wstring& path, std::initializer_list<const wchar_t*> allowed) {
    const std::wstring extension = lowerExtension(path);
    if (extension.empty()) return false;

    for (const wchar_t* candidate : allowed) {
        if (extension == candidate) return true;
    }
    return false;
}

std::wstring fileNameOf(const std::wstring& path) {
    const size_t separator = path.find_last_of(L"\\/");
    return (separator == std::wstring::npos) ? path : path.substr(separator + 1);
}

std::wstring withoutExtension(const std::wstring& path) {
    const std::wstring extension = lowerExtension(path);
    if (extension.empty()) return path;
    return path.substr(0, path.size() - extension.size());
}

}
