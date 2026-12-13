R"PENTA_GENERIC_PY(# Generated Studio adapter for checked, immutable multiplication tables.
from dataclasses import dataclass
import math
import numpy as np
import penta_export_runtime as _runtime


@dataclass(frozen=True)
class _Table:
    identity: str
    kind: str
    dimension: int
    terms: tuple
    unit: tuple
    conjugation: tuple
    metric: tuple


@dataclass(frozen=True, repr=False)
class _Element:
    table: _Table
    c: tuple

    def __repr__(self):
        return f"{self.table.kind or 'algebra'}({list(self.c)})"


def penta_generic_table(identity):
    return _TABLES[identity]


def _value(x):
    return x.value if isinstance(x, _runtime.Dual) else x


def _element(table, coefficients):
    if isinstance(coefficients, _Element):
        if coefficients.table.identity != table.identity:
            raise ValueError("Algebra definitions differ")
        return coefficients
    c = tuple(np.asarray(coefficients, dtype=object).ravel(order="F"))
    if len(c) != table.dimension or not all(math.isfinite(_value(x)) for x in c):
        raise ValueError("Expected one finite coefficient per algebra basis element")
    return _Element(table, c)


def _cast(table, value):
    if isinstance(value, _Element):
        return _element(table, value)
    if not table.unit:
        raise ValueError("Embedding a real scalar requires an algebra unit")
    return _element(table, [value * u for u in table.unit])


def _multiply(table, a, b):
    out = [0] * table.dimension
    for i, j, k, coefficient in table.terms:
        out[k] += (a.c[i] * b.c[j]) * coefficient
    return _element(table, out)


def _binary(op, table, a, b):
    if op == "*":
        if not isinstance(a, _Element):
            return _element(table, [a * x for x in _element(table, b).c])
        if not isinstance(b, _Element):
            return _element(table, [x * b for x in _element(table, a).c])
        return _multiply(table, _element(table, a), _element(table, b))
    if op == "/":
        if _value(b) == 0:
            raise ValueError("Algebra real division requires a nonzero divisor")
        return _element(table, [x / b for x in _element(table, a).c])
    if op == "^":
        n = int(b)
        if n != b or not 0 <= n <= 4096:
            raise ValueError("Exported algebra powers require an integer in 0..4096")
        if n == 0:
            return _cast(table, 1)
        base = _element(table, a)
        result = base
        for _ in range(n - 1):
            result = _multiply(table, result, base)
        return result
    a, b = _cast(table, a), _cast(table, b)
    if op == "+":
        return _element(table, [x + y for x, y in zip(a.c, b.c)])
    if op == "-":
        return _element(table, [x - y for x, y in zip(a.c, b.c)])
    if op in ("==", "!="):
        return (all(x == y for x, y in zip(a.c, b.c))) == (op == "==")
    raise ValueError("Unsupported exported algebra operator " + op)


def _map_array(source, operation, dtype=object):
    source = np.asarray(source, dtype=object)
    out = np.empty(source.shape, dtype=dtype)
    for index in np.ndindex(source.shape):
        out[index] = operation(source[index])
    return out


def _array_binary(op, table, a, b, am, bm):
    a = np.asarray(a, dtype=object) if am else a
    b = np.asarray(b, dtype=object) if bm else b
    if op in ("^", ".^"):
        power = int(b)
        if power != b or not 0 <= power <= 64:
            raise ValueError("Exported algebra matrix powers require an integer in 0..64")
        if op == ".^":
            return _map_array(a, lambda x: _binary("^", table, x, b))
        if a.ndim != 2 or a.shape[0] != a.shape[1]:
            raise ValueError("An algebra matrix power requires a square shape")
        if power == 0:
            return _map_array(np.eye(a.shape[0]), lambda x: _cast(table, x))
        out = a.copy()
        for _ in range(power - 1):
            out = _array_binary("*", table, out, a, True, True)
        return out
    if op in ("==", "!="):
        aa, bb = np.atleast_2d(a), np.atleast_2d(b)
        equal = aa.shape == bb.shape and all(
            _binary("==", table, x, y) for x, y in zip(aa.flat, bb.flat)
        )
        return equal == (op == "==")
    if am and bm and op == "*":
        if a.ndim != 2 or b.ndim != 2 or a.shape[1] != b.shape[0]:
            raise ValueError("Algebra matrix product dimensions do not contract")
        out = np.empty((a.shape[0], b.shape[1]), dtype=object)
        for i, j in np.ndindex(out.shape):
            cell = _element(table, [0] * table.dimension)
            for k in range(a.shape[1]):
                cell = _binary("+", table, cell, _binary("*", table, a[i, k], b[k, j]))
            out[i, j] = cell
        return out
    if am and bm and a.shape != b.shape:
        raise ValueError("Entrywise algebra matrix operations require equal shapes")
    scalar_op = op.removeprefix(".")
    out = np.empty(a.shape if am else b.shape, dtype=object)
    for index in np.ndindex(out.shape):
        out[index] = _binary(scalar_op, table, a[index] if am else a, b[index] if bm else b)
    return out


def _mapped(table, matrix, a):
    n = table.dimension
    return [sum(matrix[i * n + j] * a.c[j] for j in range(n)) for i in range(n)]


def _index(table, value):
    index = int(value)
    if index != value or not 0 <= index < table.dimension:
        raise IndexError("Algebra coordinate lies outside the zero-based basis")
    return index


def _apply(op, table, value, *args):
    a = _element(table, value)
    if op == "coeff":
        return a.c[_index(table, args[0])]
    if op == "scalar":
        return a.c[0]
    if op == "pure":
        return _element(table, (0,) + a.c[1:])
    if op == "algebra_coefficients":
        dtype = object if any(isinstance(x, _runtime.Dual) for x in a.c) else float
        return np.asarray(a.c, dtype=dtype).reshape(1, -1)
    if op == "conj":
        return _element(table, _mapped(table, table.conjugation, a))
    if op == "norm2":
        return sum(x * y for x, y in zip(a.c, _mapped(table, table.metric, a)))
    if op == "algebra_norm":
        if any(isinstance(x, _runtime.Dual) for x in a.c):
            return _runtime.p_unary("sqrt", sum(x * x for x in a.c))
        magnitude = math.hypot(*a.c)
        if not math.isfinite(magnitude):
            raise ValueError("The coefficient Euclidean norm is unrepresentable")
        return magnitude
    if op in ("sin", "cos", "exp", "sinh", "cosh") and table.kind == "quaternion":
        result = _runtime.p_unary(op, _runtime.Penta(list(a.c) + [0]))
        return _element(table, result.c[:4])
    if op == "commutator":
        b = _element(table, args[0])
        return _binary("-", table, _multiply(table, a, b), _multiply(table, b, a))
    if op == "associator":
        b, c = (_element(table, argument) for argument in args)
        ab_c = _multiply(table, _multiply(table, a, b), c)
        a_bc = _multiply(table, a, _multiply(table, b, c))
        return _binary("-", table, ab_c, a_bc)
    if op in ("leftop", "rightop", "algebra_leftop", "algebra_rightop"):
        out = np.zeros((table.dimension, table.dimension))
        for i, j, k, coefficient in table.terms:
            if op.endswith("leftop"):
                out[k, j] += a.c[i] * coefficient
            else:
                out[k, i] += coefficient * a.c[j]
        return out
    raise ValueError("Unsupported exported algebra operation " + op)


def _pack(values):
    out = []
    for value in values:
        if isinstance(value, (_Element, _runtime.Penta)):
            out.extend(value.c)
        elif isinstance(value, np.ndarray):
            out.extend(_pack(list(value.ravel(order="C"))))
        elif isinstance(value, (list, tuple)):
            out.extend(_pack(value))
        else:
            out.append(value)
    return out


def penta_generic(operation, *args):
    if operation == "pack":
        return _pack(args[0])
    table, *values = args
    if operation == "element":
        return _element(table, values[0])
    if operation == "cast":
        return _cast(table, values[0])
    if operation == "array":
        return _map_array(values[0], lambda x: _cast(table, x))
    if operation == "basis":
        c = [0] * table.dimension
        c[_index(table, values[0])] = 1
        return _element(table, c)
    if operation == "series":
        samples = np.asarray(values[0], dtype=object)
        out = np.empty((len(samples), 1), dtype=object)
        for k, sample in enumerate(samples):
            out[k, 0] = _element(table, sample)
        return out
    if operation == "bin":
        return _binary(*values[:1], table, *values[1:])
    if operation == "array_bin":
        return _array_binary(*values[:1], table, *values[1:])
    if operation == "transpose":
        value, conjugate, matrix = values
        if matrix:
            return (_map_array(np.asarray(value).T, lambda x: _apply("conj", table, x))
                    if conjugate else np.asarray(value).T.copy())
        return _apply("conj", table, value) if conjugate else _element(table, value)
    if operation == "apply":
        return _apply(*values[:1], table, *values[1:])
    if operation == "apply_array":
        op, value, *arguments = values
        dtype = float if op in ("coeff", "scalar", "algebra_norm", "norm2") else object
        return _map_array(value, lambda x: _apply(op, table, x, *arguments), dtype)
    raise ValueError("Unknown checked algebra adapter " + operation)
)PENTA_GENERIC_PY"
