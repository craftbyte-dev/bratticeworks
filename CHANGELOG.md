# Changelog

## 0.2.0

- Newton's method beside Hardy Cross, settling large networks in a handful of passes.
- Scenarios: stop, slow or reverse a fan, change, scale or close an airway, free a fixed
  quantity, with the regulators left as set, and a comparison across reversed airways.
- Sensitivity of an airway's air to every other airway's resistance.
- Surveys: barometer reduction with base drift, traverses, smoke and pitot readings, station
  balances, and calibration of a network from a survey with the calibrated network written
  back out.
- Checks before solving for fans installed nowhere, lost junctions, short circuits and
  duplicated airways; per airway velocity limits.
- Imperial network files and tables, fan curves from their own files, fans at a set speed,
  rows pasted from spreadsheets.
- New commands: summary, schematic, sensitivity, calibrate, mix, air, ladder, size, duct,
  methane, diesel and fumes, and help files.
- Every JSON document names the version that wrote it.

## 0.1.0

- Networks of junctions, airways and fans solved by Hardy Cross over a least resistance
  spanning tree, with fixed quantities, regulators and natural ventilation.
- Airway sections, the Atkinson equation, shock losses and the lining table.
- Fan curves by least squares and the fan laws.
- The solve, check, fan and survey commands, with JSON and CSV output.
