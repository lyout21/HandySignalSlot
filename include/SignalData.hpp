#pragma once

#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "SignalDataBase.h"
#include "Trackable.h"
#include "ThreadPool.hpp"

namespace HandySignalSlot
{

    namespace detail
    {
        template<class... Ts>
        struct Overloaded : Ts... { using Ts::operator()...; };
        template<class... Ts>
        Overloaded(Ts...) -> Overloaded<Ts...>;
    }

    template<typename... Args>
    class Signal;

    /**
     * @brief Signal 内部数据结构，线程安全地管理槽列表与连接生命周期。
     */
    template<typename... Args>
    class SignalData : public SignalDataBase, public std::enable_shared_from_this<SignalData<Args...>> {
    public:
        class SlotCallable
        {
        public:
            enum class Kind : unsigned char
            {
                Empty = 0,
                FunctionPointer = 1,
                MemberThunk = 2,
                FunctionObject = 3,
                Custom = 4
            };

        private:
            using FunctionPtr = void (*)(Args...);
            using StubPtr = void (*)(void*, Args...);

            struct Thunk
            {
                void *object{nullptr};
                StubPtr stub{nullptr};
            };

            struct CustomCallableBase
            {
                virtual ~CustomCallableBase() = default;
                virtual void invoke(Args... args) const = 0;
                virtual std::unique_ptr<CustomCallableBase> clone() const = 0;
                virtual bool valid() const { return true; }
            };

            class CustomHolder
            {
            public:
                CustomHolder() = default;
                explicit CustomHolder(std::unique_ptr<CustomCallableBase> p) : ptr_(std::move(p)) {}

                CustomHolder(const CustomHolder &other)
                        : ptr_(other.ptr_ ? other.ptr_->clone() : nullptr)
                {}

                CustomHolder(CustomHolder &&) noexcept = default;

                CustomHolder &operator=(const CustomHolder &other)
                {
                    if (this != &other)
                    {
                        ptr_ = other.ptr_ ? other.ptr_->clone() : nullptr;
                    }
                    return *this;
                }

                CustomHolder &operator=(CustomHolder &&) noexcept = default;

                const CustomCallableBase *get() const noexcept { return ptr_.get(); }

                explicit operator bool() const noexcept
                {
                    return ptr_ && ptr_->valid();
                }

            private:
                std::unique_ptr<CustomCallableBase> ptr_;
            };

            template<typename T>
            class MemberCallable final : public CustomCallableBase
            {
            public:
                MemberCallable(T *object, void(T::*method)(Args...))
                        : object_(object), method_(method)
                {}

                void invoke(Args... args) const override
                {
                    if (object_ != nullptr && method_ != nullptr)
                    {
                        std::invoke(method_, object_, std::forward<Args>(args)...);
                    }
                }

                std::unique_ptr<CustomCallableBase> clone() const override
                {
                    return std::make_unique<MemberCallable>(*this);
                }

                bool valid() const override
                {
                    return object_ != nullptr && method_ != nullptr;
                }

            private:
                T *object_;
                void(T::*method_)(Args...);
            };

            template<typename T>
            class ConstMemberCallable final : public CustomCallableBase
            {
            public:
                ConstMemberCallable(T *object, void(T::*method)(Args...) const)
                        : object_(object), method_(method)
                {}

                void invoke(Args... args) const override
                {
                    if (object_ != nullptr && method_ != nullptr)
                    {
                        std::invoke(method_, object_, std::forward<Args>(args)...);
                    }
                }

                std::unique_ptr<CustomCallableBase> clone() const override
                {
                    return std::make_unique<ConstMemberCallable>(*this);
                }

                bool valid() const override
                {
                    return object_ != nullptr && method_ != nullptr;
                }

            private:
                T *object_;
                void(T::*method_)(Args...) const;
            };

            template<typename T>
            class WeakMemberCallable final : public CustomCallableBase
            {
            public:
                WeakMemberCallable(std::weak_ptr<T> object, void(T::*method)(Args...))
                        : object_(std::move(object)), method_(method)
                {}

                void invoke(Args... args) const override
                {
                    auto object = object_.lock();
                    if (object && method_ != nullptr)
                    {
                        std::invoke(method_, object.get(), std::forward<Args>(args)...);
                    }
                }

                std::unique_ptr<CustomCallableBase> clone() const override
                {
                    return std::make_unique<WeakMemberCallable>(*this);
                }

            private:
                std::weak_ptr<T> object_;
                void(T::*method_)(Args...);
            };

            template<typename T>
            class ConstWeakMemberCallable final : public CustomCallableBase
            {
            public:
                ConstWeakMemberCallable(std::weak_ptr<T> object, void(T::*method)(Args...) const)
                        : object_(std::move(object)), method_(method)
                {}

                void invoke(Args... args) const override
                {
                    auto object = object_.lock();
                    if (object && method_ != nullptr)
                    {
                        std::invoke(method_, object.get(), std::forward<Args>(args)...);
                    }
                }

                std::unique_ptr<CustomCallableBase> clone() const override
                {
                    return std::make_unique<ConstWeakMemberCallable>(*this);
                }

            private:
                std::weak_ptr<T> object_;
                void(T::*method_)(Args...) const;
            };

            template<auto Method, typename T>
            class WeakMemberThunkCallable final : public CustomCallableBase
            {
            public:
                explicit WeakMemberThunkCallable(std::weak_ptr<T> object)
                        : object_(std::move(object))
                {}

                void invoke(Args... args) const override
                {
                    auto object = object_.lock();
                    if (object)
                    {
                        std::invoke(Method, object.get(), std::forward<Args>(args)...);
                    }
                }

                std::unique_ptr<CustomCallableBase> clone() const override
                {
                    return std::make_unique<WeakMemberThunkCallable>(*this);
                }

            private:
                std::weak_ptr<T> object_;
            };

            template<auto Method, typename T>
            static void memberStub(void *object, Args... args)
            {
                if (object != nullptr)
                {
                    std::invoke(Method, static_cast<T*>(object), std::forward<Args>(args)...);
                }
            }

            // 备选顺序必须与 Kind 一一对应
            using Storage = std::variant<
                    std::monostate,                  // Kind::Empty
                    FunctionPtr,                     // Kind::FunctionPointer
                    Thunk,                           // Kind::MemberThunk
                    std::function<void(Args...)>,    // Kind::FunctionObject
                    CustomHolder>;                   // Kind::Custom

            Storage storage_;

        public:
            SlotCallable() = default;

            SlotCallable(FunctionPtr function)
            {
                if (function != nullptr)
                {
                    storage_ = function;
                }
            }

            SlotCallable(const std::function<void(Args...)> &function)
            {
                if (function)
                {
                    storage_ = function;
                }
            }

            SlotCallable(std::function<void(Args...)> &&function)
            {
                if (function)
                {
                    storage_ = std::move(function);
                }
            }

            template<typename F, typename = std::enable_if_t<!std::is_same_v<std::decay_t<F>, SlotCallable>
                                                            && !std::is_same_v<std::decay_t<F>, FunctionPtr>>>
            explicit SlotCallable(F &&function)
            {
                std::function<void(Args...)> fn(std::forward<F>(function));
                if (fn)
                {
                    storage_ = std::move(fn);
                }
            }

            SlotCallable(const SlotCallable &) = default;
            SlotCallable(SlotCallable &&) noexcept = default;
            SlotCallable &operator=(const SlotCallable &) = default;
            SlotCallable &operator=(SlotCallable &&) noexcept = default;

            static SlotCallable fromFunctionPointer(FunctionPtr function)
            {
                return SlotCallable(function);
            }

            template<auto Method, typename T>
            static SlotCallable fromMember(T *object)
            {
                SlotCallable slot;
                if (object != nullptr)
                {
                    slot.storage_ = Thunk{static_cast<void *>(object), &memberStub<Method, T>};
                }
                return slot;
            }

            template<auto Method, typename T>
            static SlotCallable fromWeakMember(std::weak_ptr<T> object)
            {
                SlotCallable slot;
                slot.assignCustom(std::make_unique<WeakMemberThunkCallable<Method, T>>(std::move(object)));
                return slot;
            }

            template<typename T>
            static SlotCallable fromMember(T *object, void(T::*method)(Args...))
            {
                SlotCallable slot;
                slot.assignCustom(std::make_unique<MemberCallable<T>>(object, method));
                return slot;
            }

            template<typename T>
            static SlotCallable fromMember(T *object, void(T::*method)(Args...) const)
            {
                SlotCallable slot;
                slot.assignCustom(std::make_unique<ConstMemberCallable<T>>(object, method));
                return slot;
            }

            template<typename T>
            static SlotCallable fromWeakMember(std::weak_ptr<T> object, void(T::*method)(Args...))
            {
                SlotCallable slot;
                slot.assignCustom(std::make_unique<WeakMemberCallable<T>>(std::move(object), method));
                return slot;
            }

            template<typename T>
            static SlotCallable fromWeakMember(std::weak_ptr<T> object, void(T::*method)(Args...) const)
            {
                SlotCallable slot;
                slot.assignCustom(std::make_unique<ConstWeakMemberCallable<T>>(std::move(object), method));
                return slot;
            }

            void operator()(Args... args) const
            {
                std::visit(detail::Overloaded{
                        [](std::monostate) {},
                        [&](FunctionPtr f) { f(std::forward<Args>(args)...); },
                        [&](const Thunk &t) { t.stub(t.object, std::forward<Args>(args)...); },
                        [&](const std::function<void(Args...)> &f) { f(std::forward<Args>(args)...); },
                        [&](const CustomHolder &h) { h.get()->invoke(std::forward<Args>(args)...); },
                }, storage_);
            }

            explicit operator bool() const
            {
                return std::visit(detail::Overloaded{
                        [](std::monostate) { return false; },
                        [](FunctionPtr f) { return f != nullptr; },
                        [](const Thunk &t) { return t.object != nullptr && t.stub != nullptr; },
                        [](const std::function<void(Args...)> &f) { return static_cast<bool>(f); },
                        [](const CustomHolder &h) { return static_cast<bool>(h); },
                }, storage_);
            }

            Kind kind() const noexcept
            {
                return static_cast<Kind>(storage_.index());
            }

        private:
            void assignCustom(std::unique_ptr<CustomCallableBase> callable)
            {
                if (callable && callable->valid())
                {
                    storage_ = CustomHolder{std::move(callable)};
                }
            }
        };

        using Slot = SlotCallable;

        struct SlotInfo
        {
            enum class TrackingKind : unsigned char
            {
                None,
                Token,
                Trackable
            };

            Slot slot;
            ConnectionId connection_id;
            std::weak_ptr<::HandySignalSlot::ThreadPool> thread_pool;
            std::weak_ptr<void> tracking_token;
            std::weak_ptr<TrackableRecord> trackable_record;
            ConnectionType type: 3;
            bool blocked: 1;
            TrackingKind tracking_kind: 2;

            SlotInfo(Slot &&slot_value, ConnectionId connection_id_value, ConnectionType connection_type,
                     const std::shared_ptr<::HandySignalSlot::ThreadPool> &thread_pool_value = nullptr)
                    : slot(std::move(slot_value)), connection_id(connection_id_value), thread_pool(thread_pool_value), type(connection_type), blocked(false), tracking_kind(TrackingKind::None)
            {}

            SlotInfo(Slot &&slot_value, ConnectionId connection_id_value, ConnectionType connection_type,
                     const std::shared_ptr<::HandySignalSlot::ThreadPool> &thread_pool_value, std::weak_ptr<void> &&tracking_token_value)
                    : slot(std::move(slot_value)), connection_id(connection_id_value), thread_pool(thread_pool_value),
                      tracking_token(std::move(tracking_token_value)), type(connection_type), blocked(false), tracking_kind(TrackingKind::Token)
            {}

            SlotInfo(Slot &&slot_value, ConnectionId connection_id_value, ConnectionType connection_type,
                     const std::shared_ptr<::HandySignalSlot::ThreadPool> &thread_pool_value, std::weak_ptr<TrackableRecord> &&trackable_record_value)
                    : slot(std::move(slot_value)), connection_id(connection_id_value), thread_pool(thread_pool_value),
                      trackable_record(std::move(trackable_record_value)), type(connection_type), blocked(false), tracking_kind(TrackingKind::Trackable)
            {}

            bool trackedObjectExpired() const
            {
                switch (tracking_kind)
                {
                    case TrackingKind::Token:
                        return tracking_token.expired();
                    case TrackingKind::Trackable:
                        return trackable_record.expired();
                    case TrackingKind::None:
                        return false;
                }
                return false;
            }

            void unregisterTrackableState(const std::weak_ptr<SignalDataBase> &weak_data)
            {
                if (tracking_kind == TrackingKind::Trackable)
                {
                    if (auto record = trackable_record.lock())
                    {
                        record->unregisterConnection(weak_data, connection_id);
                    }
                }
            }
        };

        using SlotHandle = std::shared_ptr<SlotInfo>;

    private:
        friend class Signal<Args...>;

    public:
        SignalData() = default;

    private:

        SlotInfo* findSlotById(ConnectionId connection_id)
        {
            auto it = std::find_if(slots_.begin(), slots_.end(),
                                  [connection_id](const SlotHandle &info) { return info && info->connection_id == connection_id; });
            return (it != slots_.end()) ? it->get() : nullptr;
        }

        const SlotInfo* findSlotById(ConnectionId connection_id) const
        {
            auto it = std::find_if(slots_.begin(), slots_.end(),
                                  [connection_id](const SlotHandle &info) { return info && info->connection_id == connection_id; });
            return (it != slots_.end()) ? it->get() : nullptr;
        }

        /**
         * @brief 清理已失效的无效连接。调用方必须持有独占锁。
         */
        size_t removeInvalidConnections()
        {
            const size_t old_size = slots_.size();
            auto new_end = std::remove_if(slots_.begin(), slots_.end(),
                                         [](const SlotHandle &info)
                                         {
                                             return !info || info->trackedObjectExpired();
                                         });

            slots_.erase(new_end, slots_.end());
            return old_size - slots_.size();
        }

        ConnectionId getNextIdAndIncrement()
        {
            return next_id_.fetch_add(1, std::memory_order_relaxed);
        }

        bool removeSlotById(ConnectionId connection_id)
        {
            auto it = std::find_if(slots_.begin(), slots_.end(),
                                  [connection_id](const SlotHandle &info) { return info && info->connection_id == connection_id; });
            if (it != slots_.end())
            {
                slots_.erase(it);
                return true;
            }
            return false;
        }

        SlotHandle take(ConnectionId connection_id)
        {
            auto it = std::find_if(slots_.begin(), slots_.end(),
                                  [connection_id](const SlotHandle &info) { return info && info->connection_id == connection_id; });
            if (it != slots_.end())
            {
                SlotHandle result = std::move(*it);
                slots_.erase(it);
                return result;
            }
            return nullptr;
        }

        size_t size() const
        {
            return slots_.size();
        }

        bool empty() const
        {
            return slots_.empty();
        }

        std::vector<SlotHandle> moveSlots()
        {
            std::vector<SlotHandle> result;
            result.swap(slots_);
            return result;
        }

        std::unique_lock<std::shared_mutex> lock()
        {
            return std::unique_lock<std::shared_mutex>(mutex_);
        }

        std::shared_lock<std::shared_mutex> sharedLock() const
        {
            return std::shared_lock<std::shared_mutex>(mutex_);
        }

        bool emplaceNewSlot(SlotInfo&& slot_info)
        {
            if (!slot_info.slot)
            {
                return false;
            }

            auto slot_handle = std::make_shared<SlotInfo>(std::move(slot_info));
            auto lock_guard = lock();
            slots_.emplace_back(std::move(slot_handle));
            return true;
        }

        template<typename F>
        bool emplaceNewSlot(SlotInfo&& slot_info, F&& pre_emplace)
        {
            if (!slot_info.slot)
            {
                return false;
            }

            auto slot_handle = std::make_shared<SlotInfo>(std::move(slot_info));
            auto lock_guard = lock();
            if (!std::forward<F>(pre_emplace)())
            {
                return false;
            }
            slots_.emplace_back(std::move(slot_handle));
            return true;
        }

        /**
         * @brief 断开所有连接：先在锁内移出所有槽，再在锁外注销 Trackable 回调
         */
        void disconnectAllConnections()
        {
            std::vector<SlotHandle> snapshot;
            {
                auto lock_guard = lock();
                snapshot = moveSlots();
            }
            const std::weak_ptr<SignalDataBase> weak_self = weakSelfAsBase();
            for (auto &slot_info : snapshot)
            {
                if (slot_info)
                {
                    slot_info->unregisterTrackableState(weak_self);
                }
            }
        }

        size_t connectionCount()
        {
            cleanupInvalidConnections();
            auto lock_guard = sharedLock();
            return size();
        }

        /**
         * @brief 为 emit 获取有效槽快照：只读过滤无效连接，不修改槽列表。
         */
        std::vector<SlotHandle> getSlotsSnapshot()
        {
            std::vector<SlotHandle> result;
            bool foundInvalidConnection = false;
            {
                auto lock_guard = sharedLock();
                if (empty())
                {
                    return result;
                }
                result.reserve(slots_.size());
                for (const auto &slot_info : slots_)
                {
                    if (!slot_info || slot_info->trackedObjectExpired())
                    {
                        foundInvalidConnection = true;
                        continue;
                    }

                    if (!slot_info->blocked && slot_info->slot)
                    {
                        result.push_back(slot_info);
                    }
                }
            }

            // 正常路径只遍历一次；只有发现失效连接时才进行独占清理。
            if (foundInvalidConnection)
            {
                cleanupInvalidConnections();
            }

            return result;
        }

        std::weak_ptr<SignalDataBase> weakSelfAsBase()
        {
            return std::weak_ptr<SignalDataBase>(this->shared_from_this());
        }

        std::vector<SlotHandle> slots_;
        std::atomic<ConnectionId> next_id_{1};
        mutable std::shared_mutex mutex_;

    public:
        size_t cleanupInvalidConnections()
        {
            auto lock_guard = lock();
            return removeInvalidConnections();
        }

        bool isConnectionValid(ConnectionId connection_id) const override
        {
            auto lock_guard = sharedLock();
            return findSlotById(connection_id) != nullptr;
        }

        void setConnectionBlocked(ConnectionId connection_id, bool blocked) override
        {
            auto lock_guard = lock();
            auto* slot_info = findSlotById(connection_id);
            if (slot_info != nullptr)
            {
                slot_info->blocked = blocked;
            }
        }

        bool isConnectionBlocked(ConnectionId connection_id) const override
        {
            auto lock_guard = sharedLock();
            auto* slot_info = findSlotById(connection_id);
            if (slot_info != nullptr)
            {
                return slot_info->blocked;
            }
            return false;
        }

        /**
         * @brief 断开指定连接
         */
        void disconnectConnection(ConnectionId connection_id) override
        {
            SlotHandle slot_info;
            {
                auto lock_guard = lock();
                slot_info = take(connection_id);
            }
            if (slot_info)
            {
                slot_info->unregisterTrackableState(weakSelfAsBase());
            }
        }

        void removeConnectionSlotOnly(ConnectionId connection_id) override
        {
            auto lock_guard = lock();
            take(connection_id);
        }
    };

} // namespace HandySignalSlot
