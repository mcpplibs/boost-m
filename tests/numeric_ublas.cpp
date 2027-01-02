// mcpplibs.mwrap.boost.numeric.ublas smoke — vector & matrix linear algebra
#include "test_assert.hpp"
import std;
import mcpplibs.mwrap.boost.numeric.ublas;

int main() {
    namespace ub = boost::numeric::ublas;

    ub::vector<double> v(3, 1.0);
    ub::vector<double> w(3, 2.0);
    ub::vector<double> sum = v + w;
    assert(sum(0) == 3.0 && sum(1) == 3.0 && sum(2) == 3.0);
    assert(ub::inner_prod(v, w) == 6.0);

    ub::matrix<double> m(2, 2, 0.0);
    m(0, 0) = 1.0;
    m(0, 1) = 2.0;
    m(1, 0) = 3.0;
    m(1, 1) = 4.0;
    ub::vector<double> x(2);
    x(0) = 1.0;
    x(1) = 1.0;
    ub::vector<double> y = ub::prod(m, x);
    assert(y(0) == 3.0 && y(1) == 7.0);
    return 0;
}
