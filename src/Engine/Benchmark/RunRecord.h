#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "Library/Json/JsonFwd.h"

class FileSystem;

namespace bench {

/** Run settings fixed at the start of a benchmark run. Written into the record and the trace header. */
struct RunConfig {
    std::string outDir;          ///< Directory for `run-record.json` and `trace.jsonl`.
    std::string category;        ///< `deaths-allowed`, `no-deaths` (the first wipe ends the run) or `budget` (deaths-allowed
                                 ///< rules; the agent's self-reported cost decides eligibility, see `onUsage`).
    std::string chapter;         ///< Chapter id (`1`, `2`, ...) or `new-game`.
    std::string startSave;       ///< Path of the save the run starts from; empty for a new game.
    std::string targetRung;      ///< Story-ladder rung that ends the run; empty = play until a cap.
    int maxActions = 0;          ///< 0 = no cap.
    int maxGameHours = 0;        ///< In-game hours from the start; 0 = no cap.
    std::string setup;           ///< The fixed harness setup the run plays under, as text (reflexes etc).
    int seed = -1;               ///< Game RNG seed applied after the start state loads; -1 = leave the RNG as loaded.
};

/** Reseeds the gameplay RNG, so combat and loot rolls from one start state depend only on `seed`. */
void seedGame(int seed);

struct GameDataFile {
    std::string path;    ///< Under the data filesystem root, e.g. `data/icons.lod`.
    std::string sha256;  ///< Hex sha256 of the file's bytes.
};

/**
 * Lists the game data the benchmark pins, sorted by path: the `.lod` files directly under `data`, every file under
 * `data/tables` and `data/resource_mask_table.json`. Dot-named entries and the Windows shell files `Thumbs.db` and
 * `desktop.ini` are skipped, they are OS metadata, not game data.
 * @param fs                            The data filesystem, as the engine reads it.
 * @returns                             The files, sorted by path.
 */
std::vector<GameDataFile> gameDataManifest(const FileSystem &fs);

/**
 * The digest `game_data_sha256` carries: sha256 over `<path>\0<sha256>\n` for each manifest entry, in order.
 * @param manifest                      A list from `gameDataManifest`.
 * @returns                             Hex sha256.
 */
std::string gameDataSha256(const std::vector<GameDataFile> &manifest);

/**
 * The player-level commands a benchmark run may send. Everything else - teleport, raid-clear, quest-bit, give-item,
 * set-level, guild grants, loading an arbitrary file - substitutes for playing and is refused while a run is active.
 * `reload` (load this run's own earlier snapshot, counted) is the only way back in time.
 */
[[nodiscard]] const std::vector<std::string_view> &playerVerbs();
[[nodiscard]] bool isPlayerVerb(std::string_view verb);

/**
 * The engine-side record of one benchmark run: counted here, never by the agent. The serve loop calls it
 * around every action; the engine's own death paths call `noteCharacterDeath` / `notePartyWipe`. The counters live
 * outside the game state, so a reload cannot take a death back.
 *
 * Files in `RunConfig::outDir`:
 * - `trace.jsonl` - header line (build pin, config, start save hash), then one line per request (`seq`, the request
 *   exactly as received, `refused` if the run refused it) and one result line per admitted action. Replaying every
 *   `req` line in order from the start save on the same build reproduces the run (measured: 292/292 steps
 *   byte-identical, ).
 * - `run-record.json` - the counters, rewritten after every action (crash-safe: write to `.tmp`, rename).
 */
class RunRecord {
 public:
    static RunRecord &instance();

    [[nodiscard]] bool active() const { return _active; }
    [[nodiscard]] bool ended() const { return !_endReason.empty(); }
    [[nodiscard]] const std::string &endReason() const { return _endReason; }

    /** Starts the run on the state that is loaded now (the start save, or a new game). */
    void begin(const RunConfig &config);

    /** Refusal text for a request the run cannot take (not a player verb, or the run has ended); empty = admitted. */
    [[nodiscard]] std::string admissionRefusal(std::string_view verb) const;

    /** An admitted request number `seq` (the serve loop's request counter) is about to run. */
    void onAction(int seq, const Json &request);
    /** A request the run refused without running it. Traced too, so a replay sends the same requests in the same order. */
    void onRefused(int seq, const Json &request, std::string_view reason);
    void onReload(int toStep);

    /**
     * The agent harness reports its own usage so far: `model`, `input_tokens`, `output_tokens`, `cost_usd`,
     * `wall_seconds` (running totals; the last report stands). Self-reported - the engine cannot see the model - but
     * recorded here and traced, so a replay re-derives the same record. Not a game action: no game time passes, and
     * it is accepted after the run has ended too. Returns a refusal for a malformed report, else empty.
     */
    std::string onUsage(int seq, const Json &request);
    void noteCharacterDeath(std::string_view name);
    void notePartyWipe();
    void noteWallGuard(std::string_view what);

    /**
     * Samples the state after an admitted action and rewrites the record.
     * @param ok                        Whether the action ran (a refusal still costs an action).
     * @param honestHp                  The party plays on retail hit points (no harness damage lane).
     * @returns                         End reason if this action ended the run (`target`, `wipe`, `action-cap`,
     *                                  `time-cap`), else empty.
     */
    std::string afterAction(bool ok, bool honestHp);

    /** Closes the run (quit, idle exit). Writes the final record and the trace's last line. */
    void finish(std::string_view reason);

    [[nodiscard]] Json toJson() const;

 private:
    void sample();
    void writeRecord() const;
    void appendTrace(const Json &line);

    bool _active = false;
    RunConfig _config;
    std::string _engineSha;
    std::string _engineBuild;
    std::string _engineBinarySha;
    std::string _gameDataSha;
    std::vector<GameDataFile> _gameDataManifest;
    int _gameDataFiles = 0;
    std::string _startSaveSha;

    int _seq = 0;
    int _actions = 0;
    int _rejected = 0;
    int _refused = 0;
    int _reloads = 0;
    int _characterDeaths = 0;
    int _partyWipes = 0;
    std::vector<Json> _deaths;
    std::vector<std::string> _wallGuards;
    bool _honest = true;
    int _usageReports = 0;
    std::string _usageModel;
    double _inputTokens = 0, _outputTokens = 0, _costUsd = 0, _wallSeconds = 0;

    std::vector<std::string_view> _heldAtStart;
    std::vector<Json> _reached;         // {id, step, game_hours}, in the order they were first held
    std::vector<std::string_view> _held; // latched: held at start or reached since
    bool _victory = false;
    int _victoryStep = 0;

    int64_t _startMinutes = 0;
    int64_t _nowMinutes = 0;
    std::string _endReason;
};

} // namespace bench
