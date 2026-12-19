# Specifications

Index of the project specifications. Written in English.
Specs describe **what** the product must do (behaviour, formats, thresholds). Architecture and coding rules stay in [`../agents.md`](../agents.md).

## Conventions

- One file per topic or user story, small and focused.
- Requirements have a stable ID (`REQ-<topic>-<nn>`) and are verifiable.
- Acceptance criteria are checkboxes. A box is ticked only after validation **on the board**, not after a successful build.
- Status values: `draft` (being discussed) â†’ `approved` (to implement) â†’ `implemented` (code done, not bench-validated) â†’ `validated` (tested on hardware).
- If code and spec disagree, do not pick silently: ask the user.
- Any behaviour change updates the matching spec in the same commit.

## Index

| ID | Title | Status |
|---|---|---|
| [US-001](US-001-single-csv-10hz.md) | Single CSV file logged at 10 Hz | implemented |
| [US-002](US-002-display-position-rotation.md) | Show GPS position and roll/pitch/heading on the screen | implemented |
| [US-003](US-003-attitude-angles-in-csv.md) | Roll, pitch and heading angles in the CSV | implemented |
