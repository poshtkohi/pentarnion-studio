R"WAVE_PY(

def _portable_plot_label(text, values):
    for value in values:
        number = np.asarray(value)
        if number.ndim or not np.isrealobj(number) or not np.isfinite(number):
            raise ValueError('Portable formatted labels require finite real scalar values')
        if '{}' not in text:
            raise ValueError('Missing {} placeholder for a portable label value')
        text = text.replace('{}', format(float(number), '.15g'), 1)
    return _portable_plot_text(text)


def _portable_plot_artists(ax):
    from matplotlib.lines import Line2D
    return [artist for artist in ax.get_children()
            if isinstance(artist, Line2D) or getattr(artist, '_penta_mesh_marker', False)]


def _portable_geometry_axes(plt, dimensions):
    ax = plt.gca()
    style = getattr(ax, '_penta_plot_style', {})
    want_3d = dimensions == 3
    if hasattr(ax, 'zaxis') != want_3d:
        if style.get('hold', False) and ax.has_data():
            raise ValueError('Held plots must have the same dimensions')
        spec = ax.get_subplotspec()
        panel = getattr(ax, '_penta_subplot_number', None)
        key = getattr(ax, '_penta_subplot_key', None)
        _portable_remove_colorbar(ax)
        ax.remove()
        ax = plt.gcf().add_subplot(spec or 111, projection='3d' if want_3d else None)
        if panel is not None:
            ax._penta_subplot_number = panel
        if key is not None:
            ax._penta_subplot_key = key
        plt.sca(ax)
    return ax


def _portable_remove_colorbar(ax):
    bar = getattr(ax, '_penta_colorbar', None)
    if bar is not None:
        bar.remove()
        ax._penta_colorbar = None


def _portable_clear_plot_artists(ax):
    for artist in (*ax.lines, *ax.collections, *ax.images):
        artist.remove()
    ax._penta_field_artist = None
    ax.relim()
    if hasattr(ax, 'zaxis'):
        from matplotlib.transforms import Bbox
        ax.xy_dataLim = Bbox.null()
        ax.zz_dataLim = Bbox.null()


def _portable_color_map(value):
    colors = np.asarray(value, dtype=float)
    if (colors.ndim != 2 or colors.shape[1] != 3 or not 2 <= len(colors) <= 8192 or
            not np.all(np.isfinite(colors) & (colors >= 0) & (colors <= 1))):
        raise ValueError('Color map requires 2..8192 RGB rows in [0, 1]')
    # Piecewise linear interpolation produces a visible gradient between stops.
    from matplotlib.colors import LinearSegmentedColormap
    return LinearSegmentedColormap.from_list('Studio palette', colors)


def _portable_apply_field_style(ax, style):
    artist = getattr(ax, '_penta_field_artist', None)
    colors = style.get('color_map')
    palette = _portable_color_map(colors) if colors is not None else None
    bounds = style.get('color_limits')
    if bounds is not None:
        bounds = np.asarray(bounds, dtype=float).ravel(order='F')
        if bounds.size != 2 or not np.isfinite(bounds).all() or bounds[0] >= bounds[1]:
            raise ValueError('Color limits require two finite increasing values')
    if artist is not None:
        if palette is not None:
            artist.set_cmap(palette)
        if bounds is not None:
            artist.set_clim(*bounds)
        bar = getattr(ax, '_penta_colorbar', None)
        if bar is not None:
            bar.update_normal(artist)


def _portable_field_plot(plt, name, x, y, values):
    ax = _portable_geometry_axes(plt, 3 if name == 'surf' else 2)
    style = getattr(ax, '_penta_plot_style', {})
    fixed = [ax.get_xlim() if not ax.get_autoscalex_on() and ax.has_data() else None,
             ax.get_ylim() if not ax.get_autoscaley_on() and ax.has_data() else None]
    if name == 'surf':
        fixed.append(ax.get_zlim() if not ax.get_autoscalez_on() and ax.has_data() else None)
    held = bool(style.get('hold', False))
    colorbar = getattr(ax, '_penta_colorbar', None)
    if not held:
        _portable_clear_plot_artists(ax)
    if name == 'surf':
        X, Y = np.meshgrid(x, y)
        field = ax.plot_surface(X, Y, values, cmap='viridis', linewidth=0, antialiased=True)
    else:
        field = ax.pcolormesh(x, y, values, shading='nearest', cmap='viridis')
    ax._penta_field_artist = field
    for a, bounds in zip('xyz', fixed):
        if bounds is not None:
            getattr(ax, f'set_{a}lim')(bounds)
    # Give each panel an independent scale, including after movie updates.
    if colorbar is None:
        ax._penta_colorbar = ax.figure.colorbar(field, ax=ax, fraction=.050, pad=.035)
    _portable_plot_style(ax, {})


def _portable_marker_mesh(plt, mesh):
    from matplotlib.collections import PolyCollection
    if getattr(mesh, 'format', '') != 'PentarnionSurfaceMesh-v1' or getattr(mesh, 'coordinate_kind', '') != 'real' or mesh.embedding_dimension != 2:
        raise ValueError('Portable meshplot currently expects a two-dimensional real surface mesh')
    vertices = np.asarray(mesh.vertices, dtype=float)
    triangles = np.asarray(mesh.triangles, dtype=float)
    if (vertices.ndim != 2 or vertices.shape[1] != 2 or triangles.ndim != 2 or triangles.shape[1] != 3
            or len(vertices) > 1000000 or len(triangles) > 1000000 or not np.isfinite(vertices).all()
            or not np.isfinite(triangles).all() or (triangles != np.floor(triangles)).any()
            or (triangles < 1).any() or (triangles > len(vertices)).any()):
        raise ValueError('Invalid portable triangle mesh')
    ax = _portable_geometry_axes(plt, 2)
    style = getattr(ax, '_penta_plot_style', {})
    if not style.get('hold', False):
        _portable_remove_colorbar(ax)
        _portable_clear_plot_artists(ax)
    mesh_artist = PolyCollection(vertices[triangles.astype(np.intp)-1], edgecolors='none')
    mesh_artist._penta_mesh_marker = True
    ax.add_collection(mesh_artist)
    ax.autoscale_view()
    _portable_plot_style(ax, {})


def _portable_load_template(ax, name):
    import json
    by_name = getattr(p_plot_csv, 'style_assets', {})
    if name not in by_name:
        raise ValueError('Plot template is not in the checked export bundle')
    source = _portable_bundle_file(by_name[name])
    if source.stat().st_size > 1024 * 1024:
        raise ValueError('Plot template exceeds the size limit')
    with source.open(encoding='utf-8-sig') as handle:
        metadata = json.load(handle)
    if metadata.get('format') != 'PentarnionPlotTemplate' or metadata.get('version') != 1:
        raise ValueError('Unsupported plot template format')
    labels = metadata.get('labels', [])
    style = metadata.get('style', {}).copy()
    bounds = style.pop('limits', [None] * 3)
    legend_labels = style.pop('legend_labels', [])
    _portable_plot_style(ax, _portable_plot_options(SimpleNamespace(**style), (
        'font_family','font_size','line_width','line_style','colors','legend_visible',
        'context_visible','title_near_axes','equal','hold','grid_visible','legend_location',
        'legend_box','color_limits','color_map'), 'loadplottemplate'))
    if len(labels) == 5:
        ax.set_title(_portable_plot_text(labels[0]))
        ax._penta_xlabel = _portable_plot_text(labels[1])
        ax.set_ylabel(_portable_plot_text(labels[2]))
        if hasattr(ax, 'zaxis'):
            ax.set_zlabel(_portable_plot_text(labels[3]))
        ax._penta_caption = _portable_plot_text(labels[4])
        _portable_xlabel(ax)
    for axis, limits in zip('xyz', bounds):
        if limits is not None:
            getattr(ax, f'set_{axis}lim')(limits)
    if legend_labels:
        _portable_plot_legend(ax, legend_labels)
    _portable_plot_style(ax, {})


def _portable_write_numeric_csv(matrix, name, settings=None):
    import csv
    import os
    import tempfile
    path = _portable_bundle_file(name)
    if path.suffix.lower() != '.csv':
        raise ValueError('Portable writematrix requires a CSV destination')
    options = _portable_plot_options(settings, ('header',), 'writematrix')
    header = options.get('header', '')
    values = np.asarray(matrix)
    if (values.ndim != 2 or values.size > 10000000 or not np.isrealobj(values) or
            not np.isfinite(values).all()):
        raise ValueError('Portable CSV output requires a finite real matrix')
    if (header and (len(header.split(',')) != values.shape[1] or '"' in header or
                    any(c in header for c in '\r\n\x00'))):
        raise ValueError('CSV header must contain one unquoted name per column')
    temporary = None
    try:
        with tempfile.NamedTemporaryFile(dir=path.parent, suffix='.csv', encoding='utf-8',
                newline='', mode='w', delete=False) as stream:
            temporary = stream.name
            rows = csv.writer(stream, lineterminator='\n')
            if header:
                rows.writerow(header.split(','))
            rows.writerows([format(float(value), '.17g') for value in row] for row in values)
        os.replace(temporary, path)
    finally:
        if temporary is not None and os.path.exists(temporary):
            os.unlink(temporary)


def _portable_movie_encoder():
    import shutil
    import os
    candidate = os.environ.get('IMAGEIO_FFMPEG_EXE') or shutil.which('ffmpeg')
    if candidate:
        return candidate
    try:
        import imageio_ffmpeg
        return imageio_ffmpeg.get_ffmpeg_exe()
    except (ImportError, RuntimeError):
        return None


def _portable_movie_capabilities():
    import subprocess
    encoder = _portable_movie_encoder()
    if encoder is None:
        return SimpleNamespace(mp4=False, avi=False)
    try:
        result = subprocess.run((encoder, '-hide_banner', '-encoders'), capture_output=True,
                                check=True, timeout=8, text=True)
        return SimpleNamespace(mp4='libx264 ' in result.stdout, avi='mjpeg ' in result.stdout)
    except (OSError, subprocess.SubprocessError):
        return SimpleNamespace(mp4=False, avi=False)


def _portable_movie_count(value, label, minimum, maximum):
    if not np.isscalar(value) or not np.isfinite(value) or int(value) != value or not minimum <= value <= maximum:
        raise ValueError(f'{label} must be an integer between {minimum} and {maximum}')
    return int(value)


def _portable_movie_fps(value):
    if not np.isscalar(value) or not np.isfinite(value) or not 0 < value <= 120:
        raise ValueError('Movie fps must be positive and at most 120')
    return float(value)


class _PortableMovie:
    def __init__(self, number, settings):
        import tempfile
        import matplotlib.pyplot as plt
        from pathlib import Path
        options = _portable_plot_options(settings, ('fps','max_frames','max_bytes'), 'moviecreate')
        if not plt.fignum_exists(number):
            raise ValueError('moviecreate requires an existing figure')
        original = plt.gcf().number
        self.figure = plt.figure(number)
        plt.figure(original)
        self.fps = _portable_movie_fps(options.get('fps', 10))
        self.limit = _portable_movie_count(options.get('max_frames', 240), 'max_frames', 1, 240)
        self.byte_limit = _portable_movie_count(options.get('max_bytes', 256*1024*1024),
                                               'max_bytes', 1024, 1024**3-1)
        self.temporary = tempfile.TemporaryDirectory(prefix='penta-frames-')
        self.directory = Path(self.temporary.name)
        self.count = 0
        self.retained = 0
        self.closed = False

    def capture(self):
        if self.closed or self.count >= self.limit:
            raise ValueError('Movie is closed or exceeds max_frames')
        if self.count == 0:
            plot_axes = [ax for ax in self.figure.axes if ax.get_label() != '<colorbar>']
            if len(plot_axes) > 1:
                self.figure.set_size_inches(12, 5.6)
                self.figure.subplots_adjust(left=.08, right=.98, bottom=.22, top=.91, wspace=.23)
            elif len(plot_axes) == 1 and hasattr(plot_axes[0], 'zaxis'):
                self.figure.set_size_inches(9.6, 8)
                self.figure.subplots_adjust(left=.03, right=.92, bottom=.11, top=.91)
        for ax in self.figure.axes:
            _portable_position_footer_legend(ax)
        target = self.directory / f'frame-{self.count + 1:05}.png'
        self.figure.savefig(target, dpi=100, format='png', facecolor='white')
        size = target.stat().st_size
        if self.retained + size > self.byte_limit:
            target.unlink()
            raise ValueError('Movie captures exceed max_bytes')
        self.count += 1
        self.retained += size
        return self.count

    def info(self):
        return SimpleNamespace(frames=self.count, position=self.count, retained_bytes=self.retained,
                               fps=self.fps, duration_seconds=self.count/self.fps,
                               display_time=max(0, self.count-1)/self.fps,
                               state='closed' if self.closed else 'paused')

    def close(self):
        if not self.closed:
            self.temporary.cleanup()
            self.closed = True

    def export(self, destination, settings):
        import os
        import subprocess
        import tempfile
        if self.closed or self.count == 0:
            raise ValueError('movieexport requires a captured recording')
        options = _portable_plot_options(settings, ('format','width','height','fps','overwrite',
            'max_bytes','max_seconds','create_directory'), 'movieexport')
        format_name = options.get('format', 'avi')
        if format_name not in ('mp4', 'avi'):
            raise ValueError('Portable movie export supports mp4 and avi')
        width = _portable_movie_count(options.get('width', 640), 'width', 160, 4096)
        height = _portable_movie_count(options.get('height', 360), 'height', 120, 4096)
        if width % 2 or height % 2:
            raise ValueError('Portable movie dimensions must be even')
        fps = _portable_movie_fps(options.get('fps', self.fps))
        timeout = options.get('max_seconds', 60)
        if not np.isfinite(timeout) or not 0 < timeout <= 600:
            raise ValueError('max_seconds must be positive and at most 600')
        maximum = _portable_movie_count(options.get('max_bytes', 256*1024*1024),
                                        'max_bytes', 1024, 1024**3-1)
        target = _portable_bundle_file(destination)
        if target.suffix.lower() != '.' + format_name:
            raise ValueError('Movie destination extension must agree with the selected file format')
        if options.get('create_directory', False):
            target.parent.mkdir(parents=True, exist_ok=True)
        overwrite = bool(options.get('overwrite', False))
        if target.exists() and not overwrite:
            raise FileExistsError('Movie destination exists; set overwrite=1 explicitly')
        encoder = _portable_movie_encoder()
        if encoder is None:
            raise RuntimeError('Install imageio-ffmpeg or provide FFmpeg for movie export')
        codec = 'libx264' if format_name == 'mp4' else 'mjpeg'
        sizing = (f'scale={width}:{height}:force_original_aspect_ratio=decrease,'
                  f'pad={width}:{height}:(ow-iw)/2:(oh-ih)/2:white,setsar=1')
        codec_options = (['-pix_fmt', 'yuv420p', '-movflags', '+faststart']
                         if format_name == 'mp4' else ['-q:v', '3'])
        with tempfile.NamedTemporaryFile(dir=target.parent, suffix='.' + format_name, delete=False) as file:
            temporary = file.name
        try:
            subprocess.run([encoder, '-hide_banner', '-loglevel', 'error', '-nostdin', '-y',
                '-framerate', format(fps,'.15g'), '-start_number', '1',
                '-i', str(self.directory / 'frame-%05d.png'), '-frames:v', str(self.count),
                '-vf', sizing, '-an', '-c:v', codec, *codec_options, temporary],
                capture_output=True, text=True, timeout=float(timeout), check=True)
            size = os.path.getsize(temporary)
            if size <= 0 or size > maximum:
                raise ValueError('Encoded movie exceeds the output size allowance or contains no data')
            if overwrite:
                os.replace(temporary, target)
            else:
                os.link(temporary, target)
        except subprocess.CalledProcessError as exc:
            raise RuntimeError('FFmpeg could not encode the portable movie: ' + exc.stderr.strip()) from exc
        finally:
            if os.path.exists(temporary):
                os.unlink(temporary)
        return SimpleNamespace(frames=self.count, bytes=size, width=width, height=height, fps=fps,
                               duration_seconds=self.count/fps, path=str(target), manifest='',
                               codec='H.264' if format_name == 'mp4' else 'MJPEG',
                               format=format_name, status='exported')
)WAVE_PY"

