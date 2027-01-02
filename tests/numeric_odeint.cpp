// mcpplibs.mwrap.boost.numeric.odeint smoke — runge_kutta4 & integrate_const
#include "test_assert.hpp"
import std;
import mcpplibs.mwrap.boost.numeric.odeint;

int main() {
    namespace ode = boost::numeric::odeint;

    using state_t = std::array<double, 1>;
    state_t x{1.0};
    ode::runge_kutta4<state_t> stepper;
    auto rhs = [](const state_t& s, state_t& dxdt, double) { dxdt[0] = -s[0]; };
    stepper.do_step(rhs, x, 0.0, 0.1);
    assert(x[0] > 0.88 && x[0] < 0.91);

    state_t y{1.0};
    std::size_t steps = ode::integrate_const(stepper, rhs, y, 0.0, 1.0, 0.1);
    assert(steps == 10);
    assert(y[0] > 0.36 && y[0] < 0.38);
    return 0;
}
