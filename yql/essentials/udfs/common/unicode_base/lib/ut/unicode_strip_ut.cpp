#include <yql/essentials/udfs/common/unicode_base/lib/unicode_strip.h>

#include <library/cpp/testing/unittest/registar.h>
#include <util/charset/wide.h>
#include <util/string/strip.h>

using NYql::NUnicodeBase::StripUtf8;

namespace {

template <typename T>
struct TCountingAllocator {
    using value_type = T;

    explicit TCountingAllocator(size_t& calls)
        : Calls(&calls)
    {
    }

    template <typename U>
    TCountingAllocator(const TCountingAllocator<U>& other)
        : Calls(other.Calls)
    {
    }

    T* allocate(size_t n) {
        ++*Calls;
        return std::allocator<T>{}.allocate(n);
    }

    void deallocate(T* ptr, size_t n) {
        std::allocator<T>{}.deallocate(ptr, n);
    }

    template <typename U>
    bool operator==(const TCountingAllocator<U>& other) const {
        return Calls == other.Calls;
    }

    size_t* Calls;
};

void Check(TStringBuf input, TStringBuf expected) {
    size_t allocations = 0;
    std::vector<char, TCountingAllocator<char>> buffer{TCountingAllocator<char>(allocations)};
    UNIT_ASSERT_VALUES_EQUAL(StripUtf8(input, buffer), expected);
    UNIT_ASSERT(buffer.empty());
    UNIT_ASSERT_VALUES_EQUAL(allocations, 0);
}

} // namespace

Y_UNIT_TEST_SUITE(TUnicodeStrip) {
Y_UNIT_TEST(ValidUtf8) {
    Check("", "");
    Check(" \t\r\n", "");
    Check("  left", "left");
    Check("right\t", "right");
    Check("plain", "plain");
    Check("\xC2\xA0\xE2\x80\x89hello world\xE3\x80\x80", "hello world");
    Check("\xE2\x80\x89\xF0\x9F\x98\x80\xCC\x81\xC2\xA0", "\xF0\x9F\x98\x80\xCC\x81");
    Check(TStringBuf(" \0 a ", 5), TStringBuf("\0 a", 3));
}

Y_UNIT_TEST(AsciiSpaceMatchesUnicode) {
    for (unsigned int value = 0; value < 0x80; ++value) {
        const auto ch = static_cast<char>(value);
        const char input[] = {' ', ch, 'x', ch, '\t'};
        const auto expected = IsSpace(value) ? TStringBuf(input + 2, 1) : TStringBuf(input + 1, 3);
        Check(TStringBuf(input, sizeof(input)), expected);
    }
    Check(" \t\n\v\f\r ", "");
}

Y_UNIT_TEST(AsciiChunkBoundaries) {
    const size_t sizes[] = {7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65};
    for (const auto size : sizes) {
        TString input(size, 'x');
        input.front() = ' ';
        input.back() = '\t';
        const TStringBuf expected(input.data() + 1, size - 2);
        Check(input, expected);
        const TString prefixed = "x" + input;
        Check(TStringBuf(prefixed).SubStr(1), expected);
        const TString mixed = input + "\xC2\xA0";
        Check(mixed, expected);
    }
}

Y_UNIT_TEST(ReturnedView) {
    const TString input = "  " + TString(1024 * 1024, 'x') + "\t";
    size_t allocations = 0;
    std::vector<char, TCountingAllocator<char>> buffer{TCountingAllocator<char>(allocations)};
    const auto result = StripUtf8(input, buffer);
    UNIT_ASSERT_VALUES_EQUAL(result.size(), 1024 * 1024);
    UNIT_ASSERT(result.data() == input.data() + 2);
    UNIT_ASSERT_VALUES_EQUAL(allocations, 0);
}

Y_UNIT_TEST(RobustConversion) {
    const TStringBuf cases[] = {
        " \x80\x80 ",
        "\xC0\xAF",
        " \xE2\x82",
        "\xFF x \xF4\x90\x80\x80 ",
        "\xED\xA0\x80",
        "\xED\xA0\x80\xED\xB0\x80",
        " \xE2\x82 ",
        "\xE2\x80\x89 \x80x\xE3\x80\x80",
        " \xC0\xAF \xC2\xA0",
        " \xDF\xC1\x61"
        "bcdefghijklmnop ",
        " \xE0\x80\x80\x61"
        "bcdefghijklmnop ",
    };
    for (const auto input : cases) {
        const auto wide = UTF8ToUTF32<true>(input);
        const auto expected = WideToUTF8(StripString(wide, [](auto it) { return IsSpace(*it); }));
        std::vector<char> buffer;
        UNIT_ASSERT_VALUES_EQUAL(StripUtf8(input, buffer), expected);
    }
}

Y_UNIT_TEST(ReusesRobustBuffer) {
    const TStringBuf inputs[] = {
        " \xFF first \t",
        "\x80second ",
    };
    std::vector<char> buffer;
    for (const auto input : inputs) {
        const auto wide = UTF8ToUTF32<true>(input);
        const auto expected = WideToUTF8(StripString(wide, [](auto it) { return IsSpace(*it); }));
        const auto result = StripUtf8(input, buffer);
        UNIT_ASSERT(result.data() == buffer.data());
        UNIT_ASSERT_VALUES_EQUAL(result, expected);
    }
}
} // Y_UNIT_TEST_SUITE(TUnicodeStrip)
