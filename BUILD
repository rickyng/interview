cc_library(
    name = "limit_order_book",
    hdrs = ["LimitOrderBook.h"],
    visibility = ["//visibility:public"],
)

cc_library(
    name = "csvExtract",
    hdrs = ["csvExtract.h"],
    visibility = ["//visibility:public"],
)

cc_binary(
    name = "app",
    srcs = ["main.cpp"],
    deps = ["//:limit_order_book", "//:csvExtract"],
)