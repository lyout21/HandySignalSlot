#pragma once

#include "ConnectionFwd.h"
#include <memory>

namespace HandySignalSlot {

/**
 * @brief Signal 内部数据的抽象基类
 *
 * 用于类型擦除：Connection 通过 weak_ptr<SignalDataBase> 直接调用虚函数，
 * 无需保存 std::function 回调。具体实现为各 Signal<Args...>::SignalData。
 */
class SignalDataBase {
public:
    virtual ~SignalDataBase() = default;

    /** 断开指定连接（从 Signal 移除槽，并在有关联 Trackable 时调用其 unregisterConnection） */
    virtual void disconnectConnection(Internal::ConnectionId id) = 0;

    /**
     * @brief 仅从 Signal 移除槽，不调用 Trackable::unregisterConnection
     * @note 供 Trackable 析构等场景：Trackable 侧登记列表已清空，避免与 disconnectConnection 重复注销。
     */
    virtual void removeConnectionSlotOnly(Internal::ConnectionId id) = 0;

    /** 检查连接是否仍然存在 */
    virtual bool isConnectionValid(Internal::ConnectionId id) const = 0;

    /** 设置连接的屏蔽状态 */
    virtual void setConnectionBlocked(Internal::ConnectionId id, bool blocked) = 0;

    /** 查询连接的屏蔽状态 */
    virtual bool isConnectionBlocked(Internal::ConnectionId id) const = 0;
};

} // namespace HandySignalSlot
