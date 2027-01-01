import std;
import mcpplibs.mwrap.boost.asio;

int main() try {
    boost::asio::io_context io;
    boost::asio::steady_timer timer(io, std::chrono::seconds(30));
    int callbacks = 0;
    boost::system::error_code result;
    timer.async_wait([&](const boost::system::error_code& ec) {
        ++callbacks;
        result = ec;
    });
    const auto cancelled = timer.cancel();
    // io_uring can also schedule internal submission work counted by run().
    io.run();
    if (cancelled != 1 || callbacks != 1 ||
        result != boost::asio::error::operation_aborted) {
        std::println(
            "Timer cancellation failed (cancelled={}, callbacks={}, error={})",
            cancelled, callbacks, result.message());
        return 1;
    }
    return 0;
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
