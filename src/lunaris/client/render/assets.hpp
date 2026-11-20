#pragma once

#include <string>

namespace lunaris::assets {

std::wstring find(const std::wstring& rel);

std::wstring gameFile(const std::wstring& rel);

bool read(const std::wstring& path, std::string& out);

}
