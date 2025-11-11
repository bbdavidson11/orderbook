find_package(Threads REQUIRED)
find_package(hdr_histogram REQUIRED)

add_executable(ringbuffer_bench
  ringbuffer_bench.cpp
)
target_link_libraries(ringbuffer_bench PRIVATE
  gateway
)
target_include_directories(ringbuffer_bench PRIVATE
  ${PROJECT_SOURCE_DIR}/include
)

add_executable(branch_test
  branch_test.cpp
)
target_link_libraries(branch_test PRIVATE
  gateway
  Threads::Threads
)
target_include_directories(branch_test PRIVATE
  ${PROJECT_SOURCE_DIR}/include
)
target_compile_options(branch_test PRIVATE
  -O3 -march=native -ffast-math
)

add_executable(coinbase_live_bench
  coinbase_live_bench.cpp
)
target_link_libraries(coinbase_live_bench PRIVATE
  gateway
  hdr_histogram::hdr_histogram_static
  Threads::Threads
)
target_include_directories(coinbase_live_bench PRIVATE
  ${PROJECT_SOURCE_DIR}/include
)
target_compile_options(coinbase_live_bench PRIVATE
  -O3 -march=native -ffast-math
)
