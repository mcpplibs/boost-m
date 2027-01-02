#include <cassert>
import std;
import mcpplibs.mwrap.boost.asio;

int main() {
    namespace asio = boost::asio;
    using tcp      = asio::ip::tcp;

    asio::io_context io(1);
    tcp::socket      sock(io);
    boost::system::error_code ec;

    // Issue #31: with BOOST_ASIO_NO_DEPRECATED defined, BOOST_ASIO_SYNC_OP_VOID
    // becomes void so synchronous overloads taking error_code& return void.
    static_assert(std::is_same_v<decltype(sock.open(tcp::v4(), ec)), void>);
    static_assert(std::is_same_v<decltype(sock.close(ec)), void>);

    sock.open(tcp::v4(), ec);
    assert(!ec);
    sock.close(ec);
    assert(!ec);

    auto strand = asio::make_strand(io);
    int  steps  = 0;
    asio::post(strand, [&] { ++steps; });
    asio::steady_timer timer(io, std::chrono::milliseconds(1));
    timer.async_wait([&](const boost::system::error_code& tec) {
        assert(!tec);
        ++steps;
    });
    io.run();
    assert(steps == 2);

    std::println("asio-config OK: sync_op_void=void steps={}", steps);
    return 0;
}
