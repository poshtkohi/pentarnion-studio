R"PENTA_M(
function out=penta_core(operation,varargin)
% Checked value classes, rooted files, and the data-only PentarnionValue envelope.
persistent root
out=[];
switch operation
case 'root'
    root=fileparts(varargin{1});
case 'make_error'
    code=varargin{1};message=varargin{2};
    if isempty(code)||any(code==0)||any(message==0)||any(strcmp(code,{'R1005','R1006','R1009','R1010','R1999','R2703','R2740'}))
        error('A script error needs nonempty code and NUL-free text. Control codes are reserved.');
    end
    out=struct('code',code,'message',message);
case 'error_field'
    out=varargin{1}.(varargin{2});
case 'throw_error'
    exception=MException('PentaExport:ScriptError','%s',jsonencode(varargin{1}));
    throw(exception);
case 'caught_error'
    exception=varargin{1};
    if ~strcmp(exception.identifier,'PentaExport:ScriptError')
        rethrow(exception);
    end
    out=jsondecode(exception.message);

case 'make_object'
    out=penta_core_make_object(varargin{:});
case 'get_field'
    original=varargin{1};
    out=original.values{penta_core_property(original,varargin{2})};
case 'set_field'
    out=varargin{1};
    out.values{penta_core_property(out,varargin{2})}=varargin{3};
case 'dispatch'
    identities=varargin{1};functions=varargin{2};parameters=varargin{3};
    found=find(strcmp(identities,parameters{1}.identity),1);
    if isempty(found),error('Receiver has no checked implementation');end
    out=functions{found}(parameters{:});
case 'sequence'
    capacity=16384;
    if numel(varargin)==3,capacity=varargin{3};end
    if ~isscalar(capacity)||capacity~=fix(capacity)||capacity<1||capacity>16384
        error('List capacity must be in 1..16384');
    end
    out=struct('kind','list','sample',varargin{2},'capacity',capacity,'values',{{}});
case 'seq_push'
    out=varargin{1};
    if numel(out.values)>=out.capacity,error('Portable typed list capacity exceeded');end
    out.values{end+1}=varargin{2};
case 'seq_get'
    seq=varargin{1};index=varargin{2};
    if index<1||index>numel(seq.values),error('Portable typed list index out of bounds');end
    out=seq.values{index};
case 'seq_size'
    out=numel(varargin{1}.values);
case 'fs.project_root'
    out=root;
case {'fs.path','path.text'}
    out=varargin{1};
case 'path.join'
    joined=java.io.File(varargin{1}).toPath();
    for n=2:numel(varargin)
        joined=joined.resolve(java.io.File(varargin{n}).toPath());
    end
    out=char(joined.toString());
case 'path.parent'
    out=fileparts(varargin{1});
case {'path.name','path.stem','path.extension'}
    [~,stem,ext]=fileparts(varargin{1});
    switch operation
        case 'path.name',out=[stem,ext];
        case 'path.stem',out=stem;
        case 'path.extension',out=ext;
    end
case {'fs.exists','fs.is_file','fs.is_directory'}
    path=penta_core_path(root,varargin{1});
    switch operation
        case 'fs.exists',out=isfile(path)||isfolder(path);
        case 'fs.is_file',out=isfile(path);
        case 'fs.is_directory',out=isfolder(path);
    end
case 'fs.create_directory'
    path=penta_core_path(root,varargin{1});
    parents=penta_core_preference(varargin,2,true);
    if ~parents&&~isfolder(fileparts(path)),error('Create the parent directory first');end
    [ok,message]=mkdir(path);
    if ~ok,error('%s',message);end
    out=0;
case 'fs.read_text'
    out=penta_core_utf8_decode(penta_core_read(root,varargin{1}));
case 'fs.write_text'
    penta_core_write(root,varargin{1},unicode2native(varargin{2},'UTF-8'),penta_core_preference(varargin,3,false));
    out=0;
case 'serialize.save_json'
    text=penta_core_to_json(varargin{2});
    penta_core_write(root,varargin{1},unicode2native(text,'UTF-8'),penta_core_preference(varargin,3,false));
    out=0;
case 'serialize.load_json'
    text=penta_core_utf8_decode(penta_core_read(root,varargin{1}));
    out=penta_core_from_json(text,varargin{2});
case 'serialize.save_binary'
    penta_core_write(root,varargin{1},penta_core_to_binary(varargin{2}),penta_core_preference(varargin,3,false));
    out=0;
case 'serialize.load_binary'
    out=penta_core_from_binary(penta_core_read(root,varargin{1}),varargin{2});
case 'serialize.to_json'
    out=penta_core_to_json(varargin{1});
case 'serialize.from_json'
    out=penta_core_from_json(varargin{:});
case 'text.concat'
    out=[varargin{:}];
case 'text.from_codepoint'
    cp=varargin{1};
    if cp<0||cp>hex2dec('10ffff')||(cp>=hex2dec('d800')&&cp<=hex2dec('dfff'))
        error('Invalid Unicode scalar');
    end
    if cp<=65535,out=char(cp);else
        cp=cp-65536;
        out=char([55296+floor(cp/1024),56320+mod(cp,1024)]);
    end
case 'text.format_real'
    out=penta_core_format_real(varargin{:});
case 'text.format_integer'
    number=varargin{1};base=10;
    if numel(varargin)==2,base=varargin{2};end
    if base<2||base>36,error('Integer base must be in 2..36');end
    out=lower(dec2base(abs(number),base));
    if number<0,out=['-',out];end
otherwise
    error('Unknown portable project operation: %s',operation);
end
end

function value=penta_core_preference(args,index,default)
value=default;
if numel(args)>=index,value=args{index};end
if ~isscalar(value)||~ismember(value,[0 1]),error('Use a boolean or 0/1');end
value=logical(value);
end

function resolved=penta_core_path(root,input)
if isempty(root),error('Missing portable project root');end
rootFile=java.io.File(root);
rootPath=rootFile.getCanonicalFile().toPath();
inputFile=java.io.File(input);
if ~inputFile.isAbsolute(),inputFile=java.io.File(root,input);end
inputPath=inputFile.getCanonicalFile().toPath();
if ~inputPath.startsWith(rootPath)
    error('Portable data paths must stay inside their export bundle');
end
resolved=char(inputPath.toString());
end

function text=penta_core_utf8_decode(bytes)
text=native2unicode(bytes,'UTF-8');
if ~isequal(bytes,unicode2native(text,'UTF-8')),error('Portable file contents must be valid UTF-8');end
end

function data=penta_core_read(root,input)
path=penta_core_path(root,input);
[fid,message]=fopen(path,'rb');
if fid<0,error('%s',message);end
cleanup=onCleanup(@()fclose(fid)); %#ok<NASGU>
data=fread(fid,8*1024*1024+1,'*uint8').';
if numel(data)>8*1024*1024,error('Portable data file exceeds 8 MiB');end
end

function penta_core_delete_temporary(path)
if isfile(path), delete(path); end
end

function penta_core_write(root,input,data,overwrite)
path=penta_core_path(root,input);
if numel(data)>8*1024*1024,error('Portable data file exceeds 8 MiB');end
folder=fileparts(path);
if ~isfolder(folder),error('Create the output directory before writing');end
temporary=tempname(folder);
cleanup=onCleanup(@()penta_core_delete_temporary(temporary)); %#ok<NASGU>
[fid,message]=fopen(temporary,'wb');
if fid<0,error('%s',message);end
try
    count=fwrite(fid,data,'uint8');
catch problem
    fclose(fid);
    rethrow(problem);
end
closed=fclose(fid);
if count~=numel(data)||closed~=0,error('Unable to write complete checkpoint');end
if overwrite
    [ok,message]=movefile(temporary,path,'f');
    if ~ok,error('%s',message);end
else
    from=java.io.File(temporary).toPath();
    to=java.io.File(path).toPath();
    javaMethod('move','java.nio.file.Files',from,to,javaArray('java.nio.file.CopyOption',0));
end
end

function index=penta_core_property(value,name)
if ~isstruct(value)||~isfield(value,'penta_object'),error('Expected a checked object');end
index=find(strcmp(value.names,name),1);
if isempty(index),error('Unknown checked object field');end
end

function out=penta_core_make_object(name,identity,base,names,types,values)
if ~isempty(base)
    names=[base.names,names];
    types=[base.types,types];
    values=[base.values,values];
end
out=struct('penta_object',name,'identity',identity,'names',{names},'types',{types},'values',{values});
end

function out=penta_core_encode(value,kind,depth)
if depth>32,error('Checkpoint nesting exceeds 32');end
if isstruct(value)&&isfield(value,'penta_object')
    fields=struct;
    for n=1:length(value.names)
        name=value.names{n};
        if ~isvarname(name),error('Checkpoint property name cannot be represented by MATLAB');end
        fields.(name)=penta_core_encode(value.values{n},value.types{n},depth+1);
    end
    out=struct('type','object','class',value.penta_object,'identity',value.identity,'value',fields);
elseif strcmp(kind,'real')&&isnumeric(value)&&isscalar(value)&&isreal(value)&&isfinite(value)
    out=struct('type','real','value',double(value));
elseif strcmp(kind,'boolean')&&isscalar(value)&&ismember(value,[0 1])
    out=struct('type','boolean','value',logical(value));
elseif strcmp(kind,'string')&&ischar(value)
    out=struct('type','string','value',value);
else
    error('Portable class checkpoints support finite real, boolean, string and object fields');
end
end

function out=penta_core_decode(data,prototype,kind,depth)
if depth>32||~isstruct(data)||~isscalar(data),error('Invalid portable checkpoint field');end
if isstruct(prototype)&&isfield(prototype,'penta_object')
    if ~isequal(sort(fieldnames(data)),{'class';'identity';'type';'value'})||~strcmp(data.type,'object')...
        ||~strcmp(data.class,prototype.penta_object)||~strcmp(data.identity,prototype.identity)...
        ||~isstruct(data.value)||~isscalar(data.value)||~isequal(sort(fieldnames(data.value)),sort(prototype.names(:)))
        error('Saved class identity or fields differ from the checked prototype');
    end
    out=prototype;
    for n=1:numel(prototype.names)
        out.values{n}=penta_core_decode(data.value.(prototype.names{n}),prototype.values{n},prototype.types{n},depth+1);
    end
else
    if ~isequal(sort(fieldnames(data)),{'type';'value'})||~strcmp(data.type,kind)
        error('Saved field type differs from the checked prototype');
    end
    value=data.value;
    if ~(strcmp(kind,'real')&&isnumeric(value)&&isscalar(value)&&isreal(value)&&isfinite(value))...
            && ~(strcmp(kind,'boolean')&&islogical(value)&&isscalar(value))...
            && ~(strcmp(kind,'string')&&ischar(value))
        error('Invalid typed checkpoint scalar');
    end
    out=value;
end
end

function out=penta_core_to_json(value)
out=jsonencode(struct('format','PentarnionValue','version',1,'payload',penta_core_encode(value,'record',0)));
end

function out=penta_core_from_json(text,prototype)
if numel(unicode2native(text,'UTF-8'))>8*1024*1024,error('JSON checkpoint exceeds 8 MiB');end
data=jsondecode(text);
if ~isstruct(data)||~isscalar(data)||~isequal(sort(fieldnames(data)),{'format';'payload';'version'})...
        ||~strcmp(data.format,'PentarnionValue')||~isnumeric(data.version)||~isequal(data.version,1)
    error('Invalid PentarnionValue JSON envelope');
end
out=penta_core_decode(data.payload,prototype,'record',0);
end

function out=penta_core_uint_encode(n,width,bigEndian)
out=zeros(1,width,'uint8');
n=uint64(n);
for i=1:width
    offset=i;
    if bigEndian,offset=width+1-i;end
    out(offset)=uint8(bitand(n,255));
    n=bitshift(n,-8);
end
end

function n=penta_core_uint_decode(bytes,bigEndian)
if ~bigEndian,bytes=fliplr(bytes);end
n=uint64(0);
for byte=bytes
    n=bitor(bitshift(n,8),uint64(byte));
end
end

function out=penta_core_cbor_header(major,n)
if n<24,out=uint8(major*32+n);
elseif n<=255,out=[uint8(major*32+24),uint8(n)];
elseif n<=65535,out=[uint8(major*32+25),penta_core_uint_encode(n,2,true)];
else,out=[uint8(major*32+26),penta_core_uint_encode(n,4,true)];end
end

function out=penta_core_cbor_write(value)
if islogical(value)
    out=uint8(244+value);
elseif isnumeric(value)
    out=[uint8(251),penta_core_uint_encode(typecast(double(value),'uint64'),8,true)];
elseif ischar(value)
    bytes=unicode2native(value,'UTF-8');
    out=[penta_core_cbor_header(3,numel(bytes)),bytes];
elseif isstruct(value)
    names=sort(fieldnames(value));
    out=penta_core_cbor_header(5,numel(names));
    for n=1:numel(names)
        key=names{n};
        out=[out,penta_core_cbor_write(key),penta_core_cbor_write(value.(key))]; %#ok<AGROW>
    end
else
    error('Unsupported portable CBOR value');
end
end

function out=penta_core_cbor_read(payload)
position=1;
nodes=0;
out=item(0);
if position~=numel(payload)+1,error('Trailing bytes in CBOR checkpoint');end
    function data=take(count)
        if count>numel(payload)+1-position,error('Truncated CBOR checkpoint');end
        offsets=position:(position+count-1);
        data=payload(offsets);
        position=position+count;
    end
    function value=item(depth)
        nodes=nodes+1;
        if depth>68||nodes>100000,error('CBOR checkpoint budget exceeded');end
        initial=double(take(1));
        major=floor(initial/32);
        info=mod(initial,32);
        if major==7
            switch info
                case {20,21},value=logical(info==21);
                case 25
                    bits=uint16(penta_core_uint_decode(take(2),true));
                    exponent=double(bitand(bitshift(bits,-10),31));
                    fraction=double(bitand(bits,1023));
                    sign=1-2*double(bitget(bits,16));
                    if exponent==0,value=sign*pow2(fraction/1024,-14);
                    elseif exponent==31,value=NaN;
                    else,value=sign*pow2(1+fraction/1024,exponent-15);end
                case 26,value=double(typecast(uint32(penta_core_uint_decode(take(4),true)),'single'));
                case 27,value=typecast(penta_core_uint_decode(take(8),true),'double');
                otherwise,error('Unsupported portable CBOR scalar');
            end
            return;
        end
        if info>=28,error('Unsupported portable CBOR length');end
        size=info;
        if info>=24,size=double(penta_core_uint_decode(take(2^(info-24)),true));end
        switch major
            case 0,value=size;
            case 1,value=-size-1;
            case 3,value=penta_core_utf8_decode(take(size));
            case 5
                if size>100000,error('CBOR map is too large');end
                value=struct;
                for j=1:size
                    key=item(depth+1);
                    if ~ischar(key)||~isvarname(key)||isfield(value,key),error('Invalid or duplicate CBOR map key');end
                    value.(key)=item(depth+1);
                end
            otherwise,error('Unsupported portable CBOR value');
        end
    end
end

function checksum=penta_core_crc(payload)
crc=java.util.zip.CRC32();
crc.update(typecast(uint8(payload),'int8'));
checksum=uint64(crc.getValue());
end

function binary=penta_core_to_binary(value)
payload=penta_core_cbor_write(penta_core_encode(value,'record',0));
binary=[uint8('PENTAVAL'),uint8([1,0,0,0]),penta_core_uint_encode(numel(payload),8,false),...
    penta_core_uint_encode(penta_core_crc(payload),4,false),payload];
end

function out=penta_core_from_binary(binary,prototype)
if numel(binary)<24||~isequal(binary(1:8),uint8('PENTAVAL'))||~isequal(binary(9:12),uint8([1,0,0,0]))
    error('Invalid PentarnionValue binary envelope');
end
payload=binary(25:end);
if penta_core_uint_decode(binary(13:20),false)~=numel(payload)...
        ||penta_core_uint_decode(binary(21:24),false)~=penta_core_crc(payload)
    error('Invalid PentarnionValue binary length or checksum');
end
out=penta_core_decode(penta_core_cbor_read(payload),prototype,'record',0);
end

function out=penta_core_format_real(value,style,precision)
if ~isfinite(value)||precision<0||precision>1000||precision~=fix(precision)
    error('Portable real formatting needs a finite real and explicit precision 0..1000');
end
switch style
    case 'general',letter='g';
    case 'fixed',letter='f';
    case 'scientific',letter='e';
    otherwise,error('Unsupported portable real formatting style');
end
out=sprintf(['%.*',letter],precision,value);
end
)PENTA_M"

