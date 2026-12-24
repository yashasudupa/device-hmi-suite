#include "TransportContracts.hpp"
#include "SerialPort.hpp"

namespace fia_hmi {

std::unique_ptr<IByteSource> make_byte_source(const TransportConfig& cfg, std::string& err) {
    if (cfg.mode == TransportMode::Synthetic) {
        return nullptr;  // Caller keeps existing synthetic generator path
    }
    auto port = std::make_unique<SerialPort>();
    if (!port->open_raw(cfg.device, cfg.baud_rate, err)) {
        return nullptr;
    }
    return port;
}

}  // namespace fia_hmi