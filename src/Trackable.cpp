#include "Trackable.h"

#include <algorithm>

namespace HandySignalSlot {

TrackableRecord::TrackableRecord() = default;

TrackableRecord::~TrackableRecord()
{
    std::vector<std::pair<std::weak_ptr<SignalDataBase>, ConnectionId>> snapshot;
    {
        std::unique_lock lock(mutex_);
        snapshot = std::move(connections_);
    }
    for (auto& [data, id] : snapshot) {
        auto ptr = data.lock();
        if (ptr)
            ptr->removeConnectionSlotOnly(id);
    }
}

void TrackableRecord::registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id)
{
    if (!data.expired() && id != 0) {
        std::unique_lock lock(mutex_);
        connections_.emplace_back(std::move(data), id);
    }
}

void TrackableRecord::unregisterConnection(const std::weak_ptr<SignalDataBase>& data, ConnectionId id)
{
    if (id == 0)
        return;
    std::unique_lock lock(mutex_);
    auto it = std::find_if(connections_.begin(), connections_.end(),
        [&data, id](const auto& p) {
            return p.second == id && !(p.first.owner_before(data)) && !(data.owner_before(p.first));
        });
    if (it != connections_.end())
        connections_.erase(it);
}

Trackable::Trackable() : record_(std::make_shared<TrackableRecord>()) {}

std::weak_ptr<TrackableRecord> Trackable::trackableRecord() const noexcept
{
    return record_;
}

void Trackable::registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id) const
{
    if (record_)
        record_->registerConnection(std::move(data), id);
}

void Trackable::unregisterConnection(const std::weak_ptr<SignalDataBase>& data, ConnectionId id) const
{
    if (record_)
        record_->unregisterConnection(data, id);
}

} // namespace HandySignalSlot
