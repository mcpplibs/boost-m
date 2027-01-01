#include <cassert>
#include <cerrno>
#include <stdlib.h>
import std;
import mcpplibs.mwrap.boost.asio;

int main() {
    namespace asio = boost::asio;
    namespace fs   = std::filesystem;

    // stream_file is exported on Linux only when BOOST_ASIO_HAS_IO_URING
    // enables BOOST_ASIO_HAS_FILE.
    asio::io_context io;
    bool             posted = false;
    asio::post(io, [&] { posted = true; });
    io.run();
    assert(posted);

    auto pattern = (fs::temp_directory_path() / "boost-mwrap-asio-XXXXXX").string();
    if (!::mkdtemp(pattern.data()))
        throw std::system_error(errno, std::generic_category(), "mkdtemp");

    struct temporary_file {
        fs::path path;
        ~temporary_file() {
            std::error_code ignored;
            fs::remove(path, ignored);
            fs::remove(path.parent_path(), ignored);
        }
    } tmp{fs::path(pattern) / "payload.txt"};

    try {
        asio::io_context file_io;
        asio::stream_file writer(
            file_io,
            tmp.path.string(),
            asio::file_base::write_only | asio::file_base::create |
                asio::file_base::truncate);
        const std::string payload = "hello io_uring";
        std::size_t       written = 0;
        asio::async_write(
            writer, asio::buffer(payload),
            [&](const boost::system::error_code& ec, std::size_t n) {
                assert(!ec);
                written = n;
            });
        file_io.run();
        assert(written == payload.size());
        writer.close();

        asio::io_context  read_io;
        asio::stream_file reader(read_io, tmp.path.string(), asio::file_base::read_only);
        std::string       buf(payload.size(), '\0');
        std::size_t       got = 0;
        asio::async_read(
            reader, asio::buffer(buf),
            [&](const boost::system::error_code& ec, std::size_t n) {
                assert(!ec);
                got = n;
            });
        read_io.run();
        assert(got == payload.size());
        assert(buf == payload);
        reader.close();
        std::println("asio-io-uring OK: async file round-trip='{}'", buf);
    } catch (const boost::system::system_error& ex) {
        // Sandboxed kernels/containers may block io_uring_setup with EPERM/ENOSYS.
        const int code = ex.code().value();
        if (code == static_cast<int>(std::errc::operation_not_permitted) ||
            code == static_cast<int>(std::errc::function_not_supported)) {
            std::println(
                "asio-io-uring OK (kernel restricted io_uring_setup: {})",
                ex.what());
            return 0;
        }
        throw;
    }

    return 0;
}
