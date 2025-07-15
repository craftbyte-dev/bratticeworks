#include "bratticeworks/cli.hpp"

#include <array>
#include <format>
#include <string_view>

#include "args.hpp"
#include "bratticeworks/error.hpp"
#include "bratticeworks/version.hpp"
#include "commands.hpp"
#include "file_formats.hpp"

namespace bw::cli {

namespace {

constexpr std::array<Command, 17> commands{{
    {"air", "work out the state of the air from a psychrometer",
     "bratticeworks air --dry C [--wet C | --humidity PCT] [--pressure PA] [--depth M ...]",
     "Prints the humidity, moisture content, density and enthalpy of the air from a barometer\n"
     "reading and the dry and wet bulbs, or the relative humidity. With a depth it follows\n"
     "the air down a shaft to the foot.\n\n"
     "  --dry C            the dry bulb temperature\n"
     "  --wet C            the wet bulb temperature\n"
     "  --humidity PCT     the relative humidity, instead of the wet bulb\n"
     "  --pressure PA      the barometric pressure; 101325 by default\n"
     "  --depth M          follow the air this far down a shaft\n"
     "  --bottom-dry C     the dry bulb measured at the foot; otherwise the air is taken as\n"
     "                     compressed without gaining heat from the walls\n"
     "  --gradient K/100M  the geothermal gradient, to print the virgin rock temperature\n"
     "  --surface-rock C   the rock temperature just below the surface; the dry bulb if not\n"
     "                     given\n",
     air_command},
    {"calibrate", "bring a network into line with a pressure survey",
     "bratticeworks calibrate [--write FILE] NETWORK SURVEY",
     "Replaces the resistance of each airway the survey measured with what its leg reduced\n"
     "to, at the density of the airway's air, then solves the calibrated network and sets the\n"
     "quantities it gives beside those the survey measured. Legs are matched to airways by id\n"
     "and by the junctions at their ends; legs across a fan are left out.\n\n"
     "  --write FILE   write the calibrated network as a network file\n",
     calibrate_command},
    {"check", "look over a network and its solution for trouble",
     "bratticeworks check [--min-velocity M/S] [--max-velocity M/S] [--min-efficiency PCT] "
     "[--json] NETWORK",
     "Looks over the network for fans installed nowhere, junctions nothing reaches, airways\n"
     "with no resistance and airways entered twice. Unless one of those makes the network\n"
     "meaningless to solve, solves it and reports airways too slow or too fast, airways that\n"
     "carry almost nothing or run backwards, dead ends, fans stalled or off their curves, fixed\n"
     "quantities that need a booster, and air recirculating round a loop that never reaches\n"
     "the surface. Exits with 3 when there is a warning or a problem and 1 when the network\n"
     "cannot be read or solved.\n\n"
     "  --min-velocity M/S   slowest air allowed where an airway's area is known; 0.25\n"
     "  --max-velocity M/S   fastest air allowed; 6\n"
     "  --min-efficiency PCT a fan less efficient than this is warned about; 50\n"
     "  --json               write the findings as JSON\n",
     check_command},
    {"diesel", "work out the air a diesel fleet needs",
     "bratticeworks diesel [--per-kw M3/S] [--weighted] KW...",
     "Adds up the rated power of the engines working in a split and multiplies it by the air\n"
     "the regulations ask for each kW.\n\n"
     "  --per-kw M3/S   air for each kW of rated power; 0.06 by default\n"
     "  --weighted      count the largest engine in full, the next at 75% and the rest at 50%\n",
     diesel_command},
    {"duct", "work out the duty of an auxiliary fan and its duct",
     "bratticeworks duct --length M --diameter M (--face M3/S | --fan CURVE) [OPTIONS]",
     "Follows the air from the fan down a forcing duct to a blind heading, joint by joint,\n"
     "with what each joint leaks. Given the air the face needs it finds the fan's duty; given\n"
     "a fan curve it finds what reaches the face.\n\n"
     "  --length M        the duct's length from the fan to the outlet\n"
     "  --diameter M      its diameter\n"
     "  --face M3/S       the air the face needs\n"
     "  --fan CURVE       a fan curve file to drive the duct with instead\n"
     "  --k KG/M3         the duct's friction factor; 0.0037 by default\n"
     "  --joints M        the distance between joints; 10 by default\n"
     "  --leakage M3/S    what 100 m of duct leaks at 1000 Pa; none by default\n"
     "  --density KG/M3   the density of the air; 1.2 by default\n"
     "  --every M         the step of the table along the duct; 50 by default\n",
     duct_command},
    {"fan", "fit a fan curve and find its duty",
     "bratticeworks fan [--resistance R] [--duty Q:P] [--speed RATIO] [--density KG/M3] "
     "[--series CURVE | --parallel CURVE] [--json] CURVE",
     "Fits the manufacturer's points of a fan curve, one a line as quantity, pressure and\n"
     "optionally shaft power, and prints the fitted curve across them with the stall point\n"
     "at the peak of the pressure. Exits with 3 when the fan cannot meet the resistance.\n\n"
     "  --resistance R     find where the fan meets a system of R Ns2/m8\n"
     "  --duty Q:P         find the speed at which the fan passes Q m3/s at P Pa\n"
     "  --speed RATIO      run the fan at this fraction of the speed of its curve\n"
     "  --density KG/M3    run the fan in air of this density\n"
     "  --series CURVE     add a second fan in the same airway, pressures adding\n"
     "  --parallel CURVE   add a second fan beside the first, quantities adding\n"
     "  --json             write the curve and the answers as JSON\n",
     fan_command},
    {"fumes", "time how long blasting fumes take to clear",
     "bratticeworks fumes --volume M3 --quantity M3/S --start PPM --target PPM [--every MIN]",
     "Treats the heading as perfectly mixed, so the fumes fall away exponentially with the\n"
     "air that sweeps it, and prints the time to the re-entry concentration with the\n"
     "concentration along the way.\n\n"
     "  --volume M3      the volume of the heading the fumes fill\n"
     "  --quantity M3/S  the air reaching the face\n"
     "  --start PPM      the concentration just after the blast\n"
     "  --target PPM     the concentration at which people may go back in\n"
     "  --every MIN      the step of the table; 5 minutes by default\n",
     fumes_command},
    {"ladder", "work out the leakage through stoppings between an intake and return",
     "bratticeworks ladder --crosscuts N --intake R --return R --stopping R --face R "
     "--quantity M3/S [--all]",
     "Follows the air out from a face along a pair of parallel airways with a stopping in each\n"
     "crosscut, adding what each stopping leaks, and prints the air the intake must carry at\n"
     "the mouth for the face to get its quantity.\n\n"
     "  --crosscuts N    stoppings between the mouth and the face\n"
     "  --intake R       resistance of the intake from one crosscut to the next\n"
     "  --return R       the same for the return\n"
     "  --stopping R     resistance of each stopping\n"
     "  --face R         resistance of the face where the two meet\n"
     "  --quantity M3/S  the air the face needs\n"
     "  --all            print every crosscut, not only every fifth\n",
     ladder_command},
    {"methane", "work out the air that dilutes a methane emission",
     "bratticeworks methane --emission M3/S [--limit PCT] [--intake PCT] [--width M --velocity "
     "M/S]",
     "Prints the air that holds an emission of methane to its limit given what the intake air\n"
     "already carries, and with a width and velocity the layering number of the roof. Exits\n"
     "with 3 when the gas would lie in a layer.\n\n"
     "  --emission M3/S  the methane given off\n"
     "  --limit PCT      the most the return may carry; 1% by default\n"
     "  --intake PCT     what the intake already carries; none by default\n"
     "  --width M        the width of the roof the gas feeds into\n"
     "  --velocity M/S   the air velocity along it\n",
     methane_command},
    {"mix", "work out the air where airstreams meet",
     "bratticeworks mix --stream Q:DRY:WET --stream Q:DRY:WET... [--pressure PA]",
     "Mixes airstreams as they meet at a junction, adding their dry air, moisture and heat by\n"
     "mass, and prints the temperatures, moisture and density of the air that leaves.\n\n"
     "  --stream Q:DRY:WET  a stream's quantity, dry bulb and wet bulb; give two or more\n"
     "  --pressure PA       the barometric pressure at the junction; 101325 by default\n",
     mix_command},
    {"scenario", "see where the air goes when something changes",
     "bratticeworks scenario [--change CHANGE]... [--changes FILE] [--all] [--json | --csv] "
     "NETWORK",
     "Solves the network, leaves every regulator at the opening it was set to, makes the\n"
     "changes and solves again. Prints the airways whose air moved, the fans before and after\n"
     "and anything the check finds in the new state, and exits with 3 when that is a problem.\n"
     "A change is one of:\n\n"
     "  stop FAN               the fan stops; its airway keeps its own resistance\n"
     "  speed FAN RATIO        the fan runs at a fraction of its speed\n"
     "  resistance AIRWAY R    the airway takes a new resistance\n"
     "  scale AIRWAY FACTOR    the airway's resistance is multiplied\n"
     "  close AIRWAY [R]       a stopping is built across it, 500 Ns2/m8 unless given\n"
     "  unfix AIRWAY           its regulator is taken out\n"
     "  reverse FAN [SHARE]    the fan runs backwards, giving a share of its air; 0.6\n\n"
     "  --change CHANGE       a change; may be given more than once\n"
     "  --changes FILE        a file of changes, one a line\n"
     "  --threshold PCT       the smallest change worth printing; 5 by default\n"
     "  --all                 print every airway\n"
     "  --json                write every airway before and after, the fans and the findings\n"
     "                        as JSON\n"
     "  --csv                 write every airway before and after as comma separated values\n",
     scenario_command},
    {"schematic", "draw the network as a Graphviz graph",
     "bratticeworks schematic [--unsolved] [--down] [--out FILE] NETWORK",
     "Writes the network as a DOT graph for Graphviz to lay out: junctions as nodes with the\n"
     "surface ones boxed, and airways as arrows the way the air goes, heavier the more they\n"
     "carry. Fans are red and regulated airways blue; airways carrying nothing are dashed.\n"
     "Render it with, for example, dot -Tsvg.\n\n"
     "  --unsolved   draw the airways as they were entered, without solving\n"
     "  --down       lay the graph out down the page rather than across it\n"
     "  --out FILE   write the graph to a file instead of standard output\n",
     schematic_command},
    {"sensitivity", "rank the airways by how much they move the air in one",
     "bratticeworks sensitivity --target AIRWAY [--top N] NETWORK",
     "Solves the network, leaves every regulator at its setting, then raises each airway's\n"
     "resistance by 1% in turn and prints the airways that move the target's air the most:\n"
     "the change in m3/s and the percentage change for each percent of resistance. The\n"
     "top of the list is where work on an airway pays off for the target.\n\n"
     "  --target AIRWAY   the airway whose air matters\n"
     "  --top N           how many airways to print; 10 by default\n",
     sensitivity_command},
    {"size", "find the airway size of least yearly cost",
     "bratticeworks size --quantity M3/S [OPTIONS]",
     "Weighs the excavation of an airway, spread over its life with interest, against the\n"
     "power the fans draw to push the air through it, and prints the area that costs least\n"
     "each year with the cost of sizes either side of it.\n\n"
     "  --quantity M3/S    the air the airway carries\n"
     "  --length M         its length; 1000 by default, which does not change the answer\n"
     "  --k K|LINING       its friction factor or lining; bolted by default\n"
     "  --shaft            a circular shaft or raise rather than a rectangular drive\n"
     "  --aspect RATIO     width over height of a drive; 1 by default\n"
     "  --excavation COST  per m3 of rock taken out; 80 by default\n"
     "  --interest PCT     a year; 8 by default\n"
     "  --years N          the life of the airway; 15 by default\n"
     "  --energy COST      per kWh; 0.12 by default\n"
     "  --hours H          the fans run each year; 8760 by default\n"
     "  --efficiency PCT   of the fans; 70 by default\n",
     size_command},
    {"solve", "work out how the air divides through a network",
     "bratticeworks solve [--junctions] [--meshes] [--imperial] [--newton] [--json | --csv] "
     "NETWORK",
     "Distributes the air through every airway by the Hardy Cross method and prints each\n"
     "airway's quantity, velocity and pressure drop, the duty of every fan and the regulator\n"
     "each fixed quantity needs, with the opening to cut where the airway's section is known,\n"
     "or the booster it would need where the split is too stiff.\n"
     "Where the air in the shafts differs in density from the outside air, the natural\n"
     "ventilation pressure around each mesh is printed as well.\n\n"
     "  --junctions   also print the pressure at each junction against the outside air\n"
     "  --meshes      also print each mesh the solver worked round and how closely it balances\n"
     "  --imperial    print kcfm, fpm, inches of water, practical units, feet and hp\n"
     "  --newton      correct every mesh at once by Newton's method, which settles in a\n"
     "                few passes on a large network\n"
     "  --json        write the airways, fans, junctions and natural ventilation as JSON\n"
     "  --csv         write the airway table, or with --junctions the junction table, as\n"
     "                comma separated values\n",
     solve_command},
    {"summary", "sum up a solved network on one page", "bratticeworks summary NETWORK",
     "Solves the network and prints its size, the air taken in from the surface, the power\n"
     "the fans give the air and where it goes, in the airways and at the regulators, and for\n"
     "a mine with one main fan its resistance and equivalent orifice.\n",
     summary_command},
    {"survey", "reduce a pressure survey to resistances",
     "bratticeworks survey [--airways] [--tolerance PCT] [--json | --csv] SURVEY",
     "Reduces each leg of a gauge and tube or barometer survey to its resistance, at the\n"
     "density it was measured in and at standard density, and to the friction factor of the\n"
     "Atkinson equation where its length and section were measured. Then checks that the\n"
     "quantities balance at every station where legs meet, and exits with 3 when one is out\n"
     "by more than the tolerance.\n\n"
     "  --airways         print the legs as airway lines for a network file instead\n"
     "  --tolerance PCT   how far a station may be out of balance; 5 percent by default\n"
     "  --json            write the legs and the balances as JSON\n"
     "  --csv             write the legs as comma separated values\n",
     survey_command},
}};

void print_usage(std::ostream& out) {
    out << "usage: bratticeworks COMMAND [OPTIONS] FILE\n\ncommands:\n";
    for (const auto& c : commands) {
        out << std::format("  {:<12}{}\n", c.name, c.summary);
    }
    out << "\nRun 'bratticeworks COMMAND --help' for the options of a command and\n"
           "'bratticeworks help files' for the files it reads.\n";
}

}  // namespace

int run(const std::vector<std::string>& words, std::istream& in, std::ostream& out,
        std::ostream& err) {
    if (words.empty()) {
        print_usage(err);
        return 2;
    }
    const std::string& name = words[0];
    if (name == "help" || name == "--help" || name == "-h") {
        if (words.size() > 1 && words[1] == "files") {
            out << file_formats();
            return 0;
        }
        if (words.size() > 1) {
            for (const auto& c : commands) {
                if (c.name == words[1]) {
                    out << "usage: " << c.usage << "\n\n" << c.details;
                    return 0;
                }
            }
            err << "bratticeworks: no help for '" << words[1] << "', which is not a command\n";
            print_usage(err);
            return 2;
        }
        print_usage(out);
        return 0;
    }
    if (name == "--version") {
        out << "bratticeworks " << bw::version << '\n';
        return 0;
    }
    for (const auto& c : commands) {
        if (c.name != name) {
            continue;
        }
        Args args(std::vector<std::string>(words.begin() + 1, words.end()));
        Streams io{in, out};
        try {
            if (args.flag("help")) {
                out << "usage: " << c.usage << "\n\n" << c.details;
                return 0;
            }
            return c.run(args, io);
        } catch (const UsageError& e) {
            err << "bratticeworks " << c.name << ": " << e.what() << "\nusage: " << c.usage << '\n';
            return 2;
        } catch (const InputError& e) {
            err << "bratticeworks " << c.name << ": " << e.what() << '\n';
            return 1;
        }
    }
    err << "bratticeworks: unknown command '" << name << "'\n";
    print_usage(err);
    return 2;
}

}  // namespace bw::cli
