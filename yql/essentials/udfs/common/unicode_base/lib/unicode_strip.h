#pragma once

#include <util/charset/unidata.h>
#include <util/charset/utf8.h>
#include <util/charset/wide.h>
#include <util/generic/strbuf.h>
#include <util/generic/ylimits.h>
#include <util/string/ascii.h>

#include <memory>
#include <vector>

namespace NYql::NUnicodeBase {

template <typename TAllocator>
TStringBuf StripUtf8Robust(TStringBuf input, std::vector<char, TAllocator>& buffer) {
    // Use the original robust decoder, including its vectorized path, but
    // allocate both temporary buffers through the caller's allocator.
    using TWideAllocator = typename std::allocator_traits<TAllocator>::template rebind_alloc<wchar32>;
    std::vector<wchar32, TWideAllocator> wide(input.size(), TWideAllocator(buffer.get_allocator()));
    size_t count = 0;
    UTF8ToWideImpl<true>(input.data(), input.size(), wide.data(), count);

    const auto* first = wide.data();
    const auto* last = first + count;
    while (first != last && IsSpace(*first)) {
        ++first;
    }
    while (first != last && IsSpace(last[-1])) {
        --last;
    }

    buffer.clear();
    for (auto* current = first; current != last; ++current) {
        unsigned char bytes[4];
        size_t written;
        WriteUTF8Char(*current, written, bytes);
        if (buffer.size() > Max<ui32>() - written) {
            ythrow yexception() << "Unicode::Strip: UTF-8 string is too long";
        }
        buffer.insert(buffer.end(), bytes, bytes + written);
    }

    return TStringBuf(buffer.data(), buffer.size());
}

// Returns a view of input (valid UTF-8) or buffer (robust fallback).
template <typename TAllocator>
TStringBuf StripUtf8(TStringBuf input, std::vector<char, TAllocator>& buffer) {
    if (input.empty()) {
        return input;
    }

    if (IsStringASCII(input.begin(), input.end())) {
        const auto* first = input.begin();
        const auto* last = input.end();
        while (first != last && IsAsciiSpace(static_cast<unsigned char>(*first))) {
            ++first;
        }
        while (first != last && IsAsciiSpace(static_cast<unsigned char>(last[-1]))) {
            --last;
        }
        return TStringBuf(first, last - first);
    }

    const auto* current = reinterpret_cast<const unsigned char*>(input.begin());
    const auto* end = reinterpret_cast<const unsigned char*>(input.end());
    const auto* first = end;
    const auto* last = end;

    while (current != end) {
        const auto* runeStart = current;
        wchar32 rune;
        if (ReadUTF8CharAndAdvance<StrictUTF8::Yes>(rune, current, end) != RECODE_OK) {
            return StripUtf8Robust(input, buffer);
        }

        if (!IsSpace(rune)) {
            if (first == end) {
                first = runeStart;
            }
            last = current;
        }
    }

    return TStringBuf(reinterpret_cast<const char*>(first), last - first);
}

} // namespace NYql::NUnicodeBase
