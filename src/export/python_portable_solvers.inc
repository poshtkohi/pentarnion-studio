R"PENTA_SOLVER_PY(import math
import time
from types import SimpleNamespace

import numpy as np


def _coordinates(value):
    return np.asarray(getattr(value, 'c', value), dtype=float).reshape(-1)


def _vectors(series, builder):
    if builder is None:
        return series[:, :1]
    result = np.empty((len(series), 1), dtype=object)
    for i, row in enumerate(series):
        result[i, 0] = builder(row)
    return result


def penta_explicit_ode(function, names, widths, constructors, initial, params, settings):
    from scipy.integrate import solve_ivp

    start, end = float(settings.get('t0', 0)), float(settings.get('t1', 10))
    initial = np.concatenate([_coordinates(v) for v in initial])
    direction = math.copysign(1, end - start)
    if not np.isfinite([start, end]).all() or not np.isfinite(initial).all() or len(initial) != sum(widths):
        raise ValueError('Explicit ODE needs finite time bounds and its complete initial coordinate vector')
    if 'output_times' in settings:
        times = np.asarray(settings['output_times'], dtype=float).reshape(-1)
    else:
        step = float(settings.get('sample_step', .01))
        if not np.isfinite(step) or step <= 0 or abs(end - start) / step >= 1000000:
            raise ValueError('Invalid or excessive explicit ODE sampling grid')
        offsets = np.arange(math.ceil(abs(end - start) / step)) * step
        offsets = offsets[offsets < abs(end - start)]
        times = np.append(start + direction * offsets, end)
    if (not 1 <= len(times) <= 1000000 or not np.isfinite(times).all()
            or np.any(direction * np.diff(times) <= 0)
            or np.any(direction * (times - start) < 0)
            or np.any(direction * (times - end) > 0)
            or len(times) * len(initial) > 8000000):
        raise ValueError('Requested ODE output times must be ordered and inside the declared interval')

    boundaries = np.cumsum([0, *widths])
    calls = event_calls = 0
    maximum = int(settings.get('max_evaluations', 1000000))
    limit = float(settings.get('max_seconds', 120))
    if maximum < 1 or not np.isfinite(limit) or limit <= 0:
        raise ValueError('Invalid explicit ODE work limit')
    clock = time.perf_counter()

    def rhs(t, y):
        nonlocal calls
        calls += 1
        if calls > maximum or time.perf_counter() - clock > limit:
            raise RuntimeError('Explicit ODE exceeded its work allowance')
        value = _coordinates(function(t, y, params))
        if len(value) != len(y) or not np.isfinite(value).all():
            raise ValueError('Explicit ODE callback must return its complete finite coordinate vector')
        return value

    callback = settings.get('events')

    def evaluate_events(t, y):
        nonlocal event_calls
        event_calls += 1
        groups = []
        for i, builder in enumerate(constructors):
            row = y[boundaries[i]:boundaries[i + 1]]
            groups.append(row[0] if builder is None else builder(row))
        result = _coordinates(callback(t, *groups, *params))
        if not np.isfinite(result).all():
            raise ValueError('Explicit ODE event values must be finite')
        return result

    def event_options(key, default, legal, count):
        values = np.asarray(settings.get(key, default), dtype=float).reshape(-1)
        if len(values) == 1:
            values = np.repeat(values, count)
        if len(values) != count or not np.isin(values, legal).all():
            raise ValueError('Invalid explicit ODE event option ' + key)
        return values

    events, event_directions = [], []
    if callback is not None:
        count = len(evaluate_events(start, initial))
        if not 1 <= count <= 64:
            raise ValueError('Explicit ODE needs between one and 64 event values')
        event_directions = event_options('event_direction', 0, [-1, 0, 1], count)
        terminal = event_options('event_terminal', 0, [0, 1], count)
        for idx in range(count):
            def event(t, y, index=idx):
                values = evaluate_events(t, y)
                if len(values) != count:
                    raise ValueError('Explicit ODE callback changed its event count')
                return values[index]
            event.direction = float(event_directions[idx])
            event.terminal = bool(terminal[idx])
            events.append(event)

    occurrences = []
    result = None
    if start != end:
        steps = {}
        for key, target in [('initial_step', 'first_step'), ('max_step', 'max_step')]:
            value = float(settings.get(key, 0))
            if not np.isfinite(value) or value < 0:
                raise ValueError('Invalid explicit ODE time step')
            if value:
                steps[target] = min(value, abs(end - start))
        rtol, atol = float(settings.get('rtol', 1e-6)), float(settings.get('atol', 1e-8))
        if not np.isfinite([rtol, atol]).all() or min(rtol, atol) <= 0:
            raise ValueError('Explicit ODE tolerances must be positive and finite')
        result = solve_ivp(rhs, (start, end), initial, method='RK45', dense_output=True,
                           events=events or None, rtol=rtol, atol=atol, **steps)
        if not result.success:
            raise RuntimeError(result.message)
        actual = result.t[-1]
        times = times[direction * (times - actual) <= 0]
        if result.status == 1 and (not len(times) or times[-1] != actual):
            times = np.append(times, actual)
        step = math.sqrt(np.finfo(float).eps) * max(1, abs(start), abs(actual))
        for idx, roots in enumerate(result.t_events or []):
            for event_time, value in zip(roots, result.y_events[idx]):
                before = max(min(start, actual), event_time - step)
                after = min(max(start, actual), event_time + step)
                slope = np.sign(evaluate_events(after, result.sol(after))[idx] -
                                evaluate_events(before, result.sol(before))[idx])
                occurrences.append((float(event_time), idx + 1, value, int(slope)))
        occurrences.sort(key=lambda event: (direction * event[0], event[1]))
    sampled = result.sol(times).T if result is not None else initial[None, :]
    fields = {'t': times[:, None]}
    for i, name in enumerate(names):
        fields[name] = _vectors(sampled[:, boundaries[i]:boundaries[i + 1]], constructors[i])
    fields['_penta_explicit'] = SimpleNamespace(
        result=result, initial=initial, start=start, end=end if result is None else result.t[-1],
        names=names, constructors=constructors, boundaries=boundaries, events=occurrences,
        calls=calls, event_calls=event_calls, elapsed=time.perf_counter()-clock)
    return SimpleNamespace(**fields)


def penta_ode_query(fallback, name, solution, *args):
    meta = getattr(solution, '_penta_explicit', None)
    if meta is None:
        return fallback(name, solution, *args)
    if name == 'odeevents':
        return SimpleNamespace(t=np.array([e[0] for e in meta.events])[:, None],
                               y=np.array([e[2] for e in meta.events]).reshape(-1, len(meta.initial)),
                               index=np.array([e[1] for e in meta.events], dtype=int)[:, None],
                               direction=np.array([e[3] for e in meta.events], dtype=int)[:, None],
                               terminal=int(meta.result is not None and meta.result.status == 1))
    if name == 'odestats':
        steps = 0 if meta.result is None else len(meta.result.t) - 1
        return SimpleNamespace(method='scipy_rk45', jacobian='none', steps=steps,
                               rhs_evaluations=meta.calls, jacobian_evaluations=0,
                               event_evaluations=meta.event_calls, sensitivity_rhs_evaluations=0,
                               error_test_failures=-1, nonlinear_iterations=-1,
                               last_step=0 if not steps else meta.result.t[-1]-meta.result.t[-2],
                               last_order=-1, elapsed_seconds=meta.elapsed, cache_hit=0, cache_key='',
                               terminal_event=int(meta.result is not None and meta.result.status == 1),
                               dense_segments=steps, sensitivity_count=0, sensitivity_parameters=0,
                               sensitivity_initial=0)
    if name != 'deval':
        raise ValueError('Explicit ODE exports do not integrate sensitivities')
    query = np.asarray(args[0], dtype=float)
    state = args[1] if len(args) > 1 else meta.names[0] if len(meta.names) == 1 else None
    low, high = sorted((meta.start, meta.end))
    if state not in meta.names or not np.isfinite(query).all() or np.any((query < low) | (query > high)):
        raise ValueError('Invalid explicit ODE dense query')
    i = meta.names.index(state)
    sampled = (meta.result.sol(query.ravel()).T if meta.result is not None
               else np.broadcast_to(meta.initial, (query.size, len(meta.initial))))
    return _vectors(sampled[:, meta.boundaries[i]:meta.boundaries[i + 1]], meta.constructors[i]).reshape(query.shape)
)PENTA_SOLVER_PY"
