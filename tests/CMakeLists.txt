add_executable(fastbook_tests
    test_types.cpp
    test_price_level.cpp
    test_order_book.cpp
    test_matching.cpp
    test_order_types.cpp
    test_properties.cpp
)
target_link_libraries(fastbook_tests PRIVATE fastbook Catch2::Catch2WithMain)

add_test(NAME fastbook_tests COMMAND fastbook_tests)
