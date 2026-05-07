/**
 * @file connection_types.cpp
 * @brief HandySignalSlot 连接方式示例
 * 
 * 本示例演示 HandySignalSlot 的四种连接方式：
 * - Direct（直连）：同步执行，在当前线程立即调用
 * - Async（异步）：通过 std::async 并行执行，emit 返回前等待完成
 * - ThreadPool（线程池）：放入线程池队列执行
 * - Detached（分离线程）：独立线程 fire-and-forget，emit 立即返回
 */

#include <iostream>
#include <thread>
#include <chrono>
#include <memory>
#include "Signal.hpp"

// 示例1：Direct（直连）连接方式
void example1_direct_connection()
{
    std::cout << "\n=== 示例1：Direct（直连）连接方式 ===" << std::endl;
    
    HandySignalSlot::Signal<int> signal;
    
    // 连接槽函数，使用 Direct 连接方式（默认）
    signal.connect([](int x) {
        std::cout << "Direct 连接: 线程ID=" << std::this_thread::get_id() 
                  << ", 值=" << x << std::endl;
    }, HandySignalSlot::ConnectionType::Direct);
    
    std::cout << "发出信号线程ID=" << std::this_thread::get_id() << std::endl;
    signal.emit(42);
    std::cout << "信号发出完成（同步等待）" << std::endl;
}

// 示例2：Async（异步）连接方式
void example2_async_connection()
{
    std::cout << "\n=== 示例2：Async（异步）连接方式 ===" << std::endl;
    
    HandySignalSlot::Signal<int> signal;
    
    // 连接槽函数，使用 Async 连接方式
    signal.connect([](int x) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::cout << "Async 连接: 线程ID=" << std::this_thread::get_id() 
                  << ", 值=" << x << std::endl;
    }, HandySignalSlot::ConnectionType::Async);
    
    std::cout << "发出信号线程ID=" << std::this_thread::get_id() << std::endl;
    signal.emit(42);
    std::cout << "信号发出完成（等待本次 Async 槽函数完成）" << std::endl;
}

// 示例3：ThreadPool（线程池）连接方式
void example3_threadpool_connection()
{
    std::cout << "\n=== 示例3：ThreadPool（线程池）连接方式 ===" << std::endl;
    
    // 创建线程池（4个工作线程）
    auto pool = std::make_shared<HandySignalSlot::ThreadPool>(4);
    
    HandySignalSlot::Signal<int> signal;
    
    // 连接槽函数，使用 ThreadPool 连接方式
    signal.connect([](int x) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::cout << "ThreadPool 连接: 线程ID=" << std::this_thread::get_id() 
                  << ", 值=" << x << std::endl;
    }, HandySignalSlot::ConnectionType::ThreadPool, pool);
    
    std::cout << "发出信号线程ID=" << std::this_thread::get_id() << std::endl;
    signal.emit(42);
    std::cout << "信号发出完成（放入线程池队列）" << std::endl;
    
    // 等待线程池任务完成
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    
    // 关闭线程池
    pool->shutdown();
    pool->wait();
}

// 示例4：Detached（分离线程）连接方式
void example4_detached_connection()
{
    std::cout << "\n=== 示例4：Detached（分离线程）连接方式 ===" << std::endl;

    HandySignalSlot::Signal<int> signal;

    // 连接槽函数，使用 Detached 连接方式
    signal.connect([](int x) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::cout << "Detached 连接: 线程ID=" << std::this_thread::get_id()
                  << ", 值=" << x << std::endl;
    }, HandySignalSlot::ConnectionType::Detached);

    std::cout << "发出信号线程ID=" << std::this_thread::get_id() << std::endl;
    signal.emit(42);
    std::cout << "信号发出完成（Detached 槽函数仍可能在后台执行）" << std::endl;

    // 示例程序等待一小段时间，方便观察 detached 线程输出
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
}

// 示例5：混合连接方式
void example5_mixed_connection_types()
{
    std::cout << "\n=== 示例5：混合连接方式 ===" << std::endl;
    
    auto pool = std::make_shared<HandySignalSlot::ThreadPool>(4);
    HandySignalSlot::Signal<int> signal;
    
    // 直连：快速响应
    signal.connect([](int x) {
        std::cout << "[Direct] 快速响应: " << x << std::endl;
    }, HandySignalSlot::ConnectionType::Direct);
    
    // 异步：独立线程
    signal.connect([](int x) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::cout << "[Async] 独立线程: " << x << std::endl;
    }, HandySignalSlot::ConnectionType::Async);
    
    // 线程池：并发控制
    signal.connect([](int x) {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::cout << "[ThreadPool] 线程池: " << x << std::endl;
    }, HandySignalSlot::ConnectionType::ThreadPool, pool);

    // 分离线程：无需等待结果的后台通知
    signal.connect([](int x) {
        std::this_thread::sleep_for(std::chrono::milliseconds(120));
        std::cout << "[Detached] 分离线程: " << x << std::endl;
    }, HandySignalSlot::ConnectionType::Detached);
    
    std::cout << "发出信号 100:" << std::endl;
    signal.emit(100);
    
    // 等待线程池和 detached 任务完成，方便示例输出完整
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    
    pool->shutdown();
    pool->wait();
}

// 示例6：高频率信号（使用线程池）
void example6_high_frequency_signals()
{
    std::cout << "\n=== 示例6：高频率信号（使用线程池） ===" << std::endl;
    
    auto pool = std::make_shared<HandySignalSlot::ThreadPool>(4);
    HandySignalSlot::Signal<int> signal;
    
    int count = 0;
    
    // 使用线程池连接方式处理高频率信号
    signal.connect([&count](int x) {
        count++;
        std::cout << "处理信号 #" << count << ": " << x << std::endl;
    }, HandySignalSlot::ConnectionType::ThreadPool, pool);
    
    // 发出多个信号
    std::cout << "发出10个信号:" << std::endl;
    for (int i = 1; i <= 10; ++i) {
        signal.emit(i);
    }
    
    // 等待所有任务完成
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    pool->shutdown();
    pool->wait();
}

// 示例7：耗时操作（使用异步或线程池）
void example7_heavy_computation()
{
    std::cout << "\n=== 示例7：耗时操作（使用异步或线程池） ===" << std::endl;
    
    auto pool = std::make_shared<HandySignalSlot::ThreadPool>(4);
    HandySignalSlot::Signal<int> signal;
    
    // 使用线程池处理耗时操作
    signal.connect([](int n) {
        std::cout << "开始计算: " << n << std::endl;
        // 模拟耗时计算
        long long sum = 0;
        for (int i = 0; i < n * 1000000; ++i) {
            sum += i;
        }
        std::cout << "计算完成: " << n << ", 结果=" << sum << std::endl;
    }, HandySignalSlot::ConnectionType::ThreadPool, pool);
    
    std::cout << "发出信号（不阻塞主线程）" << std::endl;
    signal.emit(100);
    std::cout << "主线程继续执行其他任务..." << std::endl;
    
    // 等待计算完成
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    pool->shutdown();
    pool->wait();
}

void run_connection_types_examples()
{
    std::cout << "========================================" << std::endl;
    std::cout << "HandySignalSlot 连接方式示例" << std::endl;
    std::cout << "========================================" << std::endl;
    
    example1_direct_connection();
    example2_async_connection();
    example3_threadpool_connection();
    example4_detached_connection();
    example5_mixed_connection_types();
    example6_high_frequency_signals();
    example7_heavy_computation();
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "所有示例执行完成" << std::endl;
    std::cout << "========================================" << std::endl;
    
}

