#pragma once


#include <cstdint>

namespace HandySignalSlot {
    using ConnectionId = uint64_t;

    /**
     * @brief 连接方式枚举
     *
     * - Direct: 直连，同步执行，在当前线程立即调用
     * - Async: 异步并行，使用独立线程并行启动所有 Async 槽，emit 返回前等待全部完成（fork-join 语义）
     * - ThreadPool: 线程池，放入线程池队列执行
     * - Detached: 独立线程 fire-and-forget，emit 立即返回不等待槽执行结束
     */
    enum class ConnectionType : uint8_t
    {
        Direct = 0,
        Async = 1,
        ThreadPool = 2,
        Detached = 3
    };
}
