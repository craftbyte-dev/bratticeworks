#include "bratticeworks/ladder.hpp"

#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"

namespace bw::ladder {

double Result::resistance() const {
    return mouth_quantity > 0 ? mouth_difference / (mouth_quantity * mouth_quantity) : 0;
}

Result solve(const Ladder& l, double face_quantity) {
    if (l.crosscuts < 0) {
        throw InputError(std::format("a pair of airways cannot have {} crosscuts", l.crosscuts));
    }
    if (!(l.intake >= 0) || !(l.return_side >= 0) || !(l.face > 0)) {
        throw InputError(
            "the intake and return resistances must be zero or more and the face's "
            "positive");
    }
    if (l.crosscuts > 0 && !(l.stopping > 0)) {
        throw InputError(
            std::format("a stopping's resistance must be positive, not {}", l.stopping));
    }
    if (!(face_quantity > 0)) {
        throw InputError(std::format("the face needs a positive quantity, not {}", face_quantity));
    }
    Result r;
    r.face_quantity = face_quantity;
    double q = face_quantity;
    double dp = l.face * q * q;
    for (int c = 1; c <= l.crosscuts; ++c) {
        // Out by one panel: the air in the intake and return both lose their drop.
        dp += (l.intake + l.return_side) * q * q;
        double leak = std::sqrt(dp / l.stopping);
        q += leak;
        r.crosscuts.push_back({c, dp, leak, q});
    }
    // The last panel, from the outermost crosscut to the mouth.
    dp += (l.intake + l.return_side) * q * q;
    r.mouth_quantity = q;
    r.mouth_difference = dp;
    return r;
}

}  // namespace bw::ladder
