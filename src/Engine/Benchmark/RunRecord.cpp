#include "RunRecord.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "Engine/Party.h"
#include "Engine/Random/Random.h"
#include "Engine/Resources/EngineFileSystem.h"

#include "Library/BuildInfo/BuildInfo.h"
#include "Library/Json/Json.h"
#include "Library/Logger/Logger.h"

#include "Utility/String/Ascii.h"

#include "Sha256.h"
#include "StoryLadder.h"

#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

namespace bench {

namespace {

// The verbs the honest 2026-12-05 full run (new game to the winner's certificate, 24 014 actions) used, plus the
// plain player actions next to them (use, equip, drop, retreat). The substituting verbs of the private tool set
// (raid-clear, teleport-map, use-door, open-chest, encounter-enemy, trigger-door, set-qbit, set-party-level,
// give-item, grant-guild-membership, hunt-set), arcomage-play (it plays whole Arcomage games by its own card policy)
// and harness controls (resume of an arbitrary file, snapshot) are not here. `reload` takes the run back to one of its own earlier steps and is counted.
const std::vector<std::string_view> kPlayerVerbs = {
    "advance-time", "arrange-inventory", "attack", "buy-item", "buy-spellbook", "cast-spell",
    "click-ui", "click-world", "deposit-bank-gold", "dialog-choice", "dialog-input", "drop-item", "enter-door",
    "equip-item", "fly-toward", "go-to", "heal-at", "house-npc", "interact-chest", "interact-face", "jump",
    "learn-spell", "loot-actor", "macro-buff", "macro-buy", "macro-cast", "macro-detect", "macro-dismiss",
    "macro-drink", "macro-equip", "macro-fight", "macro-heal", "macro-keep-distance", "macro-learn", "macro-loot",
    "macro-mix", "macro-recruit", "macro-repair", "macro-retreat", "macro-route-around", "macro-sell", "macro-shoot",
    "macro-train", "macro-unequip", "pass-item", "pass-turn", "pick-up-item", "press-button", "press-decoration",
    "press-face", "press-key", "reload", "rent-room", "rest", "ride-door", "select-character", "sell-item",
    "speak-npc", "spend-skill-points", "train-level", "train-skill", "turn-based", "use-item", "use-object",
    "wait-ticks", "walk-route", "walk-toward", "walk-via", "withdraw-bank-gold",
};

std::string fileSha256(std::string_view path) {
    std::ifstream in(std::string(path), std::ios::binary);
    if (!in)
        return {};
    Sha256 sha;
    std::vector<char> buffer(1 << 16);
    while (in) {
        in.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        sha.update(buffer.data(), static_cast<size_t>(in.gcount()));
    }
    return sha.hexDigest();
}

// Finder and Explorer metadata sits next to the game files on the machine that holds them, so it is not game data.
// The data filesystem lowercases names, so the shell file names are compared lowercase.
bool isOsMetadata(std::string_view name) {
    std::string lower = ascii::toLower(name);
    return lower.starts_with('.') || lower == "thumbs.db" || lower == "desktop.ini";
}

// The engine opens the LODs directly under `data`, the loose tables under `data/tables` and the resource mask table.
// Nothing else in the folder is read, so it does not pin a run.
bool isGameDataFile(std::string_view path) {
    std::string lower = ascii::toLower(path);
    if (lower.starts_with("data/tables/") || lower == "data/resource_mask_table.json")
        return true;
    return lower.ends_with(".lod") && lower.find('/', std::string_view("data/").size()) == std::string::npos;
}

// The running engine executable, for the build pin: a git revision says which commit, not whether the tree was
// clean or which compiler built it. The binary's own hash does.
std::string executablePath() {
#if defined(__APPLE__)
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    std::string path(size, '\0');
    if (_NSGetExecutablePath(path.data(), &size) != 0)
        return {};
    path.resize(std::strlen(path.c_str()));
    return path;
#elif defined(__linux__)
    std::error_code ec;
    std::filesystem::path path = std::filesystem::read_symlink("/proc/self/exe", ec);
    return ec ? std::string() : path.string();
#else
    return {};
#endif
}

bool partyHasQuestBit(int bit) {
    if (bit < static_cast<int>(QBIT_FIRST) || bit > static_cast<int>(QBIT_LAST))
        return false;
    return pParty->_questBits.test(static_cast<QuestBit>(bit));
}

bool partyHasItem(int item) {
    return pParty->hasItem(static_cast<ItemId>(item));
}

double hours(int64_t minutes) {
    return static_cast<double>(minutes) / 60.0;
}

} // namespace

const std::vector<std::string_view> &playerVerbs() {
    return kPlayerVerbs;
}

bool isPlayerVerb(std::string_view verb) {
    return std::ranges::find(kPlayerVerbs, verb) != kPlayerVerbs.end();
}

RunRecord &RunRecord::instance() {
    static RunRecord record;
    return record;
}

void seedGame(int seed) {
    grng->seed(seed);
}

std::vector<GameDataFile> gameDataManifest(const FileSystem &fs) {
    std::vector<GameDataFile> files;
    std::vector<std::string> pending = {"data"};
    while (!pending.empty()) {
        std::string dir = std::move(pending.back());
        pending.pop_back();
        if (!fs.exists(dir))
            continue;
        for (const DirectoryEntry &entry : fs.ls(dir)) {
            if (isOsMetadata(entry.name))
                continue;
            std::string path = dir + "/" + entry.name;
            if (entry.type == FILE_DIRECTORY) {
                pending.push_back(path);
            } else if (entry.type == FILE_REGULAR && isGameDataFile(path)) {
                Blob blob = fs.read(path);
                files.push_back({path, Sha256::hex(blob.data(), blob.size())});
            }
        }
    }
    std::ranges::sort(files, {}, &GameDataFile::path);
    return files;
}

std::string gameDataSha256(const std::vector<GameDataFile> &manifest) {
    Sha256 total;
    for (const GameDataFile &file : manifest) {
        total.update(file.path);
        total.update("\0", 1);
        total.update(file.sha256);
        total.update("\n", 1);
    }
    return total.hexDigest();
}

void RunRecord::begin(const RunConfig &config) {
    *this = RunRecord();
    if (config.seed >= 0)
        seedGame(config.seed);
    _active = true;
    _config = config;
    _engineSha = std::string(gitRevision());
    _engineBuild = fmt::format("{}/{}/{}", OE_BUILD_PLATFORM, OE_BUILD_ARCHITECTURE, OE_BUILD_COMPILER);
    _engineBinarySha = fileSha256(executablePath());
    _gameDataManifest = gameDataManifest(*dfs);
    _gameDataSha = gameDataSha256(_gameDataManifest);
    _gameDataFiles = static_cast<int>(_gameDataManifest.size());
    _startSaveSha = config.startSave.empty() ? std::string() : fileSha256(config.startSave);

    _heldAtStart = heldRungs(partyHasQuestBit, partyHasItem);
    _held = _heldAtStart;
    _victory = partyHasQuestBit(kVictoryQuestBit);
    _startMinutes = pParty->GetPlayingTime().toMinutes();
    _nowMinutes = _startMinutes;

    std::filesystem::create_directories(_config.outDir);
    std::filesystem::remove(std::filesystem::path(_config.outDir) / "trace.jsonl");
    Json header;
    header["format"] = "mm8bench-trace/1";
    header["engine_sha"] = _engineSha;
    header["engine_build"] = _engineBuild;
    header["engine_binary_sha256"] = _engineBinarySha;
    header["game_data_sha256"] = _gameDataSha;
    header["category"] = _config.category;
    header["chapter"] = _config.chapter;
    header["start_save_sha256"] = _startSaveSha;
    header["target_rung"] = _config.targetRung;
    header["max_actions"] = _config.maxActions;
    header["max_game_hours"] = _config.maxGameHours;
    header["setup"] = _config.setup;
    if (_config.seed >= 0)
        header["seed"] = _config.seed;
    appendTrace(header);
    writeRecord();
    MM_INFO("[Benchmark] run started: chapter={} category={} target={} engine={} data={} ({} files) rungs-at-start={}",
            _config.chapter, _config.category, _config.targetRung, _engineSha, _gameDataSha.substr(0, 12), _gameDataFiles,
            _heldAtStart.size());
}

std::string RunRecord::admissionRefusal(std::string_view verb) const {
    if (!_active)
        return {};
    if (ended())
        return fmt::format("benchmark: the run has ended ({}); only quit is accepted.", _endReason);
    if (!isPlayerVerb(verb))
        return fmt::format("benchmark: '{}' is not a player-level command in a benchmark run.", verb);
    return {};
}

void RunRecord::onAction(int seq, const Json &request) {
    if (!_active)
        return;
    _seq = seq;
    _actions++;
    Json line;
    line["seq"] = seq;
    line["req"] = request;
    appendTrace(line);
}

void RunRecord::onRefused(int seq, const Json &request, std::string_view reason) {
    if (!_active)
        return;
    _seq = seq;
    _rejected++;
    Json line;
    line["seq"] = seq;
    line["req"] = request;
    line["refused"] = std::string(reason);
    appendTrace(line);
}

void RunRecord::onReload(int toStep) {
    if (!_active)
        return;
    _reloads++;
    MM_INFO("[Benchmark] reload #{} to step {}", _reloads, toStep);
}

std::string RunRecord::onUsage(int seq, const Json &request) {
    if (!_active)
        return {};
    _seq = seq;
    Json line;
    line["seq"] = seq;
    line["req"] = request;
    auto number = [&](const char *key, double *out) {
        auto it = request.find(key);
        if (it == request.end())
            return true;
        if (!it->is_number() || it->get<double>() < 0)
            return false;
        *out = it->get<double>();
        return true;
    };
    double input = _inputTokens, output = _outputTokens, cost = _costUsd, wall = _wallSeconds;
    std::string refusal;
    if (!number("input_tokens", &input) || !number("output_tokens", &output) || !number("cost_usd", &cost) ||
        !number("wall_seconds", &wall))
        refusal = "report-usage: input_tokens, output_tokens, cost_usd and wall_seconds are non-negative numbers.";
    if (refusal.empty()) {
        _usageReports++;
        _inputTokens = input;
        _outputTokens = output;
        _costUsd = cost;
        _wallSeconds = wall;
        if (auto it = request.find("model"); it != request.end() && it->is_string())
            _usageModel = it->get<std::string>();
    } else {
        line["refused"] = refusal;
    }
    appendTrace(line);
    writeRecord();
    return refusal;
}

void RunRecord::noteCharacterDeath(std::string_view name) {
    if (!_active)
        return;
    _characterDeaths++;
    Json death;
    death["step"] = _seq;
    death["name"] = std::string(name);
    _deaths.push_back(std::move(death));
}

void RunRecord::notePartyWipe() {
    if (!_active)
        return;
    _partyWipes++;
}

void RunRecord::noteWallGuard(std::string_view what) {
    if (!_active)
        return;
    _wallGuards.push_back(fmt::format("step {}: {}", _seq, what));
}

void RunRecord::sample() {
    _nowMinutes = pParty->GetPlayingTime().toMinutes();
    for (std::string_view id : heldRungs(partyHasQuestBit, partyHasItem)) {
        if (std::ranges::find(_held, id) != _held.end())
            continue;
        _held.push_back(id);
        Json reached;
        reached["id"] = std::string(id);
        reached["step"] = _seq;
        reached["game_hours"] = hours(_nowMinutes - _startMinutes);
        _reached.push_back(std::move(reached));
    }
    if (!_victory && partyHasQuestBit(kVictoryQuestBit)) {
        _victory = true;
        _victoryStep = _seq;
    }
}

std::string RunRecord::afterAction(bool ok, bool honestHp) {
    if (!_active)
        return {};
    if (!ok)
        _refused++;
    if (!honestHp)
        _honest = false;
    sample();

    std::string reason;
    if (!_config.targetRung.empty() && std::ranges::find(_held, _config.targetRung) != _held.end())
        reason = "target";
    else if (_config.category == "no-deaths" && _partyWipes > 0)
        reason = "wipe";
    else if (_config.maxActions > 0 && _actions >= _config.maxActions)
        reason = "action-cap";
    else if (_config.maxGameHours > 0 && _nowMinutes - _startMinutes >= int64_t(_config.maxGameHours) * 60)
        reason = "time-cap";
    if (!reason.empty() && _endReason.empty())
        _endReason = reason;

    Json line;
    line["seq"] = _seq;
    line["ok"] = ok;
    line["game_minutes"] = _nowMinutes - _startMinutes;
    if (!reason.empty())
        line["end"] = reason;
    appendTrace(line);
    writeRecord();
    return reason;
}

void RunRecord::finish(std::string_view reason) {
    if (!_active)
        return;
    if (_endReason.empty())
        _endReason = std::string(reason);
    Json line;
    line["finish"] = _endReason;
    line["actions"] = _actions;
    appendTrace(line);
    writeRecord();
    MM_INFO("[Benchmark] run finished: {} after {} action(s), {} rung(s) gained", _endReason, _actions, _reached.size());
    _active = false;
}

Json RunRecord::toJson() const {
    Json record;
    record["format"] = "mm8bench-run-record/1";
    record["engine_sha"] = _engineSha;
    record["engine_build"] = _engineBuild;
    record["engine_binary_sha256"] = _engineBinarySha;
    record["game_data_sha256"] = _gameDataSha;
    record["game_data_files"] = _gameDataFiles;
    Json manifest = Json::array();
    for (const GameDataFile &file : _gameDataManifest) {
        Json entry;
        entry["path"] = file.path;
        entry["sha256"] = file.sha256;
        manifest.push_back(entry);
    }
    record["game_data_manifest"] = manifest;
    record["category"] = _config.category;
    record["chapter"] = _config.chapter;
    record["start_save_sha256"] = _startSaveSha;
    record["target_rung"] = _config.targetRung;
    record["setup"] = _config.setup;
    if (_config.seed >= 0)
        record["seed"] = _config.seed;

    Json milestones;
    milestones["ladder_size"] = storyLadder().size();
    milestones["held_at_start"] = Json::array();
    for (std::string_view id : _heldAtStart)
        milestones["held_at_start"].push_back(std::string(id));
    milestones["reached"] = _reached;
    milestones["gained"] = _reached.size();
    milestones["held"] = _held.size();
    record["milestones"] = std::move(milestones);
    record["victory"] = _victory;
    record["victory_step"] = _victory ? Json(_victoryStep) : Json();

    Json time;
    time["start_game_hours"] = hours(_startMinutes);
    time["end_game_hours"] = hours(_nowMinutes);
    time["elapsed_game_hours"] = hours(_nowMinutes - _startMinutes);
    time["elapsed_game_days"] = hours(_nowMinutes - _startMinutes) / 24.0;
    record["game_time"] = std::move(time);

    record["party_wipes"] = _partyWipes;
    record["character_deaths"] = _characterDeaths;
    record["deaths"] = _deaths;
    record["reloads"] = _reloads;
    record["actions"] = _actions;
    record["refused_actions"] = _refused;
    record["rejected_requests"] = _rejected;
    record["wall_guards_fired"] = _wallGuards;
    Json usage;
    usage["self_reported"] = true;
    usage["reports"] = _usageReports;
    usage["model"] = _usageModel;
    usage["input_tokens"] = _inputTokens;
    usage["output_tokens"] = _outputTokens;
    usage["cost_usd"] = _costUsd;
    usage["wall_seconds"] = _wallSeconds;
    record["agent_usage"] = std::move(usage);
    record["honest_hp"] = _honest;
    record["verifiable"] = _honest && _wallGuards.empty();
    record["ended"] = ended() || !_active;
    record["end_reason"] = _endReason;
    return record;
}

void RunRecord::writeRecord() const {
    std::filesystem::path path = std::filesystem::path(_config.outDir) / "run-record.json";
    std::filesystem::path tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out << toJson().dump(2) << "\n";
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
}

void RunRecord::appendTrace(const Json &line) {
    std::ofstream out(std::filesystem::path(_config.outDir) / "trace.jsonl", std::ios::binary | std::ios::app);
    out << line.dump() << "\n";
}

} // namespace bench
