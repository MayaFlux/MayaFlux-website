#include "user_project.hpp"
#include "MayaFlux/Buffers/BufferManager.hpp"
#include "MayaFlux/Buffers/Root/RootAudioBuffer.hpp"
#include "MayaFlux/Nodes/NodeGraphManager.hpp"
/** Runs it as the engine does, one channel after the other, with nothing playing. */
int main(int, char* argv[])
{
    Init();
    auto& piece = make_persistent<Piece>();
    piece.choir.air.open();
    piece.sing(vega.read_audio(argv[1]));
    const auto is = [](const char* what, bool ok) { std::cout << (ok ? "ok    " : "WRONG ") << what << "\n"; };
    constexpr uint32_t block = 512;
    double sums[2] {}, apart = 0.0, wrong = 0.0;
    size_t sizes = 0;
    for (int b = 0; b < 48000 * 30 / block; ++b) {
        std::array<std::vector<double>, 2> heard;
        for (uint32_t side : { 0U, 1U }) {
            get_buffer_manager()->process_channel(Buffers::ProcessingToken::AUDIO_BACKEND, side, block);
            heard[side] = get_root_audio_buffer(side).get_data();
            for (const auto& one : get_node_graph_manager()->process_audio_networks(Nodes::ProcessingToken::AUDIO_RATE, block, side))
                for (size_t i = 0; i < one.size(); ++i)
                    heard[side][i] += one[i];
        }
        const auto& net = *piece.choir.air.network;
        for (uint32_t side : { 0U, 1U }) {
            const auto out = *net.get_output_block(side);
            sizes += out.size() == block;
            for (size_t i = 0; i < block; ++i) {
                sums[side] += heard[side][i] * heard[side][i];
                wrong = std::max(wrong, std::abs(heard[side][i] - out[i]));
            }
        }
        for (size_t i = 0; i < block; ++i)
            apart += std::pow(heard[0][i] - heard[1][i], 2);
        get_scheduler()->process_token(Vruta::ProcessingToken::SAMPLE_ACCURATE, block);
    }
    std::cout << std::format("left {:.4f} right {:.4f} apart {:.4f}, at most {:.6f} from what the network made\n", std::sqrt(sums[0] / 1.44e6), std::sqrt(sums[1] / 1.44e6), std::sqrt(apart / 1.44e6), wrong);
    is("both ears hear it", sums[0] > 10.0 && sums[1] > 10.0);
    is("they do not hear the same", apart > 5.0);
    is("each hears its own output, of the same block", wrong < 1e-6);
    std::cout.flush();
    std::_Exit(0);
}
