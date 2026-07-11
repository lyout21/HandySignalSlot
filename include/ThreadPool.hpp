#pragma once

#include <vector>
#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <future>
#include <functional>
#include <atomic>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace HandySignalSlot {

namespace detail {

template<typename T>
struct TypeIdentity {
    using type = T;
};

template<typename T>
using TypeIdentityT = typename TypeIdentity<T>::type;

} // namespace detail

/**
 * @brief 固定大小的线程池，支持任务队列大小限制和优雅关闭。
 */
class ThreadPool {
public:
    enum class State {
        Running,
        ShuttingDown,
        Shutdown
    };

private:
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    mutable std::mutex queue_mutex_;
    std::condition_variable condition_;
    std::condition_variable not_full_condition_;
    std::condition_variable idle_condition_;
    std::atomic<bool> stop_;
    std::atomic<State> state_;
    std::atomic<size_t> active_tasks_;
    size_t max_queue_size_;

public:
    /**
     * @param num_threads 工作线程数量，默认为硬件并发数
     * @param max_queue_size 任务队列最大大小，0 表示无限制
     */
    explicit ThreadPool(size_t num_threads = std::thread::hardware_concurrency(),
                       size_t max_queue_size = 0)
        : stop_(false), state_(State::Running), active_tasks_(0), max_queue_size_(max_queue_size) {
        if (num_threads == 0) {
            num_threads = 1;
        }

        for (size_t i = 0; i < num_threads; ++i) {
            workers_.emplace_back([this] {
                while (true) {
                    std::function<void()> task;

                    {
                        std::unique_lock<std::mutex> lock(queue_mutex_);

                        condition_.wait(lock, [this] {
                            return stop_.load(std::memory_order_relaxed) || !tasks_.empty();
                        });

                        if (stop_.load(std::memory_order_relaxed) && tasks_.empty()) {
                            return;
                        }

                        task = std::move(tasks_.front());
                        tasks_.pop();
                        active_tasks_.fetch_add(1, std::memory_order_relaxed);

                        if (max_queue_size_ > 0) {
                            not_full_condition_.notify_one();
                        }
                    }

                    if (task) {
                        try {
                            task();
                        } catch (...) {
                        }

                        {
                            std::lock_guard<std::mutex> lock(queue_mutex_);
                            active_tasks_.fetch_sub(1, std::memory_order_relaxed);
                            if (tasks_.empty() && active_tasks_.load(std::memory_order_relaxed) == 0) {
                                idle_condition_.notify_all();
                            }
                        }
                    }
                }
            });
        }
    }

    ~ThreadPool() {
        join();
    }

    /**
     * @brief 提交任务到线程池
     * @throws std::runtime_error 如果线程池已关闭
     */
    template<typename F, typename... Args>
    auto enqueue(F&& f, Args&&... args)
        -> std::future<std::invoke_result_t<F, Args...>> {
        using ReturnType = std::invoke_result_t<F, Args...>;

        if (state_.load(std::memory_order_acquire) != State::Running) {
            throw std::runtime_error("ThreadPool is not running");
        }

        auto task = std::make_shared<std::packaged_task<ReturnType()>>(
            std::bind(std::forward<F>(f), std::forward<Args>(args)...)
        );

        std::future<ReturnType> result = task->get_future();

        {
            std::unique_lock<std::mutex> lock(queue_mutex_);

            if (state_.load(std::memory_order_acquire) != State::Running) {
                throw std::runtime_error("ThreadPool is not running");
            }

            if (max_queue_size_ > 0) {
                not_full_condition_.wait(lock, [this] {
                    return tasks_.size() < max_queue_size_ || state_.load(std::memory_order_relaxed) != State::Running;
                });

                if (state_.load(std::memory_order_acquire) != State::Running) {
                    throw std::runtime_error("ThreadPool is not running");
                }
            }

            tasks_.emplace([task]() {
                (*task)();
            });
        }

        condition_.notify_one();

        return result;
    }

    template<typename T, typename R, typename... Args>
    auto enqueue(T* obj, R(T::*method)(Args...), detail::TypeIdentityT<Args>... args)
        -> std::future<R> {
        if (state_.load(std::memory_order_acquire) != State::Running) {
            throw std::runtime_error("ThreadPool is not running");
        }

        auto task = std::make_shared<std::packaged_task<R()>>(
            [obj, method, args...]() mutable {
                return std::invoke(method, obj, std::forward<Args>(args)...);
            }
        );

        std::future<R> result = task->get_future();

        {
            std::unique_lock<std::mutex> lock(queue_mutex_);

            if (state_.load(std::memory_order_acquire) != State::Running) {
                throw std::runtime_error("ThreadPool is not running");
            }

            if (max_queue_size_ > 0) {
                not_full_condition_.wait(lock, [this] {
                    return tasks_.size() < max_queue_size_ || state_.load(std::memory_order_relaxed) != State::Running;
                });

                if (state_.load(std::memory_order_acquire) != State::Running) {
                    throw std::runtime_error("ThreadPool is not running");
                }
            }

            tasks_.emplace([task]() {
                (*task)();
            });
        }

        condition_.notify_one();

        return result;
    }

    template<typename T, typename R, typename... Args>
    auto enqueue(const T* obj, R(T::*method)(Args...) const, detail::TypeIdentityT<Args>... args)
        -> std::future<R> {
        if (state_.load(std::memory_order_acquire) != State::Running) {
            throw std::runtime_error("ThreadPool is not running");
        }

        auto task = std::make_shared<std::packaged_task<R()>>(
            [obj, method, args...]() mutable {
                return std::invoke(method, obj, std::forward<Args>(args)...);
            }
        );

        std::future<R> result = task->get_future();

        {
            std::unique_lock<std::mutex> lock(queue_mutex_);

            if (state_.load(std::memory_order_acquire) != State::Running) {
                throw std::runtime_error("ThreadPool is not running");
            }

            if (max_queue_size_ > 0) {
                not_full_condition_.wait(lock, [this] {
                    return tasks_.size() < max_queue_size_ || state_.load(std::memory_order_relaxed) != State::Running;
                });

                if (state_.load(std::memory_order_acquire) != State::Running) {
                    throw std::runtime_error("ThreadPool is not running");
                }
            }

            tasks_.emplace([task]() {
                (*task)();
            });
        }

        condition_.notify_one();

        return result;
    }

    size_t size() const {
        return workers_.size();
    }

    void shutdown() {
        State expected = State::Running;
        if (state_.compare_exchange_strong(expected, State::ShuttingDown,
                                           std::memory_order_acq_rel)) {
            stop_.store(true, std::memory_order_release);
            condition_.notify_all();
            if (max_queue_size_ > 0) {
                not_full_condition_.notify_all();
            }
        }
    }

    void join() {
        shutdown();
        for (auto& worker : workers_) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        state_.store(State::Shutdown, std::memory_order_release);
        idle_condition_.notify_all();
    }

    void wait() {
        join();
    }

    void waitForIdle() {
        std::unique_lock<std::mutex> lock(queue_mutex_);
        idle_condition_.wait(lock, [this] {
            return tasks_.empty() && active_tasks_.load(std::memory_order_relaxed) == 0;
        });
    }

    bool isShutdown() const {
        return state_.load(std::memory_order_acquire) != State::Running;
    }

    State getState() const {
        return state_.load(std::memory_order_acquire);
    }

    bool isRunning() const {
        return state_.load(std::memory_order_acquire) == State::Running;
    }

    bool isShuttingDown() const {
        return state_.load(std::memory_order_acquire) == State::ShuttingDown;
    }

    size_t getMaxQueueSize() const {
        return max_queue_size_;
    }

    size_t activeTaskCount() const {
        return active_tasks_.load(std::memory_order_relaxed);
    }

    size_t pendingTaskCount() const {
        std::lock_guard<std::mutex> lock(queue_mutex_);
        return tasks_.size();
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;
    ThreadPool(ThreadPool&&) = delete;
    ThreadPool& operator=(ThreadPool&&) = delete;
};

} // namespace HandySignalSlot
