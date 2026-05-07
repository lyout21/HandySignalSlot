#include "Connection.h"

namespace HandySignalSlot {

Connection::Connection() : signal_ptr_(nullptr), id_(0), valid_(false) {}

Connection::Connection(void* signal_ptr, std::weak_ptr<SignalDataBase> data_weak_ptr, ConnectionId id)
    : signal_ptr_(signal_ptr), data_weak_ptr_(std::move(data_weak_ptr)), id_(id), valid_(signal_ptr != nullptr && id != 0)
{}

Connection::Connection(Connection&& other) noexcept
    : signal_ptr_(other.signal_ptr_), data_weak_ptr_(std::move(other.data_weak_ptr_)),
      id_(other.id_), valid_(other.valid_)
{
    other.signal_ptr_ = nullptr;
    other.id_ = 0;
    other.valid_ = false;
}

Connection& Connection::operator=(Connection&& other) noexcept
{
    if (this != &other) {
        if (valid_)
            disconnect();
        signal_ptr_ = other.signal_ptr_;
        data_weak_ptr_ = std::move(other.data_weak_ptr_);
        id_ = other.id_;
        valid_ = other.valid_;
        other.signal_ptr_ = nullptr;
        other.id_ = 0;
        other.valid_ = false;
    }
    return *this;
}

bool Connection::isValid() const
{
    return valid_;
}

bool Connection::connected() const
{
    if (!valid_ || signal_ptr_ == nullptr)
        return false;
    auto data = data_weak_ptr_.lock();
    if (!data)
        return false;
    return data->isConnectionValid(id_);
}

void Connection::disconnect()
{
    if (!valid_ || signal_ptr_ == nullptr)
        return;
    auto data = data_weak_ptr_.lock();
    if (data)
        data->disconnectConnection(id_);
    signal_ptr_ = nullptr;
    data_weak_ptr_.reset();
    id_ = 0;
    valid_ = false;
}

void Connection::block()
{
    if (!valid_ || signal_ptr_ == nullptr)
        return;
    auto data = data_weak_ptr_.lock();
    if (data)
        data->setConnectionBlocked(id_, true);
}

void Connection::unblock()
{
    if (!valid_ || signal_ptr_ == nullptr)
        return;
    auto data = data_weak_ptr_.lock();
    if (data)
        data->setConnectionBlocked(id_, false);
}

bool Connection::blocked() const
{
    if (!valid_ || signal_ptr_ == nullptr)
        return false;
    auto data = data_weak_ptr_.lock();
    if (!data)
        return false;
    return data->isConnectionBlocked(id_);
}

void* Connection::getSignalPtr() const
{
    return signal_ptr_;
}

ConnectionId Connection::getId() const
{
    return id_;
}

ScopedConnection::ScopedConnection(Connection&& conn) noexcept : conn_(std::move(conn)) {}

ScopedConnection::~ScopedConnection()
{
    if (conn_.isValid())
        conn_.disconnect();
}

ScopedConnection::ScopedConnection(ScopedConnection&& other) noexcept : conn_(std::move(other.conn_)) {}

ScopedConnection& ScopedConnection::operator=(ScopedConnection&& other) noexcept
{
    if (this != &other) {
        if (conn_.isValid())
            conn_.disconnect();
        conn_ = std::move(other.conn_);
    }
    return *this;
}

ScopedConnection& ScopedConnection::operator=(Connection&& conn) noexcept
{
    if (conn_.isValid())
        conn_.disconnect();
    conn_ = std::move(conn);
    return *this;
}

void ScopedConnection::disconnect()
{
    conn_.disconnect();
}

bool ScopedConnection::isValid() const
{
    return conn_.isValid();
}

bool ScopedConnection::connected() const
{
    return conn_.connected();
}

const Connection& ScopedConnection::get() const
{
    return conn_;
}

Connection ScopedConnection::release() noexcept
{
    return std::move(conn_);
}

void ScopedConnection::block()
{
    conn_.block();
}

void ScopedConnection::unblock()
{
    conn_.unblock();
}

bool ScopedConnection::blocked() const
{
    return conn_.blocked();
}

} // namespace HandySignalSlot
