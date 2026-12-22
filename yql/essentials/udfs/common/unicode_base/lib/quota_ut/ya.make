UNITTEST()

SRCS(unicode_strip_quota_ut.cpp)

PEERDIR(
    yql/essentials/minikql
    yql/essentials/public/udf/service/exception_policy
    yql/essentials/sql/pg_dummy
    yql/essentials/udfs/common/unicode_base/lib
)

YQL_LAST_ABI_VERSION()

END()
