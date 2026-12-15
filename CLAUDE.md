# ESP32 Phone Agent

One ESP32-S3 board that lets an AI agent see and tap any phone, iPhone or Android, like a person. Built on
[ESP32 iPhone Agent by Henry Yuan](https://github.com/onehumanbeing/esp32-iphone-agent) (MIT).

Maintainers may keep private agent routing in `CLAUDE.local.md` (git-ignored).

## Where things live
| Path | Holds |
|---|---|
| `CONTEXT.md` | What the system is, and the MIT-only rule |
| `docs/ACTIVE.md` | The only home for plan status |
| `docs/getting-started.md` | Buying the board and running the first experiment |
| `docs/planning/` | Open plans (`NN-final-<topic>-plan.md`), made with `planning-doc-generator` |
| `docs/completed/` | Finished plans, same number |
| `docs/research/` | Evidence the plans cite |
| `firmware/` | Board firmware (`phone_hid/`), `flash.sh`, host tests (`tests/run.sh`) |
| `scripts/check-licence.sh` | Licence and clean-room check; run before every commit |
| `map/` | Edit map: start at `map/CLAUDE.md` |
| `reference/upstream/` | Read-only clone of upstream (git-ignored); pin in `reference/CONTEXT.md` |

## Where to go for a task
- First experiment or hardware question: `docs/getting-started.md`.
- Any code change beyond a small fix: a plan in `docs/planning/` first (template sections 0-9, BR/TR requirement IDs), then `docs/ACTIVE.md`.
- Changing firmware, apps or host tools: `map/CLAUDE.md`, then the card it names.

## Rules
- Keep the MIT notice (`LICENSE`, `NOTICE.upstream`) and credit upstream in the README and any demo or post.
- Never edit `reference/upstream/`; copy what we adopt into our own folders with its notice.
- Never flash or control a phone without its owner's consent.
- Log changes in `map/log.md`.
