#pragma once

#include "ConnectionFwd.h"
#include "SignalDataBase.h"
#include <memory>
#include <shared_mutex>
#include <utility>
#include <vector>

namespace HandySignalSlot {

/**
 * @brief 可跟踪对象基类
 *
 * 直接保存 (weak_ptr<SignalDataBase>, ConnectionId)，析构时对仍有效的 data 调用 removeConnectionSlotOnly(id)，仅从 Signal 侧移除槽。
 * 支持移动语义但不支持拷贝（与 Connection 一致）。移动后源对象处于无效状态（isValid() 为 false）。
 */
class Trackable {
private:
    struct ControlBlock {
        std::shared_ptr<void> token;
        std::vector<std::pair<std::weak_ptr<SignalDataBase>, Internal::ConnectionId>> connections_;
        mutable std::shared_mutex mutex_;

        ControlBlock();
        ~ControlBlock();

        void registerConnection(std::weak_ptr<SignalDataBase> data, Internal::ConnectionId id);
        void unregisterConnection(const std::weak_ptr<SignalDataBase>& data, Internal::ConnectionId id);
    };

    std::unique_ptr<ControlBlock> controlBlock_;

public:
    /** @brief 默认构造函数（有效状态，拥有独立控制块） */
    Trackable();

    virtual ~Trackable() = default;

    Trackable(Trackable&& other) noexcept;
    Trackable& operator=(Trackable&& other) noexcept;

    Trackable(const Trackable&) = delete;
    Trackable& operator=(const Trackable&) = delete;

    bool isValid() const noexcept;

    std::weak_ptr<void> trackingToken() const noexcept;

    /** @brief 注册连接：析构时将对该 data 调用 disconnectConnection(id) */
    void registerConnection(std::weak_ptr<SignalDataBase> data, Internal::ConnectionId id) const;

    /** @brief 注销连接（如 Signal 端已主动断开时调用） */
    void unregisterConnection(const std::weak_ptr<SignalDataBase>& data, Internal::ConnectionId id) const;
};

} // namespace HandySignalSlot
