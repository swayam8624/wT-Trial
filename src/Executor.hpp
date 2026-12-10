#pragma once
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>
namespace ops {
// Bounded background executor. No widget is accessed on a worker thread.
class Executor {
    std::mutex mutex_;
    std::condition_variable ready_;
    std::deque<std::function<void()>> queue_;
    bool stopping_=false;
    std::vector<std::thread> workers_;
    void run();
public:
    explicit Executor(unsigned count=2);
    ~Executor();
    Executor(const Executor&)=delete;
    Executor& operator=(const Executor&)=delete;
    bool submit(std::function<void()>);
    void stop();
};
}
