#pragma once

#include <initializer_list>
#include <string>
#include <string_view>

#include "Utility/SmallVector.h"

/**
 * What a node of a Lua tree is. The comments say what the children of a node are, in order.
 */
enum class LuaIrKind {
    LUA_IR_BOOLEAN,        // `true` or `false`.
    LUA_IR_NUMBER,
    LUA_IR_STRING,         // A string in quotes.
    LUA_IR_NAME,           // A name of a variable.
    LUA_IR_INDEX,          // An object and a key. It's `object.key` if the key is a string that can be a name, and `object[key]` if not.
    LUA_IR_CALL,           // A function and its arguments. A single table as the arguments goes without the parentheses, `f{...}`.
    LUA_IR_TABLE,          // The fields of a table.
    LUA_IR_FIELD,          // A key and a value. It's `key = value` if the key is a name, and `[key] = value` if not.
    LUA_IR_FUNCTION,       // The block of a `function() ... end`.
    LUA_IR_NOT,            // An operand.
    LUA_IR_OR,             // Two operands, here and in the kinds below.
    LUA_IR_EQUAL,
    LUA_IR_ADD,
    LUA_IR_MULTIPLY,
    LUA_IR_MODULO,

    LUA_IR_BLOCK,          // Statements. A call is a statement too.
    LUA_IR_LOCAL,          // A name, and a value if the variable gets one.
    LUA_IR_ASSIGNMENT,     // A target and a value.
    LUA_IR_NAMED_FUNCTION, // The name and the block of a `function a.b() ... end`.
    LUA_IR_IF,             // A condition and a block. After them can go a block for an `else`, or another if for an `elseif`.
    LUA_IR_DO,             // A block.
    LUA_IR_GOTO,
    LUA_IR_LABEL,
    LUA_IR_RETURN,         // A value, if one is returned.
    LUA_IR_BLANK_LINE,
};
using enum LuaIrKind;

/**
 * A node of a Lua tree. Other nodes are indices into the tree that holds this one.
 */
struct LuaIrNode {
    LuaIrKind kind = LUA_IR_BLOCK;
    int parent = -1;
    int firstChild = -1;
    int lastChild = -1;
    int nextSibling = -1;
    union {
        bool boolean;
        struct {
            double value;
            bool isHex; // Whether it's written as `0x...`.
        } number;
        struct {
            int offset;
            int size;
        } text; // Where the tree keeps the text of a string, a name, a goto or a label.
        bool isMultiline; // Whether the fields of a table go one per line.
    } data = {};
};

/**
 * Lua code as a tree. All nodes of a tree sit in one array and all their text in one buffer. Both have room for a
 * small tree inside the object, so the call of one evt command takes no allocation, and a big tree takes a few.
 *
 * Every function that makes a node returns its index. A node goes into one parent and only once.
 */
class LuaIr {
 public:
    static constexpr int NONE = -1;

    int boolean(bool value);
    int number(double value);
    int hexNumber(double value);
    int string(std::string_view value);
    int name(std::string_view text);
    int index(int object, int key);

    /**
     * @param names                     Names to chain, e.g. `{"evt", "map"}`.
     * @return                          The first name indexed by the rest, `evt.map`.
     */
    int path(std::initializer_list<std::string_view> names);

    int call(int callee, std::initializer_list<int> arguments = {});
    int table();
    int multilineTable();
    int field(int key, int value);
    int function(int body);
    int negation(int operand);

    /**
     * @param kind                      One of the kinds that take two operands.
     * @param left                      Left operand.
     * @param right                     Right operand.
     * @return                          The operation.
     */
    int binary(LuaIrKind kind, int left, int right);

    int block();
    int local(std::string_view variable, int value = NONE);
    int assignment(int target, int value);
    int namedFunction(int target, int body);

    /**
     * @param condition                 Condition of an if.
     * @param body                      Block that runs if it holds.
     * @param otherwise                 A block for an `else`, an if for an `elseif`, or `NONE`.
     * @return                          The if.
     */
    int branch(int condition, int body, int otherwise = NONE);

    int scope(int body);
    int jump(std::string_view target);
    int label(std::string_view text);
    int result(int value = NONE);
    int blankLine();

    /**
     * @param parent                    A block, a table or a call.
     * @param child                     Statement, field or argument to add to its end.
     */
    void append(int parent, int child);

    const LuaIrNode &node(int index) const {
        return _nodes[index];
    }

    /**
     * @param index                     A string, a name, a goto or a label.
     * @return                          Its text.
     */
    std::string_view text(int index) const;

    /**
     * @param root                      Node to print.
     * @param[out] result               String to add its code to. A block comes out as its lines, and anything else
     *                                  as an expression, with no line end after it.
     */
    void print(int root, std::string &result) const;

    /**
     * @param root                      Node to print.
     * @return                          Its code, see `print`.
     */
    std::string toString(int root) const;

 private:
    int add(LuaIrKind kind, std::initializer_list<int> children = {});
    int addText(LuaIrKind kind, std::string_view text);

 private:
    gch::small_vector<LuaIrNode, 48> _nodes; // 48 are enough for a call with nine arguments.
    gch::small_vector<char, 128> _text;
};

/**
 * @param text                          Text to quote.
 * @return                              The text as a Lua string.
 */
std::string luaString(std::string_view text);
