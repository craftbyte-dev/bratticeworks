# bratticeworks

Ventilation network planning for underground mines.

A mine's ventilation engineer keeps a model of every airway, door, regulator and fan
underground, and asks it the same questions again and again: how much air reaches each
working place, what the main fan will run at, which regulator has to be set to what, and
what happens when a fan stops or a stopping is knocked out. bratticeworks is that model,
with the surveys that keep it honest and the calculations that go with it.

## What it does

- **Network solving** by Hardy Cross or Newton's method over the fundamental meshes of a
  least resistance spanning tree, with fans on fitted curves, fixed quantities held by
  regulators, and natural ventilation from the density of the air in each shaft.
- **Results**: quantity, velocity and pressure drop in every airway, the pressure at every
  junction against the outside air, each fan's duty, power and efficiency, the regulator
  each fixed quantity needs and the opening to cut for it, or the booster it would need.
- **Checks** before and after solving: slow or fast air against usual or per airway limits,
  dead ends, stalled fans, recirculation round a loop that never reaches the surface, fans
  installed nowhere and airways entered twice.
- **What if**: stop, slow or reverse a fan, open a door, build a stopping, with the
  regulators left as set, and see where the air goes. Rank the airways by how much they move
  the air in one that matters.
- **Surveys**: gauge and tube or barometer pressure surveys with base drift, station
  densities from the hygrometer, quantities from anemometer traverses, smoke or pitot tubes,
  the closure at every station, and calibration of the network from what was measured.
- **Airways**: sections, the Atkinson equation with a table of linings, shock losses for
  bends, area changes, entries, exits and obstructions, and the most economic size to drive.
- **Fans**: least squares curves, the fan laws, series and parallel pairs, the speed for a
  duty, and auxiliary fans on leaky ducts.
- **Air**: psychrometry, mixing of airstreams, autocompression down a shaft, virgin rock
  temperature, methane and diesel dilution, the methane layering number, blasting fume
  clearance and leakage through the stoppings between an intake and its return.
- **Files**: metric or imperial network files, fan curves pasted from a spreadsheet, and
  output as tables, JSON, comma separated values or a Graphviz schematic.

## Building

bratticeworks needs a C++20 compiler and CMake 3.25. It has no dependencies; the tests use
Catch2, which CMake fetches.

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ctest --test-dir build

## Using it

    bratticeworks solve examples/beacon-hill/beacon-hill.ini
    bratticeworks solve --junctions --meshes examples/beacon-hill/beacon-hill.ini
    bratticeworks check examples/beacon-hill/beacon-hill.ini
    bratticeworks summary examples/beacon-hill/beacon-hill.ini
    bratticeworks scenario --changes examples/beacon-hill/scenarios/main-fan-stops.txt examples/beacon-hill/beacon-hill.ini
    bratticeworks sensitivity --target FACE examples/beacon-hill/beacon-hill.ini
    bratticeworks survey examples/beacon-hill/march-2025-survey.ini
    bratticeworks calibrate examples/beacon-hill/beacon-hill.ini examples/beacon-hill/march-2025-survey.ini
    bratticeworks schematic --out mine.dot examples/beacon-hill/beacon-hill.ini
    bratticeworks fan --resistance 0.04 examples/beacon-hill/curves/main-fan.txt
    bratticeworks solve --imperial examples/kestrel/kestrel.ini
    bratticeworks duct --length 400 --diameter 0.9 --leakage 0.05 --fan examples/kestrel/curves/aux-fan.txt
    bratticeworks air --dry 4.5 --wet 3 --pressure 101870 --depth 520
    bratticeworks mix --stream 30:10:7 --stream 10:30:25
    bratticeworks methane --emission 0.35 --width 5 --velocity 2
    bratticeworks diesel --weighted 250 180 120
    bratticeworks fumes --volume 1200 --quantity 6 --start 2000 --target 25
    bratticeworks size --quantity 100
    bratticeworks ladder --crosscuts 12 --intake 0.002 --return 0.003 --stopping 50 --face 0.05 --quantity 20

`bratticeworks help COMMAND` lists a command's options and `bratticeworks help files`
describes every file it reads. Commands exit with 0 when all is well, 1 when an input
cannot be read or a network cannot be solved, 2 for a command line that cannot be run and
3 when they found something to look at.

## A network file

    [network]
    name = Holme Moss
    density = 1.18

    [junctions]
    DC-TOP    0  surface
    UC-TOP    0  surface
    PB     -400
    RET    -400

    [fan main]
    file = curves/main-fan.txt

    [airways]
    down  DC-TOP PB      k=0.02 l=400 section="circle 7.3" shock=entry
    west  PB     RET     k=bolted l=1200 section="rect 5x4"
    east  PB     RET     k=longwall l=250 section="area 16 per 18" fixed=60
    up    RET    UC-TOP  r=0.01 fan=main

## Examples

`examples/beacon-hill` is a two shaft colliery with a longwall district, a development
district on auxiliary fans and the natural ventilation of a cold downcast and a warm
upcast, with its main fan curve, a pressure survey of the north district and the scenarios
a ventilation officer plans for. `examples/kestrel` is a decline mine with a fresh air
raise, in imperial units, with a raise fan and an auxiliary fan. CI runs every command
over them.

## Method and accuracy

The solver stops when no mesh correction exceeds a millionth of a cubic metre a second;
Kirchhoff's laws are checked over hundreds of random networks in the tests. Friction factors
are quoted at 1.2 kg/m3 and scaled to the density of the air. Psychrometry follows the
Magnus form and the aspirated psychrometer equation, good to a fraction of a percent over
mine temperatures. Fan curves are least squares polynomials of the maker's points; outside
those points they are extrapolated and the checks say so.
