#include <yql/essentials/minikql/mkql_alloc.h>
#include <yql/essentials/udfs/common/unicode_base/lib/unicode_base_udf.h>

#include <library/cpp/testing/unittest/registar.h>

using NKikimr::NMiniKQL::TScopedAlloc;
using NYql::NUdf::TBlockItem;
using NYql::NUdf::TStringRef;

Y_UNIT_TEST_SUITE(TUnicodeStripScopedQuota) {
    Y_UNIT_TEST(ValidUsesInputViewWithoutScratch) {
        const TString payload(256 * 1024, 'x');
        const TString input = "\xC2\xA0" + payload + "\xE3\x80\x80";
        TScopedAlloc alloc(__LOCATION__);
        const auto before = alloc.GetAllocated();
        alloc.SetLimit(before + 128 * 1024);
        bool called = false;
        TStripper::BlockDoExecute(TBlockItem(TStringRef(input.data(), input.size())), [&](TBlockItem item) {
            const auto result = item.AsStringRef();
            UNIT_ASSERT_VALUES_EQUAL(TStringBuf(result), TStringBuf(payload));
            UNIT_ASSERT_C(result.Data() == input.data() + 2, "Strip did not pass the trimmed input view");
            called = true;
        });
        UNIT_ASSERT(called);
        UNIT_ASSERT_VALUES_EQUAL(alloc.GetPeakAllocated(), before);
    }

    Y_UNIT_TEST(FallbackChargesAndReleasesScratch) {
        TString input(256 * 1024, 'x');
        input[0] = '\xFF';
        TScopedAlloc alloc(__LOCATION__);
        const auto used = alloc.GetUsed();
        alloc.SetLimit(alloc.GetAllocated() + 4 * 1024 * 1024);
        {
            TStripper::TBuffer scratch;
            const auto result = NYql::NUnicodeBase::StripUtf8(input, scratch);
            UNIT_ASSERT(!result.empty());
            UNIT_ASSERT(result.data() == scratch.data());
            UNIT_ASSERT_GE(alloc.GetUsed(), used + scratch.capacity());
            UNIT_ASSERT_GE(alloc.GetPeakUsed(), used + input.size() * sizeof(wchar32));
        }
        UNIT_ASSERT_VALUES_EQUAL(alloc.GetUsed(), used);
    }

    Y_UNIT_TEST(FallbackRespectsLimitAndUnwinds) {
        TString input(256 * 1024, 'x');
        input[0] = '\xFF';
        TScopedAlloc alloc(__LOCATION__);
        const auto used = alloc.GetUsed();
        alloc.SetLimit(alloc.GetAllocated() + input.size() * sizeof(wchar32) + input.size() / 2);
        const auto trim = [&] {
            TStripper::TBuffer scratch;
            NYql::NUnicodeBase::StripUtf8(input, scratch);
        };
        UNIT_ASSERT_EXCEPTION(trim(), NKikimr::TMemoryLimitExceededException);
        UNIT_ASSERT_GE(alloc.GetPeakUsed(), used + input.size() * sizeof(wchar32));
        UNIT_ASSERT_VALUES_EQUAL(alloc.GetUsed(), used);
    }
}
