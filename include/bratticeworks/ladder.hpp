#pragma once

#include <vector>

/// Leakage between a pair of parallel airways: an intake and a return driven side by side to a
/// working face, with a stopping in every crosscut between them. The pressure difference across
/// the stoppings rises towards the mouth of the pair, and so does what they leak, so the air
/// reaching the face is a fraction of what enters the intake.
namespace bw::ladder {

/// A pair of airways with stoppings at regular crosscuts.
struct Ladder {
    int crosscuts = 0;       ///< stoppings between the mouth and the face
    double intake = 0;       ///< resistance of the intake between crosscuts, N s^2/m^8
    double return_side = 0;  ///< resistance of the return between crosscuts
    double stopping = 0;     ///< resistance of each stopping
    double face = 0;         ///< resistance of the face where the two meet
};

/// One crosscut, counted from the face.
struct Crosscut {
    int number = 0;              ///< 1 for the crosscut nearest the face
    double difference = 0;       ///< Pa between intake and return there
    double leakage = 0;          ///< m^3/s through the stopping
    double intake_quantity = 0;  ///< m^3/s in the intake just outbye of the crosscut
};

/// What the pair needs to deliver air to the face.
struct Result {
    double face_quantity = 0;
    double mouth_quantity = 0;    ///< m^3/s entering the intake at the mouth
    double mouth_difference = 0;  ///< Pa between intake and return at the mouth
    std::vector<Crosscut> crosscuts;

    /// The share of the air at the mouth that reaches the face.
    double efficiency() const { return mouth_quantity > 0 ? face_quantity / mouth_quantity : 0; }

    /// The resistance the pair presents at its mouth, mouth difference over quantity squared.
    double resistance() const;
};

/// Marches out from the face, which takes the quantity given, adding each crosscut's leakage.
/// Throws bw::InputError for resistances or a count that cannot be built.
Result solve(const Ladder& ladder, double face_quantity);

}  // namespace bw::ladder
