#pragma once
#include <boost/lockfree/spsc_queue.hpp>

template <typename T, size_t CAPACITY = 1 << 14>
class RingBuffer {
 public:
  bool push(const T& v) { return q_.push(v); }
  bool pop(T& v) { return q_.pop(v); }
 private:
  boost::lockfree::spsc_queue<T, boost::lockfree::capacity<CAPACITY>> q_;
};
