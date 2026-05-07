/**
 * @file basic_usage.cpp
 * @brief HandySignalSlot 基本使用示例
 * 
 * 本示例演示 HandySignalSlot 的基本用法，包括：
 * - 创建信号和连接槽函数
 * - 发出信号
 * - 参数传递
 * - 多种槽函数类型
 * - 连接管理
 */

#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include "Signal.hpp"

// 示例1：基本连接和发出信号
void example1_basic_connect_emit()
{
    std::cout << "\n=== 示例1：基本连接和发出信号 ===" << std::endl;
    
    // 创建一个信号，参数类型为 int
    HandySignalSlot::Signal<int> signal;
    
    // 连接一个 Lambda 表达式作为槽函数
    signal.connect([](int x) {
        std::cout << "收到信号: " << x << std::endl;
    });
    
    // 发出信号
    signal.emit(42);
    // 或者使用 operator()
    signal(100);
}

// 示例2：多个参数
void example2_multiple_parameters()
{
    std::cout << "\n=== 示例2：多个参数 ===" << std::endl;
    
    // 创建一个信号，参数类型为 int 和 std::string
    HandySignalSlot::Signal<int, const std::string&> signal;
    
    // 连接槽函数
    signal.connect([](int id, const std::string& name) {
        std::cout << "ID: " << id << ", Name: " << name << std::endl;
    });
    
    // 发出信号
    signal.emit(1, "Alice");
    signal.emit(2, "Bob");
}

// 示例3：多个槽函数
void example3_multiple_slots()
{
    std::cout << "\n=== 示例3：多个槽函数 ===" << std::endl;
    
    HandySignalSlot::Signal<int> signal;
    
    // 连接多个槽函数
    signal.connect([](int x) {
        std::cout << "槽函数1: " << x << std::endl;
    });
    
    signal.connect([](int x) {
        std::cout << "槽函数2: " << x * 2 << std::endl;
    });
    
    signal.connect([](int x) {
        std::cout << "槽函数3: " << x * 3 << std::endl;
    });
    
    // 发出信号，所有槽函数都会被调用
    std::cout << "发出信号 10:" << std::endl;
    signal.emit(10);
}

// 示例4：函数指针
namespace {
void function_pointer_handler(int x)
{
    std::cout << "函数指针处理: " << x << std::endl;
}

struct BasicMethodReceiver {
    explicit BasicMethodReceiver(std::string name)
        : name_(std::move(name))
    {}

    void handle(int x) {
        std::cout << name_ << " 编译期成员函数处理: " << x << std::endl;
    }

private:
    std::string name_;
};
} // namespace

void example4_function_pointer()
{
    std::cout << "\n=== 示例4：函数指针 ===" << std::endl;

    HandySignalSlot::Signal<int> signal;

    // 连接函数指针
    signal.connect(function_pointer_handler);

    signal.emit(42);
}

// 示例5：函数对象
void example5_function_object()
{
    std::cout << "\n=== 示例5：函数对象 ===" << std::endl;
    
    // 定义一个函数对象
    struct Handler {
        void operator()(int x) {
            std::cout << "函数对象处理: " << x << std::endl;
        }
    };
    
    HandySignalSlot::Signal<int> signal;
    Handler handler;
    
    // 连接函数对象
    signal.connect(handler);
    
    signal.emit(42);
}

// 示例6：编译期成员函数连接
void example6_compile_time_member_function()
{
    std::cout << "\n=== 示例6：编译期成员函数连接 ===" << std::endl;

    HandySignalSlot::Signal<int> signal;

    BasicMethodReceiver rawReceiver("raw pointer");

    // 成员函数作为模板参数传入，原始指针版本走成员函数 thunk 快路径
    signal.connect<&BasicMethodReceiver::handle>(&rawReceiver);

    auto sharedReceiver = std::make_shared<BasicMethodReceiver>("weak_ptr");
    std::weak_ptr<BasicMethodReceiver> weakReceiver = sharedReceiver;

    // weak_ptr 版本不会延长对象生命周期，对象销毁后自动跳过调用
    signal.connect<&BasicMethodReceiver::handle>(weakReceiver);

    std::cout << "对象存活时:" << std::endl;
    signal.emit(10);

    sharedReceiver.reset();
    signal.cleanupInvalidConnections();

    std::cout << "weak_ptr 对象销毁后:" << std::endl;
    signal.emit(20);
}

// 示例7：连接管理
void example7_connection_management()
{
    std::cout << "\n=== 示例7：连接管理 ===" << std::endl;
    
    HandySignalSlot::Signal<int> signal;
    
    // 连接槽函数并保存连接句柄
    auto conn1 = signal.connect([](int x) {
        std::cout << "连接1: " << x << std::endl;
    });
    
    auto conn2 = signal.connect([](int x) {
        std::cout << "连接2: " << x << std::endl;
    });
    
    // 发出信号
    std::cout << "发出信号前，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit(10);
    
    // 断开一个连接
    conn1.disconnect();
    std::cout << "断开连接1后，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit(20);
    
    // 断开所有连接
    signal.disconnectAll();
    std::cout << "断开所有连接后，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit(30);  // 不会调用任何槽函数
}

// 示例8：ScopedConnection（RAII 自动断开）
void example8_scoped_connection()
{
    std::cout << "\n=== 示例8：ScopedConnection（RAII 自动断开） ===" << std::endl;
    
    HandySignalSlot::Signal<int> signal;
    
    {
        // 使用 ScopedConnection，离开作用域时自动断开
        HandySignalSlot::ScopedConnection scopedConn = signal.connect([](int x) {
            std::cout << "ScopedConnection: " << x << std::endl;
        });
        
        std::cout << "作用域内，连接数量: " << signal.connectionCount() << std::endl;
        signal.emit(10);
    }  // scopedConn 析构，连接自动断开
    
    std::cout << "作用域外，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit(20);  // 不会调用槽函数
}

// 示例9：block/unblock（屏蔽连接）
void example9_block_unblock()
{
    std::cout << "\n=== 示例9：block/unblock（屏蔽连接） ===" << std::endl;
    
    HandySignalSlot::Signal<int> signal;
    
    auto conn1 = signal.connect([](int x) {
        std::cout << "连接1: " << x << std::endl;
    });
    
    auto conn2 = signal.connect([](int x) {
        std::cout << "连接2: " << x << std::endl;
    });
    
    // 发出信号
    std::cout << "屏蔽前:" << std::endl;
    signal.emit(10);
    
    // 屏蔽连接1
    conn1.block();
    std::cout << "屏蔽连接1后:" << std::endl;
    signal.emit(20);
    
    // 取消屏蔽连接1
    conn1.unblock();
    std::cout << "取消屏蔽连接1后:" << std::endl;
    signal.emit(30);
}

// 示例10：无参数信号
void example10_no_parameters()
{
    std::cout << "\n=== 示例10：无参数信号 ===" << std::endl;
    
    // 创建无参数信号
    HandySignalSlot::Signal<> signal;
    
    signal.connect([]() {
        std::cout << "无参数槽函数被调用" << std::endl;
    });
    
    signal.emit();
}

void run_basic_usage_examples()
{
    std::cout << "========================================" << std::endl;
    std::cout << "HandySignalSlot 基本使用示例" << std::endl;
    std::cout << "========================================" << std::endl;
    
    example1_basic_connect_emit();
    example2_multiple_parameters();
    example3_multiple_slots();
    example4_function_pointer();
    example5_function_object();
    example6_compile_time_member_function();
    example7_connection_management();
    example8_scoped_connection();
    example9_block_unblock();
    example10_no_parameters();
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "所有示例执行完成" << std::endl;
    std::cout << "========================================" << std::endl;
    
}

