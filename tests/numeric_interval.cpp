// mcpplibs.mwrap.boost.numeric.interval smoke — interval arithmetic with explicit policies
// NB: boost::numeric::interval<double> with default policies<> involves the
// rounded_math<double> explicit specialization; explicit policies (or integer
// intervals with exact rounding) are directly instantiable from the module face.
#include "test_assert.hpp"
import std;
import mcpplibs.mwrap.boost.numeric.interval;

int main() {
    namespace bn = boost::numeric;
    namespace il = boost::numeric::interval_lib;

    using exact_policy = il::policies<
        il::save_state_nothing<il::rounded_arith_exact<double>>,
        il::checking_base<double>>;
    using interval_t = bn::interval<double, exact_policy>;

    interval_t a(1.0, 2.0);
    interval_t b(3.0, 4.0);
    interval_t sum = a + b;
    assert(bn::lower(sum) == 4.0 && bn::upper(sum) == 6.0);
    assert(bn::width(sum) == 2.0);
    assert(bn::median(sum) == 5.0);
    assert(bn::in(5.0, sum));
    assert(!bn::zero_in(sum));

    interval_t h = bn::hull(a, b);
    assert(bn::lower(h) == 1.0 && bn::upper(h) == 4.0);
    return 0;
}
