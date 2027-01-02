import std;
import mcpplibs.mwrap.boost.beast;

using socket_type = boost::asio::ip::tcp::socket;
using stream_type = boost::asio::ssl::stream<socket_type>;
static_assert(std::is_same_v<stream_type,
                             boost::asio::custom_asio::ssl::stream<socket_type>>);

int main() {}
