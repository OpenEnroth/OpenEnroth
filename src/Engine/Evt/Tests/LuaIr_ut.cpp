#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Evt/LuaIr.h"

UNIT_TEST(LuaIr, Values) {
    // A whole number should have no fraction, a hex number should stay hex, and a string should be quoted and escaped.
    LuaIr lua;
    EXPECT_EQ(lua.toString(lua.boolean(true)), "true");
    EXPECT_EQ(lua.toString(lua.boolean(false)), "false");
    EXPECT_EQ(lua.toString(lua.number(240)), "240");
    EXPECT_EQ(lua.toString(lua.number(2.5)), "2.5");
    EXPECT_EQ(lua.toString(lua.number(-1)), "-1");
    EXPECT_EQ(lua.toString(lua.hexNumber(0x10080)), "0x10080");
    EXPECT_EQ(lua.toString(lua.string("a \"b\"\n")), "\"a \\\"b\\\"\\n\"");
}

UNIT_TEST(LuaIr, Indexing) {
    // A key that can be a name should go after a dot, and any other key into brackets.
    LuaIr lua;
    EXPECT_EQ(lua.toString(lua.path({"evt", "map"})), "evt.map");
    EXPECT_EQ(lua.toString(lua.index(lua.path({"evt", "map"}), lua.number(5))), "evt.map[5]");
    EXPECT_EQ(lua.toString(lua.index(lua.name("t"), lua.string("end"))), "t[\"end\"]");
    EXPECT_EQ(lua.toString(lua.index(lua.name("t"), lua.string("two words"))), "t[\"two words\"]");
    EXPECT_EQ(lua.toString(lua.index(lua.string("s"), lua.string("len"))), "(\"s\").len");
}

UNIT_TEST(LuaIr, Calls) {
    // A call should have its arguments in parentheses, unless a table is all that it takes.
    LuaIr lua;
    EXPECT_EQ(lua.toString(lua.call(lua.name("f"))), "f()");
    EXPECT_EQ(lua.toString(lua.call(lua.name("f"), {lua.number(1), lua.string("x")})), "f(1, \"x\")");

    int table = lua.table();
    lua.append(table, lua.field(lua.name("Id"), lua.number(5)));
    lua.append(table, lua.field(lua.name("On"), lua.boolean(true)));
    EXPECT_EQ(lua.toString(lua.call(lua.path({"evt", "SetLight"}), {table})), "evt.SetLight{Id = 5, On = true}");
    EXPECT_EQ(lua.toString(lua.call(lua.name("f"), {lua.table()})), "f{}");
    EXPECT_EQ(lua.toString(lua.call(lua.name("f"), {lua.table(), lua.number(1)})), "f({}, 1)");
}

UNIT_TEST(LuaIr, Operators) {
    // An operand should get parentheses only where Lua would group it another way without them.
    LuaIr lua;
    auto name = [&](std::string_view text) { return lua.name(text); };
    auto equal = [&](std::string_view text, int value) { return lua.binary(LUA_IR_EQUAL, lua.name(text), lua.number(value)); };

    EXPECT_EQ(lua.toString(lua.binary(LUA_IR_OR, lua.binary(LUA_IR_OR, equal("i", 0), equal("i", 2)), equal("i", 3))), "i == 0 or i == 2 or i == 3");
    EXPECT_EQ(lua.toString(lua.negation(lua.binary(LUA_IR_OR, name("a"), name("b")))), "not (a or b)");
    EXPECT_EQ(lua.toString(lua.negation(lua.call(name("f")))), "not f()");
    EXPECT_EQ(lua.toString(lua.binary(LUA_IR_ADD, lua.binary(LUA_IR_MULTIPLY, lua.number(9), name("h")), lua.binary(LUA_IR_MULTIPLY, lua.number(30), name("m")))), "9*h + 30*m");
    EXPECT_EQ(lua.toString(lua.binary(LUA_IR_MULTIPLY, lua.binary(LUA_IR_ADD, name("a"), name("b")), name("c"))), "(a + b)*c");
    EXPECT_EQ(lua.toString(lua.binary(LUA_IR_MODULO, name("a"), lua.binary(LUA_IR_MODULO, name("b"), name("c")))), "a % (b % c)");
    EXPECT_EQ(lua.toString(lua.binary(LUA_IR_MODULO, lua.call(lua.path({"Game", "Rand"})), lua.number(3))), "Game.Rand() % 3");
}

UNIT_TEST(LuaIr, Statements) {
    // Statements should go one per line, and a block one step deeper than what holds it. A label should stand one step
    // out, an if inside an if should become an elseif, and a do around a lone return should stay on one line.
    LuaIr lua;
    int jumping = lua.block();
    lua.append(jumping, lua.jump("_5"));
    int returning = lua.block();
    lua.append(returning, lua.result(lua.name("visible")));
    int early = lua.block();
    lua.append(early, lua.result());

    int body = lua.block();
    lua.append(body, lua.local("visible", lua.boolean(true)));
    lua.append(body, lua.local("i"));
    lua.append(body, lua.assignment(lua.name("i"), lua.number(1)));
    lua.append(body, lua.branch(lua.name("a"), jumping, lua.branch(lua.name("b"), lua.block(), returning)));
    lua.append(body, lua.scope(early));
    lua.append(body, lua.label("_5"));
    lua.append(body, lua.call(lua.name("f")));

    int chunk = lua.block();
    lua.append(chunk, lua.assignment(lua.index(lua.path({"evt", "map"}), lua.number(1)), lua.function(body)));
    lua.append(chunk, lua.blankLine());
    lua.append(chunk, lua.namedFunction(lua.path({"events", "LoadMap"}), lua.block()));
    lua.append(chunk, lua.call(lua.name("Timer"), {lua.function(lua.block()), lua.name("day")}));

    EXPECT_EQ(lua.toString(chunk),
              "evt.map[1] = function()\n"
              "    local visible = true\n"
              "    local i\n"
              "    i = 1\n"
              "    if a then\n"
              "        goto _5\n"
              "    elseif b then\n"
              "    else\n"
              "        return visible\n"
              "    end\n"
              "    do return end\n"
              "::_5::\n"
              "    f()\n"
              "end\n"
              "\n"
              "function events.LoadMap()\n"
              "end\n"
              "Timer(function()\n"
              "end, day)\n");
}

UNIT_TEST(LuaIr, MultilineTable) {
    // A multiline table should have a field on each line, with a comma after every one of them.
    LuaIr lua;
    int table = lua.multilineTable();
    lua.append(table, lua.field(lua.number(1), lua.string("a")));
    lua.append(table, lua.field(lua.number(3), lua.string("b")));
    int chunk = lua.block();
    lua.append(chunk, lua.local("TXT", lua.call(lua.name("Localize"), {table})));

    EXPECT_EQ(lua.toString(chunk),
              "local TXT = Localize{\n"
              "    [1] = \"a\",\n"
              "    [3] = \"b\",\n"
              "}\n");
}
