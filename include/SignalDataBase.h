#pragma once

#include "CommonTypes.h"
#include <memory>

namespace HandySignalSlot {

/**
 * @brief Signal 内部数据的抽象基类
 */
class SignalDataBase {
public:
    virtual ~SignalDataBase() = default;

     /**
     * @brief 断开指定连接
     */
    virtual void disconnectConnection(ConnectionId id) = 0;

    /**
     * @brief 仅从 Signal 移除槽
     */
    virtual void removeConnectionSlotOnly(ConnectionId id) = 0;

    /**
     * @brief 检查连接是否仍然存在
     */
    virtual bool isConnectionValid(ConnectionId id) const = 0;

    /**
     * @brief 设置连接的屏蔽状态
     */
    virtual void setConnectionBlocked(ConnectionId id, bool blocked) = 0;

    
     /**
     * @brief 查询连接的屏蔽状态
     */
    virtual bool isConnectionBlocked(ConnectionId id) const = 0;
};

} // namespace HandySignalSlot
