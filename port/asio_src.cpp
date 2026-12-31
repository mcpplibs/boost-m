// Separate compilation implementation TU for Boost.Asio.
// Compiled only when feature `backend-asio-separate-compilation` is active.
#include <boost/asio/impl/src.hpp>
#if defined(MCPP_FEATURE_BACKEND_ASIO_OPENSSL) || defined(MCPP_FEATURE_BACKEND_ASIO_WOLFSSL)
#include <boost/asio/ssl/impl/src.hpp>
#endif
