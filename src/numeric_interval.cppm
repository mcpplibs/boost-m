// mcpplibs.mwrap.boost.numeric.interval — module facade
module;
#include <boost/numeric/interval.hpp>
#include <boost/numeric/interval/compare/tribool.hpp>
#include <boost/numeric/interval/ext/integer.hpp>
#include <boost/numeric/interval/io.hpp>
#include <boost/numeric/interval/limits.hpp>

export module mcpplibs.mwrap.boost.numeric.interval;

export import mcpplibs.mwrap.boost.config;
export import mcpplibs.mwrap.boost.logic;
export import mcpplibs.mwrap.boost.type_traits;

#include "../generated/exports/numeric_interval.inc"
