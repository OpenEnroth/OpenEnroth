#include "LuaIr.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

#include "Utility/String/Format.h"

static constexpr std::string_view INDENT = "    ";

static constexpr std::array<std::string_view, 22> KEYWORDS = {
    "and", "break", "do", "else", "elseif", "end", "false", "for", "function", "goto", "if",
    "in", "local", "nil", "not", "or", "repeat", "return", "then", "true", "until", "while"
};

struct BinaryOperator {
    LuaIrKind kind;
    int precedence; // Higher holds its operands tighter. These are the precedences of Lua.
    std::string_view text;
};

static constexpr std::array<BinaryOperator, 5> BINARY_OPERATORS = {{
    {LUA_IR_OR, 1, " or "},
    {LUA_IR_EQUAL, 3, " == "},
    {LUA_IR_ADD, 5, " + "},
    {LUA_IR_MULTIPLY, 6, "*"}, // Tight, the way MMExtension's scripts write `5*const.Minute`.
    {LUA_IR_MODULO, 6, " % "},
}};

static constexpr int NOT_PRECEDENCE = 7;
static constexpr int VALUE_PRECEDENCE = 9;

static const BinaryOperator *binaryOperator(LuaIrKind kind) {
    auto pos = std::ranges::find(BINARY_OPERATORS, kind, &BinaryOperator::kind);
    return pos == BINARY_OPERATORS.end() ? nullptr : &*pos;
}

static int precedence(LuaIrKind kind) {
    if (const BinaryOperator *op = binaryOperator(kind))
        return op->precedence;
    return kind == LUA_IR_NOT ? NOT_PRECEDENCE : VALUE_PRECEDENCE;
}

static bool isName(std::string_view text) {
    auto isLetter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
    auto isDigit = [](char c) { return c >= '0' && c <= '9'; };

    if (text.empty() || !isLetter(text[0]) || std::ranges::contains(KEYWORDS, text))
        return false;
    return std::ranges::all_of(text, [&](char c) { return isLetter(c) || isDigit(c); });
}

/**
 * Prints a Lua tree, see `LuaIr::print`.
 */
class LuaIrPrinter {
 public:
    LuaIrPrinter(const LuaIr &lua, std::string &result) : _lua(lua), _result(result) {}

    /**
     * @param block                     Block to print.
     * @param depth                     How far its lines are indented.
     */
    void printBlock(LuaIrRef block, int depth) {
        assert(_lua.node(block).kind == LUA_IR_BLOCK);
        for (LuaIrRef statement = _lua.node(block).firstChild; statement != LUA_IR_NONE; statement = _lua.node(statement).nextSibling)
            printLines(statement, depth);
    }

    /**
     * @param expression                Expression to print.
     * @param depth                     How far the line that it starts on is indented.
     */
    void printExpression(LuaIrRef expression, int depth) {
        const LuaIrNode &node = _lua.node(expression);
        switch (node.kind) {
        case LUA_IR_BOOLEAN:
            _result += node.data.boolean ? "true" : "false";
            break;
        case LUA_IR_NUMBER:
            printNumber(node);
            break;
        case LUA_IR_STRING:
            printString(_lua.text(expression));
            break;
        case LUA_IR_NAME:
            _result += _lua.text(expression);
            break;
        case LUA_IR_INDEX:
            printPrefix(node.firstChild, depth);
            if (isNameKey(node.lastChild)) {
                _result += '.';
                _result += _lua.text(node.lastChild);
            } else {
                _result += '[';
                printExpression(node.lastChild, depth);
                _result += ']';
            }
            break;
        case LUA_IR_CALL: {
            LuaIrRef argument = _lua.node(node.firstChild).nextSibling;
            printPrefix(node.firstChild, depth);
            if (argument != LUA_IR_NONE && argument == node.lastChild && _lua.node(argument).kind == LUA_IR_TABLE) {
                printExpression(argument, depth);
            } else {
                _result += '(';
                printList(argument, depth);
                _result += ')';
            }
            break;
        }
        case LUA_IR_TABLE:
            if (node.data.isMultiline) {
                _result += "{\n";
                for (LuaIrRef field = node.firstChild; field != LUA_IR_NONE; field = _lua.node(field).nextSibling) {
                    printIndent(depth + 1);
                    printExpression(field, depth + 1);
                    _result += ",\n";
                }
                printIndent(depth);
                _result += '}';
            } else {
                _result += '{';
                printList(node.firstChild, depth);
                _result += '}';
            }
            break;
        case LUA_IR_FIELD:
            if (isNameKey(node.firstChild)) {
                _result += _lua.text(node.firstChild);
            } else {
                _result += '[';
                printExpression(node.firstChild, depth);
                _result += ']';
            }
            _result += " = ";
            printExpression(node.lastChild, depth);
            break;
        case LUA_IR_FUNCTION:
            _result += "function()\n";
            printBlock(node.firstChild, depth + 1);
            printIndent(depth);
            _result += "end";
            break;
        case LUA_IR_NOT:
            _result += "not ";
            printOperand(node.firstChild, NOT_PRECEDENCE, depth);
            break;
        case LUA_IR_COMMENTED:
            printExpression(node.firstChild, depth);
            printComment(node.lastChild, depth);
            break;
        default: {
            const BinaryOperator *op = binaryOperator(node.kind);
            assert(op);
            printOperand(node.firstChild, op->precedence, depth);
            _result += op->text;
            printOperand(node.lastChild, op->precedence + 1, depth); // These all group to the left.
            break;
        }
        }
    }

 private:
    void printIndent(int depth) {
        for (int i = 0; i < depth; i++)
            _result += INDENT;
    }

    void printNumber(const LuaIrNode &node) {
        double value = node.data.number.value;
        if (node.data.number.isHex) {
            fmt::format_to(std::back_inserter(_result), "0x{:X}", static_cast<uint64_t>(value));
        } else if (value == std::floor(value) && std::abs(value) < 1e15) {
            fmt::format_to(std::back_inserter(_result), "{}", static_cast<int64_t>(value));
        } else {
            fmt::format_to(std::back_inserter(_result), "{}", value);
        }
    }

    void printString(std::string_view text) {
        _result += '"';
        for (char c : text) {
            if (c == '"' || c == '\\') {
                _result += '\\';
                _result += c;
            } else if (c == '\n') {
                _result += "\\n";
            } else if (c == '\r') {
                _result += "\\r";
            } else if (static_cast<unsigned char>(c) < 0x20) {
                fmt::format_to(std::back_inserter(_result), "\\{:03}", static_cast<int>(c));
            } else {
                _result += c;
            }
        }
        _result += '"';
    }

    void printComment(LuaIrRef value, int depth) {
        _result += "  -- ";
        printExpression(value, depth);
    }

    // Prints the expressions from `first` on, with commas between them.
    void printList(LuaIrRef first, int depth) {
        for (LuaIrRef expression = first; expression != LUA_IR_NONE; expression = _lua.node(expression).nextSibling) {
            if (expression != first)
                _result += ", ";
            printExpression(expression, depth);
        }
    }

    // Prints an expression that is indexed or called.
    void printPrefix(LuaIrRef expression, int depth) {
        LuaIrKind kind = _lua.node(expression).kind;
        bool isBare = kind == LUA_IR_NAME || kind == LUA_IR_INDEX || kind == LUA_IR_CALL; // Lua takes anything else only in parentheses.
        if (!isBare)
            _result += '(';
        printExpression(expression, depth);
        if (!isBare)
            _result += ')';
    }

    /**
     * @param expression                Operand to print.
     * @param minPrecedence             The lowest precedence that the operand can have without parentheses.
     * @param depth                     How far the line that it starts on is indented.
     */
    void printOperand(LuaIrRef expression, int minPrecedence, int depth) {
        bool isBare = precedence(_lua.node(expression).kind) >= minPrecedence;
        if (!isBare)
            _result += '(';
        printExpression(expression, depth);
        if (!isBare)
            _result += ')';
    }

    bool isNameKey(LuaIrRef key) const {
        return _lua.node(key).kind == LUA_IR_STRING && isName(_lua.text(key));
    }

    bool isNamePath(LuaIrRef expression) const {
        const LuaIrNode &node = _lua.node(expression);
        return node.kind == LUA_IR_NAME || (node.kind == LUA_IR_INDEX && isNameKey(node.lastChild) && isNamePath(node.firstChild));
    }

    // Prints a statement with its indent and its line ends.
    void printLines(LuaIrRef statement, int depth) {
        const LuaIrNode &node = _lua.node(statement);
        switch (node.kind) {
        case LUA_IR_BLANK_LINE:
            _result += '\n';
            break;
        case LUA_IR_LABEL:
            printIndent(depth - 1);
            _result += "::";
            _result += _lua.text(statement);
            _result += "::\n";
            break;
        case LUA_IR_IF:
            printIndent(depth);
            _result += "if ";
            printBranches(statement, depth);
            printIndent(depth);
            _result += "end\n";
            break;
        default:
            printIndent(depth);
            if (node.kind == LUA_IR_RETURN && node.nextSibling != LUA_IR_NONE) {
                _result += "do ";
                printStatement(statement, depth);
                _result += " end";
            } else {
                if (startsWithParenthesis(statement))
                    _result += ';'; // Without it Lua reads the line as a call of what the line before ends with.
                printStatement(statement, depth);
            }
            _result += '\n';
            break;
        }
    }

    bool startsWithParenthesis(LuaIrRef statement) const {
        const LuaIrNode &node = _lua.node(statement);
        if (node.kind == LUA_IR_COMMENTED || node.kind == LUA_IR_ASSIGNMENT)
            return startsWithParenthesis(node.firstChild);
        if (node.kind != LUA_IR_CALL && node.kind != LUA_IR_INDEX)
            return false;

        LuaIrKind prefix = _lua.node(node.firstChild).kind;
        if (prefix == LUA_IR_CALL || prefix == LUA_IR_INDEX)
            return startsWithParenthesis(node.firstChild);
        return prefix != LUA_IR_NAME;
    }

    // Prints a statement other than an if, with no indent and no line end.
    void printStatement(LuaIrRef statement, int depth) {
        const LuaIrNode &node = _lua.node(statement);
        switch (node.kind) {
        case LUA_IR_CALL:
            printExpression(statement, depth);
            break;
        case LUA_IR_COMMENTED:
            printStatement(node.firstChild, depth);
            printComment(node.lastChild, depth);
            break;
        case LUA_IR_LOCAL:
            _result += "local ";
            printExpression(node.firstChild, depth);
            if (node.lastChild != node.firstChild) {
                _result += " = ";
                printExpression(node.lastChild, depth);
            }
            break;
        case LUA_IR_ASSIGNMENT:
            if (_lua.node(node.lastChild).kind == LUA_IR_FUNCTION && isNamePath(node.firstChild)) {
                _result += "function ";
                printExpression(node.firstChild, depth);
                _result += "()\n";
                printBlock(_lua.node(node.lastChild).firstChild, depth + 1);
                printIndent(depth);
                _result += "end";
            } else {
                printExpression(node.firstChild, depth);
                _result += " = ";
                printExpression(node.lastChild, depth);
            }
            break;
        case LUA_IR_GOTO:
            _result += "goto ";
            _result += _lua.text(statement);
            break;
        case LUA_IR_RETURN:
            _result += "return";
            if (node.firstChild != LUA_IR_NONE) {
                _result += ' ';
                printExpression(node.firstChild, depth);
            }
            break;
        default:
            assert(false);
        }
    }

    // Prints an if from its condition on, up to its `end`.
    void printBranches(LuaIrRef branch, int depth) {
        LuaIrRef condition = _lua.node(branch).firstChild;
        LuaIrRef block = _lua.node(condition).nextSibling;
        LuaIrRef otherwise = _lua.node(block).nextSibling;

        printExpression(condition, depth);
        _result += " then\n";
        printBlock(block, depth + 1);
        if (otherwise == LUA_IR_NONE)
            return;

        printIndent(depth);
        if (_lua.node(otherwise).kind == LUA_IR_IF) {
            _result += "elseif ";
            printBranches(otherwise, depth);
        } else {
            _result += "else\n";
            printBlock(otherwise, depth + 1);
        }
    }

 private:
    const LuaIr &_lua;
    std::string &_result;
};

LuaIrRef LuaIr::makeBoolean(bool value) {
    LuaIrRef result = add(LUA_IR_BOOLEAN);
    node(result).data.boolean = value;
    return result;
}

LuaIrRef LuaIr::makeNumber(double value) {
    assert(std::isfinite(value));

    LuaIrRef result = add(LUA_IR_NUMBER);
    node(result).data.number = {value, false};
    return result;
}

LuaIrRef LuaIr::makeHexNumber(uint64_t value) {
    LuaIrRef result = add(LUA_IR_NUMBER);
    node(result).data.number = {static_cast<double>(value), true};
    return result;
}

LuaIrRef LuaIr::makeString(std::string_view value) {
    return addText(LUA_IR_STRING, value);
}

LuaIrRef LuaIr::makeName(std::string_view name) {
    assert(isName(name));
    return addText(LUA_IR_NAME, name);
}

LuaIrRef LuaIr::makeIndex(LuaIrRef object, LuaIrRef key) {
    return add(LUA_IR_INDEX, {object, key});
}

LuaIrRef LuaIr::makePath(std::initializer_list<std::string_view> names) {
    assert(names.size() != 0);

    LuaIrRef result = LUA_IR_NONE;
    for (std::string_view name : names)
        result = result == LUA_IR_NONE ? makeName(name) : makeIndex(result, makeString(name));
    return result;
}

LuaIrRef LuaIr::makeCall(LuaIrRef function, std::initializer_list<LuaIrRef> arguments) {
    LuaIrRef result = add(LUA_IR_CALL, {function});
    for (LuaIrRef argument : arguments)
        link(result, argument);
    return result;
}

LuaIrRef LuaIr::makeTable() {
    LuaIrRef result = add(LUA_IR_TABLE);
    node(result).data.isMultiline = false;
    return result;
}

LuaIrRef LuaIr::makeMultilineTable() {
    LuaIrRef result = add(LUA_IR_TABLE);
    node(result).data.isMultiline = true;
    return result;
}

LuaIrRef LuaIr::makeField(LuaIrRef key, LuaIrRef value) {
    return add(LUA_IR_FIELD, {key, value});
}

LuaIrRef LuaIr::makeFunction(LuaIrRef block) {
    assert(node(block).kind == LUA_IR_BLOCK);
    return add(LUA_IR_FUNCTION, {block});
}

LuaIrRef LuaIr::makeNot(LuaIrRef operand) {
    return add(LUA_IR_NOT, {operand});
}

LuaIrRef LuaIr::makeBinary(LuaIrKind kind, LuaIrRef left, LuaIrRef right) {
    assert(binaryOperator(kind));
    return add(kind, {left, right});
}

LuaIrRef LuaIr::makeCommented(LuaIrRef code, LuaIrRef comment) {
    return add(LUA_IR_COMMENTED, {code, comment});
}

LuaIrRef LuaIr::makeBlock() {
    return add(LUA_IR_BLOCK);
}

LuaIrRef LuaIr::makeLocal(std::string_view name, LuaIrRef value) {
    LuaIrRef result = add(LUA_IR_LOCAL, {makeName(name)});
    if (value != LUA_IR_NONE)
        link(result, value);
    return result;
}

LuaIrRef LuaIr::makeAssignment(LuaIrRef target, LuaIrRef value) {
    assert(node(target).kind == LUA_IR_NAME || node(target).kind == LUA_IR_INDEX);
    return add(LUA_IR_ASSIGNMENT, {target, value});
}

LuaIrRef LuaIr::makeIf(LuaIrRef condition, LuaIrRef block, LuaIrRef otherwise) {
    assert(node(block).kind == LUA_IR_BLOCK);

    LuaIrRef result = add(LUA_IR_IF, {condition, block});
    if (otherwise != LUA_IR_NONE) {
        assert(node(otherwise).kind == LUA_IR_BLOCK || node(otherwise).kind == LUA_IR_IF);
        link(result, otherwise);
    }
    return result;
}

LuaIrRef LuaIr::makeGoto(std::string_view label) {
    assert(isName(label));
    return addText(LUA_IR_GOTO, label);
}

LuaIrRef LuaIr::makeLabel(std::string_view label) {
    assert(isName(label));
    return addText(LUA_IR_LABEL, label);
}

LuaIrRef LuaIr::makeReturn(LuaIrRef value) {
    LuaIrRef result = add(LUA_IR_RETURN);
    if (value != LUA_IR_NONE)
        link(result, value);
    return result;
}

LuaIrRef LuaIr::makeBlankLine() {
    return add(LUA_IR_BLANK_LINE);
}

void LuaIr::append(LuaIrRef parent, LuaIrRef child) {
    assert(node(parent).kind == LUA_IR_BLOCK || node(parent).kind == LUA_IR_TABLE || node(parent).kind == LUA_IR_CALL);
    link(parent, child);
}

void LuaIr::print(LuaIrRef root, std::string &result) const {
    result.reserve(result.size() + _text.size() + 8 * _nodes.size()); // A guess that is close enough to save most of the regrowth.

    LuaIrPrinter printer(*this, result);
    if (node(root).kind == LUA_IR_BLOCK) {
        printer.printBlock(root, 0);
    } else {
        printer.printExpression(root, 0);
    }
}

std::string LuaIr::toString(LuaIrRef root) const {
    std::string result;
    print(root, result);
    return result;
}

std::string_view LuaIr::text(LuaIrRef ref) const {
    const LuaIrNode &source = node(ref);
    assert(source.kind == LUA_IR_STRING || source.kind == LUA_IR_NAME || source.kind == LUA_IR_GOTO || source.kind == LUA_IR_LABEL);
    return std::string_view(_text.data() + source.data.text.offset, source.data.text.size);
}

LuaIrRef LuaIr::add(LuaIrKind kind, std::initializer_list<LuaIrRef> children) {
    LuaIrRef result = static_cast<LuaIrRef>(_nodes.size());
    _nodes.emplace_back().kind = kind;
    for (LuaIrRef child : children)
        link(result, child);
    return result;
}

LuaIrRef LuaIr::addText(LuaIrKind kind, std::string_view text) {
    LuaIrRef result = add(kind);
    node(result).data.text = {static_cast<int>(_text.size()), static_cast<int>(text.size())};
    _text.insert(_text.end(), text.begin(), text.end());
    return result;
}

void LuaIr::link(LuaIrRef parent, LuaIrRef child) {
    assert(static_cast<size_t>(parent) < _nodes.size() && static_cast<size_t>(child) < _nodes.size());
    assert(node(child).parent == LUA_IR_NONE && child != parent);

    node(child).parent = parent;
    if (node(parent).lastChild == LUA_IR_NONE) {
        node(parent).firstChild = child;
    } else {
        node(node(parent).lastChild).nextSibling = child;
    }
    node(parent).lastChild = child;
}
