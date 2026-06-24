#pragma once

#include "SignalDataBase.h"
#include <atomic>
#include <memory>
#include <shared_mutex>
#include <vector>

namespace HandySignalSlot
{

    class TrackableRecord
    {
    public:
        TrackableRecord();
        ~TrackableRecord();

        bool registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id);
        void unregisterConnection(const std::weak_ptr<SignalDataBase> &data, ConnectionId id);

        bool isInvalidated() const noexcept
        {
            return invalidated_.load(std::memory_order_acquire);
        }

    private:
        friend class Trackable;

        void invalidateAndDetachAll();

        std::vector<std::pair<std::weak_ptr<SignalDataBase>, ConnectionId>> connections_;
        mutable std::shared_mutex mutex_;
        std::atomic<bool> invalidated_{false};
    };

    template<typename... Args>
    class Signal;

/**
 * @brief 可跟踪对象基类
 */
    class Trackable
    {
    public:
        Trackable();
        virtual ~Trackable();

        Trackable(const Trackable &) = delete;
        Trackable &operator=(const Trackable &) = delete;
        Trackable(Trackable &&) = delete;
        Trackable &operator=(Trackable &&) = delete;

    private:
        std::shared_ptr<TrackableRecord> record_;

        template<typename... Args>
        friend
        class Signal;

        std::weak_ptr<TrackableRecord> trackableRecord() const noexcept;

        /** @brief 注册连接 */
        bool registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id) const;
        /** @brief 注销连接 */
        void unregisterConnection(const std::weak_ptr<SignalDataBase> &data, ConnectionId id) const;
    };

} // namespace HandySignalSlot
