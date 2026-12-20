R"PENTA_PY(
def _p_exact_text(sp, text):
    # Parse arithmetic directly. Target evaluation never treats a source string as code.
    import ast
    text = text.strip().replace('^', '**')
    def convert(node):
        if isinstance(node, ast.Constant) and type(node.value) in (int, float):
            return sp.Rational(ast.get_source_segment(text, node))
        if isinstance(node, ast.Name) and node.id == 'pi':
            return sp.pi
        if isinstance(node, ast.UnaryOp) and isinstance(node.op, (ast.UAdd, ast.USub)):
            value = convert(node.operand)
            return -value if isinstance(node.op, ast.USub) else value
        if isinstance(node, ast.BinOp):
            names = {ast.Add: '+', ast.Sub: '-', ast.Mult: '*', ast.Div: '/', ast.Pow: '^'}
            if type(node.op) in names:
                return _p_symbolic_binary(sp, names[type(node.op)], convert(node.left), convert(node.right))
        if (isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and len(node.args) == 1
                and not node.keywords and node.func.id in _p_symbolic_scalar_names):
            return _p_symbolic_function(sp, node.func.id)(convert(node.args[0]))
        raise ValueError('Unsupported syntax in closed exact symbolic literal')
    return convert(ast.parse(text, mode='eval').body)

_p_symbolic_scalar_names = ('sqrt', 'sin', 'cos', 'sinh', 'cosh', 'exp', 'log', 'abs', 'tan', 'tanh')
def _p_symbolic_function(sp, name):
    return sp.Abs if name == 'abs' else getattr(sp, name)

class _PExactHamilton:
    def __init__(self, coordinates):
        self.coordinates = tuple(coordinates)
        if len(self.coordinates) != 4:
            raise ValueError('Exact Hamilton values require four coefficients')
    def __repr__(self):
        return f"Hamilton{self.coordinates!r}"

def _p_symbolic_binary(sp, operation, a, b):
    aq, bq = isinstance(a, _PExactHamilton), isinstance(b, _PExactHamilton)
    if aq or bq:
        if operation == '*':
            if not aq: return _PExactHamilton(a*x for x in b.coordinates)
            if not bq: return _PExactHamilton(x*b for x in a.coordinates)
            w, x, y, z = a.coordinates
            p, q, r, s = b.coordinates
            return _PExactHamilton([w*p-x*q-y*r-z*s, w*q+x*p+y*s-z*r,
                                    w*r-x*s+y*p+z*q, w*s+x*r-y*q+z*p])
        if operation in ('+', '-'):
            ca = a.coordinates if aq else (a, 0, 0, 0)
            cb = b.coordinates if bq else (b, 0, 0, 0)
            return _PExactHamilton(x+y if operation == '+' else x-y for x, y in zip(ca, cb))
        if operation == '/' and aq and not bq:
            return _PExactHamilton(x/b for x in a.coordinates)
        if operation == '^' and aq and not bq and b.is_Integer and 0 <= b <= 32:
            result = _PExactHamilton([sp.S.One, 0, 0, 0])
            for _ in range(int(b)):
                result = _p_symbolic_binary(sp, '*', result, a)
            return result
        raise ValueError('Invalid exact Hamilton operand or operator')
    am, bm = isinstance(a, sp.MatrixBase), isinstance(b, sp.MatrixBase)
    if operation == '*' or operation == '.*':
        return a.multiply_elementwise(b) if operation == '.*' and am and bm else a*b
    if operation in ('+', '-') and (am or bm):
        if am and bm:
            return a+b if operation == '+' else a-b
        if am: return a.applyfunc(lambda x: x+b if operation == '+' else x-b)
        return b.applyfunc(lambda x: a+x if operation == '+' else a-x)
    if operation in ('/', './') and not bm: return a/b
    if operation == '+' and not (am or bm): return a+b
    if operation == '-' and not (am or bm): return a-b
    if operation in ('^', '.^') and not bm:
        return a.applyfunc(lambda x:x**b) if am and operation == '.^' else a**b
    raise ValueError('Unsupported exact symbolic operator')

def _p_symbolic_matrix(sp, rows):
    parts = []
    for row in rows:
        matrices = [value if isinstance(value, sp.MatrixBase) else sp.Matrix([[value]]) for value in row]
        parts.append(sp.Matrix.hstack(*matrices))
    return sp.ImmutableMatrix(sp.Matrix.vstack(*parts)) if parts else sp.ImmutableMatrix(0, 0, [])


def _p_prove_single_angle_radical_zero(sp, value):
    # For rational functions of sin(t), cos(t), and one square root of a
    # polynomial in those functions, certify a zero numerator modulo the
    # two defining polynomial identities. This never splits principal roots.
    angles = {item.args[0] for item in value.atoms(sp.sin, sp.cos)}
    if len(angles) != 1 or sp.count_ops(value) > 2000:
        return False
    angle, = angles
    if not angle.is_Symbol or angle.is_real is not True:
        return False
    sine, cosine, root = (sp.Dummy(name) for name in ('sine', 'cosine', 'root'))
    transformed = value.xreplace({sp.sin(angle): sine, sp.cos(angle): cosine})
    if not transformed.free_symbols <= {sine, cosine}:
        return False
    powers = {item for item in transformed.atoms(sp.Pow)
              if item.base.free_symbols and item.exp.is_Rational and item.exp.q != 1}
    if not powers or any(item.exp.q != 2 for item in powers):
        return False
    bases = {item.base for item in powers}
    if len(bases) != 1:
        return False
    radicand, = bases
    try:
        rad = sp.Poly(radicand, sine, cosine, domain='EX')
        if rad.total_degree() > 4 or rad.degree(cosine) > 0:
            return False
        transformed = transformed.xreplace({p: root**int(2*p.exp) for p in powers})
        numerator, denominator = sp.together(transformed).as_numer_denom()
        # Confirm a nonempty domain using exact unit-circle points. Only
        # the polynomial remainder, never point evaluation, proves the identity.
        regular = False
        for sv, cv in ((0,1),(0,-1),(1,0),(-1,0)):
            rv = sp.sqrt(radicand.subs(sine, sv))
            dv = sp.simplify(denominator.subs({sine: sv, cosine: cv, root: rv}, simultaneous=True))
            if rv.is_real is True and dv.is_finite is True and dv.is_zero is False:
                regular = True
                break
        if not regular:
            return False
        poly = sp.Poly(numerator, root, cosine, sine, domain='EX')
        if poly.total_degree() > 32 or len(poly.terms()) > 500:
            return False
        reduced = sp.S.Zero
        for (r, c, s), coefficient in poly.terms():
            reduced += coefficient * root**(r % 2) * radicand**(r // 2) * \
                       cosine**(c % 2) * (1-sine**2)**(c // 2) * sine**s
        coefficients = sp.Poly(reduced, root, cosine, sine, domain='EX').coeffs()
        return all(sp.simplify(coefficient) == 0 for coefficient in coefficients)
    except sp.PolynomialError:
        return False

def _p_symbolic_zero_scalar(sp, value):
    value = sp.sympify(value)
    if value.has(sp.nan, sp.zoo, sp.oo, -sp.oo):
        return 'unknown'
    if value == 0:
        return 'proved'
    if _p_prove_single_angle_radical_zero(sp, value):
        return 'proved'
    reduced = sp.simplify(value)
    if reduced == 0 or reduced.is_zero is True:
        return 'proved'
    if reduced.is_zero is False:
        return 'disproved'
    return 'unknown'

def p_symbolic(name, *args):
    import sympy as sp
    if name == 'literal':
        return sp.Rational(args[0])
    if name == 'symbol':
        return sp.Symbol(args[0], real=True) if args[1] else sp.Symbol(args[0], complex=True)
    if name == 'exact':
        return _p_exact_text(sp, args[0])
    if name == 'exact_matrix':
        body = args[0].strip()[1:-1]
        return sp.ImmutableMatrix([[_p_exact_text(sp, entry) for entry in row.split(',')]
                                   for row in body.split(';')])
    if name == 'hamilton':
        a = args[0]
        if not isinstance(a, sp.MatrixBase) or a.rows != 1 and a.cols != 1:
            raise ValueError('Hamilton symbolic coordinates require a vector')
        return _PExactHamilton(a)
    if name == 'components':
        return sp.ImmutableMatrix(args[0].coordinates)
    if name == 'binary':
        return _p_symbolic_binary(sp, *args)
    if name == 'unary':
        if args[0] == '+': return args[1]
        if args[0] == '-': return _p_symbolic_binary(sp, '*', sp.S.NegativeOne, args[1])
        raise ValueError('Unsupported exact symbolic unary operator')
    if name == 'matrix':
        return _p_symbolic_matrix(sp, args[0])
    if name == 'get':
        values = p_get(np.array(args[0].tolist(), dtype=object), args[1])
        return sp.ImmutableMatrix(values.tolist()) if isinstance(values, np.ndarray) else values
    if name == 'transpose':
        return args[0].H if args[1] else args[0].T
    if name == 'predicate':
        relation, a, b = args
        predicates = {'lt': sp.Lt, 'le': sp.Le, 'gt': sp.Gt, 'ge': sp.Ge, 'eq': sp.Eq, 'ne': sp.Ne}
        return predicates[relation](a,b)
    if name == 'truth':
        reduced = sp.simplify(args[0])
        return 'true' if reduced is sp.true else 'false' if reduced is sp.false else 'unknown'
    a = args[0]
    if name == 'zero':
        values = a.coordinates if isinstance(a, _PExactHamilton) else a if isinstance(a, sp.MatrixBase) else [a]
        statuses = [_p_symbolic_zero_scalar(sp, x) for x in values]
        return 'disproved' if 'disproved' in statuses else 'unknown' if 'unknown' in statuses else 'proved'
    def map_entries(fn):
        if isinstance(a, _PExactHamilton): return _PExactHamilton(fn(x) for x in a.coordinates)
        return a.applyfunc(fn) if isinstance(a, sp.MatrixBase) else fn(a)
    if name == 'compose':
        formals = list(args[1]) if isinstance(args[1], sp.MatrixBase) else [args[1]]
        actuals = list(args[2]) if isinstance(args[2], sp.MatrixBase) else [args[2]]
        if len(formals)!=len(actuals) or not all(x.is_Symbol for x in formals):
            raise ValueError('Exact simultaneous substitution requires equally sized lists of distinct formal symbols and values')
        if len(set(formals))!=len(formals):
            raise ValueError('Duplicate formal symbol in exact simultaneous substitution')
        pairs = list(zip(formals, actuals))
        return map_entries(lambda x: sp.sympify(x).subs(pairs, simultaneous=True))
    if name == 'diff':
        return map_entries(lambda x: sp.diff(x, *args[1:]))
    if name == 'jacobian':
        variables = args[1] if isinstance(args[1], sp.MatrixBase) else [args[1]]
        return (a if isinstance(a,sp.MatrixBase) else sp.ImmutableMatrix([a])).jacobian(variables)
    if name == 'subs':
        return map_entries(lambda x: sp.sympify(x).subs(args[1],args[2]))
    if name in ('expand','factor','simplify'):
        return map_entries(getattr(sp,name))
    if name in _p_symbolic_scalar_names:
        return map_entries(_p_symbolic_function(sp,name))
    raise ValueError('No portable symbolic adapter for ' + name)
)PENTA_PY"

