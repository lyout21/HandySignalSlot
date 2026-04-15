#pragma once

#include "ConnectionFwd.h"
#include "SignalDataBase.h"
#include <memory>
#include <utility>

namespace HandySignalSlot {

// 前向声明，仅用于 friend
template<typename... Args>
class Signal;

/**
 * @brief 连接句柄类
 *
 * 用于管理信号与槽之间的连接。
 * 通过 SignalDataBase 虚接口直接操作，无需 std::function 回调。
 * 支持移动语义，但不支持拷贝（避免重复断开）。
 */
class Connection {
private:
    void* signalPtr_;
    std::weak_ptr<SignalDataBase> dataWeakPtr_;
    Internal::ConnectionId id_;
    bool valid_;

public:
    /** @brief 默认构造函数（无效连接） */
    Connection();

    /**
     * @brief 构造函数（用于线程安全地跟踪 Signal 生命周期）
     */
    Connection(void* signalPtr, std::weak_ptr<SignalDataBase> dataWeakPtr, Internal::ConnectionId id);

    Connection(Connection&& other) noexcept;
    Connection& operator=(Connection&& other) noexcept;

    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;

    bool isValid() const;

    bool connected() const;

    void disconnect();

    void block();

    void unblock();

    bool blocked() const;

    void* getSignalPtr() const;
    Internal::ConnectionId getId() const;

    template<typename... Args>
    friend class Signal;
};

/**
 * @brief 作用域连接类（RAII 包装器）
 */
class ScopedConnection {
private:
    Connection conn_;

public:
    ScopedConnection(Connection&& conn) noexcept;

    ~ScopedConnection();

    ScopedConnection(ScopedConnection&& other) noexcept;
    ScopedConnection& operator=(ScopedConnection&& other) noexcept;

    ScopedConnection& operator=(Connection&& conn) noexcept;

    ScopedConnection(const ScopedConnection&) = delete;
    ScopedConnection& operator=(const ScopedConnection&) = delete;

    void disconnect();
    bool isValid() const;
    bool connected() const;
    const Connection& get() const;
    Connection release() noexcept;
    void block();
    void unblock();
    bool blocked() const;
};

} // namespace HandySignalSlot
