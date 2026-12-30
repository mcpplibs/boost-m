// mcpplibs.mwrap.boost.numeric.conversion smoke — numeric_cast, bounds, converter
#include "test_assert.hpp"
import std;
import mcpplibs.mwrap.boost.numeric.conversion;

int main() {
    namespace bn = boost::numeric;

    // numeric_cast: in-range narrowing
    double d = 3.7;
    int i = boost::numeric_cast<int>(d);
    assert(i == 3);

    // bounds<T>
    assert(bn::bounds<int>::lowest() == std::numeric_limits<int>::lowest());
    assert(bn::bounds<int>::highest() == std::numeric_limits<int>::max());

    // positive_overflow thrown on out-of-range cast
    bool caught = false;
    try {
        (void)boost::numeric_cast<unsigned char>(1000);
    } catch (const bn::positive_overflow&) {
        caught = true;
    }
    assert(caught);

    // converter<T, S>
    using conv_t = bn::converter<int, double>;
    assert(conv_t::convert(42.0) == 42);
    return 0;
}
