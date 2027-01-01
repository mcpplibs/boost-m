#include <cassert>
import std;
import mcpplibs.mwrap.boost.asio;

int main() {
    namespace asio = boost::asio;

    asio::io_context io;
    auto             addr = asio::ip::make_address("127.0.0.1");
    assert(addr.is_v4());

    bool fired = false;
    asio::steady_timer timer(io, std::chrono::milliseconds(1));
    timer.async_wait([&](const boost::system::error_code& ec) {
        assert(!ec);
        fired = true;
    });
    io.run();
    assert(fired);

    std::println("asio-separate OK: addr={}", addr.to_string());
    return 0;
}
