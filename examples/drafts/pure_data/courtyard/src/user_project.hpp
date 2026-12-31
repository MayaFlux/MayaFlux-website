#include "score.hpp"

void settings()
{
}

void compose()
{
    auto& courtyard = make_persistent<Courtyard>();
    auto& score = make_persistent<EventChain>(get_scheduler(), "score");

    write(score, courtyard);
    score.start();
}
