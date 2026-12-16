#ifndef __VARIABLESYNCSERVICE_HPP__
#define __VARIABLESYNCSERVICE_HPP__


#include "asio.hpp"
#include <cstdint>
#include <iostream>
#include <string>

using asio::ip::tcp;

// 连接信息
struct NetworkSession {
    asio::io_context io;
    tcp::socket socket;
    tcp::resolver resolver;
    asio::error_code ec;

    NetworkSession() : socket(io), resolver(io) {}
};

// 1. 建立网络连接
bool connect_to_server(NetworkSession& session, const std::string& host, const std::string& port) {
    auto endpoints = session.resolver.resolve(host, port, session.ec);
    if (session.ec) {
        std::cerr << "Resolve failed: " << session.ec.message() << "\n";
        return false;
    }

    asio::connect(session.socket, endpoints, session.ec);
    if (session.ec) {
        std::cerr << "Connect failed: " << session.ec.message() << "\n";
        return false;
    }

    // std::cout << "Connected to server\n";
    return true;
}

// 2. 发送信息并接收回显（4 字节大端长度前缀分帧）
inline void write_framed_message(asio::ip::tcp::socket& socket, const std::string& msg, asio::error_code& ec) {
    uint32_t length = static_cast<uint32_t>(msg.size());
    unsigned char header[4] = {
        static_cast<unsigned char>((length >> 24) & 0xFF),
        static_cast<unsigned char>((length >> 16) & 0xFF),
        static_cast<unsigned char>((length >> 8) & 0xFF),
        static_cast<unsigned char>(length & 0xFF)
    };
    asio::write(socket, asio::buffer(header, sizeof(header)), ec);
    if (ec) return;
    asio::write(socket, asio::buffer(msg), ec);
}

inline std::string read_framed_message(asio::ip::tcp::socket& socket, asio::error_code& ec) {
    unsigned char header[4];
    asio::read(socket, asio::buffer(header, sizeof(header)), ec);
    if (ec) return "";

    uint32_t length =
        (static_cast<uint32_t>(header[0]) << 24) |
        (static_cast<uint32_t>(header[1]) << 16) |
        (static_cast<uint32_t>(header[2]) << 8) |
        static_cast<uint32_t>(header[3]);

    std::string msg(length, '\0');
    if (length > 0) {
        asio::read(socket, asio::buffer(msg.data(), length), ec);
        if (ec) return "";
    }
    return msg;
}

std::string send_message(NetworkSession& session, const std::string& msg) {
    session.ec.clear();
    write_framed_message(session.socket, msg, session.ec);
    if (session.ec) {
        std::cerr << "Send failed: " << session.ec.message() << "\n";
        return "";
    }

    std::string response = read_framed_message(session.socket, session.ec);
    if (session.ec) {
        std::cerr << "Receive failed: " << session.ec.message() << "\n";
        return "";
    }
    return response;
}

// 3. 关闭连接
void close_connection(NetworkSession& session) {
    session.socket.close(session.ec);
    if (session.ec) {
        std::cerr << "Close failed: " << session.ec.message() << "\n";
    } else {
        // std::cout << "Connection closed\n";
    }
}

#endif