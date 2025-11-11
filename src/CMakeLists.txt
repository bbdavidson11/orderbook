cmake_minimum_required(VERSION 3.23)
project(md_gateway VERSION 0.1 LANGUAGES CXX)

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(nlohmann_json REQUIRED)

add_library(gateway STATIC
  coinbase_ws_client.cpp
  coinbase_to_orderbook.cpp
  orderbook_1_map.cpp
  orderbook_2_vector.cpp
  orderbook_3_vector_reversed.cpp
  orderbook_4_vector_branchless.cpp
  orderbook_5_vector_likely.cpp
  orderbook_6_vector_linear.cpp
)

target_link_libraries(gateway PUBLIC
  Boost::boost
  cxxopts::cxxopts
  nlohmann_json::nlohmann_json
  OpenSSL::SSL
  OpenSSL::Crypto
)

target_compile_options(gateway PRIVATE
  -O3 -march=native -ffast-math
)

target_include_directories(gateway PUBLIC
  ${PROJECT_SOURCE_DIR}/include
)
