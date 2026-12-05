#pragma once

#include <initializer_list>
#include <string>

namespace infrastructure {

std::wstring lowerExtension(const std::wstring& path);

bool hasExtension(const std::wstring& path, std::initializer_list<const wchar_t*> allowed);

std::wstring fileNameOf(const std::wstring& path);

std::wstring withoutExtension(const std::wstring& path);

}
