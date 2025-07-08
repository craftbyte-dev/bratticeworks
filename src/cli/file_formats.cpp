#include "file_formats.hpp"

namespace bw::cli {

std::string_view file_formats() {
    return R"(bratticeworks reads four kinds of file. In all of them a # starts a comment, blank
lines are ignored, and files saved on Windows, with or without a byte order mark, read the
same as any other. Rows of figures, such as fan points and barometer stations, may be
separated by commas as well as spaces, so they can be pasted from a spreadsheet.

NETWORK FILES are in sections, which may come in any order.

  [network]
  name = Beacon Hill colliery
  density = 1.18           the mean density of the mine air, kg/m3
  outside = 1.22           the density of the open air at the surface
  units = imperial         feet, cfm, inches of water and P.U.; metric if left out

  [junctions]
  DC-TOP   152  surface    a name, an elevation and, for a shaft top or portal, surface
  DC-PB   -368

  [fan main]
  file = curves/main-fan.txt   points from a fan curve file beside the network file,
  speed = 0.88                 run at a fraction of the speed the curve was drawn for
  degree = 3                   or list the points here, as in a fan curve file
  100  3800  800

  [airways]
  id  from  to  then any of:
    r=0.012              a resistance, N s2/m8
    k=0.012 or k=bolted  a friction factor, or one of the linings below
    l=450                the length, m
    section="rect 5x4"   rect WxH, arch WxH (height to the crown), circle D, area A per P
    area=18.5            the area alone, for velocities, when the shape is not known
    shock="bend 90 0.5"  bend DEG R/W, expansion A1 A2, contraction A1 A2, entry, exit,
                         obstruction AREA AIRWAY-AREA [DRAG]; may be repeated
    fan=main             the fan in the airway, blowing from -> to
    fixed=25             a quantity a regulator holds, m3/s
    density=1.13         the density of the air in the airway, for natural ventilation
    vmin=0.5 vmax=4      the slowest and fastest air allowed here, for check
    note="belt road"     printed beside the airway

  An airway's resistance is its r, plus the Atkinson resistance of k, l and section at the
  network's density, plus its shocks.

  Linings: concrete 0.004, shotcrete 0.0055, meshed 0.008, bolted 0.012, arches 0.014,
  irregular 0.016, conveyor 0.017, timbered 0.025, shaft 0.035, longwall 0.040.

FAN CURVE FILES hold the maker's points, one a line: quantity, fan pressure and optionally
shaft power. Settings come before the points.

  units = imperial         cfm, inches of water and horsepower
  degree = 3               of the fitted polynomial; 3 by default
  density = 1.2            the density the curve is drawn for
  100  3800  800

SURVEY FILES hold a pressure survey.

  [survey]
  name = North district    date = 2025-03-12    density = 1.18
  anemometer = 0.04 1.015  the offset and slope from the instrument's certificate
  observer = 0.4           the body area a moving traverse is corrected for, m2

  [base]                   the base barometer: time and pressure
  08:30  101870

  [stations]               barometer stations: name, elevation, pressure, and
  N1  -372  108224  17.5  14.0  10:20      optionally dry bulb, wet bulb and time

  [legs]
  airway  from  to  then drop= (a gauge reading, Pa; without it the barometer readings at
  the two stations are reduced), one of quantity=, velocity=, smoke=METRES/SECONDS or
  pitot=PA, and optionally l=, section= and density=.

CHANGES FILES list what-if changes for the scenario command, one a line:

  stop FAN | speed FAN RATIO | resistance AIRWAY R | scale AIRWAY FACTOR
  close AIRWAY [R] | unfix AIRWAY | reverse FAN [SHARE]
)";
}

}  // namespace bw::cli
