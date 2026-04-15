#pragma once

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <shared_mutex>
#include <utility>
#include <vector>

#include "SignalDataBase.h"
#include "Trackable.h"
#include "ThreadPool.h"

namespace HandySignalSlot
{

    template<typename... Args>
    class Signal;

    /**
     * @brief 连接方式枚举
     *
     * - Direct: 直连，同步执行，在当前线程立即调用
     * - Async: 异步，使用独立线程异步执行
     * - ThreadPool: 线程池，放入线程池队列执行
     */
    enum class ConnectionType : uint8_t
    {
        Direct = 0,
        Async = 1,
        ThreadPool = 2
    };

    /**
     * @brief Signal 内部数据结构，线程安全地管理槽列表与连接生命周期。
     *
     * 继承 SignalDataBase，供 Connection 通过虚接口直接调用。
     * 所有涉及 Trackable 回调的操作均在释放自身锁后进行，避免与 Trackable 锁形成 ABBA 死锁。
     */
    template<typename... Args>
    class SignalData : public SignalDataBase, public std::enable_shared_from_this<SignalData<Args...>> {
    public:
        using Slot = std::function<void(Args...)>;

        struct SlotInfo
        {
            Slot slot;
            Internal::ConnectionId connectionId;
            std::weak_ptr<::HandySignalSlot::ThreadPool> threadPool;
            std::weak_ptr<void> trackingToken;
            const Trackable *trackableObject = nullptr;
            ConnectionType type: 3;
            bool blocked: 1;
            bool hasTrackingToken: 1;

            SlotInfo(Slot &&s, Internal::ConnectionId cid, ConnectionType t,
                     const std::shared_ptr<::HandySignalSlot::ThreadPool> &pool = nullptr)
                    : slot(std::move(s)), connectionId(cid), threadPool(pool), type(t), blocked(false), hasTrackingToken(false)
            {}

            SlotInfo(Slot &&s, Internal::ConnectionId cid, ConnectionType t, const std::shared_ptr<::HandySignalSlot::ThreadPool> &pool,
                     std::weak_ptr<void> &&token)
                    : slot(std::move(s)), connectionId(cid), threadPool(pool), trackingToken(std::move(token)), type(t), blocked(
                    false), hasTrackingToken(true)
            {}
        };

    private:
        friend class Signal<Args...>;

    public:
        SignalData() = default;

    private:

        SlotInfo* findSlotById(Internal::ConnectionId cid)
        {
            auto it = std::find_if(slots_.begin(), slots_.end(),
                                  [cid](const SlotInfo &info) { return info.connectionId == cid; });
            return (it != slots_.end()) ? &(*it) : nullptr;
        }

        const SlotInfo* findSlotById(Internal::ConnectionId cid) const
        {
            auto it = std::find_if(slots_.begin(), slots_.end(),
                                  [cid](const SlotInfo &info) { return info.connectionId == cid; });
            return (it != slots_.end()) ? &(*it) : nullptr;
        }

        /**
         * @brief 清理 trackingToken 已过期的无效连接。
         * @note 调用者必须持有 mutex_。返回需要在锁外执行注销的 (Trackable*, ConnectionId) 列表。
         */
        std::vector<std::pair<const Trackable *, Internal::ConnectionId>> removeInvalidConnections()
        {
            std::vector<std::pair<const Trackable *, Internal::ConnectionId>> toUnregister;

            auto newEnd = std::remove_if(slots_.begin(), slots_.end(),
                                         [&toUnregister](SlotInfo &info)
                                         {
                                             if (info.hasTrackingToken && info.trackingToken.lock() == nullptr)
                                             {
                                                 if (info.trackableObject != nullptr)
                                                 {
                                                     toUnregister.emplace_back(info.trackableObject,
                                                                               info.connectionId);
                                                 }
                                                 return true;
                                             }
                                             return false;
                                         });

            slots_.erase(newEnd, slots_.end());
            return toUnregister;
        }

        Internal::ConnectionId getNextIdAndIncrement()
        {
            return nextId_.fetch_add(1, std::memory_order_relaxed);
        }

        bool removeSlotById(Internal::ConnectionId cid)
        {
            auto it = std::find_if(slots_.begin(), slots_.end(),
                                  [cid](const SlotInfo &info) { return info.connectionId == cid; });
            if (it != slots_.end())
            {
                slots_.erase(it);
                return true;
            }
            return false;
        }

        std::optional<SlotInfo> take(Internal::ConnectionId cid)
        {
            auto it = std::find_if(slots_.begin(), slots_.end(),
                                  [cid](const SlotInfo &info) { return info.connectionId == cid; });
            if (it != slots_.end())
            {
                SlotInfo result = std::move(*it);
                slots_.erase(it);
                return result;
            }
            return std::nullopt;
        }

        size_t size() const
        {
            return slots_.size();
        }

        bool empty() const
        {
            return slots_.empty();
        }

        std::vector<SlotInfo> moveSlots()
        {
            return std::move(slots_);
        }

        std::unique_lock<std::shared_mutex> lock()
        {
            return std::unique_lock<std::shared_mutex>(mutex_);
        }

        std::shared_lock<std::shared_mutex> sharedLock() const
        {
            return std::shared_lock<std::shared_mutex>(mutex_);
        }

        Internal::ConnectionId emplaceNewSlot(SlotInfo&& slotInfo)
        {
            const Internal::ConnectionId id = slotInfo.connectionId;
            auto l = lock();
            slots_.emplace_back(std::move(slotInfo));
            return id;
        }

        template<typename F>
        Internal::ConnectionId emplaceNewSlot(SlotInfo&& slotInfo, F&& preEmplace)
        {
            const Internal::ConnectionId id = slotInfo.connectionId;
            auto l = lock();
            std::forward<F>(preEmplace)();
            slots_.emplace_back(std::move(slotInfo));
            return id;
        }

        /**
         * @brief 断开所有连接：先在锁内移出所有槽，再在锁外注销 Trackable 回调
         */
        void disconnectAllConnections()
        {
            std::vector<SlotInfo> snapshot;
            {
                auto l = lock();
                snapshot = moveSlots();
            }
            const std::weak_ptr<SignalDataBase> weakSelf = weakSelfAsBase();
            for (auto &slotInfo : snapshot)
            {
                if (slotInfo.trackableObject != nullptr)
                    slotInfo.trackableObject->unregisterConnection(weakSelf, slotInfo.connectionId);
            }
        }

        size_t connectionCount() const
        {
            auto l = sharedLock();
            return size();
        }

        /**
         * @brief 为 emit 获取槽快照：加锁清理无效连接后拷贝未屏蔽槽，
         *        然后在锁外执行 Trackable 注销回调，避免死锁。
         */
        std::vector<SlotInfo> getSlotsSnapshotForEmit()
        {
            std::vector<std::pair<const Trackable *, Internal::ConnectionId>> toUnregister;
            std::vector<SlotInfo> result;
            {
                auto l = lock();
                if (empty())
                {
                    return result;
                }
                toUnregister = removeInvalidConnections();
                if (empty())
                {
                    return result;
                }
                result.reserve(slots_.size());
                for (const auto &slotInfo : slots_)
                {
                    if (!slotInfo.blocked && slotInfo.slot)
                    {
                        result.push_back(slotInfo);
                    }
                }
            }
            if (!toUnregister.empty())
            {
                const std::weak_ptr<SignalDataBase> weakSelf = weakSelfAsBase();
                for (auto &[trackable, id] : toUnregister)
                {
                    if (trackable != nullptr)
                        trackable->unregisterConnection(weakSelf, id);
                }
            }
            return result;
        }

        std::weak_ptr<SignalDataBase> weakSelfAsBase()
        {
            return std::weak_ptr<SignalDataBase>(this->shared_from_this());
        }

        std::vector<SlotInfo> slots_;
        std::atomic<Internal::ConnectionId> nextId_{1};
        mutable std::shared_mutex mutex_;

    public:
        bool isConnectionValid(Internal::ConnectionId cid) const override
        {
            auto l = sharedLock();
            return findSlotById(cid) != nullptr;
        }

        void setConnectionBlocked(Internal::ConnectionId cid, bool blocked) override
        {
            auto l = lock();
            auto* slotInfo = findSlotById(cid);
            if (slotInfo != nullptr)
            {
                slotInfo->blocked = blocked;
            }
        }

        bool isConnectionBlocked(Internal::ConnectionId cid) const override
        {
            auto l = sharedLock();
            auto* slotInfo = findSlotById(cid);
            if (slotInfo != nullptr)
            {
                return slotInfo->blocked;
            }
            return false;
        }

        /**
         * @brief 断开指定连接：先在锁内移除槽，再在锁外注销 Trackable，避免 ABBA 死锁。
         */
        void disconnectConnection(Internal::ConnectionId cid) override
        {
            std::optional<SlotInfo> slotInfoOpt;
            {
                auto l = lock();
                slotInfoOpt = take(cid);
            }
            if (slotInfoOpt.has_value())
            {
                const Trackable *trackable = slotInfoOpt->trackableObject;
                if (trackable != nullptr)
                    trackable->unregisterConnection(weakSelfAsBase(), cid);
            }
        }

        void removeConnectionSlotOnly(Internal::ConnectionId cid) override
        {
            auto l = lock();
            take(cid);
        }
    };

} // namespace HandySignalSlot
