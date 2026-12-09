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

static constexpr int NONE = LuaIr::NONE;
static constexpr std::string_view INDENT = "    ";

static constexpr std::array<std::string_view, 22> KEYWORDS = {
    "and", "break", "do", "else", "elseif", "end", "false", "for", "function", "goto", "if",
    "in", "local", "nil", "not", "or", "repeat", "return", "then", "true", "until", "while"
};

static bool isName(std::string_view text) {
    auto isLetter = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
    auto isDigit = [](char c) { return c >= '0' && c <= '9'; };

    if (text.empty() || !isLetter(text[0]) || std::ranges::contains(KEYWORDS, text))
        return false;
    return std::ranges::all_of(text, [&](char c) { return isLetter(c) || isDigit(c); });
}

/**
 * @param text                          Text to quote.
 * @param[out] result                   String to add the text to, as a Lua string.
 */
static void appendString(std::string_view text, std::string &result) {
    result += '"';
    for (char c : text) {
        if (c == '"' || c == '\\') {
            result += '\\';
            result += c;
        } else if (c == '\n') {
            result += "\\n";
        } else if (c == '\r') {
            result += "\\r";
        } else if (static_cast<unsigned char>(c) < 0x20) {
            fmt::format_to(std::back_inserter(result), "\\{:03}", static_cast<int>(c));
        } else {
            result += c;
        }
    }
    result += '"';
}

/**
 * @param kind                          Kind of an expression.
 * @return                              How tightly it holds its operands, as a number that is higher for the kinds
 *                                      that hold tighter. These are the precedences of Lua.
 */
static int precedence(LuaIrKind kind) {
    switch (kind) {
    case LUA_IR_OR:
        return 1;
    case LUA_IR_EQUAL:
        return 3;
    case LUA_IR_ADD:
        return 5;
    case LUA_IR_MULTIPLY:
    case LUA_IR_MODULO:
        return 6;
    case LUA_IR_NOT:
        return 7;
    default:
        return 9;
    }
}

static std::string_view operatorText(LuaIrKind kind) {
    switch (kind) {
    case LUA_IR_OR:
        return " or ";
    case LUA_IR_EQUAL:
        return " == ";
    case LUA_IR_ADD:
        return " + ";
    case LUA_IR_MULTIPLY:
        return "*"; // Tight, the way MMExtension's scripts write `5*const.Minute`.
    case LUA_IR_MODULO:
        return " % ";
    default:
        assert(false);
        return {};
    }
}

namespace {

/**
 * Prints a Lua tree, see `LuaIr::toString`.
 */
class Printer {
 public:
    Printer(const LuaIr &lua, std::string &result) : _lua(lua), _result(result) {}

    /**
     * @param block                     Block to print.
     * @param depth                     How far its lines are indented.
     */
    void printBlock(int block, int depth) {
        assert(_lua.node(block).kind == LUA_IR_BLOCK);
        for (int statement = _lua.node(block).firstChild; statement != NONE; statement = _lua.node(statement).nextSibling)
            printLines(statement, depth);
    }

    /**
     * @param expression                Expression to print.
     * @param depth                     How far the line that it starts on is indented.
     */
    void printExpression(int expression, int depth) {
        const LuaIrNode &node = _lua.node(expression);
        switch (node.kind) {
        case LUA_IR_BOOLEAN:
            _result += node.data.boolean ? "true" : "false";
            break;
        case LUA_IR_NUMBER:
            printNumber(node);
            break;
        case LUA_IR_STRING:
            appendString(_lua.text(expression), _result);
            break;
        case LUA_IR_NAME:
            _result += _lua.text(expression);
            break;
        case LUA_IR_INDEX: {
            int key = node.lastChild;
            printPrefix(node.firstChild, depth);
            if (_lua.node(key).kind == LUA_IR_STRING && isName(_lua.text(key))) {
                _result += '.';
                _result += _lua.text(key);
            } else {
                _result += '[';
                printExpression(key, depth);
                _result += ']';
            }
            break;
        }
        case LUA_IR_CALL: {
            int argument = _lua.node(node.firstChild).nextSibling;
            printPrefix(node.firstChild, depth);
            if (argument != NONE && argument == node.lastChild && _lua.node(argument).kind == LUA_IR_TABLE) {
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
                for (int field = node.firstChild; field != NONE; field = _lua.node(field).nextSibling) {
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
            if (_lua.node(node.firstChild).kind == LUA_IR_NAME) {
                printExpression(node.firstChild, depth);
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
            printOperand(node.firstChild, precedence(LUA_IR_NOT), depth);
            break;
        case LUA_IR_OR:
        case LUA_IR_EQUAL:
        case LUA_IR_ADD:
        case LUA_IR_MULTIPLY:
        case LUA_IR_MODULO:
            printOperand(node.firstChild, precedence(node.kind), depth);
            _result += operatorText(node.kind);
            printOperand(node.lastChild, precedence(node.kind) + 1, depth); // These all group to the left.
            break;
        default:
            assert(false);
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

    /**
     * @param first                     The first of the expressions to print with commas between them, or `NONE`.
     * @param depth                     How far the line that they start on is indented.
     */
    void printList(int first, int depth) {
        for (int expression = first; expression != NONE; expression = _lua.node(expression).nextSibling) {
            if (expression != first)
                _result += ", ";
            printExpression(expression, depth);
        }
    }

    /**
     * @param expression                Expression that is indexed or called.
     * @param depth                     How far the line that it starts on is indented.
     */
    void printPrefix(int expression, int depth) {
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
    void printOperand(int expression, int minPrecedence, int depth) {
        bool isBare = precedence(_lua.node(expression).kind) >= minPrecedence;
        if (!isBare)
            _result += '(';
        printExpression(expression, depth);
        if (!isBare)
            _result += ')';
    }

    /**
     * @param statement                 Statement to print with its indent and line ends.
     * @param depth                     How far its lines are indented.
     */
    void printLines(int statement, int depth) {
        const LuaIrNode &node = _lua.node(statement);
        switch (node.kind) {
        case LUA_IR_BLANK_LINE:
            _result += '\n';
            break;
        case LUA_IR_LABEL:
            printIndent(depth - 1); // A label stands out to the left of the code that it marks.
            _result += "::";
            _result += _lua.text(statement);
            _result += "::\n";
            break;
        case LUA_IR_NAMED_FUNCTION:
            printIndent(depth);
            _result += "function ";
            printExpression(node.firstChild, depth);
            _result += "()\n";
            printBlock(node.lastChild, depth + 1);
            printIndent(depth);
            _result += "end\n";
            break;
        case LUA_IR_IF:
            printIndent(depth);
            _result += "if ";
            printBranches(statement, depth);
            printIndent(depth);
            _result += "end\n";
            break;
        case LUA_IR_DO: {
            int block = node.firstChild;
            int only = _lua.node(block).firstChild;
            printIndent(depth);
            if (only != NONE && only == _lua.node(block).lastChild && isOneLine(_lua.node(only).kind)) {
                _result += "do ";
                printStatement(only, depth);
                _result += " end\n";
            } else {
                _result += "do\n";
                printBlock(block, depth + 1);
                printIndent(depth);
                _result += "end\n";
            }
            break;
        }
        default:
            printIndent(depth);
            printStatement(statement, depth);
            _result += '\n';
            break;
        }
    }

    static bool isOneLine(LuaIrKind kind) {
        return kind == LUA_IR_RETURN || kind == LUA_IR_GOTO;
    }

    /**
     * @param statement                 A statement that has no block of its own. It's printed with no indent and no
     *                                  line end.
     * @param depth                     How far the line that it starts on is indented.
     */
    void printStatement(int statement, int depth) {
        const LuaIrNode &node = _lua.node(statement);
        switch (node.kind) {
        case LUA_IR_CALL:
            printExpression(statement, depth);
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
            printExpression(node.firstChild, depth);
            _result += " = ";
            printExpression(node.lastChild, depth);
            break;
        case LUA_IR_GOTO:
            _result += "goto ";
            _result += _lua.text(statement);
            break;
        case LUA_IR_RETURN:
            _result += "return";
            if (node.firstChild != NONE) {
                _result += ' ';
                printExpression(node.firstChild, depth);
            }
            break;
        default:
            assert(false);
        }
    }

    /**
     * @param branch                    An if to print from its condition on, up to its `end`.
     * @param depth                     How far its lines are indented.
     */
    void printBranches(int branch, int depth) {
        int condition = _lua.node(branch).firstChild;
        int block = _lua.node(condition).nextSibling;
        int otherwise = _lua.node(block).nextSibling;

        printExpression(condition, depth);
        _result += " then\n";
        printBlock(block, depth + 1);
        if (otherwise == NONE)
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

} // namespace

int LuaIr::boolean(bool value) {
    int result = add(LUA_IR_BOOLEAN);
    _nodes[result].data.boolean = value;
    return result;
}

int LuaIr::number(double value) {
    int result = add(LUA_IR_NUMBER);
    _nodes[result].data.number = {value, false};
    return result;
}

int LuaIr::hexNumber(double value) {
    int result = add(LUA_IR_NUMBER);
    _nodes[result].data.number = {value, true};
    return result;
}

int LuaIr::string(std::string_view value) {
    return addText(LUA_IR_STRING, value);
}

int LuaIr::name(std::string_view text) {
    assert(isName(text));
    return addText(LUA_IR_NAME, text);
}

int LuaIr::index(int object, int key) {
    return add(LUA_IR_INDEX, {object, key});
}

int LuaIr::path(std::initializer_list<std::string_view> names) {
    int result = NONE;
    for (std::string_view part : names)
        result = result == NONE ? name(part) : index(result, string(part));
    return result;
}

int LuaIr::call(int callee, std::initializer_list<int> arguments) {
    int result = add(LUA_IR_CALL, {callee});
    for (int argument : arguments)
        append(result, argument);
    return result;
}

int LuaIr::table() {
    return add(LUA_IR_TABLE);
}

int LuaIr::multilineTable() {
    int result = add(LUA_IR_TABLE);
    _nodes[result].data.isMultiline = true;
    return result;
}

int LuaIr::field(int key, int value) {
    return add(LUA_IR_FIELD, {key, value});
}

int LuaIr::function(int body) {
    return add(LUA_IR_FUNCTION, {body});
}

int LuaIr::negation(int operand) {
    return add(LUA_IR_NOT, {operand});
}

int LuaIr::binary(LuaIrKind kind, int left, int right) {
    assert(kind == LUA_IR_OR || kind == LUA_IR_EQUAL || kind == LUA_IR_ADD || kind == LUA_IR_MULTIPLY || kind == LUA_IR_MODULO);
    return add(kind, {left, right});
}

int LuaIr::block() {
    return add(LUA_IR_BLOCK);
}

int LuaIr::local(std::string_view variable, int value) {
    int result = add(LUA_IR_LOCAL, {name(variable)});
    if (value != NONE)
        append(result, value);
    return result;
}

int LuaIr::assignment(int target, int value) {
    return add(LUA_IR_ASSIGNMENT, {target, value});
}

int LuaIr::namedFunction(int target, int body) {
    return add(LUA_IR_NAMED_FUNCTION, {target, body});
}

int LuaIr::branch(int condition, int body, int otherwise) {
    int result = add(LUA_IR_IF, {condition, body});
    if (otherwise != NONE)
        append(result, otherwise);
    return result;
}

int LuaIr::scope(int body) {
    return add(LUA_IR_DO, {body});
}

int LuaIr::jump(std::string_view target) {
    return addText(LUA_IR_GOTO, target);
}

int LuaIr::label(std::string_view text) {
    return addText(LUA_IR_LABEL, text);
}

int LuaIr::result(int value) {
    int result = add(LUA_IR_RETURN);
    if (value != NONE)
        append(result, value);
    return result;
}

int LuaIr::blankLine() {
    return add(LUA_IR_BLANK_LINE);
}

void LuaIr::append(int parent, int child) {
    assert(_nodes[child].parent == NONE && child != parent);

    _nodes[child].parent = parent;
    if (_nodes[parent].lastChild == NONE) {
        _nodes[parent].firstChild = child;
    } else {
        _nodes[_nodes[parent].lastChild].nextSibling = child;
    }
    _nodes[parent].lastChild = child;
}

std::string_view LuaIr::text(int index) const {
    const LuaIrNode &node = _nodes[index];
    assert(node.kind == LUA_IR_STRING || node.kind == LUA_IR_NAME || node.kind == LUA_IR_GOTO || node.kind == LUA_IR_LABEL);
    return std::string_view(_text.data() + node.data.text.offset, node.data.text.size);
}

void LuaIr::print(int root, std::string &result) const {
    result.reserve(result.size() + _text.size() + 8 * _nodes.size()); // A guess that is close enough to save most of the regrowth.

    Printer printer(*this, result);
    if (_nodes[root].kind == LUA_IR_BLOCK) {
        printer.printBlock(root, 0);
    } else {
        printer.printExpression(root, 0);
    }
}

std::string LuaIr::toString(int root) const {
    std::string result;
    print(root, result);
    return result;
}

int LuaIr::add(LuaIrKind kind, std::initializer_list<int> children) {
    int result = _nodes.size();
    _nodes.emplace_back().kind = kind;
    for (int child : children)
        append(result, child);
    return result;
}

int LuaIr::addText(LuaIrKind kind, std::string_view text) {
    int result = add(kind);
    _nodes[result].data.text = {static_cast<int>(_text.size()), static_cast<int>(text.size())};
    _text.insert(_text.end(), text.begin(), text.end());
    return result;
}

std::string luaString(std::string_view text) {
    std::string result;
    appendString(text, result);
    return result;
}
