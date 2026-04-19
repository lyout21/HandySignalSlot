#pragma once

#include "SignalDataBase.h"
#include <shared_mutex>
#include <vector>

namespace HandySignalSlot {

/**
 * @brief 可跟踪对象基类
 */
class Trackable {
private:
    struct ControlBlock {
        std::shared_ptr<void> token;
        std::vector<std::pair<std::weak_ptr<SignalDataBase>, ConnectionId>> connections_;
        mutable std::shared_mutex mutex_;

        ControlBlock();
        ~ControlBlock();

        void registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id);
        void unregisterConnection(const std::weak_ptr<SignalDataBase>& data, ConnectionId id);
    };

    std::unique_ptr<ControlBlock> controlBlock_;

public:
    Trackable();

    virtual ~Trackable() = default;

    Trackable(Trackable&& other) noexcept;
    Trackable& operator=(Trackable&& other) noexcept;

    Trackable(const Trackable&) = delete;
    Trackable& operator=(const Trackable&) = delete;

    bool isValid() const noexcept;

    std::weak_ptr<void> trackingToken() const noexcept;

    /** @brief 注册连接 */
    void registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id) const;

    /** @brief 注销连接 */
    void unregisterConnection(const std::weak_ptr<SignalDataBase>& data, ConnectionId id) const;
};

} // namespace HandySignalSlot
