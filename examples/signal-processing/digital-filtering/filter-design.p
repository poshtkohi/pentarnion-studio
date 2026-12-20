% A windowed FIR design has a real numerator and a denominator of one.
record low=fir1(32,8,options(fs=100,type="low",window="hamming"));
record R=freqz(low.b,low.a,[0,8,40],options(fs=100));
assert(abs(R.magnitude(1)-1)<1e-10);
assert(R.magnitude(3)<0.02);
matrix h=impz(low.b,low.a,33);
assert(norm(h-low.b')<1e-10);

% Design IIR frequency-selective responses with explicit sample-rate units.
record band=butter(3,[10,25],options(fs=100,type="bandpass"));
record B=freqz(band.b,band.a,[0,15,50],options(fs=100));
assert(B.magnitude(1)<1e-8);
assert(B.magnitude(2)>0.9);
assert(B.magnitude(3)<1e-8);
record c1=cheby1(4,1,12,options(fs=100,type="low"));
record C1=freqz(c1.b,c1.a,[0,40],options(fs=100));
assert(C1.magnitude(1)>0.8 && C1.magnitude(2)<0.02);
record c2=cheby2(4,40,20,options(fs=100,type="low"));
record C2=freqz(c2.b,c2.a,[0,40],options(fs=100));
assert(abs(C2.magnitude(1)-1)<1e-9 && C2.magnitude(2)<0.02);
record elliptic=ellip(4,1,40,12,options(fs=100,type="low"));
record E=freqz(elliptic.b,elliptic.a,[0,40],options(fs=100));
assert(E.magnitude(1)>0.8 && E.magnitude(2)<0.02);
record notch=iirnotch(25,10,options(fs=100));
record N=freqz(notch.b,notch.a,[10,25],options(fs=100));
assert(N.magnitude(1)>0.9 && N.magnitude(2)<1e-9);
record peak=iirpeak(25,10,options(fs=100));
record K=freqz(peak.b,peak.a,[0,25],options(fs=100));
assert(K.magnitude(1)<1e-9 && abs(K.magnitude(2)-1)<1e-9);
display("FIR stop-band gain",R.magnitude(3),"Band-pass gain",B.magnitude(2));
