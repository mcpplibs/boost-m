import std;
import mcpplibs.mwrap.boost.asio;

int main() {
    namespace asio = boost::asio;
    namespace exp = asio::experimental;

    asio::io_context io;
    asio::steady_timer first(io, std::chrono::milliseconds(1));
    asio::steady_timer second(io, std::chrono::milliseconds(2));
    bool completed = false;
    exp::make_parallel_group(first.async_wait(), second.async_wait())
        .async_wait(exp::wait_for_all(), [&](auto, auto ec1, auto ec2) {
            completed = !ec1 && !ec2;
        });
    io.run();
    return completed ? 0 : 1;
}
