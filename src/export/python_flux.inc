R"PENTA_FLUX_PY(

def _p_flux_vector(value, label, minimum):
    array = np.asarray(value)
    if (not np.issubdtype(array.dtype, np.number) or not np.isrealobj(array)
            or array.ndim > 2 or (array.ndim == 2 and min(array.shape) != 1)):
        raise ValueError(label + ' must be a finite real vector')
    array = array.astype(float).ravel()
    if array.size < minimum or not np.isfinite(array).all():
        raise ValueError(label + ' must be a finite real vector')
    return array


def _p_flux_grid(value):
    faces = _p_flux_vector(value, 'Periodic cell faces', 3)
    width = (faces[-1] - faces[0]) / (faces.size - 1)
    tolerance = min(width / 200, 8 * np.finfo(float).eps *
                    max(abs(faces[0]), abs(faces[-1]), width))
    intervals = np.diff(faces)
    if (faces.size > 1_000_001 or not np.isfinite(width) or width <= 0
            or np.any(intervals <= 0) or np.any(abs(intervals-width) > tolerance)):
        raise ValueError('Periodic cell faces must be strictly increasing and uniformly spaced')
    return faces, faces[:-1] + intervals/2, float(width)


def _p_flux_type_matches(value, kind):
    if kind == 'real':
        return not isinstance(value, (bool, np.bool_)) and isinstance(value, (int, float, np.integer, np.floating))
    if kind == 'pentarnion':
        return type(value) is Penta
    if kind == 'quaternion':
        return type(value) is Quaternion
    return kind.startswith('table:') and isinstance(value, TableElement) and value.table.key == kind[6:]


def _p_flux_initial(initial, metadata, nx, ny, planar):
    names, kinds, widths = metadata.names, metadata.kinds, metadata.widths
    if isinstance(initial, (SimpleNamespace, dict)):
        named = p_options(initial)
        if set(named) != set(names):
            raise ValueError('Supply exactly one named initial field per conserved field')
        arrays = [named[name] for name in names]
    elif isinstance(initial, tuple):
        arrays = initial
    else:
        arrays = [initial]
    if len(arrays) != len(names):
        raise ValueError('Supply exactly one initial array per conserved field')
    fields = []
    for initial_array, kind, width in zip(arrays, kinds, widths):
        array = np.asarray(initial_array)
        if planar:
            shape_ok = array.shape == (ny, nx)
        else:
            shape_ok = array.shape in ((nx,), (1, nx), (nx, 1))
        if not shape_ok:
            raise ValueError('Initial field dimensions must match the periodic grid')
        if kind == 'real':
            coefficients = _p_flux_vector(array.reshape(-1), 'Initial cell values', nx*ny)
        else:
            flat = array.ravel(order='C')
            if not all(_p_flux_type_matches(item, kind) for item in flat):
                raise ValueError('Initial field does not preserve its declared algebra')
            coefficients = np.asarray([item.c for item in flat], dtype=float)
        fields.append(coefficients.reshape(ny, nx, width))
    initial_state = np.concatenate(fields, axis=-1)
    if not np.isfinite(initial_state).all():
        raise ValueError('Initial field coefficients must be finite')
    return initial_state


def _p_flux_bind(settings, metadata):
    provided = p_options(settings.get('parameters'))
    if set(provided)-set(metadata.parameter_names):
        raise ValueError('Unknown fixed flux parameter')
    parameters = []
    for name, kind, default, available in zip(metadata.parameter_names,
            metadata.parameter_kinds, metadata.defaults, metadata.has_default):
        if name not in provided and not available:
            raise ValueError('Missing fixed flux parameter ' + name)
        value = p_cast(provided.get(name, default), kind)
        if not _p_flux_type_matches(value, kind) or not np.isfinite(p_pack([value])).all():
            raise ValueError('Invalid fixed flux parameter ' + name)
        parameters.append(value)
    return parameters


def _p_flux_group(kind, row):
    if kind == 'real':
        return float(row[0])
    if kind == 'pentarnion':
        return Penta(row)
    if kind == 'quaternion':
        return Quaternion(row)
    return p_table_element(kind[6:], row)


def p_flux(callback, batch, x_faces, y_faces, initial, settings, metadata):
    """Conservative periodic finite volumes on a line or rectangle."""
    arguments = p_options(settings)
    p_check_options(arguments, {'times','speed','cfl','order','parameters',
                                'max_steps','max_work','max_seconds'})
    if not {'times','speed'} <= arguments.keys():
        raise ValueError('Conservative PDE settings require times and speed')
    x_faces, x, dx = _p_flux_grid(x_faces)
    planar = y_faces is not None
    if planar:
        y_faces, y, dy = _p_flux_grid(y_faces)
    else:
        y, dy = np.array([0.]), 1.
    nx, ny = len(x), len(y)
    times = _p_flux_vector(arguments['times'], 'Requested sample times', 1)
    order = p_integer_option(arguments, 'order', 2, 1, 2)
    cfl = float(arguments.get('cfl', .4))
    speed = float(arguments['speed'])
    max_seconds = float(arguments.get('max_seconds', 120))
    max_steps = p_integer_option(arguments, 'max_steps', 100_000, 1, 1_000_000)
    max_work = p_integer_option(arguments, 'max_work', 100_000_000_000 if planar else 1_000_000_000,
                                1, 1_000_000_000_000)
    if (np.any(np.diff(times) <= 0) or not np.isfinite([cfl, speed, max_seconds]).all()
            or speed < 0 or not 0 < cfl <= (1. if order == 1 else .5) or max_seconds <= 0):
        raise ValueError('Invalid conservative PDE speed, CFL, wall limit or sample ordering')
    width = sum(metadata.widths)
    cells = nx*ny
    if (cells > 1_000_000 or times.size*cells*width > 8_000_000 or
            any(times.size*cells*w > 1_000_000 or nx*w > 100_000 for w in metadata.widths) or
            times.size*ny > 100_000):
        raise ValueError('Retained conservative PDE field exceeds its storage bound')
    state = _p_flux_initial(initial, metadata, nx, ny, planar)
    parameters = _p_flux_bind(arguments, metadata)
    offsets = np.cumsum([0]+list(metadata.widths))
    rate = speed/dx + (speed/dy if planar else 0.)
    if not np.isfinite(rate):
        raise ValueError('Multidimensional CFL rate overflowed')
    maximum_step = cfl/rate if rate else np.inf
    area = dx*dy
    if not np.isfinite(area) or area <= 0:
        raise ValueError('Conservative PDE grid cell area is outside the real range')

    def coordinate_columns(values_x, values_y):
        grid_x, grid_y = np.meshgrid(values_x, values_y)
        return grid_x.reshape(-1, 1), grid_y.reshape(-1, 1)

    directions = [(1, dx, 1., 0., *coordinate_columns(x_faces[:-1], y))]
    if planar:
        directions.append((0, dy, 0., 1., *coordinate_columns(x, y_faces[:-1])))
    work = 3*state.size
    steps = count = 0
    earliest_step = largest_step = largest_cfl = 0.
    flux_start = time.perf_counter()
    initial_sum = np.sum(state, axis=(0, 1))
    initial_absolute = np.sum(abs(state), axis=(0, 1))*area
    drift = np.zeros(width)
    samples = np.empty((times.size, ny, nx, width))
    samples[0] = state
    if not np.isfinite(initial_absolute).all() or not np.isfinite(initial_sum).all():
        raise ValueError('Initial conservative PDE integral overflowed')

    def charge(amount):
        nonlocal work
        if time.perf_counter()-flux_start > max_seconds:
            raise ValueError('Conservative PDE wall-time limit exceeded')
        if work + amount > max_work:
            raise ValueError('Conservative PDE coordinate-work limit exceeded')
        work += amount

    def evaluate(when, screen_x, screen_y, normal_x, normal_y, values):
        nonlocal count
        count += len(values)
        if len(values) == 0:
            return np.empty_like(values)
        if batch is not None:
            result = np.asarray(batch(when, screen_x, screen_y,
                                      normal_x, normal_y, values, parameters))
        else:
            result = np.empty_like(values)
            for lane, row in enumerate(values):
                if lane % 256 == 0:
                    charge(0)
                leading = ((when, float(screen_x[lane, 0]), float(screen_y[lane, 0]), normal_x, normal_y)
                           if planar else (when, float(screen_x[lane, 0]), normal_x))
                groups = [_p_flux_group(kind, row[a:b])
                          for kind, a, b in zip(metadata.kinds, offsets[:-1], offsets[1:])]
                value = callback(*leading, *groups, *parameters)
                fields = value if isinstance(value, tuple) else (value,)
                if len(fields) != len(groups) or not all(_p_flux_type_matches(field, kind)
                        for field, kind in zip(fields, metadata.kinds)):
                    raise ValueError('Flux callback must preserve conserved field types in order')
                result[lane] = p_pack(fields)
        if result.shape != values.shape or not np.isrealobj(result) or not np.isfinite(result).all():
            raise ValueError('Flux callback must return every finite real coefficient')
        return result.astype(float, copy=False)

    def advance(current, when, step):
        charge(((11 if order == 2 else 9) if planar else (6 if order == 2 else 5))*current.size)
        updated = current.copy()
        for axis, spacing, normal_x, normal_y, screen_x, screen_y in directions:
            previous = np.roll(current, 1, axis=axis)
            if order == 2:
                left_difference = current-previous
                right_difference = np.roll(current, -1, axis=axis)-current
                same_sign = (((left_difference > 0) & (right_difference > 0)) |
                             ((left_difference < 0) & (right_difference < 0)))
                limited = np.minimum(np.minimum(2*abs(left_difference), 2*abs(right_difference)),
                                     abs(left_difference/2 + right_difference/2))
                slopes = np.where(same_sign, np.copysign(limited,left_difference), 0)
                left = previous+np.roll(slopes,1,axis=axis)/2
                right = current-slopes/2
            else:
                left, right = previous, current
            left, right = left.reshape(cells,width), right.reshape(cells,width)
            if not np.isfinite(left).all() or not np.isfinite(right).all():
                raise ValueError('Conservative PDE reconstruction overflowed')
            first = evaluate(when, screen_x, screen_y, normal_x, normal_y, left)
            if planar:
                # The native rectangular solver reuses a physical flux only
                # for bit-identical states at the same oriented face.
                different = np.any(left.view(np.uint64) != right.view(np.uint64), axis=1)
                second = evaluate(when, screen_x[different], screen_y[different],
                                  normal_x, normal_y, right[different])
                numerical = first.copy()
                numerical[different] = first[different]/2 + second/2 - (speed/2)*(right[different]-left[different])
            else:
                second = evaluate(when, screen_x, screen_y, normal_x, normal_y, right)
                numerical = first/2 + second/2 - (speed/2)*(right-left)
            numerical = numerical.reshape(ny,nx,width)
            updated += (step/spacing)*(numerical-np.roll(numerical,-1,axis=axis))
        return updated

    current = float(times[0])
    for sample in range(1, times.size):
        target = float(times[sample])
        while current < target:
            if steps == max_steps:
                raise ValueError('Conservative PDE step limit exceeded')
            remainder = target-current
            tolerance = min(maximum_step*1e-12, 32*np.finfo(float).eps*max(abs(current),abs(target)))
            if remainder <= maximum_step or remainder-maximum_step <= tolerance:
                end = target
            else:
                end = current+maximum_step
                if end-current > maximum_step:
                    end = float(np.nextafter(end, current))
            if not end > current:
                raise ValueError('CFL step cannot advance binary64 time')
            step = end-current
            if not np.isfinite(step):
                raise ValueError('Conservative PDE time step overflowed')
            updated = advance(state, current, step)
            if order == 2:
                updated = state/2 + advance(updated, end, step)/2
            if not np.isfinite(updated).all():
                raise ValueError('Conservative PDE update overflowed')
            state, current = updated, end
            earliest_step = min(earliest_step,step) if steps else step
            largest_step = max(largest_step,step)
            largest_cfl = max(largest_cfl,rate*step)
            steps += 1
            charge(state.size)
            drift = np.maximum(drift, abs(np.sum(state,axis=(0,1))-initial_sum)*area)
        charge(state.size)
        samples[sample] = state
    charge(0)
    if not np.isfinite(drift).all():
        raise ValueError('Conservative PDE integral drift overflowed')

    layout = 'sample_y_rows_x_coordinates' if planar else 'node_coefficients'
    entries = {}
    for index, (name, kind, group_width) in enumerate(zip(metadata.names,metadata.kinds,metadata.widths)):
        group = slice(offsets[index],offsets[index+1])
        entries[name] = SimpleNamespace(
            coefficients=np.ascontiguousarray(samples[:,:,:,group]).reshape(times.size*ny,nx*group_width),
            initial_integral=(initial_sum[group]*area).reshape(1,-1),
            initial_integral_absolute=initial_absolute[group].reshape(1,-1),
            conservation_drift=drift[group].reshape(1,-1),components=group_width,
            algebra_id=metadata.ids[index],algebra_hash=metadata.hashes[index],basis_labels=metadata.bases[index],
            value_layout=layout,gamma=GAMMA if kind == 'pentarnion' else 0.)
    result = SimpleNamespace(format='PDEFlux2-v1' if planar else 'PDEFlux-v1',
        method='rusanov_finite_volume', boundary='periodic', status='completed',
        integrator='ssprk2' if order == 2 else 'forward_euler', dimension=2 if planar else 1,
        nodes=cells, x=x.reshape(1,-1), t=times.reshape(-1,1), dx=dx, fields=SimpleNamespace(**entries),
        speed=speed,min_dt=earliest_step,max_dt=largest_step,max_cfl=largest_cfl,order=order,
        steps=steps,flux_evaluations=count,native_work=0,target_work=work)
    if planar:
        result.y=y.reshape(1,-1)
        result.x_faces=x_faces.reshape(1,-1)
        result.y_faces=y_faces.reshape(1,-1)
        result.nx,result.ny,result.dy=nx,ny,dy
    else:
        result.faces=x_faces.reshape(1,-1)
    return result

)PENTA_FLUX_PY"
