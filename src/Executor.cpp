#include "Executor.hpp"
#include <stdexcept>
namespace ops {
Executor::Executor(unsigned n) {
    if(!n||n>16)throw std::invalid_argument("Invalid worker count");
    try{for(unsigned i=0;i<n;++i)workers_.emplace_back([this]{run();});}
    catch(...){stop();throw;}
}
Executor::~Executor(){stop();}
bool Executor::submit(std::function<void()> job){
    {std::lock_guard lock(mutex_);
     if(stopping_||queue_.size()>=32)return false;
     queue_.push_back(std::move(job));}
    ready_.notify_one();return true;
}
void Executor::run(){
    for(;;){
        std::function<void()> job;
        {std::unique_lock lock(mutex_);
         ready_.wait(lock,[this]{return stopping_||!queue_.empty();});
         if(queue_.empty())return;
         job=std::move(queue_.front());queue_.pop_front();}
        // Never hold the queue mutex during I/O.
        try{job();}catch(...){/* Individual jobs report failures. */}
    }
}
void Executor::stop(){
    {std::lock_guard lock(mutex_);stopping_=true;}
    ready_.notify_all();
    for(auto& worker:workers_)if(worker.joinable())worker.join();
    workers_.clear();
}
}
