#pragma once

#include "TransportContracts.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace fia_hmi {

class SerialPort final : public IByteSource {
public:
    SerialPort() = default;
    ~SerialPort() override;

    SerialPort(const SerialPort&) = delete;
    SerialPort& operator=(const SerialPort&) = delete;

    bool open_raw(const std::string& device, int baud_rate, std::string& err);
    bool is_open() const noexcept { return fd_ >= 0; }

    int read_poll(std::uint8_t* dst,
                  std::size_t max_len,
                  int timeout_ms,
                  std::string& err) override;
    void close() noexcept override;

private:
    int fd_{-1};
};

}  // namespace fia_hmi