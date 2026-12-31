// mcpplibs.mwrap.boost.int128 — module facade
module;
#include <boost/int128.hpp>
#include <boost/int128/charconv.hpp>
#include <boost/int128/fmt_format.hpp>
#include <boost/int128/random.hpp>

export module mcpplibs.mwrap.boost.int128;

export import mcpplibs.mwrap.boost.assert;
export import mcpplibs.mwrap.boost.charconv;
export import mcpplibs.mwrap.boost.core;

#include "../generated/exports/int128.inc"

#if defined(BOOST_INT128_HAS_FORMAT)
// The std::formatter partial specialization lives in the GMF and nothing the
// module exports names it, so a consumer's std::format would not reach it.
// Naming them here (unexported) keeps them reachable.
namespace mcpplibs::mwrap::boost::int128_detail {
using formatter_i128 = std::formatter<::boost::int128::int128>;
using formatter_u128 = std::formatter<::boost::int128::uint128>;
}  // namespace mcpplibs::mwrap::boost::int128_detail
#endif
