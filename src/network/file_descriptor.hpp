#pragma once

#include <unistd.h>

class FileDescriptor {
public:
    FileDescriptor() = delete;

    explicit FileDescriptor(int fd) {_fd = fd;}
    ~FileDescriptor() {if (_fd >= 0) close(_fd);}

    FileDescriptor(FileDescriptor&) = delete;
    auto operator=(FileDescriptor&) -> FileDescriptor& = delete;

    FileDescriptor(FileDescriptor&& other)  noexcept {_fd = other._fd; other._fd = -1;}
    auto operator=(FileDescriptor&& other) noexcept -> FileDescriptor& {
        if (this == &other) return *this;
        if (_fd != -1) close(_fd);
        _fd = other._fd;
        other._fd = -1;
        return *this;
    }

    [[nodiscard]] auto get() const -> int {return _fd;}

private:
    int _fd = -1;
};
