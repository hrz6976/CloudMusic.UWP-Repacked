#include "qr/session.hpp"
#include <cassert>
#include <iostream>
using namespace session;
int main() {
    Jar jar;
    merge(jar, L"NMTID=start; Domain=.music.163.com; Path=/; Max-Age=99");
    merge(jar, L"MUSIC_U=test==; Expires=Thu, 07 Jan 2038 11:00:00 GMT; Path=/; HttpOnly, __csrf=abc; "
               L"Secure, NMTID=new; Path=/");
    assert(jar.size() == 3 && jar[L"MUSIC_U"] == L"test==" && jar[L"__csrf"] == L"abc" &&
           jar[L"NMTID"] == L"new");
    merge(jar, L"__remember_me=true; Unknown=ignored");
    assert(encode(jar) == L"MUSIC_U=test==;NMTID=new;__csrf=abc;__remember_me=true;");
    merge(jar, L"MUSIC_U=; Max-Age=0");
    assert(!jar.contains(L"MUSIC_U"));
    try {
        merge(jar, L"MUSIC_U=invalid data");
        assert(false);
    } catch (std::invalid_argument const &) {
    }
    try {
        encode(Jar{{L"MUSIC_U", std::wstring(4030, L'a')}});
        assert(false);
    } catch (std::length_error const &) {
    }
    std::cout << "OK: session fields, padding, rotation, expiry, invalid input, size cap.\n";
}
