R"PENTA_PY(
def _portable_plot_options(settings, supported, operation):
    fields = vars(settings) if settings is not None else {}
    unexpected = fields.keys() - set(supported)
    if unexpected:
        raise ValueError(f'{operation} does not support options {sorted(unexpected)}')
    return fields

def _portable_plot_text(text):
    import re
    # Keep the contents of Studio's hexadecimal colour markup in target math text.
    text = re.sub(r'\\textcolor\{#[0-9a-fA-F]{6}\}', '', text)
    array = re.fullmatch(r'\$\\begin\{array\}\{[lcr]+\}(.*)\\end\{array\}\$', text, flags=re.DOTALL)
    if array is None:
        return text
    # MathText does not implement the LaTeX array environment.
    plain = re.sub(r'\\text(?:bf|rm)?\{([^{}]*)\}', r'\1', array.group(1))
    plain = re.sub(r'_([0-9])', lambda match:chr(0x2080+int(match.group(1))), plain)
    plain = re.sub(r'\\(?:qquad|quad|;|,)', ' ', plain)
    plain = re.sub(r'\\(sin|cos|exp|log)\s*', r'\1 ', plain)
    plain = re.sub(r'[{}]', '', plain)
    return '\n'.join('     '.join(' '.join(cell.split()) for cell in row.split('&'))
                     for row in plain.split(r'\\'))

def _portable_bundle_file(name):
    from pathlib import Path, PurePosixPath
    name = name.replace('\\', '/')
    parts = name.split('/')
    if any(part in ('', '.', '..') or ':' in part for part in parts):
        raise ValueError('Use a relative path inside the export bundle')
    root = getattr(p_plot_csv, 'root', Path(__file__).resolve().parent)
    result = (root / PurePosixPath(name)).resolve()
    if not result.is_relative_to(root):
        raise ValueError('File path escapes the export bundle')
    return result

def _portable_read_csv(name):
    import csv
    import re
    path = _portable_bundle_file(name)
    if path.suffix.lower() != '.csv':
        raise ValueError('Portable readmatrix requires a numeric CSV file')
    rows = []
    with path.open(encoding='utf-8-sig', newline='') as stream:
        for row in csv.reader(stream, strict=True):
            if not row or (rows and len(row) != len(rows[0])):
                raise ValueError('CSV rows must have a consistent, nonempty shape')
            if any(re.fullmatch(r'[+-]?(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?', cell.strip()) is None for cell in row):
                raise ValueError('Portable CSV files must contain finite real values without a header')
            rows.append([float(cell) for cell in row])
    values = np.asarray(rows, dtype=float) if rows else np.empty((0, 0))
    if not np.isfinite(values).all():
        raise ValueError('Portable CSV files must contain finite real values')
    return values

def _portable_xlabel(ax):
    title = getattr(ax, '_penta_xlabel', '')
    caption = getattr(ax, '_penta_caption', '')
    ax.set_xlabel(title)
    previous = getattr(ax, '_penta_caption_artist', None)
    if previous is not None:
        previous.remove()
    ax._penta_caption_artist = None
    if caption:
        # Anchor to the rendered label (or ticks) so the caption moves with it
        # when tight_layout changes the panel bounds and tick spacing.
        def caption_anchor(renderer):
            if hasattr(ax, 'zaxis'):
                from matplotlib.transforms import Bbox
                # A perspective x label moves sideways with the camera.
                # Position the caption below the whole panel in screen space.
                bounds = ax.get_tightbbox(renderer, bbox_extra_artists=[])
                return Bbox.from_extents(ax.bbox.x0, bounds.y0, ax.bbox.x1, bounds.y1)
            if title:
                return ax.xaxis.label.get_window_extent(renderer)
            return ax.xaxis.get_tightbbox(renderer)
        ax._penta_caption_artist = ax.annotate(
            caption, xy=(0.5, 0), xycoords=caption_anchor, xytext=(0, -3),
            textcoords='offset points', ha='center', va='top', annotation_clip=False)

def _portable_position_footer_legend(ax):
    legend = ax.get_legend()
    if legend is None or not getattr(legend, '_penta_footer', False) or not legend.get_visible():
        return
    get_renderer = getattr(ax.figure.canvas, 'get_renderer', None)
    if get_renderer is None:
        return
    renderer = get_renderer()
    caption = getattr(ax, '_penta_caption_artist', None)
    label_bounds = ax.xaxis.get_tightbbox(renderer)
    bounds = caption.get_window_extent(renderer) if caption is not None else label_bounds
    bottom = min(ax.bbox.y0, bounds.y0) if bounds is not None else ax.bbox.y0
    centre = (ax.bbox.x0 + ax.bbox.x1) / 2
    anchor = ax.transAxes.inverted().transform((centre, bottom - renderer.points_to_pixels(3)))
    legend.set_bbox_to_anchor(anchor, transform=ax.transAxes)

def _portable_plot_style(ax, updates):
    style = getattr(ax, '_penta_plot_style', {})
    ax._penta_plot_style = style
    style.update(updates)
    colors = style.get('colors')
    if colors is not None:
        colors = np.asarray(colors, dtype=float).reshape(-1, 3)
        if len(colors) == 0 or not np.all(np.isfinite(colors) & (colors >= 0) & (colors <= 1)):
            raise ValueError('Plot palette requires RGB rows with entries from 0 to 1')
    if 'line_width' in style or 'line_style' in style or colors is not None:
        styles = {'solid':'-', 'dash':'--', 'dot':':', 'dashdot':'-.'}
        for index, line in enumerate(_portable_plot_artists(ax)):
            if colors is not None:
                line.set_color(colors[index % len(colors)])
            if not getattr(line, '_penta_mesh_marker', False):
                if 'line_width' in style:
                    line.set_linewidth(style['line_width'])
                if 'line_style' in style:
                    line.set_linestyle(styles[style['line_style']])
    if 'equal' in style:
        if hasattr(ax, 'zaxis'):
            ax.set_aspect('equal' if style['equal'] else 'auto')
        else:
            ax.set_aspect('equal' if style['equal'] else 'auto', adjustable='box')
    if style.get('grid_visible', True):
        ax.grid(True, color='#d4dbe1', linewidth=.65)
    else:
        ax.grid(False)
    if 'title_near_axes' in style:
        # A later title assignment uses this same pad.
        ax.set_title(ax.get_title(), pad=3 if style['title_near_axes'] else 6)
    family = {'serif':'serif','sans':'sans-serif','mono':'monospace'}
    labels = [ax.title, ax.xaxis.label, ax.yaxis.label] + ax.get_xticklabels() + ax.get_yticklabels()
    if hasattr(ax, 'zaxis'):
        labels.extend([ax.zaxis.label] + ax.get_zticklabels())
    for label in labels:
        if 'font_family' in style:
            label.set_fontfamily(family[style['font_family']])
        if 'font_size' in style:
            label.set_fontsize(style['font_size'])
    caption = getattr(ax, '_penta_caption_artist', None)
    if caption is not None:
        caption.set_fontsize(.78 * style.get('font_size', ax.xaxis.label.get_fontsize()))
        if 'font_family' in style:
            caption.set_fontfamily(family[style['font_family']])
    _portable_apply_field_style(ax, style)
    legend = ax.get_legend()
    if legend is not None and 'legend_visible' in style:
        legend.set_visible(bool(style['legend_visible']))
    _portable_position_footer_legend(ax)

def _portable_plot_lines(plt, dimensions, coordinates):
    ax = _portable_geometry_axes(plt, dimensions)
    style = getattr(ax, '_penta_plot_style', {})
    if not style.get('hold', False):
        _portable_remove_colorbar(ax)
        _portable_clear_plot_artists(ax)
    vectors = [np.asarray(value).ravel(order='F') for value in coordinates]
    if len(vectors) != dimensions or len({len(vector) for vector in vectors}) != 1:
        raise ValueError('Plot coordinates must have matching lengths')
    ax.plot(*vectors)
    _portable_plot_style(ax, style)

def _portable_plot_legend(ax, args):
    labels = list(args)
    settings = labels.pop() if labels and not isinstance(labels[-1], str) else None
    options = _portable_plot_options(settings, ('location','position','columns','font_size','box'), 'legend')
    style = getattr(ax, '_penta_plot_style', {})
    if len(labels) == 1 and labels[0] in ('on', 'off'):
        _portable_plot_style(ax, {'legend_visible': labels[0] == 'on'})
        return
    locations = {'auto':'best','northeast':'upper right','northwest':'upper left',
                 'southeast':'lower right','southwest':'lower left','outside':'upper center',
                 'eastoutside':'center left'}
    location = options.get('location', style.get('legend_location', 'auto'))
    placement = {'loc': locations[location]}
    position = np.asarray(options.get('position', [])).ravel(order='F')
    if position.size:
        if position.size != 2 or not np.all(np.isfinite(position) & (position >= 0) & (position <= 1)):
            raise ValueError('Legend position requires an [x, y] pair in normalized axes coordinates')
        placement = {'loc':'center', 'bbox_to_anchor': tuple(position)}
    elif location == 'eastoutside':
        placement['bbox_to_anchor'] = (1.02, 0.5)
    elif location == 'outside':
        placement['bbox_to_anchor'] = (0.5, -0.13)
    from matplotlib.lines import Line2D
    handles = [Line2D([], [], linestyle='', marker='D', markersize=5,
                      markerfacecolor=artist.get_facecolor()[0], markeredgewidth=0)
               if getattr(artist, '_penta_mesh_marker', False) else artist
               for artist in _portable_plot_artists(ax)[:len(labels)]]
    legend = ax.legend(handles, [_portable_plot_text(label) for label in labels],
              ncol=max(1, int(options.get('columns', 1))),
              frameon=bool(options.get('box', style.get('legend_box', True))),
              fontsize=options.get('font_size', style.get('font_size')), **placement)
    legend._penta_footer = location == 'outside' and not position.size
    _portable_plot_style(ax, {'legend_visible': True})

def _portable_export_graphics(figure, name, settings):
    import os
    import tempfile
    path = _portable_bundle_file(name)
    extension = path.suffix.lower()
    if extension not in ('.png', '.svg', '.pdf'):
        raise ValueError('Portable exportgraphics requires a PNG, SVG or PDF destination')
    options = _portable_plot_options(settings, ('width_cm','height_cm','dpi','layout','overwrite','create_directory'), 'exportgraphics')
    if options.get('create_directory', False):
        path.parent.mkdir(parents=True, exist_ok=True)
    overwrite = bool(options.get('overwrite', False))
    if path.exists() and not overwrite:
        raise FileExistsError('Figure destination exists; set overwrite=1 explicitly')
    dpi = int(options.get('dpi', 150))
    width, height = [options.get(key, 0) for key in ('width_cm', 'height_cm')]
    if bool(width) != bool(height) or not (0 <= width <= 100 and 0 <= height <= 100):
        raise ValueError('Set both positive figure dimensions, or omit both')
    if not 36 <= dpi <= 1200 or max(width, height) * dpi / 2.54 > 16000:
        raise ValueError('Figure resolution exceeds the supported range')
    layout = options.get('layout', 'default')
    if layout not in ('default','compact'):
        raise ValueError('Portable figure layout must be default or compact')
    if width:
        figure.set_size_inches(width / 2.54, height / 2.54)
    for ax in figure.axes:
        _portable_position_footer_legend(ax)
    if layout == 'compact':
        figure.tight_layout(pad=.55, w_pad=.7, h_pad=.7)
        for ax in figure.axes:
            _portable_position_footer_legend(ax)
    with tempfile.NamedTemporaryFile(dir=path.parent, suffix=extension, delete=False) as handle:
        temporary = handle.name
    try:
        figure.savefig(temporary, format=extension[1:], dpi=dpi, facecolor='white')
        if overwrite:
            os.replace(temporary, path)
        else:
            # Link only once the figure is complete and never replace an existing file.
            os.link(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)

def p_plot_csv(name, *args):
    if name == 'root':
        from pathlib import Path
        p_plot_csv.root = Path(args[0]).resolve().parent
        p_plot_csv.style_assets = {}
        return
    if name == 'readmatrix':
        return _portable_read_csv(*args)
    if name == 'writematrix':
        return _portable_write_numeric_csv(*args)
    if name == 'style_assets':
        p_plot_csv.style_assets = dict(zip(*args, strict=True))
        return
    if name == 'uicapabilities':
        return _portable_movie_capabilities()
    if name == 'moviecreate':
        return _PortableMovie(args[0], args[1] if len(args) > 1 else None)
    if name == 'moviecapture':
        return args[0].capture()
    if name == 'movieinfo':
        return args[0].info()
    if name == 'movieclose':
        return args[0].close()
    if name == 'movieexport':
        return args[0].export(args[1], args[2] if len(args) > 2 else None)
    import matplotlib.pyplot as plt
    if name == 'meshplot':
        return _portable_marker_mesh(plt, *args)
    if name == 'loadplottemplate':
        return _portable_load_template(plt.gca(), *args)
    if name == 'figure':
        number, title = args[:2]
        figure = p_figure(number, title)
        if len(args) > 2 and args[2] is True and title:
            figure.canvas.manager.set_window_title(f'Figure {figure.number}: {title}')
        return
    if name == 'subplot':
        key = tuple(int(arg) for arg in args)
        figure = plt.gcf()
        ax = next((item for item in figure.axes if getattr(item, '_penta_subplot_key', None) == key), None)
        if ax is None:
            ax = figure.add_subplot(*key)
            ax._penta_subplot_key = key
            ax._penta_subplot_number = key[2]
        plt.sca(ax)
        return
    if name == 'plot':
        dimensions, axes, coordinates = args
        if axes[0] < 0:
            _portable_plot_lines(plt, dimensions, coordinates)
        else:
            p_plot(dimensions, axes, coordinates)
        return
    if name == 'figcamera':
        number, panel, settings = args
        options = _portable_plot_options(settings, ('azimuth','elevation'), 'figcamera')
        if not plt.fignum_exists(number):
            raise ValueError('figcamera requires an existing figure')
        active = plt.gcf().number
        figure = plt.figure(number)
        plt.figure(active)
        ax = next((item for item in figure.axes if hasattr(item, 'zaxis')
                   and getattr(item, '_penta_subplot_number', 1) == panel), None)
        if ax is None or not hasattr(ax, 'zaxis'):
            raise ValueError('figcamera requires an existing three-dimensional subplot')
        ax.view_init(elev=options.get('elevation', ax.elev), azim=options.get('azimuth', ax.azim - 90) + 90)
        return
    if name == 'exportgraphics':
        _portable_export_graphics(plt.gcf(), args[0], args[1] if len(args) == 2 else None)
        return

    ax = plt.gca()
    if name in ('title','xlabel','ylabel','zlabel','caption'):
        value = _portable_plot_label(args[0], args[1:])
        if name in ('xlabel','caption'):
            setattr(ax, '_penta_' + name, value)
            _portable_xlabel(ax)
        else:
            getattr(ax, 'set_' + name)(value)
        _portable_plot_style(ax, {})
    elif name in ('hold','grid'):
        if args[0] not in ('on','off'):
            raise ValueError(f'{name} requires on or off')
        _portable_plot_style(ax, {'hold' if name == 'hold' else 'grid_visible': args[0] == 'on'})
    elif name == 'plotstyle':
        _portable_plot_style(ax, _portable_plot_options(args[0], ('font_family','font_size','line_width',
            'line_style','colors','legend_visible','context_visible','title_near_axes','equal','hold','grid_visible',
            'legend_location','legend_box','color_limits','color_map'), name))
    elif name == 'legend':
        _portable_plot_legend(ax, args)
    elif name in ('axis','xlim','ylim','zlim'):
        request = args[0]
        if isinstance(request, str):
            if request == 'auto':
                if name == 'axis':
                    _portable_plot_style(ax, {'equal': False})
                    ax.autoscale(enable=True)
                else:
                    ax.autoscale(enable=True, axis=name[0])
            elif name == 'axis' and request == 'equal':
                _portable_plot_style(ax, {'equal': True})
            else:
                raise ValueError('Axis mode must be auto or equal')
        else:
            bounds = np.asarray(request, dtype=float).ravel(order='F')
            if bounds.size not in ((4, 6) if name == 'axis' else (2,)) or not np.all(np.isfinite(bounds)) or np.any(bounds[::2] >= bounds[1::2]):
                raise ValueError('Axis bounds require two finite increasing values per axis')
            if name == 'axis':
                for key, start in zip(('xlim','ylim','zlim'), range(0, bounds.size, 2)):
                    getattr(ax, 'set_' + key)(bounds[start:start + 2])
            else:
                getattr(ax, 'set_' + name)(bounds)
    else:
        raise ValueError('Unsupported portable plotting command ' + name)
)PENTA_PY"
