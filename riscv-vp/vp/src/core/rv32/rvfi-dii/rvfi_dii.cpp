
#include "rvfi_dii.h"
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <iostream>

namespace rv32 {

rvfi_dii_interface_t::~rvfi_dii_interface_t(){
    cleanup();
}

void rvfi_dii_interface_t::init() {
    if (socket_fd >= 0) {
        close(socket_fd);
        socket_fd = -1;
    }

    if (client_fd >= 0) {
        close(client_fd);
        client_fd = -1;
    }

    // Create socket
    socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0) {
        std::cerr << "Error creating socket" << strerror(errno) << std::endl;
        return;
    }

    // Allow address reuse
    int opt = 1;
    if (setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
        std::cerr << "Error setting socket options" << strerror(errno) << std::endl;
        close(socket_fd);
        socket_fd = -1;
        return;
    }

    // Setup server address
    struct sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    server_addr.sin_port = htons(port_number);

    // Bind socket
    if (bind(socket_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        std::cerr << "Error binding socket to port " << port_number << ": " \
                  << strerror(errno) << std::endl;
        close(socket_fd);
        socket_fd = -1;
        return;
    }

    // Start listening
    if (listen(socket_fd, 1) < 0) {
        std::cerr << "Error listening on socket" << strerror(errno) << std::endl;
        close(socket_fd);
        socket_fd = -1;
        return;
    }

    std::cout << "RVFI-DII server listening on port " << std::dec << port_number \
                                                        << std::hex << std::endl;
}


void rvfi_dii_interface_t::reset() {
    cleanup();
}


void rvfi_dii_interface_t::accept_client() {
    if (client_fd >= 0) return;
    if (socket_fd < 0) return;

    struct sockaddr_in client_addr{};
    socklen_t client_addr_len = sizeof(client_addr);

    client_fd = accept(socket_fd, (struct sockaddr*)&client_addr, &client_addr_len);
    if (client_fd < 0) {
        std::cerr << "Error accepting client connection" << strerror(errno) << std::endl;
        client_fd = -1;
        return;
    }
    
    std::cout << "Client connected" << std::endl;
}


bool rvfi_dii_interface_t::read_full(int fd, void *buffer, size_t size) {
    char *p = static_cast<char*>(buffer);
    size_t got = 0;

    while (got < size) {
        ssize_t n = read(fd, p + got, size - got);

        if (n == 0) {
            return false; // connection closed
        }

        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            return false;
        }

        got += n;
    }
    return true;
}

void rvfi_dii_interface_t::read_trace(rvfi_dii_command_t *input) {
    if (!input) return;

    // Ensure client is connected
    accept_client();
    if (client_fd < 0) return;

    // Read exactly sizeof(rvfi_dii_command_t) bytes
    if (!read_full(client_fd, input, sizeof(rvfi_dii_command_t))) {
        std::cerr << "read_trace: client disconnected or read error: " \
                  << strerror(errno) << std::endl;

        close(client_fd);
        client_fd = -1;
        return;
    }
}


void rvfi_dii_interface_t::write_trace(rvfi_dii_trace_t *output) {
    if (!output || client_fd < 0) return;

    const char *buf = reinterpret_cast<const char*>(output);
    size_t total = 0;
    size_t len = sizeof(rvfi_dii_trace_t);

    while (total < len) {
        ssize_t n = send(client_fd, buf + total, len - total, 0);

        if (n > 0) {
            total += static_cast<size_t>(n);
            continue;
        }

        if (n == 0) {
            std::cerr << "socket is closed" << std::endl;
            close(client_fd);
            client_fd = -1;
            return;
        }

        if (errno == EINTR) {
            continue;
        }

        if (errno == EAGAIN || errno == EWOULDBLOCK) {
            // socket buffer full → back off instead of busy spin
            usleep(1000);  // 1 ms
            continue;
        }

        std::cerr << "Error writing to the socket: " << strerror(errno) << std::endl;
        close(client_fd);
        client_fd = -1;
        return;
    }
}

void rvfi_dii_interface_t::cleanup() {
    if (client_fd >= 0) {
        close(client_fd);
        client_fd = -1;
    }
    if (socket_fd >= 0) {
        close(socket_fd);
        socket_fd = -1;
    }
}

}


