# Original-game comparison harness

This harness plays one scenario twice and compares the two runs, checkpoint by checkpoint.

* The **original backend** plays the scenario on the real, original Might and Magic VIII, which runs on macOS under Whisky (Wine). At each checkpoint it saves a screenshot and reads a few facts off the screen.
* The **fork backend** replays the same scenario headlessly in OpenEnroth, as a game test. At each checkpoint it dumps the engine's own facts and a frame.
* The **diff** step compares facts and pixels and prints `PASS`, `FAIL` or `GAP` for every checkpoint.

A scenario is one YAML file: a starting state, a list of steps, and the checkpoints to compare. The format is in `tools/comparison-harness/docs/game-explorer-scenario-format.md`. Only steps tagged `blind-replayable` in `tools/comparison-harness/scripts/validate_scenario.py` can be recorded on the original, because the original has no hooks and can only be driven with real keys and mouse clicks.

## What is in the box

| Part | Files |
| --- | --- |
| Original backend (record) | `tools/comparison-harness/scripts/game-explorer/oe-original.sh`, `win-shot.sh`, `oe-replay-scenario.py` |
| Fork backend (replay) | project tooling*.cpp, `ScenarioReplayDev.h`, `GameTests_ScenarioReplay.cpp` |
| Scenario format | `tools/comparison-harness/scripts/validate_scenario.py`, `tools/comparison-harness/docs/game-explorer-scenario-format.md` |
| Diff | `tools/comparison-harness/scripts/pdiff.py`, `tools/comparison-harness/scripts/pdiff_regions.py`, `tools/comparison-harness/scripts/visual_invariants.py`, `tools/comparison-harness/scripts/game-explorer/verify_scenarios.py`, `masks/` |
| Samples | `scenarios/harness-sample-*.yaml` |

No recordings of the original are shipped. See "Re-recording the canon" below.

## Setup

The scripts expect the harness directory to be the root of the "private" tree, and the OpenEnroth checkout to be the engine tree:

```sh
export MM8_ENGINE_DIR=/path/to/OpenEnroth          # the checkout that holds the game test target
export MM8_AGENTS_DIR=/path/to/OpenEnroth/tools/comparison-harness
```

Python 3 with `pyyaml`, `numpy`, `Pillow` and `scikit-image` is needed. The record step also needs `pytesseract` with the Tesseract binary, and the macOS command line tools (`swift`, `osascript`, `screencapture`).

Check a scenario before using it. The validator exits 0 when it is well formed:

```sh
python3 $MM8_AGENTS_DIR/scripts/validate_scenario.py $MM8_AGENTS_DIR/scenarios/harness-sample-character-record.yaml
```

## Record (original backend)

You need your own copy of the original MM8 for Windows, and Whisky with a bottle that runs it. Run the game's own setup once and pick Software 3D and windowed mode. The game must show a 640x480 window.

1. Point the driver at your install if it is not in the default place:
   ```sh
   export OE_ORIGINAL_WINE="$HOME/Library/Application Support/com.isaacmarovitz.Whisky/Libraries/Wine/bin/wine64"
   export OE_ORIGINAL_PREFIX=/path/to/whisky/bottle
   export OE_ORIGINAL_GD="/path/to/Might and Magic 8"
   ```
2. Give the terminal the Screen Recording and Accessibility permissions in System Settings, and keep the screen unlocked. Then check that capture works: `tools/comparison-harness/scripts/game-explorer/oe-original.sh health`.
3. Record one or more scenarios. The game is launched once and closed at the end:
   ```sh
   python3 $MM8_AGENTS_DIR/scripts/game-explorer/oe-replay-scenario.py harness-sample-character-record
   ```
   For each scenario it writes `canon/<id>/facts.json` and one `canon/<id>/stepN.png` per checkpoint.

`oe-original.sh` is also usable by hand: `launch`, `shot <png>`, `click <x> <y>` in 640x480 render coordinates, `key <text>`, `key-hold`, `cleanup`. It captures with `screencapture -l <window id>` and sends input with `osascript` and CoreGraphics events, so nothing outside this directory is needed.

## Verify (fork backend and diff)

1. Build OpenEnroth with the game tests, as described in the OpenEnroth `HACKING.md`, and make sure the `ScenarioReplay` sources are part of the `OpenEnroth_GameTest` target. The pull request does that: project tooling adds them, together with the scenario parser, the navmesh planner and the rest of the replay in `test/Bin/GameTest/ReplayCore/`, and builds `thirdparty/recastnavigation` as a static library the planner links. The replay tests are skipped at configure time when that directory is missing.

   Third party: Recast and Detour (`thirdparty/recastnavigation`, zlib license, see its `License.txt`) are the navmesh library the planner uses.
2. Replay one scenario. The test skips cleanly, with no failure, when there is no MM8 data path, when `MM8_SCENARIO_ID` is unset, or when the scenario directory does not exist:
   ```sh
   export MM8_SCENARIOS_DIR=$MM8_AGENTS_DIR/scenarios
   export MM8_SCENARIO_REPLAY_OUT_DIR=/tmp/scenario-replay
   MM8_SCENARIO_ID=harness-sample-character-record \
   build/test/Bin/GameTest/OpenEnroth_GameTest --test-path test/Data --data-path "/path/to/Might and Magic 8" \
       --headless --gtest_filter='MM8.ScenarioReplay_ByEnvId'
   ```
   The replay writes `<id>/stepN.facts.json` and `<id>/stepN.png` under the output directory. A headless run writes blank frames, so run without `--headless` to compare pixels.
3. Diff:
   ```sh
   python3 $MM8_AGENTS_DIR/scripts/game-explorer/verify_scenarios.py harness-sample-character-record \
       --replay-dir /tmp/scenario-replay --no-visual
   ```
   The report lists `PASS`, `FAIL` or `GAP` per checkpoint and exits 1 if any checkpoint fails. Facts are compared with the `facts:` block of the scenario, minus the keys in `tools/comparison-harness/scripts/game-explorer/volatile-facts.json`. Without `--no-visual`, the frame is compared with the canon frame using `tools/comparison-harness/scripts/pdiff.py`, and the regions named by a checkpoint's `masks:` are ignored.

## Re-recording the canon

The canon is the set of screenshots and facts recorded on the original. It is not shipped, because the frames show the original game's art. Make it locally:

1. Record the scenarios as described above. The frames land in `canon/<id>/stepN.png`, which is the path the sample scenarios name in their `screenshot:` keys.
2. Run the verify steps above without `--no-visual`.
3. After a change to a scenario, a step, or the game window size or position, record the scenario again. Delete `canon/<id>/` first so that no stale frame is left.

## Writing a scenario

Copy a file from `scenarios/`, give it a new `id` that equals the file name without `.yaml`, use only steps that `tools/comparison-harness/scripts/validate_scenario.py` tags `blind-replayable`, start from `precondition: { new-game-default-char: true }`, and run the validator. A scenario with a `save:` precondition needs a save file that the original can load. Saves are not shipped either.
