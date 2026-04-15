#include "Connection.h"

namespace HandySignalSlot {

Connection::Connection() : signalPtr_(nullptr), id_(0), valid_(false) {}

Connection::Connection(void* signalPtr, std::weak_ptr<SignalDataBase> dataWeakPtr, Internal::ConnectionId id)
    : signalPtr_(signalPtr), dataWeakPtr_(std::move(dataWeakPtr)), id_(id), valid_(signalPtr != nullptr && id != 0)
{}

Connection::Connection(Connection&& other) noexcept
    : signalPtr_(other.signalPtr_), dataWeakPtr_(std::move(other.dataWeakPtr_)),
      id_(other.id_), valid_(other.valid_)
{
    other.signalPtr_ = nullptr;
    other.id_ = 0;
    other.valid_ = false;
}

Connection& Connection::operator=(Connection&& other) noexcept
{
    if (this != &other) {
        if (valid_)
            disconnect();
        signalPtr_ = other.signalPtr_;
        dataWeakPtr_ = std::move(other.dataWeakPtr_);
        id_ = other.id_;
        valid_ = other.valid_;
        other.signalPtr_ = nullptr;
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
    if (!valid_ || signalPtr_ == nullptr)
        return false;
    auto data = dataWeakPtr_.lock();
    if (!data)
        return false;
    return data->isConnectionValid(id_);
}

void Connection::disconnect()
{
    if (!valid_ || signalPtr_ == nullptr)
        return;
    auto data = dataWeakPtr_.lock();
    if (data)
        data->disconnectConnection(id_);
    signalPtr_ = nullptr;
    dataWeakPtr_.reset();
    id_ = 0;
    valid_ = false;
}

void Connection::block()
{
    if (!valid_ || signalPtr_ == nullptr)
        return;
    auto data = dataWeakPtr_.lock();
    if (data)
        data->setConnectionBlocked(id_, true);
}

void Connection::unblock()
{
    if (!valid_ || signalPtr_ == nullptr)
        return;
    auto data = dataWeakPtr_.lock();
    if (data)
        data->setConnectionBlocked(id_, false);
}

bool Connection::blocked() const
{
    if (!valid_ || signalPtr_ == nullptr)
        return false;
    auto data = dataWeakPtr_.lock();
    if (!data)
        return false;
    return data->isConnectionBlocked(id_);
}

void* Connection::getSignalPtr() const
{
    return signalPtr_;
}

Internal::ConnectionId Connection::getId() const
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
