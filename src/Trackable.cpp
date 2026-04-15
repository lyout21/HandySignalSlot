#include "Trackable.h"

#include <algorithm>

namespace HandySignalSlot {

Trackable::ControlBlock::ControlBlock() : token(std::make_shared<int>(0)) {}

Trackable::ControlBlock::~ControlBlock()
{
    std::vector<std::pair<std::weak_ptr<SignalDataBase>, Internal::ConnectionId>> snapshot;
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

void Trackable::ControlBlock::registerConnection(std::weak_ptr<SignalDataBase> data, Internal::ConnectionId id)
{
    if (!data.expired() && id != 0) {
        std::unique_lock lock(mutex_);
        connections_.emplace_back(std::move(data), id);
    }
}

void Trackable::ControlBlock::unregisterConnection(const std::weak_ptr<SignalDataBase>& data, Internal::ConnectionId id)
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

Trackable::Trackable() : controlBlock_(std::make_unique<ControlBlock>()) {}

Trackable::Trackable(Trackable&& other) noexcept : controlBlock_(std::move(other.controlBlock_)) {}

Trackable& Trackable::operator=(Trackable&& other) noexcept
{
    if (this != &other)
        controlBlock_ = std::move(other.controlBlock_);
    return *this;
}

bool Trackable::isValid() const noexcept
{
    return controlBlock_ != nullptr;
}

std::weak_ptr<void> Trackable::trackingToken() const noexcept
{
    return controlBlock_ ? controlBlock_->token : std::weak_ptr<void>();
}

void Trackable::registerConnection(std::weak_ptr<SignalDataBase> data, Internal::ConnectionId id) const
{
    if (controlBlock_)
        controlBlock_->registerConnection(std::move(data), id);
}

void Trackable::unregisterConnection(const std::weak_ptr<SignalDataBase>& data, Internal::ConnectionId id) const
{
    if (controlBlock_)
        controlBlock_->unregisterConnection(data, id);
}

} // namespace HandySignalSlot
