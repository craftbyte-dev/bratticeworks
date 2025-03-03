# bratticeworks

Ventilation network planning for underground mines.

A mine's ventilation engineer keeps a model of every airway, door, regulator and fan
underground and asks it the same questions again and again: how much air reaches each
working place, what the main fan will run at, which regulator has to be set to what, and
what happens when a fan stops or a stopping is knocked out. bratticeworks is that model.

It is early work. The first pieces are the unit conversions between the metric figures
the library computes in and the imperial ones still found on older plans and fan curves.

## Building

bratticeworks needs a C++20 compiler and CMake 3.25.

    cmake -S . -B build
    cmake --build build
    ctest --test-dir build
