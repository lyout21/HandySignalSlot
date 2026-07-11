/**
 * @file lifecycle_example.cpp
 * @brief HandySignalSlot 生命周期管理示例
 * 
 * 本示例演示 HandySignalSlot 的生命周期管理功能，包括：
 * - 信号对象销毁时自动断开所有连接
 * - Trackable 对象销毁时自动断开连接
 * - shared_ptr 对象销毁时自动断开连接
 * - Lambda 捕获 shared_ptr 的生命周期语义
 */

#include <iostream>
#include <memory>
#include "Signal.hpp"

// 示例1：信号对象销毁时自动断开所有连接
void example1_signal_destruction()
{
    std::cout << "\n=== 示例1：信号对象销毁时自动断开所有连接 ===" << std::endl;
    
    HandySignalSlot::Signal<int> signal;
    
    signal.connect([](int x) {
        std::cout << "槽函数被调用: " << x << std::endl;
    });
    
    std::cout << "发出信号前，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit(10);
    
    // 信号对象在作用域结束时销毁，自动断开所有连接
    std::cout << "信号对象即将销毁..." << std::endl;
}

// 示例2：Trackable 对象销毁时自动断开连接
void example2_trackable_destruction()
{
    std::cout << "\n=== 示例2：Trackable 对象销毁时自动断开连接 ===" << std::endl;
    
    // 定义一个继承自 Trackable 的处理器类
    class Handler : public HandySignalSlot::Trackable {
    public:
        Handler(const std::string& name) : name_(name) {}
        
        void handle(int x) {
            std::cout << "[" << name_ << "] 处理: " << x << std::endl;
        }
        
    private:
        std::string name_;
    };
    
    HandySignalSlot::Signal<int> signal;
    
    {
        auto handler = std::make_shared<Handler>("Handler1");
        
        // 连接成员函数，对象继承自 Trackable，会自动跟踪生命周期
        signal.connect(handler, &Handler::handle);
        
        std::cout << "发出信号前，连接数量: " << signal.connectionCount() << std::endl;
        signal.emit(10);  // 正常执行
    }  // handler 销毁，连接自动断开
    
    std::cout << "handler 销毁后，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit(20);  // 不会调用已销毁的 handler
}

// 示例3：shared_ptr 对象销毁时自动断开连接
void example3_shared_ptr_destruction()
{
    std::cout << "\n=== 示例3：shared_ptr 对象销毁时自动断开连接 ===" << std::endl;
    
    // 定义一个服务类
    class Service {
    public:
        Service(const std::string& name) : name_(name) {}
        
        void process(const std::string& msg) {
            std::cout << "[" << name_ << "] 处理消息: " << msg << std::endl;
        }
        
    private:
        std::string name_;
    };
    
    HandySignalSlot::Signal<const std::string&> signal;
    
    {
        auto service = std::make_shared<Service>("Service1");
        
        // 连接成员函数，使用 shared_ptr
        // Signal 内部只保存 weak_ptr，不会延长对象生命周期
        signal.connect(service, &Service::process);
        
        std::cout << "发出信号前，连接数量: " << signal.connectionCount() << std::endl;
        signal.emit("Hello");  // 正常执行
    }  // service 销毁，连接自动断开
    
    std::cout << "service 销毁后，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit("World");  // 不会调用已销毁的 service
}

// 示例4：weak_ptr 连接
void example4_weak_ptr_connection()
{
    std::cout << "\n=== 示例4：weak_ptr 连接 ===" << std::endl;
    
    class Service {
    public:
        void process(int x) {
            std::cout << "Service 处理: " << x << std::endl;
        }
    };
    
    HandySignalSlot::Signal<int> signal;
    
    std::shared_ptr<Service> service = std::make_shared<Service>();
    std::weak_ptr<Service> weakService = service;
    
    // 使用 weak_ptr 连接
    signal.connect(weakService, &Service::process);
    
    std::cout << "发出信号前，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit(10);  // 正常执行
    
    // 销毁 service
    service.reset();
    
    std::cout << "service 销毁后，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit(20);  // 不会调用已销毁的 service
}

// 示例5：Lambda 捕获 shared_ptr（会延长生命周期）
void example5_lambda_capture_shared_ptr()
{
    std::cout << "\n=== 示例5：Lambda 捕获 shared_ptr（会延长生命周期） ===" << std::endl;
    
    class Resource {
    public:
        Resource(const std::string& name) : name_(name) {}
        ~Resource() {
            std::cout << "Resource " << name_ << " 被销毁" << std::endl;
        }
        
        void use(int x) {
            std::cout << "Resource " << name_ << " 使用: " << x << std::endl;
        }
        
    private:
        std::string name_;
    };
    
    HandySignalSlot::Signal<int> signal;
    
    {
        auto resource = std::make_shared<Resource>("Resource1");
        
        // Lambda 捕获 shared_ptr，会延长对象生命周期
        signal.connect([resource](int x) {
            resource->use(x);
        });
        
        std::cout << "发出信号前，连接数量: " << signal.connectionCount() << std::endl;
        signal.emit(10);  // 正常执行
    }  // resource 不会立即销毁，因为被 Lambda 捕获
    
    std::cout << "作用域结束，但 resource 仍存活（被 Lambda 捕获）" << std::endl;
    signal.emit(20);  // 仍会调用，resource 仍然存活
    
    // 断开连接后，resource 才会被销毁
    signal.disconnectAll();
    std::cout << "断开所有连接后，resource 才会被销毁" << std::endl;
}

// 示例6：Lambda 捕获 weak_ptr（不会延长生命周期）
void example6_lambda_capture_weak_ptr()
{
    std::cout << "\n=== 示例6：Lambda 捕获 weak_ptr（不会延长生命周期） ===" << std::endl;
    
    class Resource {
    public:
        Resource(const std::string& name) : name_(name) {}
        ~Resource() {
            std::cout << "Resource " << name_ << " 被销毁" << std::endl;
        }
        
        void use(int x) {
            std::cout << "Resource " << name_ << " 使用: " << x << std::endl;
        }
        
    private:
        std::string name_;
    };
    
    HandySignalSlot::Signal<int> signal;
    
    {
        auto resource = std::make_shared<Resource>("Resource2");
        std::weak_ptr<Resource> weakResource = resource;
        
        // Lambda 捕获 weak_ptr，不会延长对象生命周期
        // 
        // 安全性说明：
        // 1. Lambda 内部使用 weak_ptr::lock() 检查对象是否仍然存活
        // 2. 如果对象已销毁，lock() 返回 nullptr，不会调用已销毁对象的方法
        // 3. 即使对象在 emit 执行过程中被销毁，也是安全的：
        //    - lock() 是原子操作，保证线程安全
        //    - 如果 lock() 成功，返回的 shared_ptr 会临时延长对象生命周期
        //    - 如果 lock() 失败，直接跳过，不会访问已销毁对象
        // 4. 注意：连接会一直存在，直到手动断开或 Signal 销毁
        //    因为 Signal 无法自动检测 Lambda 内部捕获的 weak_ptr 是否失效
        signal.connect([weakResource](int x) {
            if (auto res = weakResource.lock()) {
                // lock() 成功：对象仍然存活，res 会临时延长对象生命周期
                // 即使对象在 emit 执行过程中被其他线程销毁，这里也是安全的
                // 因为 lock() 返回的 shared_ptr 保证了对象在 res 作用域内不会被销毁
                res->use(x);
            } else {
                // lock() 失败：对象已销毁，安全地跳过
                std::cout << "Resource 已销毁，无法使用" << std::endl;
            }
        });
        
        std::cout << "发出信号前，连接数量: " << signal.connectionCount() << std::endl;
        signal.emit(10);  // 正常执行，resource 仍然存活
    }  // resource 立即销毁，因为只被 weak_ptr 引用
    
    std::cout << "作用域结束，resource 立即销毁" << std::endl;
    signal.emit(20);  // Lambda 仍会被调用，但会检测到 resource 已销毁并安全跳过
}

// 示例7：多个对象和连接
void example7_multiple_objects()
{
    std::cout << "\n=== 示例7：多个对象和连接 ===" << std::endl;
    
    class Handler : public HandySignalSlot::Trackable {
    public:
        Handler(int id) : id_(id) {}
        ~Handler() {
            std::cout << "Handler " << id_ << " 被销毁" << std::endl;
        }
        
        void handle(int x) {
            std::cout << "Handler " << id_ << " 处理: " << x << std::endl;
        }
        
    private:
        int id_;
    };
    
    HandySignalSlot::Signal<int> signal;
    
    {
        auto handler1 = std::make_shared<Handler>(1);
        auto handler2 = std::make_shared<Handler>(2);
        auto handler3 = std::make_shared<Handler>(3);
        
        signal.connect(handler1, &Handler::handle);
        signal.connect(handler2, &Handler::handle);
        signal.connect(handler3, &Handler::handle);
        
        std::cout << "发出信号前，连接数量: " << signal.connectionCount() << std::endl;
        signal.emit(10);
        
        // handler1 和 handler2 销毁
    }  // handler1, handler2, handler3 都销毁，连接自动断开
    
    std::cout << "所有 handler 销毁后，连接数量: " << signal.connectionCount() << std::endl;
    signal.emit(20);  // 不会调用任何 handler
}

void run_lifecycle_examples()
{
    std::cout << "========================================" << std::endl;
    std::cout << "HandySignalSlot 生命周期管理示例" << std::endl;
    std::cout << "========================================" << std::endl;
    
    example1_signal_destruction();
    example2_trackable_destruction();
    example3_shared_ptr_destruction();
    example4_weak_ptr_connection();
    example5_lambda_capture_shared_ptr();
    example6_lambda_capture_weak_ptr();
    example7_multiple_objects();
    
    std::cout << "\n========================================" << std::endl;
    std::cout << "所有示例执行完成" << std::endl;
    std::cout << "========================================" << std::endl;
    
}

