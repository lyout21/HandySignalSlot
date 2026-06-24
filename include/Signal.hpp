#pragma once

#include <functional>
#include <future>
#include <memory>
#include <optional>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include "Connection.h"
#include "Trackable.h"
#include "ThreadPool.hpp"
#include "SignalData.hpp"

namespace HandySignalSlot
{

    template<typename... Args>
    class Signal
    {
    private:
        using Slot = typename SignalData<Args...>::Slot;
        using SlotInfo = typename SignalData<Args...>::SlotInfo;
        using SlotHandle = typename SignalData<Args...>::SlotHandle;
        using FunctionPtr = void (*)(Args...);

        std::shared_ptr<SignalData<Args...>> data_;

        template<typename T>
        std::weak_ptr<TrackableRecord> getTrackableRecord(T *obj) const
        {
            if constexpr (std::is_base_of_v<Trackable, T>)
            {
                if (obj != nullptr)
                {
                    return obj->trackableRecord();
                }
            }
            return std::weak_ptr<TrackableRecord>();
        }

        template<typename T>
        bool registerConnection(T *obj, std::weak_ptr<SignalDataBase> weak_data, ConnectionId connection_id)
        {
            if constexpr (std::is_base_of_v<Trackable, T>)
            {
                if (obj != nullptr)
                    return obj->registerConnection(std::move(weak_data), connection_id);
            }
            return false;
        }

        /**
         * @brief 连接实现：接收已构造好的 Slot（无生命周期跟踪）
         */
        Connection connectImpl(Slot &&slot,
                               ConnectionType type,
                               const std::shared_ptr<ThreadPool> &pool)
        {
            if (!slot)
            {
                return Connection();
            }

            if (type == ConnectionType::ThreadPool && !pool)
            {
                return Connection();
            }

            ConnectionId id = data_->getNextIdAndIncrement();
            if (!data_->emplaceNewSlot(SlotInfo(std::move(slot), id, type, pool)))
            {
                return Connection();
            }
            return Connection(this, std::weak_ptr<SignalDataBase>(data_), id);
        }

        std::pair<Connection, ConnectionId> connectImpl(Slot &&slot,
                                                        ConnectionType type,
                                                        const std::shared_ptr<ThreadPool> &pool,
                                                        std::weak_ptr<void> &&token)
        {
            if (!slot)
            {
                return std::make_pair(Connection(), 0);
            }

            if (type == ConnectionType::ThreadPool && !pool)
            {
                return std::make_pair(Connection(), 0);
            }

            ConnectionId id = data_->getNextIdAndIncrement();
            SlotInfo slot_info(std::move(slot), id, type, pool, std::move(token));
            if (!data_->emplaceNewSlot(std::move(slot_info)))
            {
                return std::make_pair(Connection(), 0);
            }

            return std::make_pair(Connection(this, std::weak_ptr<SignalDataBase>(data_), id), id);
        }

        template<typename T>
        std::pair<Connection, ConnectionId> connectImpl(Slot &&slot,
                                                        ConnectionType type,
                                                        const std::shared_ptr<ThreadPool> &pool,
                                                        std::weak_ptr<TrackableRecord> &&trackable_record,
                                                        T *trackable_obj)
        {
            if (!slot)
            {
                return std::make_pair(Connection(), 0);
            }

            if (type == ConnectionType::ThreadPool && !pool)
            {
                return std::make_pair(Connection(), 0);
            }

            ConnectionId id = data_->getNextIdAndIncrement();
            SlotInfo slot_info(std::move(slot), id, type, pool, std::move(trackable_record));
            bool inserted = false;

            if (trackable_obj != nullptr)
            {
                inserted = data_->emplaceNewSlot(std::move(slot_info), [&]
                {
                    return registerConnection(trackable_obj, std::weak_ptr<SignalDataBase>(data_), id);
                });
            }
            else
            {
                inserted = data_->emplaceNewSlot(std::move(slot_info));
            }

            if (!inserted)
            {
                return std::make_pair(Connection(), 0);
            }

            return std::make_pair(Connection(this, std::weak_ptr<SignalDataBase>(data_), id), id);
        }

    public:
        Signal()
                : data_(std::make_shared<SignalData<Args...>>())
        {}

        ~Signal()
        {
            disconnectAll();
            data_.reset();
        }

        Signal(const Signal &) = delete;

        Signal &operator=(const Signal &) = delete;

        Signal(Signal &&) = delete;

        Signal &operator=(Signal &&) = delete;

        /**
         * @brief 连接函数指针
         */
        Connection connect(FunctionPtr func,
                           ConnectionType type = ConnectionType::Direct,
                           const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            return connectImpl(Slot::fromFunctionPointer(func), type, pool);
        }

        /**
         * @brief 连接 lambda、仿函数、std::function 等可调用对象（通过 SFINAE 排除成员函数指针）
         */
        template<typename F, typename = std::enable_if_t<
                !std::is_member_pointer_v<std::decay_t<F>> &&
                std::is_invocable_v<std::decay_t<F> &, Args...>>>
        Connection connect(F &&func,
                           ConnectionType type = ConnectionType::Direct,
                           const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            return connectImpl(Slot(std::forward<F>(func)), type, pool);
        }

        /**
         * @brief 连接编译期成员函数（thunk 快路径版本）
         */
        template<auto Method, typename T>
        Connection connect(T *obj,
                           ConnectionType type = ConnectionType::Direct,
                           const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            static_assert(std::is_invocable_v<decltype(Method), T *, Args...> ||
                          std::is_invocable_v<decltype(Method), const T *, Args...>,
                          "Method must be invocable with T* and signal arguments");

            Slot slot_func = Slot::template fromMember<Method, T>(obj);

            if constexpr (std::is_base_of_v<Trackable, T>)
            {
                std::weak_ptr<TrackableRecord> trackable_record = getTrackableRecord(obj);
                return connectImpl(std::move(slot_func), type, pool, std::move(trackable_record), obj).first;
            }
            else
            {
                return connectImpl(std::move(slot_func), type, pool);
            }
        }

        /**
         * @brief 连接编译期成员函数（shared_ptr 生命周期跟踪版本）
         */
        template<auto Method, typename T>
        Connection connect(std::shared_ptr<T> obj,
                           ConnectionType type = ConnectionType::Direct,
                           const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            static_assert(std::is_invocable_v<decltype(Method), T *, Args...> ||
                          std::is_invocable_v<decltype(Method), const T *, Args...>,
                          "Method must be invocable with T* and signal arguments");

            std::weak_ptr<T> weak_obj = obj;
            Slot slot_func = Slot::template fromWeakMember<Method, T>(weak_obj);

            std::weak_ptr<void> token(weak_obj);
            return connectImpl(std::move(slot_func), type, pool, std::move(token)).first;
        }

        /**
         * @brief 连接编译期成员函数（weak_ptr 生命周期跟踪版本）
         */
        template<auto Method, typename T>
        Connection connect(std::weak_ptr<T> obj,
                           ConnectionType type = ConnectionType::Direct,
                           const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            static_assert(std::is_invocable_v<decltype(Method), T *, Args...> ||
                          std::is_invocable_v<decltype(Method), const T *, Args...>,
                          "Method must be invocable with T* and signal arguments");

            Slot slot_func = Slot::template fromWeakMember<Method, T>(obj);

            std::weak_ptr<void> token(obj);
            return connectImpl(std::move(slot_func), type, pool, std::move(token)).first;
        }

        /**
         * @brief 连接成员函数（原始指针版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...), T *, Args...>, Connection>
        connect(T *obj, void(T::*method)(Args...),
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            Slot slot_func = Slot::template fromMember<T>(obj, method);

            if constexpr (std::is_base_of_v<Trackable, T>)
            {
                std::weak_ptr<TrackableRecord> trackable_record = getTrackableRecord(obj);
                return connectImpl(std::move(slot_func), type, pool, std::move(trackable_record), obj).first;
            }
            else
            {
                return connectImpl(std::move(slot_func), type, pool);
            }
        }

        /**
         * @brief 连接成员函数（const 成员函数，原始指针版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...) const, const T *, Args...>, Connection>
        connect(T *obj, void(T::*method)(Args...) const,
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            Slot slot_func = Slot::template fromMember<T>(obj, method);

            if constexpr (std::is_base_of_v<Trackable, T>)
            {
                std::weak_ptr<TrackableRecord> trackable_record = getTrackableRecord(obj);
                return connectImpl(std::move(slot_func), type, pool, std::move(trackable_record), obj).first;
            }
            else
            {
                return connectImpl(std::move(slot_func), type, pool);
            }
        }

        /**
         * @brief 连接成员函数（shared_ptr 版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...), T *, Args...>, Connection>
        connect(std::shared_ptr<T> obj, void(T::*method)(Args...),
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            std::weak_ptr<T> weak_obj = obj;
            Slot slot_func = Slot::template fromWeakMember<T>(weak_obj, method);

            std::weak_ptr<void> token(weak_obj);
            return connectImpl(std::move(slot_func), type, pool, std::move(token)).first;
        }

        /**
         * @brief 连接成员函数（const 成员函数，shared_ptr 版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...) const, const T *, Args...>, Connection>
        connect(std::shared_ptr<T> obj, void(T::*method)(Args...) const,
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            std::weak_ptr<T> weak_obj = obj;
            Slot slot_func = Slot::template fromWeakMember<T>(weak_obj, method);

            std::weak_ptr<void> token(weak_obj);
            return connectImpl(std::move(slot_func), type, pool, std::move(token)).first;
        }

        /**
         * @brief 连接成员函数（weak_ptr 版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...), T *, Args...>, Connection>
        connect(std::weak_ptr<T> obj, void(T::*method)(Args...),
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            Slot slot_func = Slot::template fromWeakMember<T>(obj, method);

            std::weak_ptr<void> token(obj);
            return connectImpl(std::move(slot_func), type, pool, std::move(token)).first;
        }

        /**
         * @brief 连接成员函数（const 成员函数，weak_ptr 版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...) const, const T *, Args...>, Connection>
        connect(std::weak_ptr<T> obj, void(T::*method)(Args...) const,
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPool> &pool = nullptr)
        {
            Slot slot_func = Slot::template fromWeakMember<T>(obj, method);

            std::weak_ptr<void> token(obj);
            return connectImpl(std::move(slot_func), type, pool, std::move(token)).first;
        }

        /**
         * @brief 断开指定连接
         */
        void disconnect(Connection connection)
        {
            if (!connection.isValid())
            {
                return;
            }

            if (connection.getSignalPtr() != this)
            {
                return;
            }

            data_->disconnectConnection(connection.getId());
        }

        /**
         * @brief 检查连接是否仍然存在
         */
        bool isConnectionValid(ConnectionId id) const
        {
            return data_->isConnectionValid(id);
        }

        /**
         * @brief 设置连接的屏蔽状态
         */
        void setConnectionBlocked(ConnectionId id, bool blocked)
        {
            data_->setConnectionBlocked(id, blocked);
        }

        /**
         * @brief 查询连接的屏蔽状态
         */
        bool isConnectionBlocked(ConnectionId id) const
        {
            return data_->isConnectionBlocked(id);
        }

        /**
         * @brief 断开所有连接
         */
        void disconnectAll()
        {
            data_->disconnectAllConnections();
        }

        /**
         * @brief 手动清理已失效的自动跟踪连接，返回实际清理数量。
         */
        size_t cleanupInvalidConnections()
        {
            return data_->cleanupInvalidConnections();
        }

        size_t connectionCount() const
        {
            return data_->connectionCount();
        }

        /**
         * @brief 发出信号
         */
        void emit(Args... args)
        {
            std::vector<SlotHandle> snapshot = data_->getSlotsSnapshot();
            if (snapshot.empty())
            {
                return;
            }

            using OwnedArgs = std::tuple<std::decay_t<Args>...>;
            std::optional<OwnedArgs> owned;
            auto ensure_owned = [&]() -> const OwnedArgs &
            {
                if (!owned)
                {
                    owned.emplace(args...);
                }
                return *owned;
            };

            std::vector<std::future<void>> async_futures;

            for (auto &slot_info : snapshot)
            {
                switch (slot_info->type)
                {
                    case ConnectionType::Direct:
                    {
                        try
                        {
                            slot_info->slot(args...);
                        }
                        catch (...)
                        {
                        }
                        break;
                    }

                    case ConnectionType::Async:
                    {
                        try
                        {
                            async_futures.emplace_back(std::async(std::launch::async,
                                                                  [slot_info, args_tuple = ensure_owned()]() mutable
                                                                  {
                                                                      try
                                                                      {
                                                                          std::apply(slot_info->slot, std::move(args_tuple));
                                                                      }
                                                                      catch (...)
                                                                      {
                                                                      }
                                                                  }));
                        }
                        catch (...)
                        {
                        }
                        break;
                    }

                    case ConnectionType::Detached:
                    {
                        try
                        {
                            std::thread([slot_info, args_tuple = ensure_owned()]() mutable
                                        {
                                            try
                                            {
                                                std::apply(slot_info->slot, std::move(args_tuple));
                                            }
                                            catch (...)
                                            {
                                            }
                                        }).detach();
                        }
                        catch (...)
                        {
                        }
                        break;
                    }

                    case ConnectionType::ThreadPool:
                    {
                        if (auto pool = slot_info->thread_pool.lock())
                        {
                            try
                            {
                                pool->enqueue(
                                        [slot_info, args_tuple = ensure_owned()]() mutable
                                        {
                                            try
                                            {
                                                std::apply(slot_info->slot, std::move(args_tuple));
                                            }
                                            catch (...)
                                            {
                                            }
                                        });
                            }
                            catch (...)
                            {
                            }
                        }
                        break;
                    }
                }
            }
        }

        void operator()(Args... args)
        {
            emit(std::move(args)...);
        }

      
    };

}
