#include "user_project.hpp"
/** Everything a recording goes through before it is sung, with nothing playing. loads FILE STEREO SILENCE */
int main(int, char* argv[])
{
    Init();
    auto& piece = make_persistent<Piece>();
    const auto is = [](const char* what, bool ok) { std::cout << (ok ? "ok    " : "WRONG ") << what << "\n"; };
    piece.sing(vega.read_audio(argv[1]));
    is("the poem is found to hold 106 syllables", piece.sung.size() == 1 && piece.sung.back().all.size() == 106);
    piece.sing(vega.read_audio(argv[2]));
    const auto& stereo = piece.sung.back();
    const auto near = std::ranges::count_if(stereo.all, [&](const Syllable& s) { return std::ranges::any_of(piece.sung.front().all, [&](const Syllable& o) { return std::abs(1.0 * s.opens - 1.0 * o.opens) < 1500.0; }); });
    std::cout << stereo.all.size() << " syllables in 12 s of stereo at another rate, " << near << " where they were\n";
    is("a stereo file is read by its first channel", piece.sung.size() == 2 && near + 3 > std::ssize(stereo.all) && near > 20);
    piece.sing(vega.read_audio(argv[3]));
    is("silence is not sung", piece.sung.size() == 2);
    piece.sing(nullptr);
    is("neither is nothing", piece.sung.size() == 2);
    auto ring = create_ring(your_turn);
    const auto& voice = piece.sung.front().voice;
    for (size_t at = 0; at < seconds_to_samples(your_turn + 0.1); at += 512)
        ring->append_frames(std::span<const double>(voice).subspan(at, 512));
    piece.sing(ring->snapshot(seconds_to_samples(your_turn)));
    std::cout << piece.sung.back().all.size() << " syllables in what was heard, " << piece.sung.back().voice.size() / 48000.0 << " s\n";
    is("your own eight seconds are sung", piece.sung.size() == 3 && piece.sung.back().all.size() > 15);
    std::cout.flush();
    std::_Exit(0);
}
