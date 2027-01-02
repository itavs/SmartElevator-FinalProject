#pragma once

#include <cstddef>
#include <cstdint>

namespace diagnostics {
enum class Result { ok, missing, timeout, io, invalid, busy, notReady, cleanup };

// One serialized bus owner, one noncopyable device token per client.
struct Device {
    Device() = default;
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;
    void* handle = nullptr;
    std::uint8_t address = 0;
};

struct I2cTransport {
    virtual Result start() = 0;
    virtual Result stop() = 0;
    virtual Result add(std::uint8_t address, void*& handle) = 0;
    virtual Result remove(void* handle) = 0;
    virtual Result probe(std::uint8_t address, int timeoutMs) = 0;
    virtual Result write(void* handle, const std::uint8_t* bytes, std::size_t n, int timeoutMs) = 0;
    virtual void delayUs(unsigned us) = 0;
protected:
    ~I2cTransport() = default;
};

class I2cBus {
public:
    explicit I2cBus(I2cTransport& transport) : io_(transport) {}
    I2cBus(const I2cBus&) = delete;
    I2cBus& operator=(const I2cBus&) = delete;

    Result attach(Device& d, std::uint8_t address) {
        if (address < 8 || address > 0x77) return Result::invalid;
        if (d.handle) return owns(d) && d.address == address ? Result::ok : Result::busy;
        if (clients_[address]) return Result::busy;
        if (!active_) {
            const auto r = io_.start();
            if (r != Result::ok) return r;
            active_ = true;
        }
        void* handle = nullptr;
        const auto r = io_.add(address, handle);
        if (r != Result::ok) return closeIfIdle() == Result::ok ? r : Result::cleanup;
        d.handle = handle;
        d.address = address;
        clients_[address] = &d;
        ++count_;
        return Result::ok;
    }
    Result detach(Device& d) {
        if (d.handle) {
            if (!owns(d)) return Result::invalid;
            if (io_.remove(d.handle) != Result::ok) return Result::cleanup;
            clients_[d.address] = nullptr;
            d.handle = nullptr;
            --count_;
        }
        return closeIfIdle();
    }
    Result probe(const Device& d) {
        return owns(d) ? io_.probe(d.address, timeoutMs) : Result::notReady;
    }
    Result write(const Device& d, const std::uint8_t* bytes, std::size_t n) {
        if (!owns(d)) return Result::notReady;
        if (!bytes || n == 0 || n > 32) return Result::invalid;
        return io_.write(d.handle, bytes, n, timeoutMs);
    }
    void delayUs(unsigned us) { io_.delayUs(us); }

private:
    static constexpr int timeoutMs = 50;
    I2cTransport& io_;
    Device* clients_[128]{};
    unsigned count_ = 0;
    bool active_ = false;
    bool owns(const Device& d) const {
        return d.address < 128 && clients_[d.address] == &d;
    }
    Result closeIfIdle() {
        if (!count_ && active_) {
            if (io_.stop() != Result::ok) return Result::cleanup;
            active_ = false;
        }
        return Result::ok;
    }
};

I2cBus& sharedBus();
} // namespace diagnostics
