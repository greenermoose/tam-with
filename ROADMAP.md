# tam-with roadmap

- **Current version:** 0.1.1

## Phase summary

| Phase | Name | Status | Plan |
| --- | --- | --- | --- |
| PH01 | Initial Qt 6, GTK 4, and EFL showcase and launcher | Done | [P01-toolkit-showcase.md](plans/P01-toolkit-showcase.md) |

## Phases and milestones

### Phase PH01: Initial Qt 6, GTK 4, and EFL showcase and launcher ([P01](plans/P01-toolkit-showcase.md))

- `0.1.0` — Native Qt 6, GTK 4, and EFL five-tab showcase apps, `tam-with` interactive rotate/all launcher for `tam-last`, plain `Makefile`, and smoke tests.
- `0.1.1` — Fixed EFL tab-switching `SIGSEGV` caused by `elm_object_item_data_set` overwriting the toolbar callback data pointer, and ensured Tab 4 canvas renders on reveal.

## How a milestone is done

A milestone is done when `make`, `make test`, and `make install` succeed cleanly, all three toolkit apps open and respond on `tam-pane` Wayland, and `work/WHATNOW` records the state.
