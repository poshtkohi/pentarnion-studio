# Signal Processing

This guide describes the checked native commands in the Signal Processing toolbox. See the [runnable example collection](../examples/signal-processing/).

## Fourier and Spectral Analysis

### Discrete Fourier transforms

| Command | Input and result |
| --- | --- |
| fft, ifft | One axis, optional length or options and axis |
| fft2, ifft2 | Both axes of a matrix, optional row and column counts |
| fftn, ifftn | Every axis of a matrix or typed tensor, optional requested shape |

FFT supports arbitrary checked transform lengths up to 262,144 per axis, including primes. The multidimensional path supports up to eight axes, one million spatial samples and bounded split coordinate storage. Axes are positive one-based indices. Resizing an axis truncates or pads it with zero. The forward transform is unscaled; the inverse has one factor 1/N for each transformed axis. Ordinary real and complex Fourier records contain real, imag, magnitude and phase (radians). Frequencies are in unshifted order; the first bin is DC. Real vector fft/ifft results retain the established column-vector convention unless an explicit matrix axis applies.

```p
matrix A=[1,2;3,4];
record F=fft2(A);
assert(abs(F.real(1,1)-10)<1e-12);
record recovered=ifft2(F);
assert(norm(recovered.real-A,"fro")<1e-12);
```

The first 2D Fourier bin is the sum of all matrix entries. For a general N-dimensional typed tensor the coordinate sample order has the first axis fastest. The real and imaginary parts have corresponding dimensions.

### Spectral analysis

| Command | Interpretation |
| --- | --- |
| pwelch | Welch averaged power spectral density |
| spectrogram | Short-time Fourier transform and power, with reconstructible metadata |
| istft | Weighted overlap-add reconstruction of a real signal |
| cpsd | Cross power spectral density with conjugate(X)*Y convention |
| mscohere | Magnitude-squared coherence |
| autocorr | Finite-sample autocorrelation |
| findpeaks, peakprops | Location, prominence, width and refined peak properties |

Specify fs for the sampling rate, segment for the window length, overlap as the count of shared samples and nfft for the Fourier length. Welch uses complete segments, with Hann window, constant detrending and half-segment overlap as defaults. Named windows include Hann, Hamming, Blackman and rectangular; Welch and STFT also accept explicit window values. For real input one-sided PSD has the DC and Nyquist correction; ordinary split-complex spectra use two-sided density. The magnitude-squared normalization for a Welch window w is |X|²/(fs sum(w²)), averaged over segments, with one-sided doubling of eligible bins.

```p
matrix t=(0:99)/100;
matrix signal=sin(2*acos(-1)*10*t);
record P=pwelch(signal,options(fs=100,segment=100,nfft=100,window="rectangular",detrend="none"));
assert(abs(P.frequency(11)-10)<1e-12);
assert(abs(P.power(11)-0.5)<1e-10);
record S=spectrogram(signal,options(fs=100,segment=21,overlap=10,nfft=23));
matrix x=istft(S);
assert(norm(x-signal')<1e-10);
```

STFT defaults to no detrending, which permits reconstruction. Preserve its window and shape metadata. The inverse cannot recover a removed trend or repair uncovered samples. Spectral estimators and peak properties require explicit real or supported ordinary-complex observations; for algebra-valued signal Fourier transforms see Algebra-Valued Signal Processing.

## Digital Filtering

### Design a filter

| Command | Method |
| --- | --- |
| fir1 | Windowed-sinc finite impulse response (FIR) |
| butter | Butterworth IIR |
| cheby1 | Chebyshev I IIR with passband ripple in dB |
| cheby2 | Chebyshev II IIR with stopband attenuation in dB |
| ellip | Elliptic IIR with passband ripple and stopband attenuation |
| iirnotch | Narrow band rejection at a centre frequency and quality factor |
| iirpeak | Narrow band-pass at a centre frequency and quality factor |

A design returns a record with b (numerator) and a (denominator) coefficient vectors. Use fs for the sample rate; the default fs=2 makes the Nyquist frequency one. Select type="low", "high", "bandpass" or "bandstop" with one cutoff or an increasing pair in (0,fs/2). FIR order 1–1024 gives order+1 taps, high-pass and band-stop need an even order. FIR windows include Hamming, Hann, Blackman, Bartlett and rectangular. IIR designs support prototype orders 1–12; the band transformations produce double the order. Chebyshev I ripple must be positive, at most 60 dB; Chebyshev II attenuation must be positive, at most 200 dB. Elliptic filters use both specifications with attenuation greater than ripple. Numerical checks can reject unstable or poorly resolved rounded direct-form coefficients.

### Inspect the frequency and impulse responses

```p
record low=fir1(32,8,options(fs=100,type="low",window="hamming"));
record R=freqz(low.b,low.a,[0,8,40],options(fs=100));
assert(abs(R.magnitude(1)-1)<1e-10);
assert(R.magnitude(3)<0.02);
matrix h=impz(low.b,low.a,33);
assert(norm(h-low.b')<1e-10);
```

freqz takes an optional count (default 512 equally spaced points on 0,fs/2)) or a specified frequency vector. It returns frequency, real, imag, magnitude and phase in radians. Plot magnitude against frequency, or convert nonzero magnitude to 20 log10(magnitude) for dB. [impz returns a column of samples of the causal impulse response.

### Apply a filter and carry block state

```p
matrix b=[0.5,0.5];
matrix a=[1,-0.2];
record first=filterstate(b,a,[1,2,3]);
record second=filterstate(b,a,[4,5,6],options(initial_state=first.final_state));
matrix all_samples=filter(b,a,[1,2,3,4,5,6]);
assert(norm(second.values-all_samples(4:6))<1e-12);
```

filter uses zero initial state by default. The transposed direct-form II recurrence normalizes a(1) and has max(length(a),length(b))-1 state entries. filterstate returns the final state for continuing on another block.

filtfilt applies a filter forwards and backwards, using odd reflection and finite steady initial conditions at the ends. This produces zero phase, with squared magnitude gain. Default padding is three times the filter order and the signal must be longer than its padding. A finite computed response alone does not certify an arbitrary supplied IIR denominator.

## Sample-Rate Conversion

Convert uniformly sampled signals between rates using a band-limited fractional interpolant.

- [resample(x,p,q[,options(...)])](penta-help://topic/PENTA-command-resample) changes the sample rate by the rational factor p/q.
- [decimate(x,q[,options(...)])](penta-help://topic/PENTA-command-decimate) is the integer-reduction case p=1.

The integer rate factors range from 1 to 4096 and options(half_width=12) controls the windowed-sinc support measured in lower-Nyquist sinc lobes (range 2–64). The anti-alias filter and fractional interpolation act together; symmetric reflected endpoints without repeating the endpoint define the finite observation boundary. DC normalization preserves constant signals. The result begins at the same time origin and has ceil(N*p/q) samples; it retains the signal's orientation and algebra type. For timestamps at the new sampling rate, use the interval q/(p*fs) where fs is the original rate.

```p
matrix t=(0:399)/100;
matrix x=sin(2*acos(-1)*3*t);
matrix y=resample(x,3,2,options(half_width=24));
assert(numel(y)==600);
matrix reference=sin(2*acos(-1)*3*(0:599)/150);
real interior_error=norm(y(100:500)-reference(100:500))/sqrt(401);
assert(interior_error<0.01);
```

At 150 Hz the reconstructed 3 Hz tone follows the new time axis. Filter quality depends on window support and the original frequency content. Endpoint behaviour follows the stated extension; assess interpolation accuracy away from endpoints or choose a physically appropriate observation window.

## Discrete Wavelets

Wavelet analysis separates a sampled signal into low-frequency approximation coefficients and high-frequency detail coefficients.

| Command | Purpose |
| --- | --- |
| dwt | One analysis level |
| idwt | Reconstruct a one-level record |
| wavedec | Explicit number of analysis levels |
| waverec | Reconstruct from the multilevel record |

Specify a wavelet name ("haar" or "db1", "db2", "db4"). The second argument of wavedec is the positive level count (bounded by 32 and the usable sample lengths). Use options(boundary="periodic") (the default) or options(boundary="zero"). Periodic extension wraps to the start; at odd lengths the first sample extends the last pair. Zero extension accounts for filter support with zeros outside the observation. Reconstructed signals are trimmed to the recorded original count.

The wavelet record includes coefficients, lengths, wavelet, boundary, levels, original_count and row_vector. Packed coefficients are [A_L,D_L,...,D1]; lengths contains these band sizes followed by the original count. Keep the complete record for inverse reconstruction and retain the order and shapes of coefficients if modifying bands.

```p
matrix x=[1,2,3,4,5,6,7,8];
record W=wavedec(x,2,"db2",options(boundary="periodic"));
matrix restored=waverec(W);
assert(norm(restored-x,"fro")<1e-10);
```

```p
matrix x=sin((0:63)/10);
record D=wavedec(x,2,"db4",options(boundary="zero"));
matrix restored=waverec(D);
assert(norm(restored-x,"fro")<1e-10);
```

Wavelet filters use real coefficients, so the same transform and inverse can be applied to every coordinate of a finite-dimensional algebra. Boundary choices affect the coefficient lengths and endpoint interpretation.

## Algebra-Valued Signal Processing

Signal samples can be elements of an algebra. A real linear filter applies the same real coefficients to each ordered real basis value. The arithmetic needs the underlying real vector space, so nonassociative and nonunital algebras can be processed.

### Filter and transform a Pentarnion-valued signal

```p
use_algebra("A_gamma",gamma=1);
pentarnionmatrix p=[i,j,ell,1];
pentarnionmatrix filtered=filter([0.5,0.5],[1],p);
assert(norm2(filtered(3)-(0.5*j+0.5*ell))<1e-24);
record F=fft(p);
record recovered=ifft(F);
assert(norm2(recovered.real(2)-j)<1e-24);
```

The split Fourier real and imaginary arrays both have the original algebra type. The external Fourier imaginary unit is separate from any imaginary basis element of the input algebra. Thus an algebra-valued transform does not imply a canonical algebra spectrum magnitude or phase; these fields are available for ordinary real/complex Fourier results.

Filtering, sample-rate conversion and discrete wavelets retain the sample's algebra definition and basis order. Transforming a matrix or tensor across axes retains corresponding dimensions and type.

```p
algebra L=builtin_algebra("lie_so3");
record F=fft([L.x,L.y]);
assert(algebra_norm(F.real(1)-(L.x+L.y))<1e-12);
```

The nonunital Lie algebra demonstrates that a multiplicative identity is unnecessary. An algebra's multiplication law is neither used as the Fourier imaginary unit nor changed by a real sample filter.

See Digital Filtering, Sample-Rate Conversion, and Discrete Wavelets for the corresponding numerical contracts.

The expanded signal kernels use the shared numerical work limits and the
ordinary workspace's array limits, including the per-dimension matrix limit.
The `threads` option continues to be an upper bound; the new scalar-coordinate
kernels may execute serially. For `freqz`, an integer third argument is a
sample count. Use a vector such as `[0]` to evaluate only at DC.
