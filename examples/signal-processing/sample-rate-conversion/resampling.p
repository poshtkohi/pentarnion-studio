% The ratio 3/2 changes an input sample rate of 100 Hz to 150 Hz.
% The first output uses the input time origin.
matrix t=(0:399)/100;
matrix x=sin(2*acos(-1)*3*t);
matrix y=resample(x,3,2,options(half_width=24));
assert(numel(y)==600);
matrix reference=sin(2*acos(-1)*3*(0:599)/150);
real interior_error=norm(y(100:500)-reference(100:500))/sqrt(401);
assert(interior_error<0.01);

% A 40 Hz sine cannot be represented after dividing the sample rate by four.
% Anti-alias filtering attenuates it before the rate is changed.
matrix high=sin(2*acos(-1)*40*t);
matrix down=decimate(high,4,options(half_width=24));
assert(numel(down)==100);
real aliased_amplitude=norm(down(20:80))/sqrt(61);
assert(aliased_amplitude<0.05);
display("Rational resampling RMS error",interior_error,"Suppressed stop-band RMS",aliased_amplitude);
