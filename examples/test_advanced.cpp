#include <iostream>
#include <thread>
#include <vector>
#include <atomic>
#include <chrono>
#include <exception>
#include <string>
#include "Signal.hpp"

using namespace HandySignalSlot;
using ThreadPoolType = HandySignalSlot::ThreadPool;

// 测试辅助宏
#define TEST_START(name) \
    std::cout << "  [测试] " << name << " ... " << std::flush;

#define TEST_PASS() \
    std::cout << "✓ 通过" << std::endl;

#define TEST_FAIL(reason) \
    std::cout << "✗ 失败: " << reason << std::endl;

// 测试1：多线程环境下的连接和断开
void test_thread_safe_connect_disconnect() {
    TEST_START("多线程环境下的连接和断开");
    
    Signal<int> signal;
    std::atomic<int> connectCount(0);
    std::atomic<int> disconnectCount(0);
    const int numThreads = 10;
    const int operationsPerThread = 100;
    
    std::vector<std::thread> threads;
    std::vector<Connection> connections;
    connections.resize(numThreads * operationsPerThread);
    
    // 创建线程进行连接操作
    for (int i = 0; i < numThreads; ++i) {
        threads.emplace_back([&, i]() {
            for (int j = 0; j < operationsPerThread; ++j) {
                int index = i * operationsPerThread + j;
                connections[index] = signal.connect([&connectCount](int x) {
                    connectCount++;
                });
            }
        });
    }
    
    // 等待所有连接完成
    for (auto& t : threads) {
        t.join();
    }
    threads.clear();
    
    // 验证连接数量
    size_t expectedConnections = numThreads * operationsPerThread;
    if (signal.connectionCount() != expectedConnections) {
        TEST_FAIL("连接数量不正确: 期望 " + std::to_string(expectedConnections) + 
                  ", 实际 " + std::to_string(signal.connectionCount()));
        return;
    }
    
    // 创建线程进行断开操作
    for (int i = 0; i < numThreads; ++i) {
        threads.emplace_back([&, i]() {
            for (int j = 0; j < operationsPerThread; ++j) {
                int index = i * operationsPerThread + j;
                if (connections[index].isValid()) {
                    connections[index].disconnect();
                    disconnectCount++;
                }
            }
        });
    }
    
    // 等待所有断开完成
    for (auto& t : threads) {
        t.join();
    }
    
    // 验证断开后连接数量
    if (signal.connectionCount() != 0) {
        TEST_FAIL("断开后连接数量应为0, 实际 " + std::to_string(signal.connectionCount()));
        return;
    }
    
    TEST_PASS();
}

// 测试2：多线程环境下的信号发出
void test_thread_safe_emit() {
    TEST_START("多线程环境下的信号发出");
    
    Signal<int> signal;
    std::atomic<int> callCount(0);
    const int numConnections = 10;
    const int numThreads = 5;
    const int emitsPerThread = 100;
    
    // 创建多个连接
    for (int i = 0; i < numConnections; ++i) {
        signal.connect([&callCount](int x) {
            callCount++;
        });
    }
    
    // 多个线程同时发出信号
    std::vector<std::thread> threads;
    for (int i = 0; i < numThreads; ++i) {
        threads.emplace_back([&signal, emitsPerThread]() {
            for (int j = 0; j < emitsPerThread; ++j) {
                signal.emit(42);
            }
        });
    }
    
    // 等待所有线程完成
    for (auto& t : threads) {
        t.join();
    }
    
    // 验证调用次数（每个信号应该调用所有连接）
    int expectedCalls = numConnections * numThreads * emitsPerThread;
    if (callCount.load() != expectedCalls) {
        TEST_FAIL("调用次数不正确: 期望 " + std::to_string(expectedCalls) + 
                  ", 实际 " + std::to_string(callCount.load()));
        return;
    }
    
    TEST_PASS();
}

// 测试3：多线程环境下的生命周期检查
struct TestTrackable : public Trackable {
    std::atomic<int>* callCount;
    TestTrackable(std::atomic<int>* cc) : callCount(cc) {}
    void onSignal(int x) { (*callCount)++; }
};

void test_thread_safe_lifecycle() {
    TEST_START("多线程环境下的生命周期检查");
    
    Signal<int> signal;
    std::atomic<int> callCount(0);
    const int numObjects = 10;
    const int numThreads = 5;
    const int emitsPerThread = 50;
    
    // 创建多个 Trackable 对象并连接
    std::vector<std::shared_ptr<TestTrackable>> objects;
    for (int i = 0; i < numObjects; ++i) {
        auto obj = std::make_shared<TestTrackable>(&callCount);
        signal.connect(obj, &TestTrackable::onSignal);
        objects.push_back(obj);
    }
    
    // 多个线程同时发出信号
    std::vector<std::thread> threads;
    for (int i = 0; i < numThreads; ++i) {
        threads.emplace_back([&signal, emitsPerThread]() {
            for (int j = 0; j < emitsPerThread; ++j) {
                signal.emit(42);
            }
        });
    }
    
    // 等待所有线程完成
    for (auto& t : threads) {
        t.join();
    }
    
    // 验证调用次数
    int expectedCalls = numObjects * numThreads * emitsPerThread;
    if (callCount.load() != expectedCalls) {
        TEST_FAIL("调用次数不正确: 期望 " + std::to_string(expectedCalls) + 
                  ", 实际 " + std::to_string(callCount.load()));
        return;
    }
    
    TEST_PASS();
}

// 测试4：Direct 连接的异常处理
void test_exception_direct() {
    TEST_START("Direct 连接的异常处理");
    
    Signal<int> signal;
    std::atomic<int> normalCallCount(0);
    std::atomic<int> exceptionCallCount(0);
    
    // 添加正常槽函数
    signal.connect([&normalCallCount](int x) {
        normalCallCount++;
    });
    
    // 添加抛出异常的槽函数
    signal.connect([&exceptionCallCount](int x) {
        exceptionCallCount++;
        throw std::runtime_error("测试异常");
    });
    
    // 添加另一个正常槽函数
    signal.connect([&normalCallCount](int x) {
        normalCallCount++;
    });
    
    // 发出信号（异常应该被捕获，不影响其他槽函数）
    try {
        signal.emit(42);
    } catch (...) {
        TEST_FAIL("异常不应该传播到 emit 调用者");
        return;
    }
    
    // 验证所有槽函数都被调用（包括抛出异常的）
    if (normalCallCount.load() != 2) {
        TEST_FAIL("正常槽函数调用次数不正确: 期望 2, 实际 " + 
                  std::to_string(normalCallCount.load()));
        return;
    }
    
    if (exceptionCallCount.load() != 1) {
        TEST_FAIL("异常槽函数调用次数不正确: 期望 1, 实际 " + 
                  std::to_string(exceptionCallCount.load()));
        return;
    }
    
    TEST_PASS();
}

// 测试5：Async 连接的异常处理
void test_exception_async() {
    TEST_START("Async 连接的异常处理");
    
    Signal<int> signal;
    std::atomic<int> normalCallCount(0);
    std::atomic<int> exceptionCallCount(0);
    
    // 添加正常槽函数（Async）
    signal.connect([&normalCallCount](int x) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        normalCallCount++;
    }, ConnectionType::Async);
    
    // 添加抛出异常的槽函数（Async）
    signal.connect([&exceptionCallCount](int x) {
        exceptionCallCount++;
        throw std::runtime_error("测试异常");
    }, ConnectionType::Async);
    
    // 添加另一个正常槽函数（Async）
    signal.connect([&normalCallCount](int x) {
        normalCallCount++;
    }, ConnectionType::Async);
    
    // 发出信号
    signal.emit(42);
    
    // 等待异步任务完成
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // 验证所有槽函数都被调用
    if (normalCallCount.load() != 2) {
        TEST_FAIL("正常槽函数调用次数不正确: 期望 2, 实际 " + 
                  std::to_string(normalCallCount.load()));
        return;
    }
    
    if (exceptionCallCount.load() != 1) {
        TEST_FAIL("异常槽函数调用次数不正确: 期望 1, 实际 " + 
                  std::to_string(exceptionCallCount.load()));
        return;
    }
    
    TEST_PASS();
}

// 测试6：ThreadPool 连接的异常处理
void test_exception_threadpool() {
    TEST_START("ThreadPool 连接的异常处理");
    
    ThreadPoolType pool(4);
    Signal<int> signal;
    std::atomic<int> normalCallCount(0);
    std::atomic<int> exceptionCallCount(0);
    
    // 添加正常槽函数（ThreadPool）
    auto poolPtr = std::shared_ptr<ThreadPoolType>(&pool, [](ThreadPoolType*) {});  // 非拥有指针
    signal.connect([&normalCallCount](int x) {
        normalCallCount++;
    }, ConnectionType::ThreadPool, poolPtr);
    
    // 添加抛出异常的槽函数（ThreadPool）
    signal.connect([&exceptionCallCount](int x) {
        exceptionCallCount++;
        throw std::runtime_error("测试异常");
    }, ConnectionType::ThreadPool, poolPtr);
    
    // 添加另一个正常槽函数（ThreadPool）
    signal.connect([&normalCallCount](int x) {
        normalCallCount++;
    }, ConnectionType::ThreadPool, poolPtr);
    
    // 发出信号
    signal.emit(42);
    
    // 等待线程池任务完成
    // 注意：wait() 方法会 join 工作线程，所以必须先等待任务完成
    // 通过轮询检查任务是否完成（最多等待5秒）
    int maxWaitTime = 5000;  // 5秒
    int waited = 0;
    while (waited < maxWaitTime) {
        int normal = normalCallCount.load();
        int exception = exceptionCallCount.load();
        if (normal == 2 && exception == 1) {
            break;  // 所有任务已完成
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        waited += 10;
    }
    
    // 再等待一小段时间确保所有任务完成
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // 最终检查计数
    int finalNormal = normalCallCount.load();
    int finalException = exceptionCallCount.load();
    
    // 验证所有槽函数都被调用
    if (finalNormal != 2) {
        TEST_FAIL("正常槽函数调用次数不正确: 期望 2, 实际 " + 
                  std::to_string(finalNormal) + " (异常调用: " + 
                  std::to_string(finalException) + ")");
        pool.shutdown();
        pool.wait();
        return;
    }
    
    if (finalException != 1) {
        TEST_FAIL("异常槽函数调用次数不正确: 期望 1, 实际 " + 
                  std::to_string(finalException) + " (正常调用: " + 
                  std::to_string(finalNormal) + ")");
        pool.shutdown();
        pool.wait();
        return;
    }
    
    // 关闭线程池并等待所有工作线程退出
    pool.shutdown();
    pool.wait();
    TEST_PASS();
}

// Detached 连接方式
void test_connection_type_detached() {
    TEST_START("Detached 连接方式");

    if (static_cast<int>(ConnectionType::Detached) != 3) {
        TEST_FAIL("Detached 枚举值应为3, 实际 " +
                  std::to_string(static_cast<int>(ConnectionType::Detached)));
        return;
    }

    Signal<int> signal;
    std::atomic<int> callCount(0);

    signal.connect([&callCount](int x) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        callCount.fetch_add(x);
    }, ConnectionType::Detached);

    signal.emit(1);

    int waited = 0;
    while (waited < 1000 && callCount.load() != 1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        waited += 10;
    }

    if (callCount.load() != 1) {
        TEST_FAIL("Detached 槽函数未在等待时间内执行完成");
        return;
    }

    TEST_PASS();
}

// weak_ptr 生命周期跟踪的编译期成员函数连接
struct MethodTemplateWeakReceiver {
    explicit MethodTemplateWeakReceiver(std::atomic<int>* count)
        : callCount(count)
    {}

    void onSignal(int value) {
        callCount->fetch_add(value);
    }

    std::atomic<int>* callCount;
};

void test_template_method_weak_ptr_connection() {
    TEST_START("weak_ptr 编译期成员函数连接");

    Signal<int> signal;
    std::atomic<int> callCount(0);

    auto receiver = std::make_shared<MethodTemplateWeakReceiver>(&callCount);
    std::weak_ptr<MethodTemplateWeakReceiver> weakReceiver = receiver;

    auto conn = signal.connect<&MethodTemplateWeakReceiver::onSignal>(weakReceiver);

    if (!conn.connected()) {
        TEST_FAIL("连接创建后应为 connected 状态");
        return;
    }

    signal.emit(2);
    if (callCount.load() != 2) {
        TEST_FAIL("对象存活时应调用成员函数, 实际调用值 " + std::to_string(callCount.load()));
        return;
    }

    receiver.reset();
    signal.emit(3);
    if (callCount.load() != 2) {
        TEST_FAIL("对象销毁后不应再调用成员函数, 实际调用值 " + std::to_string(callCount.load()));
        return;
    }

    size_t cleaned = signal.cleanupInvalidConnections();
    if (cleaned != 1 || signal.connectionCount() != 0) {
        TEST_FAIL("失效 weak_ptr 连接应可被清理, cleaned=" + std::to_string(cleaned) +
                  ", connectionCount=" + std::to_string(signal.connectionCount()));
        return;
    }

    TEST_PASS();
}

// 测试7：空信号处理
void test_edge_case_empty_signal() {
    TEST_START("空信号处理");
    
    Signal<int> signal;
    
    // 空信号发出（应该不会崩溃）
    signal.emit(42);
    
    // 验证连接数量为0
    if (signal.connectionCount() != 0) {
        TEST_FAIL("空信号连接数量应为0");
        return;
    }
    
    TEST_PASS();
}

// 测试8：重复连接处理
void test_edge_case_duplicate_connection() {
    TEST_START("重复连接处理");
    
    Signal<int> signal;
    std::atomic<int> callCount(0);
    
    auto slot = [&callCount](int x) { callCount++; };
    
    // 同一个槽函数连接多次
    auto conn1 = signal.connect(slot);
    auto conn2 = signal.connect(slot);
    auto conn3 = signal.connect(slot);
    
    // 验证连接数量
    if (signal.connectionCount() != 3) {
        TEST_FAIL("重复连接后连接数量应为3, 实际 " + 
                  std::to_string(signal.connectionCount()));
        return;
    }
    
    // 发出信号
    signal.emit(42);
    
    // 验证调用次数（应该调用3次）
    if (callCount.load() != 3) {
        TEST_FAIL("重复连接调用次数应为3, 实际 " + 
                  std::to_string(callCount.load()));
        return;
    }
    
    TEST_PASS();
}

// 测试9：无效连接处理
void test_edge_case_invalid_connection() {
    TEST_START("无效连接处理");
    
    Signal<int> signal;
    
    // 创建连接
    auto conn = signal.connect([](int x) {});
    
    // 断开连接
    conn.disconnect();
    
    // 再次断开（应该不会崩溃）
    conn.disconnect();
    
    // 验证连接已断开
    if (conn.connected()) {
        TEST_FAIL("断开后的连接应该返回 false");
        return;
    }
    
    // 创建无效连接并尝试断开
    Connection invalidConn;
    invalidConn.disconnect();  // 应该不会崩溃
    
    TEST_PASS();
}

// 测试10：线程池为空或已关闭的处理
void test_edge_case_threadpool_closed() {
    TEST_START("线程池为空或已关闭的处理");
    
    ThreadPoolType pool(2);
    Signal<int> signal;
    std::atomic<int> callCount(0);
    
    // 添加 ThreadPool 连接
    auto poolPtr = std::shared_ptr<ThreadPoolType>(&pool, [](ThreadPoolType*) {});  // 非拥有指针
    signal.connect([&callCount](int x) {
        callCount++;
    }, ConnectionType::ThreadPool, poolPtr);
    
    // 关闭线程池
    pool.shutdown();
    pool.wait();
    
    // 发出信号（应该捕获异常，不会崩溃）
    signal.emit(42);
    
    // 等待一下确保任务处理完成（如果有的话）
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    // 验证信号发出不会崩溃（即使线程池已关闭）
    // 注意：callCount 可能为0（因为线程池已关闭，任务可能被拒绝）
    
    TEST_PASS();
}

// 测试11：性能测试 - 单连接信号发出开销
void test_performance_single_connection() {
    TEST_START("性能测试 - 单连接信号发出开销");
    
    Signal<int> signal;
    int callCount = 0;
    
    signal.connect([&callCount](int x) {
        callCount++;
    });
    
    const int iterations = 100000;
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < iterations; ++i) {
        signal.emit(42);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    double avgTime = static_cast<double>(duration.count()) / iterations;
    
    std::cout << "    平均时间: " << avgTime << " 微秒/次" << std::endl;
    std::cout << "    总调用次数: " << callCount << std::endl;
    
    if (callCount != iterations) {
        TEST_FAIL("调用次数不正确");
        return;
    }
    
    TEST_PASS();
}

// 测试12：性能测试 - 多连接信号发出开销
void test_performance_multiple_connections() {
    TEST_START("性能测试 - 多连接信号发出开销");
    
    Signal<int> signal;
    std::atomic<int> callCount(0);
    const int numConnections = 100;
    
    // 创建多个连接
    for (int i = 0; i < numConnections; ++i) {
        signal.connect([&callCount](int x) {
            callCount++;
        });
    }
    
    const int iterations = 10000;
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < iterations; ++i) {
        signal.emit(42);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    double avgTime = static_cast<double>(duration.count()) / iterations;
    
    std::cout << "    平均时间: " << avgTime << " 微秒/次" << std::endl;
    std::cout << "    总调用次数: " << callCount.load() << std::endl;
    
    int expectedCalls = numConnections * iterations;
    if (callCount.load() != expectedCalls) {
        TEST_FAIL("调用次数不正确: 期望 " + std::to_string(expectedCalls) + 
                  ", 实际 " + std::to_string(callCount.load()));
        return;
    }
    
    TEST_PASS();
}

// 测试13：性能测试 - 连接和断开操作开销
void test_performance_connect_disconnect() {
    TEST_START("性能测试 - 连接和断开操作开销");
    
    Signal<int> signal;
    const int iterations = 10000;
    
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < iterations; ++i) {
        auto conn = signal.connect([](int x) {});
        conn.disconnect();
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start);
    double avgTime = static_cast<double>(duration.count()) / iterations;
    
    std::cout << "    平均时间: " << avgTime << " 微秒/次" << std::endl;
    
    if (signal.connectionCount() != 0) {
        TEST_FAIL("所有连接应该已断开");
        return;
    }
    
    TEST_PASS();
}

// 测试14：极限压力测试 - 多连接、多连接方式、多线程、多发射
void test_extreme_stress() {
    std::cout << "========================================" << std::endl;
    std::cout << "【极限压力测试】" << std::endl;
    std::cout << "========================================" << std::endl;
    
    // 测试参数配置
    const int numConnections = 1000;           // 连接数量
    const int numEmitThreads = 10;             // 发射线程数
    const int emitsPerThread = 1000;           // 每个线程发射次数
    const int threadPoolSize = 8;              // 线程池大小
    
    std::cout << "测试配置:" << std::endl;
    std::cout << "  - 连接数量: " << numConnections << std::endl;
    std::cout << "  - 发射线程数: " << numEmitThreads << std::endl;
    std::cout << "  - 每线程发射次数: " << emitsPerThread << std::endl;
    std::cout << "  - 线程池大小: " << threadPoolSize << std::endl;
    std::cout << "  - 总发射次数: " << (numEmitThreads * emitsPerThread) << std::endl;
    std::cout << "  - 预期总调用次数: " << (numConnections * numEmitThreads * emitsPerThread) << std::endl;
    std::cout << std::endl;
    
    // 创建线程池
    auto poolPtr = std::make_shared<ThreadPoolType>(threadPoolSize);
    
    // 创建信号
    Signal<int> signal;
    
    // 统计计数器（按连接类型分类）
    std::atomic<int> directCallCount(0);
    std::atomic<int> asyncCallCount(0);
    std::atomic<int> threadPoolCallCount(0);
    std::atomic<int> totalCallCount(0);
    
    // 连接统计
    int directConnections = 0;
    int asyncConnections = 0;
    int threadPoolConnections = 0;
    
    std::cout << "正在创建连接..." << std::flush;
    auto connectStart = std::chrono::high_resolution_clock::now();
    
    // 创建混合连接（三种连接方式）
    for (int i = 0; i < numConnections; ++i) {
        ConnectionType type;
        if (i % 3 == 0) {
            type = ConnectionType::Direct;
            directConnections++;
            signal.connect([&directCallCount, &totalCallCount](int x) {
                directCallCount++;
                totalCallCount++;
            }, type);
        } else if (i % 3 == 1) {
            type = ConnectionType::Async;
            asyncConnections++;
            signal.connect([&asyncCallCount, &totalCallCount](int x) {
                asyncCallCount++;
                totalCallCount++;
            }, type);
        } else {
            type = ConnectionType::ThreadPool;
            threadPoolConnections++;
            signal.connect([&threadPoolCallCount, &totalCallCount](int x) {
                threadPoolCallCount++;
                totalCallCount++;
            }, type, poolPtr);
        }
    }
    
    auto connectEnd = std::chrono::high_resolution_clock::now();
    auto connectDuration = std::chrono::duration_cast<std::chrono::milliseconds>(connectEnd - connectStart);
    
    std::cout << " 完成 (" << connectDuration.count() << " ms)" << std::endl;
    std::cout << "  - Direct 连接: " << directConnections << std::endl;
    std::cout << "  - Async 连接: " << asyncConnections << std::endl;
    std::cout << "  - ThreadPool 连接: " << threadPoolConnections << std::endl;
    std::cout << "  - 实际连接数: " << signal.connectionCount() << std::endl;
    std::cout << std::endl;
    
    // 验证连接数量
    if (signal.connectionCount() != static_cast<size_t>(numConnections)) {
        std::cout << "✗ 警告: 连接数量不匹配!" << std::endl;
    }
    
    // 多线程发射测试
    std::cout << "开始多线程发射测试..." << std::endl;
    const int expectedTotalCalls = numConnections * numEmitThreads * emitsPerThread;
    
    // 记录开始发射的时间（这是关键时间点）
    auto emitStart = std::chrono::high_resolution_clock::now();
    
    std::vector<std::thread> emitThreads;
    
    // 创建多个发射线程
    for (int i = 0; i < numEmitThreads; ++i) {
        emitThreads.emplace_back([&signal, emitsPerThread, i]() {
            for (int j = 0; j < emitsPerThread; ++j) {
                signal.emit(42);
            }
        });
    }
    
    // 等待所有发射线程完成（发射完成，但槽函数可能还在执行）
    for (auto& t : emitThreads) {
        t.join();
    }
    
    auto emitEnd = std::chrono::high_resolution_clock::now();
    auto emitDuration = std::chrono::duration_cast<std::chrono::milliseconds>(emitEnd - emitStart);
    
    std::cout << "信号发射完成 (" << emitDuration.count() << " ms)" << std::endl;
    std::cout << "等待所有槽函数执行完成..." << std::flush;
    
    // 等待异步和线程池任务完成（所有槽函数执行完成）
    int waitTime = 0;
    const int maxWaitTime = 30000;  // 最多等待30秒
    
    while (waitTime < maxWaitTime) {
        int currentTotal = totalCallCount.load();
        if (currentTotal >= expectedTotalCalls) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        waitTime += 100;
    }
    
    // 再等待一段时间确保所有任务完成
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    // 记录所有槽函数执行完成的时间（关键时间点）
    auto allSlotsCompleted = std::chrono::high_resolution_clock::now();
    
    // 计算从开始发射到所有槽函数执行完的总耗时
    auto totalExecutionTime = std::chrono::duration_cast<std::chrono::microseconds>(allSlotsCompleted - emitStart);
    
    std::cout << " 完成 (等待 " << waitTime << " ms)" << std::endl;
    std::cout << std::endl;
    
    // 打印结果
    std::cout << "========================================" << std::endl;
    std::cout << "测试结果统计" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "时间统计:" << std::endl;
    std::cout << "  - 连接创建时间: " << connectDuration.count() << " ms" << std::endl;
    std::cout << "  - 信号发射时间: " << emitDuration.count() << " ms" << std::endl;
    std::cout << "  - 槽函数执行等待时间: " << waitTime << " ms" << std::endl;
    std::cout << "  - 总测试时间: " << (connectDuration + emitDuration + std::chrono::milliseconds(waitTime)).count() << " ms" << std::endl;
    std::cout << std::endl;
    
    std::cout << "========================================" << std::endl;
    std::cout << "信号槽性能分析" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "关键时间指标:" << std::endl;
    double totalExecutionTimeMs = totalExecutionTime.count() / 1000.0;
    double totalExecutionTimeSec = totalExecutionTimeMs / 1000.0;
    std::cout << "  - 从开始发射到所有槽函数执行完的总耗时: " << totalExecutionTimeMs << " ms (" 
              << totalExecutionTimeSec << " 秒)" << std::endl;
    std::cout << std::endl;
    
    int actualTotalCalls = totalCallCount.load();
    if (actualTotalCalls > 0) {
        // 计算每次槽函数调用的平均耗时
        double avgTimePerSlotCall = totalExecutionTime.count() / static_cast<double>(actualTotalCalls);
        std::cout << "槽函数性能指标:" << std::endl;
        std::cout << "  - 总槽函数调用次数: " << actualTotalCalls << std::endl;
        std::cout << "  - 每次槽函数调用的平均耗时: " << avgTimePerSlotCall << " 微秒" 
                  << " (" << (avgTimePerSlotCall / 1000.0) << " 毫秒)" << std::endl;
        std::cout << "  - 槽函数调用速率: " << (actualTotalCalls / totalExecutionTimeSec) << " 次/秒" << std::endl;
        std::cout << std::endl;
        
        // 性能总结
        std::cout << "性能总结:" << std::endl;
        std::cout << "  ✓ 处理了 " << actualTotalCalls << " 次槽函数调用" << std::endl;
        std::cout << "  ✓ 总耗时: " << totalExecutionTimeMs << " ms" << std::endl;
        std::cout << "  ✓ 平均每次槽函数调用耗时: " << avgTimePerSlotCall << " 微秒" << std::endl;
        std::cout << "  ✓ 吞吐量: " << (actualTotalCalls / totalExecutionTimeSec) << " 次/秒" << std::endl;
        std::cout << std::endl;
    }
    
    std::cout << "连接统计:" << std::endl;
    std::cout << "  - Direct 连接数: " << directConnections << std::endl;
    std::cout << "  - Async 连接数: " << asyncConnections << std::endl;
    std::cout << "  - ThreadPool 连接数: " << threadPoolConnections << std::endl;
    std::cout << "  - 总连接数: " << signal.connectionCount() << std::endl;
    std::cout << std::endl;
    
    std::cout << "调用统计:" << std::endl;
    std::cout << "  - Direct 调用次数: " << directCallCount.load() << std::endl;
    std::cout << "  - Async 调用次数: " << asyncCallCount.load() << std::endl;
    std::cout << "  - ThreadPool 调用次数: " << threadPoolCallCount.load() << std::endl;
    std::cout << "  - 总调用次数: " << actualTotalCalls << std::endl;
    std::cout << "  - 预期调用次数: " << expectedTotalCalls << std::endl;
    std::cout << std::endl;
    
    std::cout << "发射性能指标:" << std::endl;
    double emitTimeSeconds = emitDuration.count() / 1000.0;
    if (emitTimeSeconds > 0) {
        double emitsPerSecond = (numEmitThreads * emitsPerThread) / emitTimeSeconds;
        double callsPerSecond = actualTotalCalls / emitTimeSeconds;
        std::cout << "  - 发射速率: " << emitsPerSecond << " 次/秒" << std::endl;
        std::cout << "  - 发射阶段调用速率: " << callsPerSecond << " 次/秒" << std::endl;
        std::cout << "  - 平均每次发射耗时: " << (emitDuration.count() * 1000.0 / (numEmitThreads * emitsPerThread)) << " 微秒" << std::endl;
    }
    std::cout << std::endl;
    
    // 验证结果
    std::cout << "结果验证:" << std::endl;
    bool allPassed = true;
    
    if (signal.connectionCount() != static_cast<size_t>(numConnections)) {
        std::cout << "  ✗ 连接数量验证失败: 期望 " << numConnections 
                  << ", 实际 " << signal.connectionCount() << std::endl;
        allPassed = false;
    } else {
        std::cout << "  ✓ 连接数量验证通过" << std::endl;
    }
    
    int actualTotal = totalCallCount.load();
    if (actualTotal == expectedTotalCalls) {
        std::cout << "  ✓ 总调用次数验证通过" << std::endl;
    } else {
        std::cout << "  ✗ 总调用次数验证失败: 期望 " << expectedTotalCalls 
                  << ", 实际 " << actualTotal << " (差异: " 
                  << (expectedTotalCalls - actualTotal) << ")" << std::endl;
        allPassed = false;
    }
    
    int expectedDirectCalls = directConnections * numEmitThreads * emitsPerThread;
    if (directCallCount.load() == expectedDirectCalls) {
        std::cout << "  ✓ Direct 调用次数验证通过" << std::endl;
    } else {
        std::cout << "  ✗ Direct 调用次数验证失败: 期望 " << expectedDirectCalls 
                  << ", 实际 " << directCallCount.load() << std::endl;
        allPassed = false;
    }
    
    int expectedAsyncCalls = asyncConnections * numEmitThreads * emitsPerThread;
    if (asyncCallCount.load() == expectedAsyncCalls) {
        std::cout << "  ✓ Async 调用次数验证通过" << std::endl;
    } else {
        std::cout << "  ✗ Async 调用次数验证失败: 期望 " << expectedAsyncCalls 
                  << ", 实际 " << asyncCallCount.load() << std::endl;
        allPassed = false;
    }
    
    int expectedThreadPoolCalls = threadPoolConnections * numEmitThreads * emitsPerThread;
    if (threadPoolCallCount.load() == expectedThreadPoolCalls) {
        std::cout << "  ✓ ThreadPool 调用次数验证通过" << std::endl;
    } else {
        std::cout << "  ✗ ThreadPool 调用次数验证失败: 期望 " << expectedThreadPoolCalls 
                  << ", 实际 " << threadPoolCallCount.load() << std::endl;
        allPassed = false;
    }
    
    std::cout << std::endl;
    
    if (allPassed) {
        std::cout << "========================================" << std::endl;
        std::cout << "✓ 极限压力测试通过!" << std::endl;
        std::cout << "========================================" << std::endl;
    } else {
        std::cout << "========================================" << std::endl;
        std::cout << "✗ 极限压力测试部分失败!" << std::endl;
        std::cout << "========================================" << std::endl;
    }
    std::cout << std::endl;
    
    // 清理线程池
    poolPtr->shutdown();
    poolPtr->wait();
}

// 测试15：连接方式性能对比 - 单线程发射，不同连接方式
void test_connection_type_performance_comparison() {
    std::cout << "========================================" << std::endl;
    std::cout << "【连接方式性能对比测试】" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "测试场景: 单线程发射，比较不同连接方式的性能" << std::endl;
    std::cout << std::endl;
    
    // 测试参数
    const int numConnections = 1000;      // 连接数量
    const int numEmits = 1000;            // 发射次数
    const int threadPoolSize = 8;         // 线程池大小
    const int expectedTotalCalls = numConnections * numEmits;
    
    std::cout << "测试配置:" << std::endl;
    std::cout << "  - 连接数量: " << numConnections << std::endl;
    std::cout << "  - 发射次数: " << numEmits << std::endl;
    std::cout << "  - 线程池大小: " << threadPoolSize << std::endl;
    std::cout << "  - 预期总调用次数: " << expectedTotalCalls << std::endl;
    std::cout << std::endl;
    
    // 创建线程池（用于 ThreadPool 连接方式）
    auto poolPtr = std::make_shared<ThreadPoolType>(threadPoolSize);
    
    // ========== 测试1: 全部直连（Direct） ==========
    std::cout << "----------------------------------------" << std::endl;
    std::cout << "测试1: 全部直连（Direct）" << std::endl;
    std::cout << "----------------------------------------" << std::endl;
    
    Signal<int> signalDirect;
    std::atomic<int> directCallCount(0);
    
    // 创建连接
    auto directStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < numConnections; ++i) {
        signalDirect.connect([&directCallCount](int x) {
            directCallCount++;
        }, ConnectionType::Direct);
    }
    auto directConnectEnd = std::chrono::high_resolution_clock::now();
    auto directConnectTime = std::chrono::duration_cast<std::chrono::microseconds>(directConnectEnd - directStart);
    
    // 发射信号
    auto directEmitStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < numEmits; ++i) {
        signalDirect.emit(42);
    }
    auto directEmitEnd = std::chrono::high_resolution_clock::now();
    auto directEmitTime = std::chrono::duration_cast<std::chrono::microseconds>(directEmitEnd - directEmitStart);
    
    // 直连是同步的，所以总时间就是发射时间
    auto directTotalTime = directEmitTime;
    
    std::cout << "  - 连接创建时间: " << (directConnectTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - 信号发射时间: " << (directEmitTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - 总执行时间: " << (directTotalTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - 调用次数: " << directCallCount.load() << std::endl;
    if (directCallCount.load() > 0) {
        double directAvgTime = directTotalTime.count() / static_cast<double>(directCallCount.load());
        std::cout << "  - 平均每次槽函数调用耗时: " << directAvgTime << " 微秒" << std::endl;
        double directThroughput = directCallCount.load() / (directTotalTime.count() / 1000000.0);
        std::cout << "  - 吞吐量: " << directThroughput << " 次/秒" << std::endl;
    }
    std::cout << std::endl;
    
    // ========== 测试2: 全部异步（Async） ==========
    std::cout << "----------------------------------------" << std::endl;
    std::cout << "测试2: 全部异步（Async）" << std::endl;
    std::cout << "----------------------------------------" << std::endl;
    
    Signal<int> signalAsync;
    std::atomic<int> asyncCallCount(0);
    
    // 创建连接
    auto asyncStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < numConnections; ++i) {
        signalAsync.connect([&asyncCallCount](int x) {
            asyncCallCount++;
        }, ConnectionType::Async);
    }
    auto asyncConnectEnd = std::chrono::high_resolution_clock::now();
    auto asyncConnectTime = std::chrono::duration_cast<std::chrono::microseconds>(asyncConnectEnd - asyncStart);
    
    // 发射信号
    auto asyncEmitStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < numEmits; ++i) {
        signalAsync.emit(42);
    }
    auto asyncEmitEnd = std::chrono::high_resolution_clock::now();
    auto asyncEmitTime = std::chrono::duration_cast<std::chrono::microseconds>(asyncEmitEnd - asyncEmitStart);
    
    // 等待所有异步任务完成
    int asyncWaitTime = 0;
    const int maxWaitTime = 30000;
    while (asyncWaitTime < maxWaitTime) {
        if (asyncCallCount.load() >= expectedTotalCalls) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        asyncWaitTime += 100;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    auto asyncAllCompleted = std::chrono::high_resolution_clock::now();
    auto asyncTotalTime = std::chrono::duration_cast<std::chrono::microseconds>(asyncAllCompleted - asyncEmitStart);
    
    std::cout << "  - 连接创建时间: " << (asyncConnectTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - 信号发射时间: " << (asyncEmitTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - 等待异步任务完成时间: " << asyncWaitTime << " ms" << std::endl;
    std::cout << "  - 总执行时间: " << (asyncTotalTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - 调用次数: " << asyncCallCount.load() << std::endl;
    if (asyncCallCount.load() > 0) {
        double asyncAvgTime = asyncTotalTime.count() / static_cast<double>(asyncCallCount.load());
        std::cout << "  - 平均每次槽函数调用耗时: " << asyncAvgTime << " 微秒" << std::endl;
        double asyncThroughput = asyncCallCount.load() / (asyncTotalTime.count() / 1000000.0);
        std::cout << "  - 吞吐量: " << asyncThroughput << " 次/秒" << std::endl;
    }
    std::cout << std::endl;
    
    // ========== 测试3: 全部线程池（ThreadPool） ==========
    std::cout << "----------------------------------------" << std::endl;
    std::cout << "测试3: 全部线程池（ThreadPool）" << std::endl;
    std::cout << "----------------------------------------" << std::endl;
    
    Signal<int> signalThreadPool;
    std::atomic<int> threadPoolCallCount(0);
    
    // 创建连接
    auto threadPoolStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < numConnections; ++i) {
        signalThreadPool.connect([&threadPoolCallCount](int x) {
            threadPoolCallCount++;
        }, ConnectionType::ThreadPool, poolPtr);
    }
    auto threadPoolConnectEnd = std::chrono::high_resolution_clock::now();
    auto threadPoolConnectTime = std::chrono::duration_cast<std::chrono::microseconds>(threadPoolConnectEnd - threadPoolStart);
    
    // 发射信号
    auto threadPoolEmitStart = std::chrono::high_resolution_clock::now();
    for (int i = 0; i < numEmits; ++i) {
        signalThreadPool.emit(42);
    }
    auto threadPoolEmitEnd = std::chrono::high_resolution_clock::now();
    auto threadPoolEmitTime = std::chrono::duration_cast<std::chrono::microseconds>(threadPoolEmitEnd - threadPoolEmitStart);
    
    // 等待所有线程池任务完成
    int threadPoolWaitTime = 0;
    while (threadPoolWaitTime < maxWaitTime) {
        if (threadPoolCallCount.load() >= expectedTotalCalls) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        threadPoolWaitTime += 100;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    auto threadPoolAllCompleted = std::chrono::high_resolution_clock::now();
    auto threadPoolTotalTime = std::chrono::duration_cast<std::chrono::microseconds>(threadPoolAllCompleted - threadPoolEmitStart);
    
    std::cout << "  - 连接创建时间: " << (threadPoolConnectTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - 信号发射时间: " << (threadPoolEmitTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - 等待线程池任务完成时间: " << threadPoolWaitTime << " ms" << std::endl;
    std::cout << "  - 总执行时间: " << (threadPoolTotalTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - 调用次数: " << threadPoolCallCount.load() << std::endl;
    if (threadPoolCallCount.load() > 0) {
        double threadPoolAvgTime = threadPoolTotalTime.count() / static_cast<double>(threadPoolCallCount.load());
        std::cout << "  - 平均每次槽函数调用耗时: " << threadPoolAvgTime << " 微秒" << std::endl;
        double threadPoolThroughput = threadPoolCallCount.load() / (threadPoolTotalTime.count() / 1000000.0);
        std::cout << "  - 吞吐量: " << threadPoolThroughput << " 次/秒" << std::endl;
    }
    std::cout << std::endl;
    
    // ========== 性能对比总结 ==========
    std::cout << "========================================" << std::endl;
    std::cout << "性能对比总结" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "信号发射时间对比:" << std::endl;
    std::cout << "  - Direct:     " << (directEmitTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - Async:      " << (asyncEmitTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - ThreadPool: " << (threadPoolEmitTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << std::endl;
    
    std::cout << "总执行时间对比（从发射开始到所有槽函数完成）:" << std::endl;
    std::cout << "  - Direct:     " << (directTotalTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - Async:      " << (asyncTotalTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << "  - ThreadPool: " << (threadPoolTotalTime.count() / 1000.0) << " ms" << std::endl;
    std::cout << std::endl;
    
    // 计算性能提升
    if (directEmitTime.count() > 0) {
        double asyncEmitSpeedup = static_cast<double>(directEmitTime.count()) / asyncEmitTime.count();
        double threadPoolEmitSpeedup = static_cast<double>(directEmitTime.count()) / threadPoolEmitTime.count();
        std::cout << "信号发射速度提升（相对于Direct）:" << std::endl;
        std::cout << "  - Async:      " << asyncEmitSpeedup << "x" << std::endl;
        std::cout << "  - ThreadPool: " << threadPoolEmitSpeedup << "x" << std::endl;
        std::cout << std::endl;
    }
    
    if (directTotalTime.count() > 0) {
        double asyncTotalSpeedup = static_cast<double>(directTotalTime.count()) / asyncTotalTime.count();
        double threadPoolTotalSpeedup = static_cast<double>(directTotalTime.count()) / threadPoolTotalTime.count();
        std::cout << "总执行速度提升（相对于Direct）:" << std::endl;
        std::cout << "  - Async:      " << asyncTotalSpeedup << "x" << std::endl;
        std::cout << "  - ThreadPool: " << threadPoolTotalSpeedup << "x" << std::endl;
        std::cout << std::endl;
    }
    
    std::cout << "结论:" << std::endl;
    std::cout << "  - Direct: 发射线程会被阻塞，必须等待所有槽函数执行完才能继续" << std::endl;
    std::cout << "  - Async: 发射线程不会被阻塞，可以快速完成发射，槽函数异步执行" << std::endl;
    std::cout << "  - ThreadPool: 发射线程不会被阻塞，槽函数在线程池中并行执行" << std::endl;
    std::cout << std::endl;
    
    // 清理线程池
    poolPtr->shutdown();
    poolPtr->wait();
    
    std::cout << "========================================" << std::endl;
    std::cout << "对比测试完成" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
}

// 运行所有测试
void run_all_tests() {
    std::cout << "========================================" << std::endl;
    std::cout << "步骤21：高级功能测试" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    
    // 线程安全测试
    std::cout << "【线程安全测试】" << std::endl;
    test_thread_safe_connect_disconnect();
    test_thread_safe_emit();
    test_thread_safe_lifecycle();
    std::cout << std::endl;
    
    // 异常处理测试
    std::cout << "【异常处理测试】" << std::endl;
    test_exception_direct();
    test_exception_async();
    test_exception_threadpool();
    std::cout << std::endl;

    // 连接方式和编译期成员函数接口测试
    std::cout << "【连接方式与成员函数模板测试】" << std::endl;
    test_connection_type_detached();
    test_template_method_weak_ptr_connection();
    std::cout << std::endl;
    
    // 边界情况测试
    std::cout << "【边界情况测试】" << std::endl;
    test_edge_case_empty_signal();
    test_edge_case_duplicate_connection();
    test_edge_case_invalid_connection();
    test_edge_case_threadpool_closed();
    std::cout << std::endl;
    
    // 性能测试
    std::cout << "【性能测试】" << std::endl;
    test_performance_single_connection();
    test_performance_multiple_connections();
    test_performance_connect_disconnect();
    std::cout << std::endl;
    
    // 极限压力测试
    //test_extreme_stress();
    std::cout << std::endl;
    
    // 连接方式性能对比测试
    test_connection_type_performance_comparison();
    
    std::cout << "========================================" << std::endl;
    std::cout << "所有测试完成" << std::endl;
    std::cout << "========================================" << std::endl;
}
