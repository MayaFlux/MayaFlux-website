#pragma once
/** One block for each ear, as the engine would ask for it. */
inline void hear(Air& air, std::vector<double>& left, std::vector<double>& right)
{
    air.network->process_batch(left.size());
    right.resize(left.size());
    std::ranges::copy(*air.network->get_output_block(0), left.begin());
    std::ranges::copy(*air.network->get_output_block(1), right.begin());
}
