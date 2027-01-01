import std;
import mcpplibs.mwrap.boost.cobalt;

boost::cobalt::task<int> answer() {
    co_return 42;
}

int main() {
    return boost::cobalt::run(answer()) == 42 ? 0 : 1;
}
