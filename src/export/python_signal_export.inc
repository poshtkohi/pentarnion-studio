R"PENTA_SIGNAL_PY(
# Matched, sequential signal and statistics operations using NumPy only.
def _p_signal_array(value):
    data = np.asarray(value)
    if data.ndim > 2 or not data.size or data.size > 1000000 or data.dtype.kind not in "biuf":
        raise ValueError("Portable signal analysis requires a finite real array of up to one million entries")
    data = np.asarray(data, dtype=float)
    if not np.all(np.isfinite(data)):
        raise ValueError("Nonfinite signal or observation")
    return np.atleast_2d(data)

def _p_signal_vector(value):
    data = _p_signal_array(value)
    if min(data.shape) != 1:
        raise ValueError("Portable signal analysis requires a vector")
    return data.reshape(-1)

def _p_signal_split(value, require_record=False):
    if isinstance(value, (SimpleNamespace, dict)):
        fields = p_options(value)
        real = _p_signal_array(fields.get("real"))
        imag = _p_signal_array(fields.get("imag"))
        if real.shape != imag.shape:
            raise ValueError("Split-complex real and imaginary shapes must match")
        out = real.astype(complex)
        out.imag = imag
        return out, True
    if require_record:
        raise ValueError("Inverse FFT requires a split-complex record")
    return _p_signal_array(value), False

def _p_signal_finite(data):
    if not np.all(np.isfinite(data)):
        raise ValueError("Portable signal result exceeds the finite range")
    return data

def _p_signal_fft(name, args):
    data, _ = _p_signal_split(args[0], name == "ifft")
    options = p_options(args[1]) if len(args) >= 2 and isinstance(args[1], (SimpleNamespace, dict)) else {}
    p_check_options(options, {"nfft", "axis"})
    if len(args) >= 2 and not isinstance(args[1], (SimpleNamespace, dict)):
        options["nfft"] = args[1]
    if len(args) == 3:
        options["axis"] = args[2]
    if min(data.shape) == 1 and "axis" not in options:
        data = data.reshape(-1, 1)
    axis = p_integer_option(options, "axis", 2 if data.shape[0] == 1 else 1, 1, 2) - 1
    length = p_integer_option(options, "nfft", data.shape[axis], 1, 262144)
    if length > 262144 or length * data.shape[1-axis] > 1000000:
        raise ValueError("FFT output exceeds the portable transform budget")
    transform = np.fft.fft if name == "fft" else np.fft.ifft
    spectrum = _p_signal_finite(transform(data, n=length, axis=axis))
    return SimpleNamespace(real=spectrum.real, imag=spectrum.imag, magnitude=_p_signal_finite(abs(spectrum)),
                           phase=np.angle(spectrum), samples=length,
                           normalization="unscaled_forward" if name=="fft" else "inverse_divided_by_n")

def _p_signal_autocorr(value, options):
    data = _p_signal_vector(value)
    p_check_options(options, {"max_lag", "demean"})
    lag = p_integer_option(options, "max_lag", min(20, data.size-1), 0, data.size-1)
    scale = np.max(abs(data))
    if scale == 0:
        raise ValueError("Autocorrelation requires positive zero-lag energy")
    data = data / scale
    if p_integer_option(options, "demean", 1, 0, 1):
        data = data - np.mean(data)
    energy = data @ data
    if energy <= 0:
        raise ValueError("Autocorrelation requires positive zero-lag energy")
    if (lag+1)*data.size <= 2000000:
        values = np.asarray([data[:data.size-k] @ data[k:] for k in range(lag+1)]) / energy
    else:
        nfft = 1 << (2*data.size-1).bit_length()
        spectrum = np.fft.rfft(data, n=nfft)
        values = np.fft.irfft(abs(spectrum)**2, n=nfft)[:lag+1] / energy
    values[0] = 1.
    return SimpleNamespace(lags=np.arange(lag+1,dtype=float)[:,None], correlation=values[:,None],
                           normalization="biased_zero_lag_energy")

def _p_signal_welch(value, options):
    data, is_complex = _p_signal_split(value)
    if min(data.shape) != 1:
        raise ValueError("Welch power density requires a vector")
    data = data.reshape(-1)
    p_check_options(options, {"fs","segment","overlap","nfft","window","demean","detrend","sides"})
    fs = float(options.get("fs",1))
    if not np.isfinite(fs) or fs <= 0:
        raise ValueError("Sampling frequency must be positive")
    default_segment = 1 << (min(data.size,256).bit_length()-1)
    segment = p_integer_option(options, "segment", default_segment, 2, min(data.size,262144))
    if segment < 2:
        raise ValueError("Welch segment must have at least two observations")
    overlap = p_integer_option(options, "overlap", segment//2, 0, segment-1)
    length = p_integer_option(options, "nfft", segment, segment, 262144)
    sides = options.get("sides", "twosided" if is_complex else "onesided")
    if sides not in ("onesided","twosided") or (sides=="onesided" and is_complex):
        raise ValueError("One-sided Welch power density requires real data")
    if "demean" in options and "detrend" in options:
        raise ValueError("Choose demean or detrend")
    trend = options.get("detrend", "constant" if p_integer_option(options,"demean",1,0,1) else "none")
    if trend not in ("none","constant","linear"):
        raise ValueError("Unsupported Welch detrend")
    window = options.get("window", "hann")
    if isinstance(window,str):
        if window in ("hann","hamming","blackman","rectangular"):
            makers = {"hann":np.hanning,"hamming":np.hamming,"blackman":np.blackman,"rectangular":np.ones}
            if window=="hann" and segment<3:
                raise ValueError("Window requires at least three points")
            window = makers[window](segment)
        else:
            raise ValueError("Unsupported Welch window")
    else:
        window = _p_signal_vector(window)
    if window.size != segment:
        raise ValueError("Custom Welch window length differs from the segment")
    window_scale = np.max(abs(window))
    if not window_scale:
        raise ValueError("Welch window must have nonzero energy")
    window = window / window_scale
    energy = window @ window
    axis = np.arange(segment) - (segment-1)/2
    bins = length//2+1 if sides=="onesided" else length
    frequencies = fs*(np.arange(bins,dtype=float)/length)
    power = np.zeros(bins)
    stride = segment-overlap
    frames = 1+(data.size-segment)//stride
    if frames*length > 4000000:
        raise ValueError("Welch exceeds the portable transform budget")
    amplitude = np.max(abs(data))
    if amplitude:
        for k in range(frames):
            signal = data[k*stride:k*stride+segment] / amplitude
            if trend != "none":
                signal = signal - np.mean(signal)
            if trend == "linear":
                signal = signal - axis*((axis @ signal)/(axis @ axis))
            spectrum = np.fft.fft(signal*window,n=length)
            power += abs(spectrum[:bins])**2 / (energy*frames)
        if sides == "onesided":
            power[1:-1 if length % 2 == 0 else None] *= 2
        amplitude_per_sqrt_hz = amplitude/np.sqrt(fs)
        power = np.where(power == 0., 0., (np.sqrt(power)*amplitude_per_sqrt_hz)**2)
    return SimpleNamespace(frequency=frequencies[:,None],power=_p_signal_finite(power)[:,None],
                           fs=fs,segment=segment,overlap=overlap,nfft=length,
                           normalization="one_sided_power_density" if sides=="onesided" else "two_sided_power_density")

def p_signal(name,*args):
    if name in ("fft","ifft"):
        return _p_signal_fft(name,args)
    if name in ("autocorr","pwelch"):
        options = p_options(args[1]) if len(args)>1 else {}
        return (_p_signal_autocorr if name=="autocorr" else _p_signal_welch)(args[0],options)
    if name in ("variance","stddev","covariance"):
        data = _p_signal_array(args[0]) if name=="covariance" else _p_signal_vector(args[0])[:,None]
        population = p_integer_option({"population":args[1]} if len(args)>1 else {}, "population", 0, 0, 1)
        count = data.shape[0] - (0 if population else 1)
        if count < 1 or data.shape[1]**2 > 1000000:
            raise ValueError("Invalid sample count or covariance result size")
        scales = np.max(abs(data),axis=0)
        normalized = data / np.where(scales==0,1.,scales)
        centered = normalized - np.mean(normalized,axis=0)
        if name=="covariance":
            matrix = centered.T @ centered / count
            return _p_signal_finite(matrix*scales[None,:]*scales[:,None])
        if name=="stddev":
            spread = float(np.linalg.norm(centered[:,0])/np.sqrt(count))*float(scales[0])
            return float(_p_signal_finite(spread))
        return float(_p_signal_finite(((centered[:,0] @ centered[:,0])/count)*scales[0]*scales[0]))
    if name == "quantile":
        sorted_values = np.sort(_p_signal_vector(args[0]))
        p = _p_signal_vector(args[1])
        if np.any((p<0)|(p>1)):
            raise ValueError("Quantile probabilities must lie inside [0, 1]")
        position = (sorted_values.size-1)*p
        lower = position.astype(int)
        weight = position-lower
        result = (1-weight)*sorted_values[lower] + weight*sorted_values[np.minimum(lower+1,sorted_values.size-1)]
        return float(result[0]) if np.ndim(args[1])==0 else result[None,:]
    if name == "histogram":
        data = _p_signal_vector(args[0]); edges = _p_signal_vector(args[1])
        if edges.size<2 or np.any(edges[1:]<=edges[:-1]):
            raise ValueError("Histogram edges must be strictly increasing")
        counts, _ = np.histogram(data,edges)
        included = int(counts.sum())
        density = counts/included/np.diff(edges) if included else np.zeros(counts.size)
        centers = edges[:-1]/2+edges[1:]/2
        return SimpleNamespace(counts=counts.astype(float)[:,None],edges=edges[:,None],
                               centers=centers[:,None],density=_p_signal_finite(density)[:,None],
                               included=included,excluded=data.size-included)
    raise ValueError("No portable signal target adapter for "+name)
)PENTA_SIGNAL_PY"
