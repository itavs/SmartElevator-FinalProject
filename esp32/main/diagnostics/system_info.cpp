#include "commands.hpp"

#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_psram.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace diagnostics {
SystemInfo systemInfo() {
    esp_chip_info_t chip{};
    esp_chip_info(&chip);
    std::uint32_t configured = 0, detected = 0;
    if (esp_flash_get_size(esp_flash_default_chip, &configured) != ESP_OK) configured = 0;
    if (esp_flash_get_physical_size(esp_flash_default_chip, &detected) != ESP_OK) detected = 0;
#ifdef CONFIG_SPIRAM
    constexpr bool psramConfigured = true;
    const auto psram = esp_psram_is_initialized() ? esp_psram_get_size() : 0;
#else
    constexpr bool psramConfigured = false;
    constexpr std::size_t psram = 0;
#endif
    constexpr auto caps = MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT;
    return {esp_app_get_description()->version, esp_get_idf_version(),
            chip.model == CHIP_ESP32S3 ? "ESP32-S3" : "unexpected model",
            chip.revision, chip.cores, CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
            configured, detected, psramConfigured, psram,
            heap_caps_get_free_size(caps), heap_caps_get_minimum_free_size(caps),
            heap_caps_get_largest_free_block(caps), uxTaskGetStackHighWaterMark(nullptr),
            static_cast<std::uint64_t>(esp_timer_get_time())};
}
} // namespace diagnostics
