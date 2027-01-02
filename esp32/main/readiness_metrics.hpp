#pragma once
#include "inhibited_adapter.hpp"
#include "smartelevator/execution_session.hpp"

namespace smartelevator::readiness {

struct Timing {
    std::uint32_t samples{};
    std::uint64_t lastUs{}, maxUs{};
};
struct Resources {
    std::size_t freeBytes, minimumBytes, largestBlockBytes, stackWatermarkBytes;
};
struct Metrics {
    Timing controller, session, wakeDelay;
    std::optional<Resources> resources;
    std::uint32_t clockErrors{}, controllerBlocks{}, controllerTrips{}, sessionErrors{};
    std::uint32_t duplicates{}, busy{}, historyRefusals{}, queueFullSamples{};
    std::uint64_t frameBytes{};
    std::size_t historyUsed{}, historyPeak{}, queueDepth{}, queueCapacity{}, queuePeak{};
    bool operationOccupied{}, queryOccupied{};
    static constexpr auto historyCapacity = execution::history_limit;
};

// One owner per instance. Read only at a synchronized boundary. No task,
// queue, logger or driver is created. Time inputs to the models stay separate.
class Monitor {
public:
    const Metrics& metrics() const { return data_; }
    void woke(std::int64_t scheduledUs);
    void observeQueue(std::size_t depth, std::size_t capacity);
#ifdef ESP_PLATFORM
    void sampleResources(); // Calling task, outside the control loop.
#endif
    physical::Decision process(physical::InhibitedAdapter&, physical::Millis,
                               const std::optional<physical::DriverStatus>&, const physical::Event&);
    execution::Result apply(execution::Session&, execution::Sender, std::string_view, physical::Millis);

private:
    Metrics data_{};
    void record(Timing&, std::int64_t start, std::int64_t end);
};
static_assert(sizeof(Monitor) <= 256, "Review readiness storage before growing it");
} // namespace smartelevator::readiness
