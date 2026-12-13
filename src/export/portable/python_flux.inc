R"penta_flux(# Portable 1D periodic finite-volume solver. SPDX-License-Identifier: Apache-2.0
import math
import time
from types import SimpleNamespace

import numpy as np


def _vector(value):
    array = np.asarray(value)
    if array.ndim not in (1, 2) or (array.ndim == 2 and min(array.shape) != 1):
        raise ValueError('pdeflux expects a vector')
    return array.reshape(-1)


def _finite(value):
    if not np.isfinite(value).all():
        raise ValueError('Nonfinite pdeflux coordinate or diagnostic')
    return value


def _pack(value, constructor, width):
    if constructor is None:
        if np.ndim(value) != 0 or isinstance(value, (bool, np.bool_)):
            raise ValueError('pdeflux expected a real scalar')
        return _finite(np.array([value], dtype=float))
    row = np.asarray(value.c, dtype=float)
    if row.shape != (width,):
        raise ValueError('Unexpected pdeflux algebra coefficient count')
    return _finite(row)


def penta_flux(flux, faces, initial, settings, names, widths, constructors,
               metadata, parameter_names, defaults):
    settings = vars(settings)
    times = _finite(_vector(settings['times']).astype(float))
    speed = float(settings['speed'])
    order = settings.get('order', 2)
    cfl = float(settings.get('cfl', 0.4))
    step_limit = settings.get('max_steps', 100000)
    seconds = float(settings.get('max_seconds', 120))
    if order not in (1, 2) or not 0 < cfl <= (1 if order == 1 else 0.5):
        raise ValueError('pdeflux requires order 1 or 2 and a CFL at most 1 or 0.5, respectively')
    if not (math.isfinite(speed) and speed >= 0 and math.isfinite(seconds) and seconds > 0
            and 1 <= step_limit <= 1000000 and step_limit == int(step_limit)):
        raise ValueError('Invalid pdeflux speed, step or time allowance')
    if not times.size or np.any(np.diff(times) <= 0):
        raise ValueError('pdeflux sample times must be finite and strictly increasing')

    faces = _finite(_vector(faces).astype(float))
    cells = faces.size - 1
    if not 2 <= cells <= 4096:
        raise ValueError('Portable pdeflux requires 2 to 4096 cells')
    dx = (faces[-1] - faces[0]) / cells
    tolerance = min(dx / 200, 8 * np.finfo(float).eps * max(abs(faces[0]), abs(faces[-1]), dx))
    spacing = np.diff(faces)
    if not math.isfinite(dx) or np.any(spacing <= 0) or np.any(np.abs(spacing - dx) > tolerance):
        raise ValueError('pdeflux requires uniformly spaced and strictly increasing faces')
    width = sum(widths)
    if times.size * cells * width > 8000000:
        raise ValueError('pdeflux retained coordinates exceed 8000000')
    ends = np.cumsum([0] + list(widths))
    columns = [slice(ends[i], ends[i+1]) for i in range(len(names))]
    if isinstance(initial, SimpleNamespace):
        initial = [getattr(initial, name) for name in names]
    elif not isinstance(initial, tuple):
        initial = [initial]
    if len(initial) != len(names):
        raise ValueError('Supply one initial array per pdeflux field')
    state = np.empty((cells, width))
    for data, part, constructor, count in zip(initial, columns, constructors, widths):
        values = _vector(data)
        if values.size != cells:
            raise ValueError('pdeflux requires one initial value per cell')
        if constructor is None:
            state[:, part.start] = _finite(values.astype(float))
        else:
            state[:, part] = [_pack(value, constructor, count) for value in values]

    bindings = vars(settings['parameters']) if 'parameters' in settings else {}
    parameters = [bindings.get(name, default) for name, default in zip(parameter_names, defaults)]
    start = time.perf_counter()
    flux_evaluations = 0
    work = state.size * (3 + times.size)

    def check_time():
        if time.perf_counter() - start > seconds:
            raise RuntimeError('Portable pdeflux exceeded its time allowance')

    def evaluate(row, position, elapsed):
        args = [float(row[part.start]) if constructor is None else constructor(row[part])
                for part, constructor in zip(columns, constructors)]
        result = flux(elapsed, position, 1.0, *args, *parameters)
        if len(names) == 1:
            result = (result,)
        return np.concatenate([_pack(value, constructor, count)
                               for value, constructor, count in zip(result, constructors, widths)])

    def advance(values, elapsed, step, original=None):
        nonlocal flux_evaluations, work
        flux_evaluations += 2 * cells
        work += cells * width * 12
        if work > 1000000000:
            raise RuntimeError('Portable pdeflux exceeded its coordinate-work allowance')
        if order == 1:
            left, right = np.roll(values, 1, axis=0), values
        else:
            before = values - np.roll(values, 1, axis=0)
            after = np.roll(values, -1, axis=0) - values
            limit = np.minimum(np.minimum(2 * np.abs(before), 2 * np.abs(after)),
                               np.abs(before / 2 + after / 2))
            slopes = np.where(np.sign(before) == np.sign(after), np.sign(before) * limit, 0)
            left, right = np.roll(values + slopes / 2, 1, axis=0), values - slopes / 2
        numerical = np.empty_like(values)
        for i in range(cells):
            check_time()
            left_flux = evaluate(left[i], float(faces[i]), elapsed)
            right_flux = evaluate(right[i], float(faces[i]), elapsed)
            numerical[i] = left_flux / 2 + right_flux / 2 - speed / 2 * (right[i] - left[i])
        update = (step / dx) * (numerical - np.roll(numerical, -1, axis=0))
        if original is not None:
            return _finite(original / 2 + values / 2 + update / 2)
        return _finite(values + update)

    def sum_columns(values):
        return np.array([math.fsum(column) for column in values.T])

    initial_sum = sum_columns(state)
    initial_integral = _finite(initial_sum * dx)
    initial_absolute = _finite(sum_columns(np.abs(state)) * dx)
    drift = np.zeros(width)
    samples = np.empty((times.size, cells, width))
    samples[0] = state
    elapsed = float(times[0])
    dt_maximum = math.inf if speed == 0 else cfl * dx / speed
    steps = 0
    min_dt, max_dt, max_cfl = 0.0, 0.0, 0.0
    for k, requested in enumerate(times[1:], 1):
        requested = float(requested)
        while elapsed < requested:
            check_time()
            if steps == step_limit:
                raise RuntimeError('Portable pdeflux exceeded its step allowance')
            rounding = min(dt_maximum * 1e-12, 32 * np.finfo(float).eps * max(abs(requested), abs(elapsed)))
            if requested - elapsed <= dt_maximum or requested - elapsed - dt_maximum <= rounding:
                next_time = requested
            else:
                next_time = elapsed + dt_maximum
                if next_time - elapsed > dt_maximum:
                    next_time = math.nextafter(next_time, elapsed)
            dt = next_time - elapsed
            if not math.isfinite(dt) or dt <= 0:
                raise RuntimeError('The pdeflux time step cannot advance the current time')
            stage = advance(state, elapsed, dt)
            state = advance(stage, next_time, dt, state) if order == 2 else stage
            elapsed = next_time
            drift = _finite(np.maximum(drift, np.abs(sum_columns(state) - initial_sum) * dx))
            min_dt = min(min_dt, dt) if steps else dt
            max_dt = max(max_dt, dt)
            max_cfl = max(max_cfl, speed * (dt / dx))
            steps += 1
        samples[k] = state

    fields = {}
    for name, part, info, count in zip(names, columns, metadata, widths):
        algebra, hash_value, basis, gamma = info
        fields[name] = SimpleNamespace(
            coefficients=samples[:, :, part].reshape(times.size, cells * count),
            initial_integral=initial_integral[None, part], initial_integral_absolute=initial_absolute[None, part],
            conservation_drift=drift[None, part], components=count, algebra_id=algebra,
            algebra_hash=hash_value, basis_labels=basis, gamma=gamma, value_layout='node_coefficients')
    return SimpleNamespace(format='PDEFlux-v1', status='completed', method='rusanov_finite_volume',
                           boundary='periodic', integrator='ssprk2' if order == 2 else 'forward_euler',
                           dimension=1, nodes=cells, order=order, t=times[:, None], faces=faces[None, :],
                           x=(faces[:-1] + np.diff(faces) / 2)[None, :], dx=dx, steps=steps,
                           flux_evaluations=flux_evaluations, native_work=0, speed=speed, min_dt=min_dt,
                           max_dt=max_dt, max_cfl=max_cfl, fields=SimpleNamespace(**fields))
)penta_flux"
