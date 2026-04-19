#pragma once

/**
 * @file CommonTypes.h
 * @brief HandySignalSlot 库共用的类型定义（如 ConnectionId、ConnectionType）
 */

#include <cstdint>

namespace HandySignalSlot {
    using ConnectionId = uint64_t;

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
}
