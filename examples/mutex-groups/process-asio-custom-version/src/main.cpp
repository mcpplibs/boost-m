import std;
import mcpplibs.mwrap.boost.process;

static_assert(std::is_same_v<boost::asio::io_context,
                             boost::asio::custom_asio::io_context>);
static_assert(std::is_constructible_v<boost::process::v1::async_pipe,
                                      boost::asio::io_context&>);

int main() {}
