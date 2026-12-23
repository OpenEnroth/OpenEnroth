// SPDX-License-Identifier: MIT
// Part of the MM8 player program (project notes): the engine in serve mode, player-level commands only.
#include "ScenarioYaml.h"

#include <fmt/format.h>

#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace scenario_yaml_detail {

static std::string_view trimView(std::string_view s) {
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string_view::npos)
        return {};
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

std::vector<std::string> splitTopLevel(std::string_view s, char delim) {
    std::vector<std::string> parts;
    int depth = 0;
    bool inQuotes = false;
    size_t start = 0;
    for (size_t i = 0; i < s.size(); i++) {
        char c = s[i];
        if (inQuotes) {
            if (c == '"')
                inQuotes = false;
            continue;
        }
        if (c == '"') {
            inQuotes = true;
        } else if (c == '{' || c == '[') {
            depth++;
        } else if (c == '}' || c == ']') {
            depth--;
        } else if (c == delim && depth == 0) {
            parts.push_back(std::string(trimView(s.substr(start, i - start))));
            start = i + 1;
        }
    }
    parts.push_back(std::string(trimView(s.substr(start))));
    return parts;
}

std::string stripQuotes(std::string_view s) {
    s = trimView(s);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"')
        return std::string(s.substr(1, s.size() - 2));
    return std::string(s);
}

static std::string_view unwrapBraces(std::string_view s) {
    s = trimView(s);
    if (s.size() >= 2 && s.front() == '{' && s.back() == '}')
        return trimView(s.substr(1, s.size() - 2));
    return s;
}

std::map<std::string, std::string> parseFlatFlowMap(std::string_view s) {
    std::map<std::string, std::string> result;
    s = unwrapBraces(s);
    if (s.empty())
        return result;
    for (const std::string &part : splitTopLevel(s, ',')) {
        size_t colon = part.find(':');
        if (colon == std::string::npos)
            continue;  // malformed entry - ignore rather than fail the whole scenario over it
        std::string key = std::string(trimView(std::string_view(part).substr(0, colon)));
        std::string value = stripQuotes(std::string_view(part).substr(colon + 1));
        result[key] = value;
    }
    return result;
}

std::vector<std::string> flowMapKeys(std::string_view s) {
    std::vector<std::string> keys;
    s = unwrapBraces(s);
    if (s.empty())
        return keys;
    for (const std::string &part : splitTopLevel(s, ',')) {
        size_t colon = part.find(':');
        if (colon == std::string::npos)
            continue;
        keys.push_back(std::string(trimView(std::string_view(part).substr(0, colon))));
    }
    return keys;
}

}  // namespace scenario_yaml_detail

using scenario_yaml_detail::stripQuotes;
using scenario_yaml_detail::parseFlatFlowMap;
using scenario_yaml_detail::flowMapKeys;
using scenario_yaml_detail::trimView;

Scenario parseScenarioYaml(const std::filesystem::path &path) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error(fmt::format("Cannot open scenario file '{}'.", path.string()));

    Scenario scenario;
    enum class Section { NONE, SETUP, STEPS, CHECKPOINTS };
    Section section = Section::NONE;

    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        size_t indent = line.find_first_not_of(' ');
        if (indent == std::string::npos)
            continue;  // blank line
        std::string_view content = trimView(std::string_view(line).substr(indent));
        if (content.empty() || content[0] == '#')
            continue;

        if (indent == 0) {
            size_t colon = content.find(':');
            std::string key = std::string(trimView(colon == std::string_view::npos ? content : content.substr(0, colon)));
            std::string_view value = colon == std::string_view::npos ? std::string_view{} : trimView(content.substr(colon + 1));

            if (key == "id") {
                scenario.id = stripQuotes(value);
                section = Section::NONE;
            } else if (key == "backend") {
                scenario.backend = stripQuotes(value);
                section = Section::NONE;
            } else if (key == "precondition") {
                scenario.precondition = parseFlatFlowMap(value);
                section = Section::NONE;
            } else if (key == "setup") {
                section = Section::SETUP;
            } else if (key == "steps") {
                section = Section::STEPS;
            } else if (key == "checkpoints") {
                section = Section::CHECKPOINTS;
            } else {
                section = Section::NONE;  // unrecognized top-level key - ignore its body too
            }
            continue;
        }

        bool isListItem = content.size() >= 2 && content[0] == '-' && content[1] == ' ';
        std::string_view itemContent = isListItem ? trimView(content.substr(2)) : content;

        if (section == Section::SETUP) {
            if (!isListItem)
                throw std::runtime_error(fmt::format("{}: expected a '- {{ ... }}' setup entry, got '{}'.", path.string(), std::string(content)));
            std::map<std::string, std::string> raw = parseFlatFlowMap(itemContent);
            if (raw.size() != 1)
                throw std::runtime_error(fmt::format("{}: setup entry must have exactly one key, got '{}'.", path.string(), std::string(itemContent)));
            ScenarioSetupOp op;
            op.kind = raw.begin()->first;
            std::string_view opValue = trimView(raw.begin()->second);
            // `spawn`'s value is itself a nested flow map (`{ monster: ..., offset: [...] }`);
            // `seed_rng`'s is a bare scalar - parseFlatFlowMap already left both un-mangled in
            // `raw` (it only strips a value's own surrounding quotes, never nested braces), so
            // just tell them apart by the leading brace and re-parse the map case.
            if (!opValue.empty() && opValue.front() == '{')
                op.fields = parseFlatFlowMap(opValue);
            else
                op.fields["value"] = std::string(opValue);
            scenario.setup.push_back(std::move(op));
        } else if (section == Section::STEPS) {
            if (!isListItem)
                throw std::runtime_error(fmt::format("{}: expected a '- {{ ... }}' step entry, got '{}'.", path.string(), std::string(content)));
            ScenarioStep step;
            step.fields = parseFlatFlowMap(itemContent);
            auto it = step.fields.find("do");
            step.verb = it != step.fields.end() ? it->second : "";
            scenario.steps.push_back(std::move(step));
        } else if (section == Section::CHECKPOINTS) {
            if (isListItem)
                scenario.checkpoints.emplace_back();
            if (scenario.checkpoints.empty())
                throw std::runtime_error(fmt::format("{}: checkpoint field '{}' with no preceding '- at: ...' entry.", path.string(), std::string(itemContent)));
            ScenarioCheckpoint &cp = scenario.checkpoints.back();

            size_t fieldColon = itemContent.find(':');
            if (fieldColon == std::string_view::npos)
                throw std::runtime_error(fmt::format("{}: malformed checkpoint field '{}'.", path.string(), std::string(itemContent)));
            std::string fieldKey = std::string(trimView(itemContent.substr(0, fieldColon)));
            std::string_view fieldValue = trimView(itemContent.substr(fieldColon + 1));

            if (fieldKey == "at") {
                size_t dash = fieldValue.find('-');
                std::string_view numPart = dash == std::string_view::npos ? fieldValue : fieldValue.substr(dash + 1);
                cp.atStep = scenarioInt(std::string(numPart));
            } else if (fieldKey == "screenshot") {
                cp.screenshot = stripQuotes(fieldValue);
            } else if (fieldKey == "facts") {
                cp.factKeys = flowMapKeys(fieldValue);
            }
            // `masks` and any other checkpoint field: not needed by this ticket, ignore.
        }
    }

    if (scenario.id.empty())
        throw std::runtime_error(fmt::format("{}: missing required 'id' key.", path.string()));

    return scenario;
}
