#include "i2c_bus.hpp"
#include "bus_settings.hpp"
#include "driver/i2c_master.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace diagnostics {
namespace {
Result result(esp_err_t code) {
    if (code == ESP_OK) return Result::ok;
    if (code == ESP_ERR_NOT_FOUND) return Result::missing;
    if (code == ESP_ERR_TIMEOUT) return Result::timeout;
    return Result::io;
}

class NativeTransport final : public I2cTransport {
    i2c_master_bus_handle_t bus_ = nullptr;
public:
    Result start() override {
        i2c_master_bus_config_t config{};
        config.i2c_port = static_cast<i2c_port_num_t>(controller);
        config.sda_io_num = static_cast<gpio_num_t>(sda);
        config.scl_io_num = static_cast<gpio_num_t>(scl);
        config.clk_source = I2C_CLK_SRC_DEFAULT;
        config.glitch_ignore_cnt = 7;
        config.flags.enable_internal_pullup = false;
        return result(i2c_new_master_bus(&config, &bus_));
    }
    Result stop() override {
        const auto r = result(i2c_del_master_bus(bus_));
        if (r == Result::ok) bus_ = nullptr;
        return r;
    }
    Result add(std::uint8_t address, void*& handle) override {
        i2c_device_config_t config{};
        config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
        config.device_address = address;
        config.scl_speed_hz = frequencyHz;
        i2c_master_dev_handle_t device = nullptr;
        const auto r = result(i2c_master_bus_add_device(bus_, &config, &device));
        if (r == Result::ok) handle = device;
        return r;
    }
    Result remove(void* h) override {
        return result(i2c_master_bus_rm_device(static_cast<i2c_master_dev_handle_t>(h)));
    }
    Result probe(std::uint8_t address, int ms) override {
        return result(i2c_master_probe(bus_, address, ms));
    }
    Result write(void* h, const std::uint8_t* data, std::size_t n, int ms) override {
        return result(i2c_master_transmit(static_cast<i2c_master_dev_handle_t>(h), data, n, ms));
    }
    void delayUs(unsigned us) override {
        if (us >= 10000) vTaskDelay(pdMS_TO_TICKS(us / 1000) + 1);
        else esp_rom_delay_us(us);
    }
};
} // namespace

I2cBus& sharedBus() {
    static NativeTransport transport;
    static I2cBus bus(transport);
    return bus;
}
} // namespace diagnostics
