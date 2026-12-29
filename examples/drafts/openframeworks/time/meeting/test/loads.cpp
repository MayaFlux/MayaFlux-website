#include "user_project.hpp"
/** Listening while they are on their way must not leave it waiting for them. */
int main(int, char* argv[])
{
    Init();
    auto& here = make_persistent<Place>();
    here.on.stop = [] { };
    here.on.live = [](const Leg&) { };
    here.takes(vega.read_audio(argv[1]));
    here.on.takes(here.said.back());
    here.press({ 0.5F, 0.5F });
    const bool waits = !here.on.done();
    here.listen();
    std::cout << (waits && here.on.done() ? "ok    " : "WRONG ") << "whoever listens is not waited for\n";
    std::cout.flush();
    std::_Exit(0);
}
