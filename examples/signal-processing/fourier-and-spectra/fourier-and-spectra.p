% A prime-length impulse has a flat Fourier spectrum.
record F=fft([1,0,0,0,0],5);
assert(norm(F.real-[1;1;1;1;1])<1e-12);
assert(norm(F.imag)<1e-12);
record back=ifft(F);
assert(norm(back.real-[1;0;0;0;0])<1e-12);

% A unit 10 Hz sine sampled at 100 Hz for one second has variance 1/2.
matrix t=(0:99)/100;
matrix signal=sin(2*acos(-1)*10*t);
record P=pwelch(signal,options(fs=100,segment=100,nfft=100,window="rectangular",detrend="none"));
assert(abs(P.frequency(11)-10)<1e-12);
assert(abs(P.power(11)-0.5)<1e-10);

% Reconstruct the windowed, overlapping short-time transform.
record S=spectrogram(signal,options(fs=100,segment=21,overlap=10,nfft=23));
matrix reconstructed=istft(S);
assert(norm(reconstructed-signal')<1e-10);

% A nonzero spectral component has coherence one with itself.
record C=mscohere(signal,signal,options(fs=100,segment=100,nfft=100,window="rectangular",detrend="none"));
assert(abs(C.coherence(11)-1)<1e-12);
record peaks=findpeaks([0,1,0,2,0],options(min_prominence=0.5));
assert(peaks.count==2);
display("Power at 10 Hz",P.power(11),"STFT reconstruction error",norm(reconstructed-signal'));
