#pragma once
// Cheap pruning before the pair search. Speed only: the prefilter must never
// reject a pair that search_block would accept.
//
// Anchor candidates. Every valid line of length L has
//     h_ref - terrain(mid) > required_mid_drop(L)
// where h_ref <= anchor(p) for both anchors p, and the midpoint pixel lies
// within L/2 (+1 px for rounding) of p. The length range is split into bands
// [L_k, L_k+1]. For a line in band k, required_mid_drop(L) >= min_required_mid_drop(L_k, L_k+1)
// and the midpoint is within L_k+1 / 2 (+1 px), so both anchors satisfy
//     anchor(p) - (min terrain in the square of that radius around p)
//         > min_required_mid_drop(L_k, L_k+1)
// Bit k of a pixel is set when it satisfies this for band k.

#include <cstdint>

#include "hl_model.hpp"
#include "params.hpp"
#include "raster.hpp"
#include "search.hpp"

namespace hlf {

// Minimum over the (2 radius + 1)^2 square around each pixel; NaN is ignored
// (all NaN gives NaN). The square is cut off at the raster border.
Raster<float> min_filter(const Raster<float>& in, int radius);

struct AnchorCandidates {
    static constexpr int bands = 8;   // one bit per band
    double min_length_m = 0;
    double max_length_m = 0;
    Raster<uint8_t> mask;             // bit k: pixel can anchor a line in band k

    // Bit of the band containing length L (L within [min_length_m, max_length_m]).
    uint8_t band_bit(double L) const {
        int k = static_cast<int>((L - min_length_m) / (max_length_m - min_length_m) * bands);
        k = k < 0 ? 0 : k >= bands ? bands - 1 : k;
        return static_cast<uint8_t>(1u << k);
    }
};

AnchorCandidates anchor_candidates(const SearchRasters& s, const SearchParams& sp, const LineModel& model);

}  // namespace hlf
