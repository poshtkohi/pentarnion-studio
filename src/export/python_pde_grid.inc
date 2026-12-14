R"PENTA_PDE2_PY(

def p_grid_axis(axis, length, periodic):
    array = np.asarray(axis, dtype=float)
    if array.ndim > 2 or (array.ndim == 2 and min(array.shape) != 1):
        raise ValueError("PDE grid axes must be vectors")
    coordinates = array.reshape(-1)
    n = coordinates.size
    if not 3 <= n <= 256 or not np.all(np.isfinite(coordinates)):
        raise ValueError("PDE grid axes require 3..256 finite coordinates")
    spacing = coordinates[1] - coordinates[0]
    expected = spacing * (n if periodic else n - 1)
    if (spacing <= 0 or not np.isfinite(expected)
            or np.any(np.abs(np.diff(coordinates) - spacing) > 1e-9 * spacing)
            or (length is not None and
                (not np.isfinite(length) or abs(length - expected) > 1e-9 * expected))):
        raise ValueError("PDE grid lengths must match increasing uniform axes, omitting periodic duplicate endpoints")
    return coordinates, spacing

def p_grid_laplacian(n, scale, periodic):
    from scipy.sparse import diags
    operator = diags((-scale, 2*scale, -scale), (-1, 0, 1), shape=(n, n), format="lil")
    if periodic:
        operator[0, -1] = operator[-1, 0] = -scale
    else:
        operator[0, 1] = operator[-1, -2] = -2*scale
    return operator.tocsc()

def p_grid_slice(field, row, coefficient=None):
    if field.dimension != 2 or row != int(row) or not 1 <= row <= len(field.t):
        raise ValueError("pdeslice requires a two-dimensional field and a one-based time index")
    if coefficient is None:
        values = field.values
    else:
        values = p_pde("pdecoeff", field, coefficient)
    return values[int(row)-1, :].reshape((field.ny, field.nx))

def p_grid_solve(fn, x, y, initial, options, names, kinds):
    from scipy.sparse import eye, kron
    from scipy.sparse.linalg import splu
    options = p_options(options)
    p_check_options(options, {
        "parameters", "integrator", "boundary", "length_x", "length_y", "diffusion",
        "diffusion_x", "diffusion_y", "t0", "t1", "time_step", "sample_step",
        "boundary_value", "max_steps", "max_reaction_evaluations", "max_wall_seconds", "threads"
    })
    boundary = options.get("boundary", "periodic")
    integrator = options.get("integrator", "rk4")
    if boundary not in ("periodic", "dirichlet", "neumann") or integrator not in ("rk4", "imex_euler"):
        raise ValueError("Unsupported structured PDE target boundary or integrator")
    periodic, fixed = boundary == "periodic", boundary == "dirichlet"
    if not fixed and "boundary_value" in options:
        raise ValueError("boundary_value requires Dirichlet boundaries")
    x, dx = p_grid_axis(x, options.get("length_x"), periodic)
    y, dy = p_grid_axis(y, options.get("length_y"), periodic)
    nx, ny = len(x), len(y)
    nodes, components = nx*ny, 5 if kinds[0] == "pentarnion" else 1
    if nodes > 16384 or np.shape(initial) != (ny, nx):
        raise ValueError("PDE initial field must be ny-by-nx with at most 16384 nodes")
    state = np.asarray(p_pack([initial]), dtype=float).reshape(nodes, components)
    if not np.all(np.isfinite(state)):
        raise ValueError("Nonfinite PDE initial field")
    diffusion_x = float(options.get("diffusion_x", options.get("diffusion", .1)))
    diffusion_y = float(options.get("diffusion_y", options.get("diffusion", .1)))
    sx, sy = diffusion_x/dx**2, diffusion_y/dy**2
    start, end = float(options.get("t0", 0)), float(options.get("t1", 1))
    step, sample = float(options.get("time_step", .001)), float(options.get("sample_step", .05))
    seconds = float(options.get("max_wall_seconds", 120))
    if (not np.all(np.isfinite([sx, sy, start, end, step, sample, seconds]))
            or min(sx, sy) < 0 or end < start or step <= 0 or sample <= 0 or not 0 < seconds <= 3600):
        raise ValueError("Invalid structured PDE target settings")
    if integrator == "rk4" and step*(sx+sy) > .60:
        raise ValueError("Explicit PDE2 RK4 diffusion bound exceeded")
    if (np.ceil((end-start)/sample) + 2)*nodes > 1000000:
        raise ValueError("PDE2 retained fields exceed one million entries")
    maximum = p_integer_option(options, "max_steps", 1000000, 1, 10000000)
    maxcalls = p_integer_option(options, "max_reaction_evaluations", 20000000, 1, 1000000000)
    requested = p_integer_option(options, "threads", 0, 0, 64)
    binding = p_options(options.get("parameters"))
    if set(binding) != set(names[4:]):
        raise ValueError("Bind every trailing PDE2 parameter")
    params = [p_cast(binding[name], kind) for name, kind in zip(names[4:], kinds[4:])]
    stiffness = kron(eye(ny), p_grid_laplacian(nx, sx, periodic), format="csc")
    stiffness += kron(p_grid_laplacian(ny, sy, periodic), eye(nx), format="csc")
    stiffness.eliminate_zeros()
    weights = np.ones((ny, nx))
    if not periodic:
        weights[[0, -1], :] *= .5
        weights[:, [0, -1]] *= .5
    weights = weights.reshape(-1) / weights.sum()
    free_grid = np.ones((ny, nx), dtype=bool)
    if fixed:
        free_grid[[0, -1], :] = False
        free_grid[:, [0, -1]] = False
    free = free_grid.reshape(-1)
    boundary_value = np.zeros_like(state)
    if fixed:
        boundary_value[~free] = p_pack([p_cast(options.get("boundary_value", 0), kinds[0])])
        state[~free] = boundary_value[~free]
    times, values, means, rms = [], [], [], []
    t, sample_index = start, 1
    clock = time.perf_counter()
    steps = calls = solves = factorizations = 0
    last_step = None

    def reaction(when, current):
        nonlocal calls
        if time.perf_counter()-clock > seconds or calls+nodes > maxcalls:
            raise ValueError("PDE2 target reaction or wall-time budget exceeded")
        result = np.empty_like(current)
        for ix in range(nodes):
            state_value = Penta(current[ix]) if components == 5 else current[ix, 0]
            result[ix, :] = p_pack([fn(state_value, when, x[ix % nx], y[ix // nx], *params)])
        calls += nodes
        if not np.all(np.isfinite(result)):
            raise ValueError("Nonfinite exported PDE2 reaction")
        return result

    def rhs(when, current):
        result = reaction(when, current) - stiffness @ current
        result[~free] = 0
        return result

    def save():
        average = weights @ state
        times.append(t)
        values.append(state.copy())
        means.append(average)
        rms.append(np.sqrt(weights @ np.sum((state-average)**2, axis=1)))

    save()
    while t < end:
        if steps >= maximum or time.perf_counter()-clock > seconds:
            raise ValueError("PDE2 target step or wall-time budget exceeded")
        target = min(end, start + sample_index*sample)
        if target <= t:
            sample_index += 1
            continue
        dt = min(step, target-t)
        if t+dt <= t:
            raise ValueError("PDE2 step cannot advance binary64 time")
        if integrator == "rk4":
            k1 = rhs(t, state)
            k2 = rhs(t+.5*dt, state+.5*dt*k1)
            k3 = rhs(t+.5*dt, state+.5*dt*k2)
            k4 = rhs(t+dt, state+dt*k3)
            state += (dt/6)*(k1+2*k2+2*k3+k4)
        else:
            force = reaction(t, state)
            if dt != last_step:
                operator = eye(nodes, format="csc") + dt*stiffness
                factor = splu(operator[free, :][:, free])
                correction = operator @ boundary_value
                last_step = dt
                factorizations += 1
            load = state + dt*force - correction
            state[free] = factor.solve(load[free])
            solves += components
        if not np.all(np.isfinite(state)):
            raise ValueError("PDE2 field escaped finite target range")
        t += dt
        steps += 1
        if t >= target-16*np.finfo(float).eps*max(1, abs(target)):
            t = target
            save()
            sample_index += 1
    def unpack(data):
        data = np.asarray(data)
        if components == 1:
            return data[..., 0]
        result = np.empty(data.shape[:-1], dtype=object)
        for index in np.ndindex(result.shape):
            result[index] = Penta(data[index])
        return result
    return SimpleNamespace(
        x=x[None, :], y=y[None, :], t=np.asarray(times)[:, None], values=unpack(values),
        mean=unpack(means).reshape(-1, 1), spatial_rms=np.asarray(rms)[:, None],
        dimension=2, nx=nx, ny=ny, steps=steps, reaction_evaluations=calls,
        native_operations=0, status="completed", message="Portable structured finite differences",
        method="fd", integrator=integrator, boundary=boundary, diffusion_x=diffusion_x,
        diffusion_y=diffusion_y, elapsed_seconds=time.perf_counter()-clock, cache_hit=0,
        cache_key="", linear_solves=solves, factorizations=factorizations, threads_requested=requested,
        threads_granted=1, threads_used=1, peak_active_threads=1, parallel_calls=0)
)PENTA_PDE2_PY"
