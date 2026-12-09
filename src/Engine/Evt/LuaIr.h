#pragma once

#include <cassert>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>

#include "Utility/SmallVector.h"

/**
 * A node of a Lua tree, as its index in the tree that holds it.
 */
enum class LuaIrRef : int {
    LUA_IR_REF_NONE = -1,
};
using enum LuaIrRef;

/**
 * What a node of a Lua tree is. The comments say what the children of a node are, in order, and how the printer
 * writes the node where it has a choice.
 */
enum class LuaIrKind {
    LUA_IR_BOOLEAN,
    LUA_IR_NUMBER,
    LUA_IR_STRING,
    LUA_IR_NAME,       // A variable.
    LUA_IR_INDEX,      // An object and a key. It's `object.key` if the key is a string that can be a name, and `object[key]` if not.
    LUA_IR_CALL,       // A function and its arguments. A single table as the arguments goes without the parentheses, `f{...}`.
    LUA_IR_TABLE,      // Fields.
    LUA_IR_FIELD,      // A key and a value. It's `key = value` if the key is a string that can be a name, and `[key] = value` if not.
    LUA_IR_FUNCTION,   // The block of a `function() ... end`.
    LUA_IR_NOT,        // An operand.
    LUA_IR_OR,         // Two operands.
    LUA_IR_EQUAL,      // Two operands.
    LUA_IR_ADD,        // Two operands.
    LUA_IR_MULTIPLY,   // Two operands.
    LUA_IR_MODULO,     // Two operands.

    LUA_IR_BLOCK,      // Statements. A call is a statement too.
    LUA_IR_LOCAL,      // A name, and a value if the variable gets one.
    LUA_IR_ASSIGNMENT, // A target and a value. A function that goes into a path of names is written `function a.b() ... end`.
    LUA_IR_IF,         // A condition and a block. After them can go a block for an `else`, or another if for an `elseif`.
    LUA_IR_GOTO,
    LUA_IR_LABEL,      // It's written one indent out, to stand out from the code that it marks.
    LUA_IR_RETURN,     // A value, if one is returned. Lua takes a return only at the end of a block, so anywhere else it's `do return end`.
    LUA_IR_BLANK_LINE,
};
using enum LuaIrKind;

struct LuaIrNode {
    LuaIrKind kind = LUA_IR_BLOCK;
    LuaIrRef parent = LUA_IR_REF_NONE;
    LuaIrRef firstChild = LUA_IR_REF_NONE;
    LuaIrRef lastChild = LUA_IR_REF_NONE;
    LuaIrRef nextSibling = LUA_IR_REF_NONE;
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
 * A node goes into one parent and only once. What a `make` function takes as children must be nodes of this tree
 * that have no parent yet.
 */
class LuaIr {
 public:
    LuaIrRef makeBoolean(bool value);
    LuaIrRef makeNumber(double value);
    LuaIrRef makeHexNumber(uint64_t value);
    LuaIrRef makeString(std::string_view value);
    LuaIrRef makeName(std::string_view name);

    /**
     * @param object                    What is indexed. It must be a name, an index or a call, which Lua indexes
     *                                  without parentheses.
     * @param key                       Key to index it by.
     * @return                          The index.
     */
    LuaIrRef makeIndex(LuaIrRef object, LuaIrRef key);

    /**
     * @param names                     Names to chain, e.g. `{"evt", "map"}`.
     * @return                          The first name indexed by the rest, `evt.map`.
     */
    LuaIrRef makePath(std::initializer_list<std::string_view> names);

    /**
     * @param function                  What is called. It must be a name, an index or a call, as in `makeIndex`.
     * @param arguments                 Arguments of the call. More can be added with `append`.
     * @return                          The call.
     */
    LuaIrRef makeCall(LuaIrRef function, std::initializer_list<LuaIrRef> arguments = {});

    LuaIrRef makeTable();
    LuaIrRef makeMultilineTable();
    LuaIrRef makeField(LuaIrRef key, LuaIrRef value);
    LuaIrRef makeFunction(LuaIrRef block);
    LuaIrRef makeNot(LuaIrRef operand);

    /**
     * @param kind                      One of the kinds that take two operands.
     * @param left                      Left operand.
     * @param right                     Right operand.
     * @return                          The operation.
     */
    LuaIrRef makeBinary(LuaIrKind kind, LuaIrRef left, LuaIrRef right);

    LuaIrRef makeBlock();
    LuaIrRef makeLocal(std::string_view name, LuaIrRef value = LUA_IR_REF_NONE);
    LuaIrRef makeAssignment(LuaIrRef target, LuaIrRef value);

    /**
     * @param condition                 Condition of the if.
     * @param block                     Block that runs if it holds.
     * @param otherwise                 A block for an `else`, an if for an `elseif`, or `LUA_IR_REF_NONE`.
     * @return                          The if.
     */
    LuaIrRef makeIf(LuaIrRef condition, LuaIrRef block, LuaIrRef otherwise = LUA_IR_REF_NONE);

    LuaIrRef makeGoto(std::string_view label);
    LuaIrRef makeLabel(std::string_view label);
    LuaIrRef makeReturn(LuaIrRef value = LUA_IR_REF_NONE);
    LuaIrRef makeBlankLine();

    /**
     * @param parent                    A block, a table or a call.
     * @param child                     Statement, field or argument to add to its end.
     */
    void append(LuaIrRef parent, LuaIrRef child);

    /**
     * @param root                      A block or an expression.
     * @param[out] result               String to add its code to. A block comes out as its lines, and an expression
     *                                  with no line end after it.
     */
    void print(LuaIrRef root, std::string &result) const;

    /**
     * @param root                      A block or an expression.
     * @return                          Its code, see `print`.
     */
    std::string toString(LuaIrRef root) const;

 private:
    friend class LuaIrPrinter;

    const LuaIrNode &node(LuaIrRef ref) const {
        assert(static_cast<size_t>(ref) < _nodes.size());
        return _nodes[static_cast<int>(ref)];
    }

    LuaIrNode &node(LuaIrRef ref) {
        assert(static_cast<size_t>(ref) < _nodes.size());
        return _nodes[static_cast<int>(ref)];
    }

    std::string_view text(LuaIrRef ref) const;
    LuaIrRef add(LuaIrKind kind, std::initializer_list<LuaIrRef> children = {});
    LuaIrRef addText(LuaIrKind kind, std::string_view text);
    void link(LuaIrRef parent, LuaIrRef child);

 private:
    gch::small_vector<LuaIrNode, 48> _nodes; // 48 are enough for a call with nine arguments.
    gch::small_vector<char, 128> _text;
};
