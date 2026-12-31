import std;
import mcpplibs.mwrap.boost.asio;

int main() try {
    boost::asio::io_context io;
    boost::asio::ip::tcp::socket socket(io);
    return socket.is_open();
} catch (const boost::system::system_error& ex) {
    // Some CI kernels and containers block io_uring_setup.
    const int code = ex.code().value();
    if (code != static_cast<int>(std::errc::operation_not_permitted) &&
        code != static_cast<int>(std::errc::function_not_supported)) {
        throw;
    }
    std::println("Skipping io_uring runtime check: {}", ex.what());
    return 0;
}
