// SPDX-License-Identifier: MIT
// Part of the MM8 player program (project notes): the engine in serve mode, player-level commands only.
#pragma once

#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

// (Game Explorer epic verifier backend phase 4). Minimal parser for the
// scenario YAML subset defined in tools/comparison-harness/docs/game-explorer-scenario-format.md.
//
// Deliberately NOT a general YAML parser: no C++ YAML library is linked in this repo (only
// `nlohmann_json`, which is JSON-only), and the corpus only ever uses single-line flow mappings
// (`{ k: v, ... }`) and flow lists (`[a, b]`) for every value that matters to a replay driver -
// block-style scalar values and multi-line flow collections never appear. A subset parser this
// narrow is a few dozen lines; a real YAML grammar (anchors, block scalars, multi-document, ...)
// would be a new third-party dependency for a format this repo's own corpus never needs. Extend
// this parser only when a real scenario file needs a construct it can't read - don't build out
// the unused generality up front.
/**
 * Parses a leading integer like `atoi` did, as a checked parse.
 *
 * @param text                          Text that may start with whitespace and a sign. Trailing text is ignored.
 * @return                              The integer, or 0 when `text` has no leading integer or it overflows.
 */
inline int scenarioInt(std::string_view text) {
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t' || text.front() == '\n'))
        text.remove_prefix(1);
    if (!text.empty() && text.front() == '+')
        text.remove_prefix(1);
    int value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    return result.ec == std::errc() ? value : 0;
}

/**
 * Parses a leading floating point number like `atof` did, as a checked parse.
 *
 * @param text                          Text that may start with whitespace. Trailing text is ignored.
 * @return                              The number, or 0 when `text` has no leading number.
 */
inline float scenarioFloat(std::string_view text) {
    const std::string copy(text);
    char *end = nullptr;
    const double value = std::strtod(copy.c_str(), &end);
    return end == copy.c_str() ? 0.0f : static_cast<float>(value);
}

struct ScenarioStep {
    std::string verb;  // the step's `do` value, e.g. "walk-to"
    std::map<std::string, std::string> fields;  // every key from the step's flow mapping, "do" included
};

struct ScenarioCheckpoint {
    int atStep = 0;  // 1-based index parsed out of `at: step-N`
    std::string screenshot;
    // Just the `facts` mapping's own key set. This ticket doesn't diff against canon (that's the
    // next ticket's job, `verify_scenarios.py`) - it only needs to know which keys the fork's own
    // facts.json must populate to match canon's key set, not what canon's values are.
    std::vector<std::string> factKeys;
};

// (Class 1 fork-only deterministic-setup ops - see tools/comparison-harness/docs/game-explorer-scenario-format.md's
// "fork-only vs parity" section). One entry of a scenario's `setup:` list, e.g. `{ seed_rng: 123 }`
// or `{ spawn: { monster: "Goblin A", offset: [200, 0, 0], count: 1 } }`. `kind` is the entry's
// single key; `fields` is that key's own value - a nested flow map's keys verbatim (`spawn`), or
// the bare scalar under the synthetic key `"value"` (`seed_rng`). Same low-abstraction shape as
// `ScenarioStep`, just without a `do` field (setup ops aren't in-game actions).
struct ScenarioSetupOp {
    std::string kind;
    std::map<std::string, std::string> fields;
};

struct Scenario {
    std::string id;
    // "" (unset) means the default, implicit "parity" backend - this scenario has a
    // real original recording and the verifier diffs against it. "fork-only" means there is no
    // original recording at all (the setup ops below construct a state the black-box original
    // can't be driven into) - the verifier must only check this scenario's own invariant
    // checkpoints, never attempt a (nonexistent) canon diff.
    std::string backend;
    std::map<std::string, std::string> precondition;
    // only meaningful for `backend: fork-only` scenarios: applied once, after
    // `precondition` and before the first `steps` entry.
    std::vector<ScenarioSetupOp> setup;
    std::vector<ScenarioStep> steps;
    std::vector<ScenarioCheckpoint> checkpoints;
};

// Throws std::runtime_error with a message naming the file on any structural problem (missing
// required top-level key, malformed step/checkpoint entry) - a loud parse failure beats a
// scenario silently replaying as if it had zero steps.
Scenario parseScenarioYaml(const std::filesystem::path &path);

// Exposed for `ScenarioYaml_Test.cpp` only.
namespace scenario_yaml_detail {

std::vector<std::string> splitTopLevel(std::string_view s, char delim);
std::string stripQuotes(std::string_view s);
std::map<std::string, std::string> parseFlatFlowMap(std::string_view s);
std::vector<std::string> flowMapKeys(std::string_view s);

}  // namespace scenario_yaml_detail
