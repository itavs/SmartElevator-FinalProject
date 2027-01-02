#include "readiness_metrics.hpp"
#include <algorithm>
#include <limits>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

namespace smartelevator::readiness {
#ifdef ESP_PLATFORM
static std::int64_t nowUs() { return esp_timer_get_time(); }

void Monitor::sampleResources() {
    constexpr auto caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    data_.resources = Resources{heap_caps_get_free_size(caps), heap_caps_get_minimum_free_size(caps),
                                heap_caps_get_largest_free_block(caps), uxTaskGetStackHighWaterMark(nullptr)};
}
#else
std::int64_t nowUs(); // Deterministic host test clock.
#endif

namespace {
void increment(std::uint32_t& n) {
    if (n != std::numeric_limits<std::uint32_t>::max()) ++n;
}
}

void Monitor::record(Timing& timing, std::int64_t start, std::int64_t end) {
    if (start < 0 || end < start) {
        increment(data_.clockErrors);
        return;
    }
    increment(timing.samples);
    timing.lastUs = static_cast<std::uint64_t>(end - start);
    timing.maxUs = std::max(timing.lastUs, timing.maxUs);
}

void Monitor::woke(std::int64_t scheduledUs) {
    const auto actual = nowUs();
    if (actual < 0 || scheduledUs < 0) {
        increment(data_.clockErrors);
        return;
    }
    record(data_.wakeDelay, std::min(scheduledUs, actual), actual);
}

void Monitor::observeQueue(std::size_t depth, std::size_t capacity) {
    data_.queueCapacity = capacity;
    data_.queueDepth = depth;
    data_.queuePeak = std::max(data_.queuePeak, depth);
    if (capacity && depth >= capacity) increment(data_.queueFullSamples);
}

physical::Decision Monitor::process(physical::InhibitedAdapter& adapter, physical::Millis now,
                                     const std::optional<physical::DriverStatus>& drivers,
                                     const physical::Event& event) {
    const auto start = nowUs();
    auto decision = adapter.process(now, drivers, event);
    record(data_.controller, start, nowUs());
    if (decision.block != physical::Block::none) increment(data_.controllerBlocks);
    if (decision.controller.outcome == physical::Outcome::tripped) increment(data_.controllerTrips);
    return decision;
}

execution::Result Monitor::apply(execution::Session& session, execution::Sender sender,
                                 std::string_view bytes, physical::Millis now) {
    const auto start = nowUs();
    const auto result = session.apply(sender, bytes, now);
    record(data_.session, start, nowUs());
    const auto room = std::numeric_limits<std::uint64_t>::max() - data_.frameBytes;
    data_.frameBytes += std::min<std::uint64_t>(room, bytes.size());
    data_.historyUsed = session.size();
    data_.historyPeak = std::max(data_.historyPeak, data_.historyUsed);
    data_.operationOccupied = session.state() == execution::State::active ||
                              session.state() == execution::State::cancelling;
    data_.queryOccupied = session.awaitingStatus();
    using R = execution::Result;
    if (result == R::duplicate) increment(data_.duplicates);
    else if (result != R::applied) {
        increment(data_.sessionErrors);
        if (result == R::busy) increment(data_.busy);
        if (result == R::full) increment(data_.historyRefusals);
    }
    return result;
}
} // namespace smartelevator::readiness
