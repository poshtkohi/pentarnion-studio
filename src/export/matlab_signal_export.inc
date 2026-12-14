R"PENTA_SIGNAL_M(
function out=penta_signal(name,varargin)
% Sequential adapters with Studio-compatible signal scaling and result layouts.
switch name
case {'fft','ifft'}
    out=penta_signal_fft(name,varargin{:});
case 'autocorr'
    options=struct;
    if numel(varargin)>1,options=varargin{2};end
    out=penta_signal_autocorr(varargin{1},options);
case 'pwelch'
    options=struct;
    if numel(varargin)>1,options=varargin{2};end
    out=penta_signal_welch(varargin{1},options);
case {'variance','stddev','covariance'}
    if strcmp(name,'covariance')
        data=penta_signal_array(varargin{1});
    else
        data=penta_signal_vector(varargin{1});
    end
    population=0;
    if numel(varargin)>1,population=penta_signal_integer(varargin{2},0,1);end
    count=size(data,1)-double(population==0);
    if count<1||size(data,2)^2>1000000,error('Invalid sample count or covariance result size');end
    scales=max(abs(data),[],1);
    divisors=scales;divisors(divisors==0)=1;
    centered=data./divisors;
    centered=centered-mean(centered,1);
    if strcmp(name,'covariance')
        out=penta_signal_finite((centered.'*centered/count).*scales.*scales.');
    else
        if strcmp(name,'stddev')
            out=penta_signal_finite((norm(centered)/sqrt(count))*scales);
        else
            out=penta_signal_finite((centered.'*centered/count)*scales*scales);
        end
    end
case 'quantile'
    samples=sort(penta_signal_vector(varargin{1}));
    probability=penta_signal_vector(varargin{2});
    if any(probability<0|probability>1),error('Quantile probabilities must lie inside [0, 1]');end
    position=(numel(samples)-1)*probability;
    lower=floor(position);
    weight=position-lower;
    out=((1-weight).*samples(lower+1)+weight.*samples(min(lower+2,numel(samples)))).';
case 'histogram'
    data=penta_signal_vector(varargin{1});edges=penta_signal_vector(varargin{2});
    if numel(edges)<2||any(edges(2:end)<=edges(1:end-1)),error('Histogram edges must be strictly increasing');end
    counts=histcounts(data,edges).';
    included=sum(counts);
    density=zeros(size(counts));
    if included,density=counts/included./diff(edges);end
    out=struct('counts',counts,'edges',edges,'centers',edges(1:end-1)/2+edges(2:end)/2,...
        'density',penta_signal_finite(density),'included',included,'excluded',numel(data)-included);
otherwise
    error('No portable signal target adapter for %s',name);
end
end

function data=penta_signal_array(value)
if ~(isnumeric(value)||islogical(value))||~ismatrix(value)||~isreal(value)||...
        isempty(value)||numel(value)>1000000||any(~isfinite(value(:)))
    error('Portable signal analysis requires a finite real array of up to one million entries');
end
data=double(value);
end

function data=penta_signal_vector(value)
data=penta_signal_array(value);
if ~isvector(data),error('Portable signal analysis requires a vector');end
data=data(:);
end

function [data,isComplex]=penta_signal_split(value,requireRecord)
isComplex=isstruct(value);
if isComplex
    if ~isfield(value,'real')||~isfield(value,'imag'),error('Expected a split-complex record');end
    realPart=penta_signal_array(value.real);
    imagPart=penta_signal_array(value.imag);
    if ~isequal(size(realPart),size(imagPart)),error('Split-complex real and imaginary shapes must match');end
    data=complex(realPart,imagPart);
elseif requireRecord
    error('Inverse FFT requires a split-complex record');
else
    data=penta_signal_array(value);
end
end

function value=penta_signal_finite(value)
if any(~isfinite(value(:))),error('Portable signal result exceeds the finite range');end
end

function n=penta_signal_integer(n,lower,upper)
if ~isnumeric(n)||~isscalar(n)||~isreal(n)||~isfinite(n)||n~=fix(n)||n<lower||n>upper
    error('Signal integer option lies outside its portable range');
end
end

function out=penta_signal_fft(name,value,varargin)
[data,~]=penta_signal_split(value,strcmp(name,'ifft'));
options=struct;
if ~isempty(varargin)
    if isstruct(varargin{1})
        options=varargin{1};
    else
        options.nfft=varargin{1};
    end
end
checkoptions(options,{'nfft','axis'});
if numel(varargin)==2,options.axis=varargin{2};end
if isvector(data)&&~isfield(options,'axis'),data=data(:);end
axis=penta_signal_integer(opt(options,'axis',1+double(size(data,1)==1)),1,2);
lengthValue=penta_signal_integer(opt(options,'nfft',size(data,axis)),1,262144);
if lengthValue*size(data,3-axis)>1000000,error('FFT output exceeds the portable transform budget');end
if strcmp(name,'fft')
    spectrum=fft(data,lengthValue,axis);normalization='unscaled_forward';
else
    spectrum=ifft(data,lengthValue,axis);normalization='inverse_divided_by_n';
end
spectrum=penta_signal_finite(spectrum);
out=struct('real',real(spectrum),'imag',imag(spectrum),'magnitude',penta_signal_finite(abs(spectrum)),...
    'phase',angle(spectrum),'samples',lengthValue,'normalization',normalization);
end

function out=penta_signal_autocorr(value,options)
data=penta_signal_vector(value);
checkoptions(options,{'max_lag','demean'});
lag=penta_signal_integer(opt(options,'max_lag',min(20,numel(data)-1)),0,numel(data)-1);
scale=max(abs(data));
if ~scale,error('Autocorrelation requires positive zero-lag energy');end
data=data/scale;
if penta_signal_integer(opt(options,'demean',1),0,1),data=data-mean(data);end
energy=data.'*data;
if energy<=0,error('Autocorrelation requires positive zero-lag energy');end
if (lag+1)*numel(data)<=2000000
    values=zeros(lag+1,1);
    for k=0:lag,values(k+1)=(data(1:end-k).'*data(1+k:end))/energy;end
else
    nfft=2^nextpow2(2*numel(data)-1);
    spectrum=fft(data,nfft);
    allLags=real(ifft(abs(spectrum).^2));
    values=allLags(1:lag+1)/energy;
end
values(1)=1;
out=struct('lags',(0:lag).','correlation',values,'normalization','biased_zero_lag_energy');
end

function out=penta_signal_welch(value,options)
[data,isComplex]=penta_signal_split(value,false);
if ~isvector(data),error('Welch power density requires a vector');end
data=data(:);
checkoptions(options,{'fs','segment','overlap','nfft','window','demean','detrend','sides'});
fs=opt(options,'fs',1);
if ~isnumeric(fs)||~isscalar(fs)||~isreal(fs)||~isfinite(fs)||fs<=0,error('Sampling frequency must be positive');end
defaultSegment=2^floor(log2(min(numel(data),256)));
segment=penta_signal_integer(opt(options,'segment',defaultSegment),2,min(numel(data),262144));
overlap=penta_signal_integer(opt(options,'overlap',floor(segment/2)),0,segment-1);
lengthValue=penta_signal_integer(opt(options,'nfft',segment),segment,262144);
if isComplex,sides=opt(options,'sides','twosided');else,sides=opt(options,'sides','onesided');end
if ~any(strcmp(sides,{'onesided','twosided'}))||(strcmp(sides,'onesided')&&isComplex)
    error('One-sided Welch power density requires real data');
end
if isfield(options,'demean')&&isfield(options,'detrend'),error('Choose demean or detrend');end
trend=opt(options,'detrend','constant');
if isfield(options,'demean')&&~penta_signal_integer(options.demean,0,1),trend='none';end
if ~any(strcmp(trend,{'none','constant','linear'})),error('Unsupported Welch detrend');end
window=opt(options,'window','hann');
if ischar(window)
    phase=2*pi*(0:segment-1).'/(segment-1);
    switch window
    case 'hann'
        if segment<3,error('Window requires at least three points');end
        window=.5-.5*cos(phase);
    case 'hamming'
        window=.54-.46*cos(phase);
    case 'blackman'
        window=.42-.5*cos(phase)+.08*cos(2*phase);
    case 'rectangular'
        window=ones(segment,1);
    otherwise
        error('Unsupported Welch window');
    end
else
    window=penta_signal_vector(window);
end
if numel(window)~=segment,error('Custom Welch window length differs from the segment');end
windowScale=max(abs(window));
if ~windowScale,error('Welch window must have nonzero energy');end
window=window/windowScale;
energy=window.'*window;
axis=(0:segment-1).'-(segment-1)/2;
bins=lengthValue;
if strcmp(sides,'onesided'),bins=floor(lengthValue/2)+1;end
stride=segment-overlap;frames=1+floor((numel(data)-segment)/stride);
if frames*lengthValue>4000000,error('Welch exceeds the portable transform budget');end
power=zeros(bins,1);amplitude=max(abs(data));
if amplitude
    for frame=0:frames-1
        signal=data(frame*stride+(1:segment))/amplitude;
        if ~strcmp(trend,'none'),signal=signal-mean(signal);end
        if strcmp(trend,'linear'),signal=signal-axis*((axis.'*signal)/(axis.'*axis));end
        spectrum=fft(signal.*window,lengthValue);
        power=power+abs(spectrum(1:bins)).^2/(energy*frames);
    end
    if strcmp(sides,'onesided')
        interior=2:(bins-double(mod(lengthValue,2)==0));
        power(interior)=2*power(interior);
    end
    nonzero=power>0;
    power(nonzero)=(sqrt(power(nonzero))*(amplitude/sqrt(fs))).^2;
end
if strcmp(sides,'onesided'),normalization='one_sided_power_density';else,normalization='two_sided_power_density';end
out=struct('frequency',fs*((0:bins-1).'/lengthValue),'power',penta_signal_finite(power),...
    'fs',fs,'segment',segment,'overlap',overlap,'nfft',lengthValue,'normalization',normalization);
end
)PENTA_SIGNAL_M"
