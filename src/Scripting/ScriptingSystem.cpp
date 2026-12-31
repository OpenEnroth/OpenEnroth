#include "ScriptingSystem.h"

#include <algorithm>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <utility>
#include <unordered_map>

#include "Engine/Resources/EngineFileSystem.h"

#include "Library/Logger/Logger.h"
#include "Library/Logger/DistLogSink.h"
#include "Library/Platform/Application/PlatformApplication.h"

#include "Utility/String/Transformations.h"

#include "IBindings.h"
#include "InputScriptEventHandler.h"
#include "ScriptLogSink.h"

LogCategory ScriptingSystem::ScriptingLogCategory("script");

/**
 * Removes everything from a Lua library except for the given names.
 *
 * @param library                       Library table to remove from.
 * @param names                         Names to keep.
 */
static void keepOnly(sol::table library, std::initializer_list<std::string_view> names) {
    std::vector<std::string> removed;
    for (const auto &[key, _] : library)
        if (std::string name = key.as<std::string>(); !std::ranges::contains(names, name))
            removed.push_back(std::move(name));
    for (const std::string &name : removed)
        library[name] = sol::lua_nil;
}

ScriptingSystem::ScriptingSystem(std::string_view scriptFolder, std::string_view entryPointFile, PlatformApplication &platformApplication, DistLogSink &distLogSink)
    : _scriptFolder(scriptFolder), _entryPointFile(entryPointFile), _platformApplication(platformApplication), _distLogSink(distLogSink) {
    _solState = std::make_unique<sol::state>();
    _scriptingLogSink = std::make_unique<ScriptLogSink>(*_solState);
    _platformApplication.installComponent(std::make_unique<InputScriptEventHandler>(*_solState));
    _distLogSink.addLogSink(_scriptingLogSink.get());

    _initBaseLibraries();
    _initPackageTable();
    _initBindingFunction();
}

ScriptingSystem::~ScriptingSystem() {
    _platformApplication.removeComponent<InputScriptEventHandler>();
    _distLogSink.removeLogSink(_scriptingLogSink.get());
}

void ScriptingSystem::executeEntryPoint() {
    std::string path = fmt::format("{}/{}", _scriptFolder, _entryPointFile);
    _solState->script(dfs->read(path).str(), path, sol::load_mode::text); // Throws if we have script errors.
}

void ScriptingSystem::_initBaseLibraries() {
    // These libraries give scripts nothing that reaches files, other programs or raw memory.
    _solState->open_libraries(
        sol::lib::base,
        sol::lib::package,
        sol::lib::table,
        sol::lib::math,
        sol::lib::string,
        sol::lib::debug,
        sol::lib::bit32,
        sol::lib::jit, // Turns the compiler on.
        sol::lib::ffi
    );

    // `ffi` calls any C function. LuaJIT opens it by itself for a number like `1LL` and leaves it in `package.loaded`,
    // but only if it's not open yet. Such numbers still use the library's data, so it can't be collected.
    _solState->registry()["OpenEnroth.ffi"] = (*_solState)["ffi"];
    (*_solState)["ffi"] = sol::lua_nil;
    keepOnly((*_solState)["package"]["loaded"], {}); // `require` returns what it finds here, `jit.opt` for example.
    keepOnly((*_solState)["package"], {}); // The default loaders of `require` load files from the working directory and native libraries.
    keepOnly((*_solState)["debug"], {"traceback"});
    keepOnly((*_solState)["jit"], {});

    // LuaJIT doesn't verify bytecode, and a crafted chunk can write anywhere in memory.
    _solState->script(R"(
        local load = load
        function _G.load(chunk, name, _, environment) return load(chunk, name, "t", environment) end
        loadstring, loadfile, dofile = _G.load, nil, nil
    )");
}

void ScriptingSystem::_initPackageTable() {
    // Usage in Lua:
    // local gameBindings = require "bindings.game" -- If the module starts with 'bindings.' we try to load/create the binding table.
    // gameBindings.doSomething()
    //
    // Note that sol::as_function is required here because some compilers mangle (mis-mangle?) different lambdas
    // inside the same function using the same signature, and this leads to problems.
    // See https://sol2.readthedocs.io/en/latest/functions.html#working-with-callables-lambdas
    _solState->add_package_loader(sol::as_function([this](const std::string &module) {
        if (module.starts_with("bindings.")) {
            return _solState->load(fmt::format("return _createBindingTable('{}')", module), module).get<sol::object>();
        } else {
            // Note that "\n\t" is needed here so that the error message is properly formatted, see `searchpath`
            // function in lua sources.
            return sol::make_object(*_solState, fmt::format("\n\tno bindings module '{}'", module));
        }
    }));

    // Other scripts are loaded from our virtual FS.
    _solState->add_package_loader(sol::as_function([this](const std::string &module) {
        std::string path = fmt::format("{}/{}.lua", _scriptFolder, replaceAll(module, '.', '/'));
        if (dfs->exists(path)) {
            return _solState->load(dfs->read(path).str(), module, sol::load_mode::text).get<sol::object>();
        } else {
            return sol::make_object(*_solState, fmt::format("\n\tno file '{}'", dfs->displayPath(path)));
        }
    }));
}

void ScriptingSystem::_initBindingFunction() {
    (*_solState)["_createBindingTable"] = sol::as_function([this](std::string tableName) {
        if (auto itr = _bindings.find(tableName); itr != _bindings.end())
            return itr->second->createBindingTable(*_solState);
        MM_WARNING_IN(ScriptingLogCategory, "Can't find a binding table with name: {}", tableName);
        return _solState->create_table();
    });
}
