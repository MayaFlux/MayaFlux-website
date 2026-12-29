#include "user_project.hpp"
/** Recordings with somebody in them and with nobody, with nothing playing. loads VOICE SILENCE */
int main(int, char* argv[])
{
    Init();
    auto& here = make_persistent<Room>();
    int again = 0;
    const auto then = [&again] { ++again; };
    here.on.stop = [](int) { };
    here.takes(vega.read_audio(argv[2]), then);
    std::cout << (again == 0 && here.read.empty() ? "ok    " : "WRONG ") << "silence at first is not read\n";
    here.takes(vega.read_audio(argv[1]), then);
    here.on.words = &here.read.back();
    here.takes(vega.read_audio(argv[2]), then);
    std::cout << (again == 1 && here.read.size() == 1 ? "ok    " : "WRONG ") << "silence later: they go on with what they had\n";
    std::cout.flush();
    std::_Exit(0);
}
