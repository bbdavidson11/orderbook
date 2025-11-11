#include <chrono>
#include <iostream>
#include "ring_buffer.hpp"

int main() {
  RingBuffer<int> buf;
  constexpr int N = 1'000'000;
  int value = 42, out = 0;
  buf.push(value);
  buf.pop(out);
  auto t0 = std::chrono::high_resolution_clock::now();
  for (int i = 0; i < N; ++i) {
    buf.push(value);
    buf.pop(out);
  }
  auto t1 = std::chrono::high_resolution_clock::now();
  double sec = std::chrono::duration<double>(t1 - t0).count();
  double ops = N / sec;
  double us  = (sec * 1e6) / N;
  std::cout << "RingBuffer " << N << " push+pop in " << sec << " s\n";
  std::cout << "Throughput : " << ops << " ops/s\n";
  std::cout << "Latency    : " << us << " us/op\n";
  return 0;
}
