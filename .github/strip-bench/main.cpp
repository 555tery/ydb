#include <yql/essentials/udfs/common/unicode_base/lib/unicode_base_udf.h>
#include <yql/essentials/minikql/mkql_alloc.h>
#include <util/stream/output.h>
#include <algorithm>
#include <chrono>
#include <vector>

namespace {
TString Old(TStringRef ref) {
    const TUtf32String input = UTF8ToUTF32<true>(ref);
    const auto& result = StripString(input, IsUnicodeSpaceAdapter(input.begin()));
    return WideToUTF8(result);
}

template <auto Run>
double Time(TStringRef input) {
    const auto repeat = 2 * 1024 * 1024 / input.Size() + 1;
    const auto begin = std::chrono::steady_clock::now();
    for (size_t i = 0; i < repeat; ++i) {
        const auto result = Run(TStringRef(input));
        const TStringBuf view = result;
        asm volatile("" : : "r"(view.data()), "r"(view.size()) : "memory");
    }
    const auto elapsed = std::chrono::steady_clock::now() - begin;
    return std::chrono::duration<double, std::nano>(elapsed).count() / repeat;
}

auto NewStrip(TStringRef input) {
    return TStripper::Execute(TStringRef(input));
}

void Compare(TStringBuf description, const TString& input) {
    const auto check = NewStrip(input);
    Y_ENSURE(TStringBuf(check) == TStringBuf(Old(input)));
    std::vector<double> oldTimes, newTimes;
    for (int i = 0; i < 9; ++i) {
        if (i % 2) {
            oldTimes.push_back(Time<Old>(input));
            newTimes.push_back(Time<NewStrip>(input));
        } else {
            newTimes.push_back(Time<NewStrip>(input));
            oldTimes.push_back(Time<Old>(input));
        }
    }
    std::sort(oldTimes.begin(), oldTimes.end());
    std::sort(newTimes.begin(), newTimes.end());
    Cout << description << " bytes=" << input.size()
         << " old_ns=" << oldTimes[4] << " new_ns=" << newTimes[4]
         << " speedup=" << oldTimes[4] / newTimes[4] << Endl;
}

void Probe(TStringBuf name, const TString& input, size_t expected) {
    NKikimr::NMiniKQL::TScopedAlloc alloc(__LOCATION__);
    auto before = alloc.GetUsed();
    alloc.SetLimit(alloc.GetAllocated() + expected + 64 * 1024);
    {
        const auto result = NewStrip(input);
        Cout << name << " bytes=" << input.size() << " output=" << TStringBuf(result).size()
             << " charged=" << alloc.GetUsed() - before << " peak=" << alloc.GetPeakUsed() << Endl;
        Y_ENSURE(alloc.GetUsed() - before >= expected);
    }
    Y_ENSURE(before == alloc.GetUsed());
}
} // namespace

int main() {
    const size_t tenMiB = 10 * 1024 * 1024;
    Probe("ASCII", TString(tenMiB, 'a'), 0);
    Probe("mixed", TString(tenMiB - 2, 'a') + "\u00a0", 0);
    Probe("malformed", TString(tenMiB, '\xff'), tenMiB * sizeof(wchar32));
    NKikimr::NMiniKQL::TScopedAlloc alloc(__LOCATION__);
    Compare("short", "  abcdefghijkl  ");
    Compare("ascii", TString(4096, 'a'));
    Compare("trailing-NBSP", TString(4094, 'a') + "\u00a0");
    Compare("leading-NBSP", "\u00a0" + TString(4094, 'a'));
    Compare("accent", TString(2047, 'x') + "é" + TString(2047, 'y'));
    TString cyr, emoji, spaces;
    for (int i = 0; i < 1024; ++i) {
        cyr += "Да";
        emoji += "😃";
        spaces += "\u2009 ";
    }
    Compare("cyrillic", cyr);
    Compare("emoji", emoji);
    Compare("spaces", spaces);
    Compare("malformed", TString(4096, '\xff'));
}
