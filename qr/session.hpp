#pragma once
#include <string>
#include <map>
#include <stdexcept>
#include <string_view>
namespace session {
using Jar = std::map<std::wstring, std::wstring>;
inline void merge(Jar &jar, std::wstring_view text) {
    // WinRT may flatten multiple Set-Cookie headers, including Expires dates.
    // Only retain fields used for the music.163.com session.
    while (!text.empty()) {
        auto end = text.find_first_of(L";,\r\n");
        auto part = text.substr(0, end);
        auto first = part.find_first_not_of(L" \t");
        if (first != part.npos) part.remove_prefix(first);
        auto equals = part.find(L'=');
        if (equals != part.npos) {
            auto name = part.substr(0, equals), value = part.substr(equals + 1);
            if (name == L"MUSIC_U" || name == L"__csrf" || name == L"NMTID" || name == L"__remember_me") {
                for (auto c : value)
                    if (c < 33 || c > 126) throw std::invalid_argument("cookie");
                if (value.empty())
                    jar.erase(std::wstring(name));
                else
                    jar[std::wstring(name)] = std::wstring(value);
            }
        }
        if (end == text.npos) break;
        text.remove_prefix(end + 1);
    }
}
inline std::wstring encode(Jar const &jar) {
    std::wstring result;
    for (auto const &[key, value] : jar)
        result += key + L"=" + value + L";";
    if (result.size() > 3900) throw std::length_error("session");
    return result;
}
} // namespace session
