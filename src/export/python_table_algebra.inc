R"PENTA_TABLE_PY(

_portable_tables = {}

def p_register_table(key, name, kind, dimension, rows, unit, conjugation, metric):
    sparse = tuple((int(left), int(right), int(out), float(coefficient))
                   for left, right, out, coefficient in rows)
    table = SimpleNamespace(key=key, name=name, kind=kind, width=dimension, terms=sparse,
                            unit=tuple(unit), conjugation=tuple(conjugation), metric=tuple(metric))
    old = _portable_tables.get(key)
    if old is not None and old != table:
        raise ValueError('Conflicting portable algebra definitions')
    _portable_tables[key] = table

class TableElement(Penta):
    """An element defined by the complete checked multiplication table."""

    def __init__(self, table, value):
        self.table = table
        self.width = table.width
        if isinstance(value, TableElement):
            if value.table.key != table.key:
                raise ValueError('Cannot mix distinct exported algebras')
            self.c = value.c.copy()
            return
        if isinstance(value, Penta):
            raise ValueError('Cannot mix distinct exported algebras')
        coefficients = np.asarray(value)
        if not np.isrealobj(coefficients):
            raise ValueError('Algebra coefficients must be real')
        if coefficients.ndim == 0:
            if not table.unit:
                raise ValueError('A scalar embedding requires a declared algebra unit')
            components = [float(value)*float(unit_entry) for unit_entry in table.unit]
        else:
            if coefficients.size != table.width or (coefficients.ndim > 1 and
                    (coefficients.ndim != 2 or min(coefficients.shape) > 1)):
                raise ValueError('Incorrect algebra coefficient vector')
            components = [float(x) for x in coefficients.ravel()]
        if not all(math.isfinite(x) for x in components):
            raise ValueError('Algebra coefficients must be finite')
        self.c = components

    def with_coordinates(self, coefficients):
        return TableElement(self.table, coefficients)

    def __pos__(self):
        return self.with_coordinates(self.c)

    def __neg__(self):
        return self.with_coordinates([-x for x in self.c])

    def __add__(self, other):
        return self.with_coordinates([x+y for x, y in zip(self.c, self.with_coordinates(other).c)])

    __radd__ = __add__

    def __sub__(self, other):
        return self + -self.with_coordinates(other)

    def __rsub__(self, other):
        return self.with_coordinates(other) + -self

    def __mul__(self, other):
        if not isinstance(other, Penta) and np.isscalar(other) and np.isrealobj(other):
            return self.with_coordinates([x*float(other) for x in self.c])
        other = self.with_coordinates(other)
        result = [0.0]*self.width
        for left, right, output, coefficient in self.table.terms:
            result[output] += self.c[left]*other.c[right]*coefficient
        return self.with_coordinates(result)

    def __rmul__(self, other):
        if not isinstance(other, Penta) and np.isscalar(other) and np.isrealobj(other):
            return self*other
        return self.with_coordinates(other)*self

    def __truediv__(self, other):
        if isinstance(other, Penta) or not np.isscalar(other) or not np.isrealobj(other):
            raise ValueError('Algebra scalar division requires a real number')
        divisor = float(other)
        if not math.isfinite(divisor) or divisor == 0:
            raise ValueError('Algebra scalar division requires a finite nonzero divisor')
        return self.with_coordinates([x/divisor for x in self.c])

    def __pow__(self, exponent):
        if not np.isscalar(exponent) or int(exponent) != exponent or not 0 <= exponent <= 4096:
            raise ValueError('Table powers require integers from 0 to 4096')
        if exponent == 0:
            return self.with_coordinates(1)
        result = self
        for step in range(1, int(exponent)):
            result = result*self
        return result

    def __eq__(self, other):
        if isinstance(other, Penta) and (not isinstance(other, TableElement) or
                                        other.table.key != self.table.key):
            return False
        return self.c == self.with_coordinates(other).c

    def __repr__(self):
        return self.table.name+'('+repr(self.c)+')'

    def conjugate(self):
        if not self.table.conjugation:
            raise ValueError('This algebra has no supplied conjugation map')
        matrix = np.reshape(self.table.conjugation, (self.width, self.width))
        return self.with_coordinates(matrix@self.c)

    def metric_norm(self):
        if not self.table.metric:
            raise ValueError('This algebra has no supplied positive metric')
        matrix = np.reshape(self.table.metric, (self.width, self.width))
        result = self.c@matrix@self.c
        if not math.isfinite(result) or result < 0:
            raise ValueError('Table metric norm lost finite nonnegative accuracy')
        return result

    def multiplication_operator(self, right):
        result = np.zeros((self.width, self.width))
        for left, right_index, output, coefficient in self.table.terms:
            if right:
                result[output, left] += coefficient*self.c[right_index]
            else:
                result[output, right_index] += coefficient*self.c[left]
        return result

def p_table_element(key, *value):
    return TableElement(_portable_tables[key], value[0] if len(value)==1 else value)

def p_table_basis(key, index):
    table = _portable_tables[key]
    if index != int(index) or not 0 <= index < table.width:
        raise ValueError('Algebra basis index out of range')
    coordinates = [0.0]*table.width
    coordinates[int(index)] = 1.0
    return TableElement(table, coordinates)

def p_table_solve(left, right, right_operation):
    if not isinstance(left, TableElement) or not isinstance(right, TableElement) or left.table.key != right.table.key:
        raise ValueError('A table equation requires two scalars of the same algebra')
    operator = left.multiplication_operator(right_operation)
    solution = p_dense_solve(operator, np.asarray(right.c)[:,None]).ravel()
    return left.with_coordinates(solution)

)PENTA_TABLE_PY"

