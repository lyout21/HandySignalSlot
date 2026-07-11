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
    class Trackable : public std::enable_shared_from_this<Trackable>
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

        /**
         * @brief 获取由 shared_ptr 管理的 Trackable 所有权。
         *
         * 裸指针连接只有在对象本身由 shared_ptr 管理时才允许建立，
         * 这样 Signal 才能在调用槽函数期间持有安全的 shared_ptr。
         */
        std::shared_ptr<Trackable> sharedTrackableOwner();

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
