#pragma once

#include "SignalDataBase.h"

namespace HandySignalSlot {

template<typename... Args>
class Signal;

/**
 * @brief 连接句柄类
 *
 * 用于管理信号与槽之间的连接。
 */
class Connection {
private:
    void* signal_ptr_;
    std::weak_ptr<SignalDataBase> data_weak_ptr_;
    ConnectionId id_;
    bool valid_;

public:
    Connection();
    Connection(void* signal_ptr, std::weak_ptr<SignalDataBase> data_weak_ptr, ConnectionId id);
    Connection(const Connection&) = delete;
    Connection(Connection&& other) noexcept;

    Connection& operator=(Connection&& other) noexcept;
    Connection& operator=(const Connection&) = delete;

    bool isValid() const;

    bool connected() const;

    void disconnect();

    void block();

    void unblock();

    bool blocked() const;

    void* getSignalPtr() const;
    ConnectionId getId() const;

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
