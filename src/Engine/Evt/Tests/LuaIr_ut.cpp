#include <string>
#include <string_view>

#include "Testing/Unit/UnitTest.h"

#include "Engine/Evt/LuaIr.h"

UNIT_TEST(LuaIr, Values) {
    // A whole number should have no fraction, a hex number should stay hex, and a string should be quoted and escaped.
    LuaIr lua;
    EXPECT_EQ(lua.toString(lua.makeBoolean(true)), "true");
    EXPECT_EQ(lua.toString(lua.makeBoolean(false)), "false");
    EXPECT_EQ(lua.toString(lua.makeNumber(240)), "240");
    EXPECT_EQ(lua.toString(lua.makeNumber(2.5)), "2.5");
    EXPECT_EQ(lua.toString(lua.makeNumber(-1)), "-1");
    EXPECT_EQ(lua.toString(lua.makeHexNumber(0x10080)), "0x10080");
    EXPECT_EQ(lua.toString(lua.makeString("a \"b\"\n")), "\"a \\\"b\\\"\\n\"");
}

UNIT_TEST(LuaIr, Indexing) {
    // A string key that can be a name should go after a dot, and any other key into brackets. What is indexed should
    // get parentheses if Lua can't index it as it stands.
    LuaIr lua;
    EXPECT_EQ(lua.toString(lua.makePath({"evt", "map"})), "evt.map");
    EXPECT_EQ(lua.toString(lua.makeIndex(lua.makePath({"evt", "map"}), lua.makeNumber(5))), "evt.map[5]");
    EXPECT_EQ(lua.toString(lua.makeIndex(lua.makeName("t"), lua.makeName("key"))), "t[key]");
    EXPECT_EQ(lua.toString(lua.makeIndex(lua.makeName("t"), lua.makeString("end"))), "t[\"end\"]");
    EXPECT_EQ(lua.toString(lua.makeIndex(lua.makeName("t"), lua.makeString("two words"))), "t[\"two words\"]");
    EXPECT_EQ(lua.toString(lua.makeIndex(lua.makeString("s"), lua.makeString("len"))), "(\"s\").len");
}

UNIT_TEST(LuaIr, Tables) {
    // A field should follow the rule of an index: a string key that can be a name goes bare, any other key into
    // brackets. A multiline table should have a field on each line, with a comma after every one of them.
    LuaIr lua;
    LuaIrRef table = lua.makeTable();
    lua.append(table, lua.makeField(lua.makeString("Id"), lua.makeNumber(5)));
    lua.append(table, lua.makeField(lua.makeString("two words"), lua.makeBoolean(true)));
    lua.append(table, lua.makeField(lua.makeNumber(3), lua.makeName("x")));
    lua.append(table, lua.makeField(lua.makeName("key"), lua.makeNumber(1)));
    EXPECT_EQ(lua.toString(table), "{Id = 5, [\"two words\"] = true, [3] = x, [key] = 1}");

    LuaIrRef texts = lua.makeMultilineTable();
    lua.append(texts, lua.makeField(lua.makeNumber(1), lua.makeString("a")));
    lua.append(texts, lua.makeField(lua.makeNumber(3), lua.makeString("b")));
    LuaIrRef script = lua.makeBlock();
    lua.append(script, lua.makeLocal("TXT", lua.makeCall(lua.makeName("Localize"), {texts})));
    EXPECT_EQ(lua.toString(script),
              "local TXT = Localize{\n"
              "    [1] = \"a\",\n"
              "    [3] = \"b\",\n"
              "}\n");
}

UNIT_TEST(LuaIr, Calls) {
    // A call should have its arguments in parentheses, unless a table is all that it takes.
    LuaIr lua;
    EXPECT_EQ(lua.toString(lua.makeCall(lua.makeName("f"))), "f()");
    EXPECT_EQ(lua.toString(lua.makeCall(lua.makeName("f"), {lua.makeNumber(1), lua.makeString("x")})), "f(1, \"x\")");
    EXPECT_EQ(lua.toString(lua.makeCall(lua.makeName("f"), {lua.makeTable()})), "f{}");
    EXPECT_EQ(lua.toString(lua.makeCall(lua.makeName("f"), {lua.makeTable(), lua.makeNumber(1)})), "f({}, 1)");
    EXPECT_EQ(lua.toString(lua.makeCall(lua.makeCall(lua.makeName("f")))), "f()()");

    // A statement that starts with a parenthesis should get a semicolon in front, so that Lua doesn't read it as a
    // call of what the statement before it ends with.
    LuaIrRef script = lua.makeBlock();
    lua.append(script, lua.makeCall(lua.makeName("f")));
    lua.append(script, lua.makeCall(lua.makeFunction(lua.makeBlock())));
    EXPECT_EQ(lua.toString(script),
              "f()\n"
              ";(function()\n"
              "end)()\n");
}

UNIT_TEST(LuaIr, Operators) {
    // An operand should get parentheses only where Lua would group it another way without them.
    LuaIr lua;
    auto name = [&](std::string_view text) { return lua.makeName(text); };
    auto equal = [&](std::string_view text, int value) { return lua.makeBinary(LUA_IR_EQUAL, lua.makeName(text), lua.makeNumber(value)); };

    EXPECT_EQ(lua.toString(lua.makeBinary(LUA_IR_OR, lua.makeBinary(LUA_IR_OR, equal("i", 0), equal("i", 2)), equal("i", 3))), "i == 0 or i == 2 or i == 3");
    EXPECT_EQ(lua.toString(lua.makeNot(lua.makeBinary(LUA_IR_OR, name("a"), name("b")))), "not (a or b)");
    EXPECT_EQ(lua.toString(lua.makeNot(lua.makeCall(name("f")))), "not f()");
    EXPECT_EQ(lua.toString(lua.makeBinary(LUA_IR_ADD, lua.makeBinary(LUA_IR_MULTIPLY, lua.makeNumber(9), name("h")), lua.makeBinary(LUA_IR_MULTIPLY, lua.makeNumber(30), name("m")))), "9*h + 30*m");
    EXPECT_EQ(lua.toString(lua.makeBinary(LUA_IR_MULTIPLY, lua.makeBinary(LUA_IR_ADD, name("a"), name("b")), name("c"))), "(a + b)*c");
    EXPECT_EQ(lua.toString(lua.makeBinary(LUA_IR_MODULO, name("a"), lua.makeBinary(LUA_IR_MODULO, name("b"), name("c")))), "a % (b % c)");
    EXPECT_EQ(lua.toString(lua.makeBinary(LUA_IR_MODULO, lua.makeCall(lua.makePath({"Game", "Rand"})), lua.makeNumber(3))), "Game.Rand() % 3");
}

UNIT_TEST(LuaIr, Statements) {
    // Statements should go one per line, and a block one step deeper than what holds it. A label should stand one step
    // out, an if in the place of an else should become an elseif, and a return that isn't the last statement of its
    // block should go into a do.
    LuaIr lua;
    LuaIrRef jumping = lua.makeBlock();
    lua.append(jumping, lua.makeGoto("_5"));
    LuaIrRef returning = lua.makeBlock();
    lua.append(returning, lua.makeReturn(lua.makeName("visible")));

    LuaIrRef body = lua.makeBlock();
    lua.append(body, lua.makeLocal("visible", lua.makeBoolean(true)));
    lua.append(body, lua.makeLocal("i"));
    lua.append(body, lua.makeAssignment(lua.makeName("i"), lua.makeNumber(1)));
    lua.append(body, lua.makeIf(lua.makeName("a"), jumping, lua.makeIf(lua.makeName("b"), lua.makeBlock(), returning)));
    lua.append(body, lua.makeReturn());
    lua.append(body, lua.makeLabel("_5"));
    lua.append(body, lua.makeCommented(lua.makeCall(lua.makeName("f")), lua.makeString("text")));
    lua.append(body, lua.makeReturn(lua.makeName("visible")));

    LuaIrRef script = lua.makeBlock();
    lua.append(script, lua.makeAssignment(lua.makeIndex(lua.makePath({"evt", "map"}), lua.makeNumber(1)), lua.makeFunction(body)));
    lua.append(script, lua.makeBlankLine());
    lua.append(script, lua.makeCall(lua.makeName("Timer"), {lua.makeFunction(lua.makeBlock()), lua.makeName("day")}));

    EXPECT_EQ(lua.toString(script),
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
              "    f()  -- \"text\"\n"
              "    return visible\n"
              "end\n"
              "\n"
              "Timer(function()\n"
              "end, day)\n");
}

UNIT_TEST(LuaIr, FunctionAssignment) {
    // A function that goes into a path of names should be written as a named function, and into anything else as an
    // assignment.
    LuaIr lua;
    LuaIrRef script = lua.makeBlock();
    lua.append(script, lua.makeAssignment(lua.makePath({"events", "LoadMap"}), lua.makeFunction(lua.makeBlock())));
    lua.append(script, lua.makeAssignment(lua.makeName("f"), lua.makeFunction(lua.makeBlock())));
    lua.append(script, lua.makeAssignment(lua.makeIndex(lua.makeName("t"), lua.makeNumber(1)), lua.makeFunction(lua.makeBlock())));

    EXPECT_EQ(lua.toString(script),
              "function events.LoadMap()\n"
              "end\n"
              "function f()\n"
              "end\n"
              "t[1] = function()\n"
              "end\n");
}
