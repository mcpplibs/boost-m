// mcpplibs.mwrap.boost.numeric — backwards-compatible aggregate facade that
// re-exports the four split Boost.Numeric sub-libraries. Each entity is owned
// by its sub-library module (one entity, one export owner).
export module mcpplibs.mwrap.boost.numeric;

export import mcpplibs.mwrap.boost.numeric.conversion;
export import mcpplibs.mwrap.boost.numeric.interval;
export import mcpplibs.mwrap.boost.numeric.odeint;
export import mcpplibs.mwrap.boost.numeric.ublas;
