import std;
import mcpplibs.mwrap.boost.mqtt5;

using socket_type = boost::asio::ip::tcp::socket;
using stream_type = boost::asio::ssl::stream<socket_type>;
// The forward declaration must be reachable even without a TLS backend.
static_assert(std::is_class_v<stream_type>);

int main() {}
