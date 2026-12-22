PROGRAM(strip_bench)

SRCS(
    main.cpp
)

PEERDIR(
    yql/essentials/udfs/common/unicode_base/lib
    yql/essentials/minikql/computation/no_llvm
    yql/essentials/public/udf/service/exception_policy
    yql/essentials/sql/pg_dummy
)

YQL_LAST_ABI_VERSION()

END()
