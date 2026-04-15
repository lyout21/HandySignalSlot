#pragma once

#include <functional>
#include <future>
#include <memory>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>
#include "Connection.h"
#include "Trackable.h"
#include "ThreadPool.h"
#include "SignalData.h"

namespace HandySignalSlot
{

    using ThreadPoolType = ::HandySignalSlot::ThreadPool;


    template<typename... Args>
    class Signal
    {
    public:
        using Slot = typename SignalData<Args...>::Slot;
        using SlotInfo = typename SignalData<Args...>::SlotInfo;

    private:
        std::shared_ptr<SignalData<Args...>> data_;

        template<typename T, typename = void>
        struct has_trackingToken : std::false_type {};

        template<typename T>
        struct has_trackingToken<T, std::void_t<decltype(std::declval<const T &>().trackingToken())>>
                : std::true_type {};

        template<typename T, typename = void>
        struct has_registerConnection : std::false_type {};

        template<typename T>
        struct has_registerConnection<T, std::void_t<decltype(
                std::declval<const T &>().registerConnection(
                        std::declval<std::weak_ptr<SignalDataBase>>(), Internal::ConnectionId{}))>>
                : std::true_type {};

        template<typename T>
        std::weak_ptr<void> getTrackingToken(T *obj) const
        {
            if constexpr (has_trackingToken<T>::value)
            {
                if (obj != nullptr)
                {
                    return obj->trackingToken();
                }
            }
            return std::weak_ptr<void>();
        }

        template<typename T>
        void registerConnection(T *obj, std::weak_ptr<SignalDataBase> weakData, Internal::ConnectionId connectionId)
        {
            if constexpr (has_registerConnection<T>::value)
            {
                if (obj != nullptr)
                    obj->registerConnection(std::move(weakData), connectionId);
            }
        }

    public:
        Signal()
                : data_(std::make_shared<SignalData<Args...>>())
        {}

        static constexpr Internal::ConnectionId initialConnectionId()
        {
            return 1;
        }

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
         * @brief 连接槽函数（右值引用版本）
         */
        Connection connect(Slot &&slot,
                           ConnectionType type = ConnectionType::Direct,
                           const std::shared_ptr<ThreadPoolType> &pool = nullptr)
        {
            if (type == ConnectionType::ThreadPool && !pool)
            {
                return Connection();
            }

            Internal::ConnectionId id = data_->getNextIdAndIncrement();
            data_->emplaceNewSlot(SlotInfo(std::move(slot), id, type, pool));
            return Connection(this, std::weak_ptr<SignalDataBase>(data_), id);
        }

        /**
         * @brief 连接槽函数（左值引用版本）
         */
        Connection connect(const Slot &slot,
                           ConnectionType type = ConnectionType::Direct,
                           const std::shared_ptr<ThreadPoolType> &pool = nullptr)
        {
            Slot slot_copy = slot;
            return connect(std::move(slot_copy), type, pool);
        }

        /**
         * @brief 连接槽函数（带跟踪令牌，右值引用版本）
         */
        std::pair<Connection, Internal::ConnectionId> connectWithId(Slot &&slot,
                                                                    ConnectionType type,
                                                                    const std::shared_ptr<ThreadPoolType> &pool,
                                                                    std::weak_ptr<void> &&token,
                                                                    const Trackable *trackableObj = nullptr)
        {
            if (type == ConnectionType::ThreadPool && !pool)
            {
                return std::make_pair(Connection(), 0);
            }

            Internal::ConnectionId id = data_->getNextIdAndIncrement();
            SlotInfo slotInfo(std::move(slot), id, type, pool, std::move(token));
            slotInfo.trackableObject = trackableObj;

            if (trackableObj != nullptr)
            {
                data_->emplaceNewSlot(std::move(slotInfo), [&]
                {
                    registerConnection(trackableObj, std::weak_ptr<SignalDataBase>(data_), id);
                });
            }
            else
            {
                data_->emplaceNewSlot(std::move(slotInfo));
            }

            return std::make_pair(Connection(this, std::weak_ptr<SignalDataBase>(data_), id), id);
        }

        /**
         * @brief 连接槽函数（带跟踪令牌，左值引用版本）
         */
        std::pair<Connection, Internal::ConnectionId> connectWithId(const Slot &slot,
                                                                    ConnectionType type,
                                                                    const std::shared_ptr<ThreadPoolType> &pool,
                                                                    const std::weak_ptr<void> &token)
        {
            Slot slot_copy = slot;
            std::weak_ptr<void> token_copy = token;
            return connectWithId(std::move(slot_copy), type, pool, std::move(token_copy));
        }

        /**
         * @brief 连接槽函数（带跟踪令牌，右值引用版本）
         */
        Connection connect(Slot &&slot,
                           ConnectionType type,
                           const std::shared_ptr<ThreadPoolType> &pool,
                           std::weak_ptr<void> &&token)
        {
            return connectWithId(std::move(slot), type, pool, std::move(token)).first;
        }

        /**
         * @brief 连接槽函数（带跟踪令牌，左值引用版本）
         */
        Connection connect(const Slot &slot,
                           ConnectionType type,
                           const std::shared_ptr<ThreadPoolType> &pool,
                           const std::weak_ptr<void> &token)
        {
            return connectWithId(slot, type, pool, token).first;
        }

        /**
         * @brief 连接任意可调用对象
         */
        template<typename F>
        Connection connect(F &&slot,
                           ConnectionType type = ConnectionType::Direct,
                           const std::shared_ptr<ThreadPoolType> &pool = nullptr)
        {
            Slot slot_func(std::forward<F>(slot));
            return connect(std::move(slot_func), type, pool);
        }

        /**
         * @brief 连接成员函数（原始指针版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...), T *, Args...>, Connection>
        connect(T *obj, void(T::*method)(Args...),
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPoolType> &pool = nullptr)
        {
            Slot slot_func = [obj, method](Args... args)
            {
                if (obj != nullptr)
                {
                    std::invoke(method, obj, std::forward<Args>(args)...);
                }
            };

            std::weak_ptr<void> token = getTrackingToken(obj);
            return connectWithId(std::move(slot_func), type, pool, std::move(token), obj).first;
        }

        /**
         * @brief 连接成员函数（const 成员函数，原始指针版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...) const, const T *, Args...>, Connection>
        connect(T *obj, void(T::*method)(Args...) const,
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPoolType> &pool = nullptr)
        {
            Slot slot_func = [obj, method](Args... args)
            {
                if (obj != nullptr)
                {
                    std::invoke(method, obj, std::forward<Args>(args)...);
                }
            };

            std::weak_ptr<void> token = getTrackingToken(obj);
            return connectWithId(std::move(slot_func), type, pool, std::move(token), obj).first;
        }

        /**
         * @brief 连接成员函数（shared_ptr 版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...), T *, Args...>, Connection>
        connect(std::shared_ptr<T> obj, void(T::*method)(Args...),
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPoolType> &pool = nullptr)
        {
            std::weak_ptr<T> weakObj = obj;
            Slot slot_func = [weakObj, method](Args... args)
            {
                auto locked = weakObj.lock();
                if (locked)
                {
                    std::invoke(method, locked.get(), std::forward<Args>(args)...);
                }
            };

            std::weak_ptr<void> token(weakObj);
            return connect(std::move(slot_func), type, pool, std::move(token));
        }

        /**
         * @brief 连接成员函数（const 成员函数，shared_ptr 版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...) const, const T *, Args...>, Connection>
        connect(std::shared_ptr<T> obj, void(T::*method)(Args...) const,
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPoolType> &pool = nullptr)
        {
            std::weak_ptr<T> weakObj = obj;
            Slot slot_func = [weakObj, method](Args... args)
            {
                auto locked = weakObj.lock();
                if (locked)
                {
                    std::invoke(method, locked.get(), std::forward<Args>(args)...);
                }
            };

            std::weak_ptr<void> token(weakObj);
            return connect(std::move(slot_func), type, pool, std::move(token));
        }

        /**
         * @brief 连接成员函数（weak_ptr 版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...), T *, Args...>, Connection>
        connect(std::weak_ptr<T> obj, void(T::*method)(Args...),
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPoolType> &pool = nullptr)
        {
            Slot slot_func = [obj, method](Args... args)
            {
                auto locked = obj.lock();
                if (locked)
                {
                    std::invoke(method, locked.get(), std::forward<Args>(args)...);
                }
            };

            std::weak_ptr<void> token(obj);
            return connect(std::move(slot_func), type, pool, std::move(token));
        }

        /**
         * @brief 连接成员函数（const 成员函数，weak_ptr 版本）
         */
        template<typename T>
        std::enable_if_t<std::is_invocable_v<void (T::*)(Args...) const, const T *, Args...>, Connection>
        connect(std::weak_ptr<T> obj, void(T::*method)(Args...) const,
                ConnectionType type = ConnectionType::Direct,
                const std::shared_ptr<ThreadPoolType> &pool = nullptr)
        {
            Slot slot_func = [obj, method](Args... args)
            {
                auto locked = obj.lock();
                if (locked)
                {
                    std::invoke(method, locked.get(), std::forward<Args>(args)...);
                }
            };

            std::weak_ptr<void> token(obj);
            return connect(std::move(slot_func), type, pool, std::move(token));
        }


        /**
         * @brief 断开指定连接
         */
        void disconnect(Connection conn)
        {
            if (!conn.isValid())
            {
                return;
            }

            if (conn.getSignalPtr() != this)
            {
                return;
            }

            data_->disconnectConnection(conn.getId());
        }

        /**
         * @brief 检查连接是否仍然存在
         */
        bool isConnectionValid(Internal::ConnectionId id) const
        {
            return data_->isConnectionValid(id);
        }

        /**
         * @brief 设置连接的屏蔽状态
         */
        void setConnectionBlocked(Internal::ConnectionId id, bool blocked)
        {
            data_->setConnectionBlocked(id, blocked);
        }

        /**
         * @brief 查询连接的屏蔽状态
         */
        bool isConnectionBlocked(Internal::ConnectionId id) const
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
         * @brief 发出信号
         */
        void emit(Args... args)
        {
            std::vector<SlotInfo> snapshot = data_->getSlotsSnapshotForEmit();
            if (snapshot.empty())
            {
                return;
            }
            const auto refs = std::make_tuple(std::forward<Args>(args)...);
            for (auto &slotInfo : snapshot)
            {
                switch (slotInfo.type)
                {
                    case ConnectionType::Direct:
                    {
                        try
                        {
                            std::apply(slotInfo.slot, refs);
                        }
                        catch (...)
                        {
                        }
                        break;
                    }

                    case ConnectionType::Async:
                    {
                        [[maybe_unused]] auto future = std::async(std::launch::async,
                                                                  [slot = std::move(
                                                                          slotInfo.slot), argsTuple = refs]() mutable
                                                                  {
                                                                      try
                                                                      {
                                                                          std::apply(slot, std::move(argsTuple));
                                                                      }
                                                                      catch (...)
                                                                      {
                                                                      }
                                                                  });
                        break;
                    }

                    case ConnectionType::ThreadPool:
                    {
                        if (auto pool = slotInfo.threadPool.lock())
                        {
                            try
                            {
                                pool->enqueue(
                                        [slot = std::move(slotInfo.slot),
                                         argsTuple = refs]() mutable
                                        {
                                            try
                                            {
                                                std::apply(slot, std::move(argsTuple));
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

        size_t connectionCount()
        {
            return data_->connectionCount();
        }

        size_t connectionCount() const
        {
            return data_->connectionCount();
        }
    };

}
