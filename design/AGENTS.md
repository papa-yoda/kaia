# Hardware engineering — kaia

Apply the root `AGENTS.md` too. Use `hardware-design-plan` before CAD. `sri` owns fit, mechanical design, tolerances, assembly and manufacturability. `monet` independently reviews form, controls and ergonomics using real renders or photos. `developer` owns device interfaces and firmware; `infra` owns OS and recovery. Lead resolves conflicts and independently checks calculations.

## Evidence for each critical claim

- Assumed: estimate, consequence if wrong and the next check.
- Sourced: exact part revision, manufacturer drawing or datasheet reference.
- Calculated: inputs, units, arithmetic, tolerances and margin.
- Simulated: model revision, result, omitted geometry and limitations.
- Measured: physical part revision, method, units and observation.
- Validated: assembled device revision, test conditions, acceptance criterion and observed outcome.

State dependencies on assumptions. Geometry, software tests and renders cannot prove physical fit, safety or device behavior. Leave missing physical checks pending.

## Wiring plans

Bench and build wiring lives as WireViz YAML in `design/wiring/`. The YAML is the editable source; `design/wiring/build/` holds untracked renders (`bash scripts/wiring.sh [name]`). A KiCad 10 schematic of the bench connections is in `design/schematic/kaia.kicad_sch` (ERC clean, 0 violations); it mirrors the YAML and is not a source of wiring changes until edited there first.

- Change connections only in the YAML, then re-render and check the PNG/SVG against the physical board, connector orientation and pin numbering.
- Keep diagrams compact: list only the connected pins, named by signal, and skip full pinouts or physical row placement unless asked.
- Treat pin numbers, voltage and current as critical claims: cite the drawing or photo in `design/SOURCES.md` and update `design/HARDWARE.md` when the plan changes. Mark unconfirmed physical order or pinout as Assumed.
- A diagram is not approval to wire or energize anything. Keep power limits in view — the SPH0645 and one 1 W speaker draw from the ESP32 USB 5 V supply — and get review before powering.

## Interface changes

State the change, affected owners, invalidated checks and smallest test. Check only relevant dimensions, tolerances, mated plugs and routing, pin/bus conflicts, power, thermal limits, display, controls, OS support and software behavior. Verify affected stack-ups, budgets and BOM totals. Keep editable CAD and check dimensions, interference and mesh integrity before calling an export printable. Record evidence by revision, not as a universal rule.

Escalate unresolved electrical, battery, charging, protection or child-safety concerns for qualified review. Require explicit approval before purchases, printing, fabrication, energizing or modifying hardware.
