enable_testing()
find_package(GTest REQUIRED)

add_executable(unit_tests
  orderbook_new_tests.cpp
)

target_link_libraries(unit_tests
  PRIVATE
    gateway
    GTest::gtest_main
)

add_test(NAME all_tests COMMAND unit_tests)
