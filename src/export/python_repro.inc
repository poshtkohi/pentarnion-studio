R"PENTA_REPRO_PY(
"""Portable numeric tables, reference checks and figure output."""

import csv
import io
import math
import os
from pathlib import Path
import re
import tempfile

import numpy as np


_NUMBER = re.compile(r'[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?')
_MAX_ELEMENTS = 100_000
_MAX_CSV_BYTES = 64 * 1024 * 1024


def _path(filename, allowed):
    if not isinstance(filename, str) or not filename or '\0' in filename:
        raise ValueError('A nonempty file path without NUL is required')
    path = Path(filename)
    if path.suffix.lower() not in allowed:
        raise ValueError('Portable output/input requires one of ' + ', '.join(allowed))
    return Path(__file__).resolve().parent / path


def _read_csv(filename):
    with _path(filename, ('.csv',)).open('rb') as source:
        data = source.read(_MAX_CSV_BYTES + 1)
    if len(data) > _MAX_CSV_BYTES:
        raise ValueError('CSV exceeds the portable byte limit')
    rows = []
    columns = 0
    for index, row in enumerate(csv.reader(io.StringIO(data.decode('utf-8-sig'), newline=''), strict=True), 1):
        if not row or (rows and len(row) != columns):
            raise ValueError(f'CSV row {index} is empty or has a different number of columns')
        columns = len(row)
        if index * columns > _MAX_ELEMENTS:
            raise ValueError('CSV exceeds the portable element limit')
        numbers = []
        for column, field in enumerate(row, 1):
            text = field.strip(' \t\r\n')
            if len(field) > 4096 or '\r' in field or '\n' in field or not _NUMBER.fullmatch(text):
                raise ValueError(f'Expected a finite number at CSV row {index}, column {column}')
            value = float(text)
            if not math.isfinite(value):
                raise ValueError(f'Expected a finite number at CSV row {index}, column {column}')
            numbers.append(value)
        rows.append(numbers)
    return np.asarray(rows, dtype=float).reshape((len(rows), columns))


def _numeric(value):
    data = np.asarray(value)
    if data.ndim > 2 or data.dtype.kind not in 'iuf' or not np.isfinite(data).all():
        raise ValueError('A finite real scalar or matrix is required')
    return data


def _write_csv(value, filename, options=None):
    path = _path(filename, ('.csv',))
    data = np.atleast_2d(_numeric(value))
    if data.size > _MAX_ELEMENTS or (data.size == 0 and data.shape != (0, 0)):
        raise ValueError('CSV requires at most 100,000 entries or a 0-by-0 empty matrix')
    header = ''
    if options is not None:
        fields = vars(options)
        header = fields.get('header')
        if (set(fields) != {'header'} or not isinstance(header, str) or len(header) > 4096
                or not re.fullmatch(r'[A-Za-z0-9_]+(?:,[A-Za-z0-9_]+)*', header)
                or header.count(',') + 1 != data.shape[1]):
            raise ValueError('CSV header requires one ASCII column name per column')
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, mode='w', encoding='utf-8', newline='\n',
                                         delete=False) as output:
            temporary = output.name
            if header:
                output.write(header + '\n')
            np.savetxt(output, data, fmt='%.17g', delimiter=',')
        os.replace(temporary, path)
    finally:
        if temporary is not None:
            Path(temporary).unlink(missing_ok=True)
    return 0


def _extreme(name, first, *rest):
    data = _numeric(first)
    if len(rest) == 1:
        other = _numeric(rest[0])
        if data.ndim and other.ndim and data.shape != other.shape:
            raise ValueError('Pairwise min/max require equal size or a scalar')
        operation = np.minimum if name == 'min' else np.maximum
        return operation(data, other)
    axis = 2 if data.ndim == 2 and data.shape[0] == 1 else 1
    if len(rest) == 2:
        dim = _numeric(rest[1])
        if _numeric(rest[0]).size or dim.ndim or not (dim == int(dim) and dim >= 1):
            raise ValueError('Use min/max(A, [], positive_integer_dimension)')
        axis = int(dim)
    if data.ndim == 0:
        return first
    if axis > data.ndim or data.shape[axis - 1] == 0:
        return data.copy()
    return (np.min if name == 'min' else np.max)(data, axis=axis - 1, keepdims=True)


def _export_graphics(filename, options=None):
    import matplotlib.pyplot as plt

    path = _path(filename, ('.png', '.svg', '.pdf'))
    settings = {} if options is None else vars(options)
    allowed = {'width_cm', 'height_cm', 'dpi', 'overwrite', 'layout', 'create_directory'}
    if set(settings) - allowed:
        raise ValueError('Unsupported portable figure output option: ' + ', '.join(sorted(set(settings) - allowed)))
    layout = settings.get('layout', 'default')
    dpi = settings.get('dpi', 150)
    width, height = settings.get('width_cm', 0), settings.get('height_cm', 0)
    overwrite = settings.get('overwrite', 0)
    create = settings.get('create_directory', 0)
    if (layout not in ('default', 'compact') or (layout == 'compact' and path.suffix.lower() != '.png')
            or not (36 <= dpi <= 1200 and dpi == int(dpi)) or overwrite not in (0, 1) or create not in (0, 1)
            or (width == 0) != (height == 0) or not (0 <= width <= 100 and 0 <= height <= 100)):
        raise ValueError('Invalid portable figure output settings')
    if not plt.get_fignums():
        raise ValueError('Open a figure before exporting it')
    figure = plt.gcf()
    original = figure.get_size_inches().copy()
    size = (width / 2.54, height / 2.54) if width else original
    if max(size) * dpi > 16_000:
        raise ValueError('Figure output dimensions exceed 16,000 pixels per side')
    if path.exists() and not overwrite:
        raise FileExistsError('Figure export destination exists: ' + str(path))
    if create:
        path.parent.mkdir(parents=True, exist_ok=True)
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, suffix=path.suffix, delete=False) as output:
            temporary = output.name
        figure.set_size_inches(size)
        figure.savefig(temporary, format=path.suffix[1:].lower(), dpi=dpi,
                       bbox_inches='tight' if layout == 'compact' else None)
        if overwrite:
            os.replace(temporary, path)
        elif os.name == 'nt':
            os.rename(temporary, path)
        else:
            os.link(temporary, path)
    finally:
        figure.set_size_inches(original)
        if temporary is not None:
            Path(temporary).unlink(missing_ok=True)
    return 0


def reproduce(name, *args):
    if name == 'read_csv':
        return _read_csv(*args)
    if name == 'write_csv':
        return _write_csv(*args)
    if name in ('min', 'max'):
        return _extreme(name, *args)
    if name in ('acos', 'log10'):
        with np.errstate(divide='raise', invalid='raise'):
            result = (np.arccos if name == 'acos' else np.log10)(_numeric(args[0]))
        return result
    if name == 'exportgraphics':
        return _export_graphics(*args)
    raise ValueError('Unsupported portable reproduction operation: ' + name)
)PENTA_REPRO_PY"
