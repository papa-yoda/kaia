# Working agreements — kaia

Project: `kaia` · hardware. Current release: **v0.1, locked** — the USB-powered bench prototype (see `PRODUCT.md`). Start with `PRODUCT.md` and `README.md`. Deliver one useful path, check it and its main failure case, then pause for feedback. Keep decisions in the owning file and document actual setup, run, test and build commands as they become available.

Keep `PRODUCT.md` concise, non-technical and easy to read. Describe the experience in everyday language; keep engineering details in the design notes.

## Ownership and learning

- Lead: coordinate affected owners, one writer per path, verify evidence independently. Pass the project slug and relevant decisions, not transcripts. Use `developer` for software, firmware and tests; `infra` for OS, provisioning, monitoring, recovery and releases; `monet` for design and independent visual, interaction and accessibility review. Provide actual desktop/mobile captures or physical renders as applicable. Return fixes to the owner and recheck.
- Classify verified team runs under `kaia` by actual discipline, not model. Record failure causes only when known. Keep reusable techniques role-specific, approved decisions shared with `project:kaia`, and revision-specific evidence here. Never save secrets, private records or raw transcripts in team memory.

## Software, when applicable

- Follow `new-homelab-app` and the shared standard in `app-alignment` (reference only). Reuse existing capabilities. Prefer static HTML/CSS/JS for simple pages, one full-stack TypeScript/Next.js app for substantial interaction, or Python for automation with FastAPI only when needed. Consider existing n8n for workflows. Prefer SQLite for ordinary local persistence. Do not force a web stack onto firmware, utilities or mechanical work.
- Use a supported runtime, one package manager and lockfile per ecosystem. Prefer npm with test/lint scripts, or uv, pytest and Ruff with executable `scripts/test` and `scripts/lint` as appropriate. Prove changes with isolated fixtures, focused tests, lint, formatting and relevant integration checks. Never use live user data in tests.
- Validate inputs and configuration. Keep secrets and generated output outside Git; only secret-free examples. Separate development from production. For hosted apps keep Compose and immutable image pins in the homelab repo, not here. Never deploy source or edit generated production config in place. Use internal Traefik HTTPS only if needed. Verify health, monitoring, backup, restore and rollback before release. Local-only tools need no server or exposure.
- Obtain explicit approval before deployment, publication, migration, destructive work or privilege/exposure changes.

For any physical or cross-discipline decision, read `design/AGENTS.md`, `design/HARDWARE.md` and `design/SOURCES.md` first. Route mechanical work to `sri`; separate simulation from target-device validation. Wiring plans are WireViz YAML in `design/wiring/`, rendered with `bash scripts/wiring.sh`; a KiCad schematic of the bench connections lives in `design/schematic/`.
