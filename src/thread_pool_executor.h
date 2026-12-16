#ifndef ECHO_APP_THREAD_POOL_EXECUTOR_H_
#define ECHO_APP_THREAD_POOL_EXECUTOR_H_

#include <cassert>
#include <cstddef>
#include <functional>
#include <queue>
#include <thread>
#include <utility>
#include <vector>

#include "absl/base/thread_annotations.h"
#include "absl/synchronization/mutex.h"
#include "net_http/server/public/httpserver_interface.h"

namespace echo_app {

// Simple fixed-size thread pool implementing net_http::EventExecutor.
class ThreadPoolExecutor final : public net_http::EventExecutor {
 public:
  explicit ThreadPoolExecutor(std::size_t num_threads) {
    assert(num_threads > 0);
    threads_.reserve(num_threads);
    for (std::size_t i = 0; i < num_threads; ++i) {
      threads_.emplace_back(&ThreadPoolExecutor::WorkLoop, this);
    }
  }

  ~ThreadPoolExecutor() override {
    {
      absl::MutexLock lock(&mu_);
      for (std::size_t i = 0; i < threads_.size(); ++i) {
        queue_.push(nullptr);
      }
    }
    for (auto& thread : threads_) {
      if (thread.joinable()) {
        thread.join();
      }
    }
  }

  ThreadPoolExecutor(const ThreadPoolExecutor&) = delete;
  ThreadPoolExecutor& operator=(const ThreadPoolExecutor&) = delete;

  void Schedule(std::function<void()> fn) override {
    assert(fn != nullptr);
    absl::MutexLock lock(&mu_);
    queue_.push(std::move(fn));
  }

 private:
  bool HasWork() const ABSL_EXCLUSIVE_LOCKS_REQUIRED(mu_) {
    return !queue_.empty();
  }

  void WorkLoop() {
    while (true) {
      std::function<void()> fn;
      {
        absl::MutexLock lock(&mu_);
        mu_.Await(absl::Condition(this, &ThreadPoolExecutor::HasWork));
        fn = std::move(queue_.front());
        queue_.pop();
      }
      if (fn == nullptr) {
        break;
      }
      fn();
    }
  }

  absl::Mutex mu_;
  std::queue<std::function<void()>> queue_ ABSL_GUARDED_BY(mu_);
  std::vector<std::thread> threads_;
};

}  // namespace echo_app

#endif  // ECHO_APP_THREAD_POOL_EXECUTOR_H_
