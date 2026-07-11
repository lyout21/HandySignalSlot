#include "Trackable.h"

#include <algorithm>
#include <mutex>

namespace HandySignalSlot
{

    TrackableRecord::TrackableRecord() = default;

    TrackableRecord::~TrackableRecord()
    {
        invalidateAndDetachAll();
    }

    void TrackableRecord::invalidateAndDetachAll()
    {
        if (invalidated_.exchange(true, std::memory_order_acq_rel))
        {
            return;
        }

        std::vector<std::pair<std::weak_ptr<SignalDataBase>, ConnectionId>> snapshot;
        {
            std::unique_lock lock(mutex_);
            snapshot = std::move(connections_);
        }
        for (auto &[data, id]: snapshot)
        {
            if (auto ptr = data.lock())
            {
                ptr->removeConnectionSlotOnly(id);
            }
        }
    }

    bool TrackableRecord::registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id)
    {
        if (data.expired() || id == 0)
        {
            return false;
        }

        {
            std::unique_lock lock(mutex_);
            if (!invalidated_.load(std::memory_order_acquire))
            {
                connections_.emplace_back(std::move(data), id);
                return true;
            }
        }

        return false;
    }

    void TrackableRecord::unregisterConnection(const std::weak_ptr<SignalDataBase> &data, ConnectionId id)
    {
        if (id == 0)
        {
            return;
        }
        std::unique_lock lock(mutex_);
        auto it = std::find_if(connections_.begin(), connections_.end(),
                               [&data, id](const auto &p)
                               {
                                   return p.second == id && !(p.first.owner_before(data)) &&
                                          !(data.owner_before(p.first));
                               });
        if (it != connections_.end())
        {
            connections_.erase(it);
        }
    }

    Trackable::Trackable()
            : record_(std::make_shared<TrackableRecord>())
    {}

    Trackable::~Trackable()
    {
        if (record_)
        {
            record_->invalidateAndDetachAll();
        }
    }

    std::weak_ptr<TrackableRecord> Trackable::trackableRecord() const noexcept
    {
        return record_;
    }

    std::shared_ptr<Trackable> Trackable::sharedTrackableOwner()
    {
        try
        {
            return shared_from_this();
        }
        catch (const std::bad_weak_ptr &)
        {
            return {};
        }
    }

    bool Trackable::registerConnection(std::weak_ptr<SignalDataBase> data, ConnectionId id) const
    {
        if (record_)
        {
            return record_->registerConnection(std::move(data), id);
        }
        return false;
    }

    void Trackable::unregisterConnection(const std::weak_ptr<SignalDataBase> &data, ConnectionId id) const
    {
        if (record_)
        {
            record_->unregisterConnection(data, id);
        }
    }

} // namespace HandySignalSlot
