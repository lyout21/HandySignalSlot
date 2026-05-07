#pragma once

#include "SignalDataBase.h"
#include <memory>
#include <shared_mutex>
#include <vector>

namespace HandySignalSlot {

struct TrackableRecord {
    std::vector<std::pair<std::weak_ptr<SignalDataBase>, ConnectionId>> connections_;
    mutable std::shared_mutex mutex_;

    TrackableRecord();
    ~TrackableRecord();

    void registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id);
    void unregisterConnection(const std::weak_ptr<SignalDataBase>& data, ConnectionId id);
};

template<typename... Args>
class Signal;

/**
 * @brief 可跟踪对象基类
 */
class Trackable {
public:
    Trackable();

    virtual ~Trackable() = default;

    Trackable(const Trackable&) = delete;
    Trackable& operator=(const Trackable&) = delete;
    Trackable(Trackable&&) = delete;
    Trackable& operator=(Trackable&&) = delete;

private:
    std::shared_ptr<TrackableRecord> record_;

    template<typename... Args>
    friend class Signal;

    std::weak_ptr<TrackableRecord> trackableRecord() const noexcept;

    /** @brief 注册连接 */
    void registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id) const;

    /** @brief 注销连接 */
    void unregisterConnection(const std::weak_ptr<SignalDataBase>& data, ConnectionId id) const;
};

} // namespace HandySignalSlot
