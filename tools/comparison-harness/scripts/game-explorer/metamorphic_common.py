#!/usr/bin/env python3
"""metamorphic_common.py — shared, dependency-free helpers for the `metamorphic:` scenario block
(epic rung 2): checkpoint-id derivation (matches the fork driver's own
`step{N}` naming, `GameTests_ScenarioReplay.cpp`'s `dumpCheckpoint`/`emitGap`) and a restricted,
`eval`-free arithmetic-expression parser/evaluator for the `arith` relation kind.

Imported by both `check_metamorphic.py` (same directory) and `tools/comparison-harness/scripts/validate_scenario.py`
(one directory up, via a `sys.path.insert` of this file's directory — same convention
project tooling/`tools/comparison-harness/scripts/pdiff_regions.py` already use to reuse a `tools/comparison-harness/scripts/pdiff.py`
sibling).

No `eval()`/`exec()` anywhere - `parse_arith` walks and validates a Python `ast.parse(...,
mode="eval")` tree against an explicit allow-list (Compare/Eq, +-*/, unary +-, `<checkpoint>.
<field>` attribute refs, numeric literals only) and `eval_arith_sides` interprets that tree itself
node-by-node; nothing is ever handed to the real Python evaluator.
"""
import ast
import re


class ArithError(ValueError):
    pass


_ALLOWED_BINOPS = (ast.Add, ast.Sub, ast.Mult, ast.Div)

# std::atoi (ScenarioYaml.cpp's `at:` parsing) reads a leading optional sign + digits and ignores
# anything after - it never raises, it returns 0 on no match at all.
_ATOI_RE = re.compile(r"\s*([+-]?\d+)")


def checkpoint_id_from_at(at_value):
    """Mirrors `ScenarioYaml.cpp`'s own `at:` parsing exactly: find the first '-', atoi() the
    part after it (or the whole value if there's no '-'), then format as `step{N}` the same way
    `GameTests_ScenarioReplay.cpp`'s `dumpCheckpoint`/`emitGap` do. `at: step-3` -> `step3`;
    a bare `at: 3` -> `step3` too (no dash to split on, atoi still parses the digits)."""
    s = str(at_value)
    dash = s.find("-")
    num_part = s[dash + 1:] if dash != -1 else s
    m = _ATOI_RE.match(num_part)
    n = int(m.group(1)) if m else 0
    return f"step{n}"


def _validate_node(node):
    if isinstance(node, ast.Expression):
        _validate_node(node.body)
    elif isinstance(node, ast.Compare):
        if len(node.ops) != 1 or not isinstance(node.ops[0], ast.Eq) or len(node.comparators) != 1:
            raise ArithError("expression must be a single '==' comparison (no chained comparisons)")
        _validate_node(node.left)
        _validate_node(node.comparators[0])
    elif isinstance(node, ast.BinOp):
        if not isinstance(node.op, _ALLOWED_BINOPS):
            raise ArithError(f"operator '{type(node.op).__name__}' not allowed (only + - * /)")
        _validate_node(node.left)
        _validate_node(node.right)
    elif isinstance(node, ast.UnaryOp):
        if not isinstance(node.op, (ast.USub, ast.UAdd)):
            raise ArithError(f"unary operator '{type(node.op).__name__}' not allowed (only +/-)")
        _validate_node(node.operand)
    elif isinstance(node, ast.Attribute):
        if not isinstance(node.value, ast.Name):
            raise ArithError("a field reference must be exactly '<checkpoint-id>.<field>'")
    elif isinstance(node, ast.Constant):
        if isinstance(node.value, bool) or not isinstance(node.value, (int, float)):
            raise ArithError(f"only numeric literals are allowed, got {node.value!r}")
    else:
        raise ArithError(f"disallowed expression element: {type(node).__name__}")


def parse_arith(expr):
    """Parses `expr` with `ast.parse(..., mode='eval')` and validates it against the restricted
    grammar (single top-level '==' comparison of +-*/ over `<checkpoint>.<field>` refs and numeric
    literals). Raises ArithError on anything else - unknown syntax, disallowed node kinds (Call,
    Subscript, comprehensions, ...), chained/multiple comparisons. Never evaluates anything."""
    try:
        tree = ast.parse(expr, mode="eval")
    except SyntaxError as e:
        raise ArithError(f"syntax error: {e}") from e
    _validate_node(tree)
    if not isinstance(tree.body, ast.Compare):
        raise ArithError("expression must be a top-level '==' comparison, e.g. 'a.gold == b.gold'")
    return tree


def extract_checkpoint_ids(expr):
    """The set of checkpoint ids (the Name half of every `<checkpoint>.<field>` reference) an
    `arith` expr touches. Raises ArithError if the expr doesn't parse under the restricted grammar."""
    tree = parse_arith(expr)
    ids = set()
    for node in ast.walk(tree):
        if isinstance(node, ast.Attribute) and isinstance(node.value, ast.Name):
            ids.add(node.value.id)
    return ids


def _eval_node(node, fields_by_checkpoint):
    if isinstance(node, ast.BinOp):
        left = _eval_node(node.left, fields_by_checkpoint)
        right = _eval_node(node.right, fields_by_checkpoint)
        if isinstance(node.op, ast.Add):
            return left + right
        if isinstance(node.op, ast.Sub):
            return left - right
        if isinstance(node.op, ast.Mult):
            return left * right
        if isinstance(node.op, ast.Div):
            if right == 0:
                raise ArithError("division by zero")
            return left / right
        raise ArithError(f"unsupported operator '{type(node.op).__name__}'")  # pragma: no cover (parse_arith already rejects this)
    if isinstance(node, ast.UnaryOp):
        value = _eval_node(node.operand, fields_by_checkpoint)
        return -value if isinstance(node.op, ast.USub) else value
    if isinstance(node, ast.Attribute):
        checkpoint_id = node.value.id
        field = node.attr
        fields = fields_by_checkpoint.get(checkpoint_id)
        if fields is None:
            raise ArithError(f"no data supplied for checkpoint '{checkpoint_id}'")
        if field not in fields:
            raise ArithError(f"field '{field}' not present at checkpoint '{checkpoint_id}'")
        value = fields[field]
        if isinstance(value, bool) or not isinstance(value, (int, float)):
            raise ArithError(f"field '{checkpoint_id}.{field}' is not numeric (got {value!r})")
        return value
    if isinstance(node, ast.Constant):
        return node.value
    raise ArithError(f"disallowed expression element: {type(node).__name__}")  # pragma: no cover


def eval_arith_sides(expr, fields_by_checkpoint):
    """Evaluates both sides of `expr`'s top-level '==' and returns `(lhs, rhs)` as numbers.
    `fields_by_checkpoint` is `{checkpoint_id: {field_name: value, ...}, ...}`. Raises ArithError
    if the expr doesn't parse, or if a referenced checkpoint/field isn't present/isn't numeric -
    the caller is expected to turn that into a SKIPPED evaluation, never a silent pass."""
    tree = parse_arith(expr)
    compare = tree.body
    lhs = _eval_node(compare.left, fields_by_checkpoint)
    rhs = _eval_node(compare.comparators[0], fields_by_checkpoint)
    return lhs, rhs
