# Hardware engineering — bloke

Apply the root `AGENTS.md` too. Use `hardware-design-plan` before CAD. `sri` owns fit, mechanical design, tolerances, assembly and manufacturability. `monet` independently reviews form, controls and ergonomics using real renders or photos. `developer` owns device interfaces and firmware; `infra` owns OS and recovery. Lead resolves conflicts and independently checks calculations.

## Evidence for each critical claim

- Assumed: estimate, consequence if wrong and the next check.
- Sourced: exact part revision, manufacturer drawing or datasheet reference.
- Calculated: inputs, units, arithmetic, tolerances and margin.
- Simulated: model revision, result, omitted geometry and limitations.
- Measured: physical part revision, method, units and observation.
- Validated: assembled device revision, test conditions, acceptance criterion and observed outcome.

State dependencies on assumptions. Geometry, software tests and renders cannot prove physical fit, safety or device behavior. Leave missing physical checks pending.

## Interface changes

State the change, affected owners, invalidated checks and smallest test. Check only relevant dimensions, tolerances, mated plugs and routing, pin/bus conflicts, power, thermal limits, display, controls, OS support and software behavior. Verify affected stack-ups, budgets and BOM totals. Keep editable CAD and check dimensions, interference and mesh integrity before calling an export printable. Record evidence by revision, not as a universal rule.

Escalate unresolved electrical, battery, charging, protection or child-safety concerns for qualified review. Require explicit approval before purchases, printing, fabrication, energizing or modifying hardware.
