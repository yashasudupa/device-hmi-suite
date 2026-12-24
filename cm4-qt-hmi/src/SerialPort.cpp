#include "SerialPort.hpp"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

namespace fia_hmi {

namespace {
speed_t to_speed(int baud) noexcept {
    switch (baud) {
        case 115200: return B115200;
        case 230400: return B230400;
        case 460800: return B460800;
        case 921600: return B921600;
        default:     return B115200;
    }
}
}  // namespace

SerialPort::~SerialPort() { close(); }

void SerialPort::close() noexcept {
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

bool SerialPort::open_raw(const std::string& device, int baud_rate, std::string& err) {
    close();

    const int fd = ::open(device.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) {
        err = std::strerror(errno);
        return false;
    }

    termios tty{};
    if (::tcgetattr(fd, &tty) != 0) {
        err = std::strerror(errno);
        ::close(fd);
        return false;
    }

    ::cfmakeraw(&tty);
    const speed_t speed = to_speed(baud_rate);
    ::cfsetispeed(&tty, speed);
    ::cfsetospeed(&tty, speed);

    tty.c_cflag |= (CLOCAL | CREAD);
    tty.c_cflag &= ~CRTSCTS;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;

    if (::tcsetattr(fd, TCSANOW, &tty) != 0) {
        err = std::strerror(errno);
        ::close(fd);
        return false;
    }

    ::tcflush(fd, TCIFLUSH);
    fd_ = fd;
    return true;
}

int SerialPort::read_poll(std::uint8_t* dst,
                          std::size_t max_len,
                          int timeout_ms,
                          std::string& err) {
    if (fd_ < 0 || dst == nullptr || max_len == 0) {
        err = "invalid serial read arguments";
        return -1;
    }

    pollfd pfd{};
    pfd.fd = fd_;
    pfd.events = POLLIN;

    const int ready = ::poll(&pfd, 1, timeout_ms);
    if (ready < 0) {
        if (errno == EINTR) {
            return 0;
        }
        err = std::strerror(errno);
        return -1;
    }
    if (ready == 0) {
        return 0;
    }

    if ((pfd.revents & (POLLERR | POLLNVAL)) != 0) {
        err = "serial poll error/hangup";
        return -1;
    }

    while (true) {
        const ssize_t n = ::read(fd_, dst, max_len);
        if (n >= 0) {
            return static_cast<int>(n);
        }
        if (errno == EINTR) {
            continue;
        }
        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            return 0;
        }
        err = std::strerror(errno);
        return -1;
    }
}

}  // namespace fia_hmi