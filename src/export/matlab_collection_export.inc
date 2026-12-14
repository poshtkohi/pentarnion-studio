R"PENTA_M(
function out=penta_collection(name,varargin)
if strcmp(name,'int64_decimal')
    out=penta_col_decimal(varargin{1});
elseif strcmp(name,'sequence')||startsWith(name,{'seq_','bytes_'})
    out=penta_col_sequence_call(name,varargin);
elseif any(strcmp(name,{'keyed','set_combine'}))||startsWith(name,'keyed_')
    out=penta_col_keyed(name,varargin);
elseif startsWith(name,'bitset_')
    out=penta_col_bitset(name,varargin);
elseif startsWith(name,'table_')
    out=penta_col_table_call(name,varargin);
elseif startsWith(name,'tree_')
    out=penta_col_tree_call(name,varargin);
elseif startsWith(name,'trie_')
    out=penta_col_trie(name,varargin);
elseif startsWith(name,{'interval_','spatial_'})
    out=penta_col_spatial(name,varargin);
elseif startsWith(name,'disjoint_')
    out=penta_col_disjoint(name,varargin);
else
    out=penta_col_named(name,varargin);
end
end

function out=penta_col_decimal(text)
% Assemble the signed integer directly from digits to avoid binary64 parsing.
negative=startsWith(text,'-');
if negative,text=text(2:end);end
out=int64(0);
for digit=text
    code=int64(double(digit)-double('0'));
    if code<0||code>9,error('Invalid portable integer literal');end
    if negative,out=out*int64(10)-code;else,out=out*int64(10)+code;end
end
end

function result=penta_col_int(value,lower,upper)
if ~isscalar(value)||~isreal(value)||~(isnumeric(value)||islogical(value))||~isfinite(value)||...
        value~=fix(value)||value<lower||value>upper
    error('Collection integer or index is outside its supported range');
end
result=double(value);
end

function out=penta_col_int64(value)
if isa(value,'int64')&&isscalar(value),out=value;return;end
if ~isscalar(value)||~isnumeric(value)||~isreal(value)||~isfinite(value)||value~=fix(value)||...
    value<-2^63||value>=2^63
    error('A signed 64-bit collection value is required');
end
out=int64(value);
end

function out=penta_col_real(value)
if ~isscalar(value)||~isnumeric(value)||~isreal(value)||~isfinite(value)
    error('A finite real collection value is required');
end
out=double(value);
end

function bytes=penta_col_text(value,maximum)
if ~ischar(value)||(~isempty(value)&&~isrow(value)),error('Expected collection text');end
bytes=unicode2native(value,'UTF-8');
if numel(bytes)>maximum,error('Collection UTF-8 byte limit exceeded');end
end

function obj=penta_col_expect(obj,format)
if ~isstruct(obj)||~isfield(obj,'format')||~strcmp(obj.format,format)
    error(['Expected a checked ',format,' value']);
end
end

function out=penta_col_vector(value)
if (~isvector(value)&&~isempty(value))||~isreal(value)||~(isnumeric(value)||islogical(value))||any(~isfinite(value(:)))
    error('A finite real collection vector is required');
end
out=value(:);
end

function out=penta_col_matrix(value)
if ~ismatrix(value)||~isreal(value)||~isnumeric(value)||any(~isfinite(value(:)))||size(value,1)>16384
    error('Invalid finite collection matrix');
end
out=double(value);
end

function out=penta_col_make_sequence(kind,sample,capacity,entries)
if capacity<1||capacity>16384||numel(entries)>capacity,error('Sequence capacity is outside its supported range');end
out=struct('format','PentaCore/sequence','kind',kind,'sample',sample,'size',numel(entries),...
    'capacity',capacity,'entries',{entries},'rank',zeros(0,2),'serial',0);
end

function out=penta_col_rank_before(rank,a,b)
out=rank(a,1)<rank(b,1)||(rank(a,1)==rank(b,1)&&rank(a,2)<rank(b,2));
end

function out=penta_col_sequence_call(name,a)
limit=16384;
if strcmp(name,'sequence')
    kind=a{1};sample=a{2};entries={};
    if ~any(strcmp(kind,{'array','list','stack','queue','deque','priority_queue','ring','bytes'}))||...
            (any(strcmp(kind,{'array','ring'}))&&numel(a)~=3)
        error('Unknown sequence kind or an explicit capacity is required');
    end
    capacity=limit;
    if numel(a)==3,capacity=penta_col_int(a{3},1,limit);end
    if strcmp(kind,'bytes'),penta_col_int(sample,0,255);end
    if strcmp(kind,'array'),entries=repmat({sample},1,capacity);end
    out=penta_col_make_sequence(kind,sample,capacity,entries);
    return;
end
if strcmp(name,'bytes_from_hex')
    value=a{1};penta_col_text(value,2*limit);
    if mod(numel(value),2)||any(~ismember(value,'0123456789abcdefABCDEF'))
        error('Hex bytes require pairs of hexadecimal digits');
    end
    if isempty(value),entries={};else,entries=num2cell(hex2dec(reshape(value,2,[]).').');end
    out=penta_col_make_sequence('bytes',0,limit,entries);
    return;
end
seq=penta_col_expect(a{1},'PentaCore/sequence');kind=seq.kind;
entries=seq.entries;rank=seq.rank;serial=seq.serial;heap=strcmp(kind,'priority_queue');
if strcmp(name,'seq_size'),out=seq.size;return;end
if strcmp(name,'bytes_hex')
    if ~strcmp(kind,'bytes'),error('Expected a byte buffer');end
    if isempty(entries),out='';else,out=lower(reshape(dec2hex([entries{:}],2).',1,[]));end
    return;
end
if any(strcmp(name,{'seq_get','seq_peek','seq_set'}))
    if isempty(entries),error('The sequence is empty');end
    if strcmp(name,'seq_peek')
        index=1;if strcmp(kind,'stack'),index=seq.size;end
    else
        index=penta_col_int(a{2},1,seq.size);
    end
    if ~strcmp(name,'seq_set'),out=entries{index};return;end
    if heap,error('A priority queue uses priority-based insertion');end
    value=a{3};if strcmp(kind,'bytes'),value=penta_col_int(value,0,255);end
    entries{index}=value;
elseif any(strcmp(name,{'seq_push','seq_push_front'}))
    front=strcmp(name,'seq_push_front');
    if strcmp(kind,'array')||(front&&~any(strcmp(kind,{'list','deque'})))||heap~=(numel(a)==3)
        error('Invalid sequence insertion operation');
    end
    value=a{2};if strcmp(kind,'bytes'),value=penta_col_int(value,0,255);end
    if seq.size==seq.capacity
        if ~strcmp(kind,'ring'),error('The sequence is full');end
        entries(1)=[];
    end
    if front,entries=[{value},entries];else,entries{end+1}=value;end
    if heap
        serial=serial+1;rank(end+1,:)=[penta_col_real(a{3}),serial];child=numel(entries);
        while child>1
            parent=floor(child/2);
            if ~penta_col_rank_before(rank,child,parent),break;end
            rank([child,parent],:)=rank([parent,child],:);
            entries([child,parent])=entries([parent,child]);
            child=parent;
        end
    end
else
    if isempty(entries)||strcmp(kind,'array')||(strcmp(name,'seq_pop_back')&&~any(strcmp(kind,{'list','deque'})))
        error('Invalid sequence removal operation');
    end
    if heap
        entries(1)=entries(end);rank(1,:)=rank(end,:);
        entries(end)=[];rank(end,:)=[];
        parent=1;
        while 2*parent<=numel(entries)
            child=2*parent;
            if child+1<=numel(entries)&&penta_col_rank_before(rank,child+1,child),child=child+1;end
            if ~penta_col_rank_before(rank,child,parent),break;end
            rank([child,parent],:)=rank([parent,child],:);
            entries([child,parent])=entries([parent,child]);
            parent=child;
        end
    else
        index=1;if any(strcmp(kind,{'list','stack','bytes'}))||strcmp(name,'seq_pop_back'),index=numel(entries);end
        entries(index)=[];
    end
end
out=seq;out.entries=entries;out.rank=rank;out.serial=serial;out.size=numel(entries);
end

function out=penta_col_key(value,sample)
if ischar(sample),penta_col_text(value,inf);out=value;else,out=penta_col_int64(value);end
end

function order=penta_col_order(left,right)
if ischar(left)
    x=unicode2native(left,'UTF-8');y=unicode2native(right,'UTF-8');
    count=min(numel(x),numel(y));different=find(x(1:count)~=y(1:count),1);
    if isempty(different),order=sign(numel(x)-numel(y));else,order=sign(double(x(different))-double(y(different)));end
else
    order=double(left>right)-double(left<right);
end
end

function [pos,seen]=penta_col_find(keys,key)
lo=1;hi=numel(keys)+1;
while lo<hi
    mid=floor((lo+hi)/2);
    if penta_col_order(keys{mid},key)<0,lo=mid+1;else,hi=mid;end
end
pos=lo;seen=pos<=numel(keys)&&penta_col_order(keys{pos},key)==0;
end

function out=penta_col_update_key(collection,position,found,key,entry,remove)
if remove
    if found,collection.keys(position)=[];collection.entries(position)=[];end
elseif found
    collection.entries{position}=entry;
else
    collection.keys=[collection.keys(1:position-1),{key},collection.keys(position:end)];
    collection.entries=[collection.entries(1:position-1),{entry},collection.entries(position:end)];
end
collection.size=numel(collection.keys);
if collection.size>16384,error('Keyed collection capacity exceeded');end
out=collection;
end

function out=penta_col_keyed(name,a)
setKinds={'set','sorted_set','multiset'};
if strcmp(name,'keyed')
    kind=a{1};sample=penta_col_key(a{2},a{2});isSet=any(strcmp(kind,setKinds));
    if ~any(strcmp(kind,[setKinds,{'dict','sorted_map','multimap'}]))||isSet~=(numel(a)==2)
        error('Unknown map or set kind or incorrect prototype count');
    end
    prototype=sample;if ~isSet,prototype=a{3};end
    out=struct('format','PentaCore/keyed','kind',kind,'size',0,'key_sample',sample,'sample',prototype,...
               'keys',{{}},'entries',{{}});
    return;
end
collection=penta_col_expect(a{1},'PentaCore/keyed');
isSet=any(strcmp(collection.kind,setKinds));
if strcmp(name,'set_combine')
    other=penta_col_expect(a{2},'PentaCore/keyed');operation=a{3};
    if ~isSet||~any(strcmp(other.kind,setKinds))||strcmp(collection.kind,'multiset')~=strcmp(other.kind,'multiset')||...
            ischar(collection.key_sample)~=ischar(other.key_sample)
        error('Set operations require compatible keys and multiplicities');
    end
    out=collection;
    if strcmp(operation,'union')
        for n=1:other.size
            key=other.keys{n};[pos,found]=penta_col_find(out.keys,key);
            multiplicity=other.entries{n};
            if found,multiplicity=max(multiplicity,out.entries{pos});end
            out=penta_col_update_key(out,pos,found,key,multiplicity,false);
        end
    elseif any(strcmp(operation,{'intersection','difference'}))
        for n=collection.size:-1:1
            key=collection.keys{n};
            [pos,seen]=penta_col_find(other.keys,key);count=0;
            if seen,count=other.entries{pos};end
            current=collection.entries{n};
            if strcmp(operation,'intersection'),remaining=min(count,current);else,remaining=max(0,current-count);end
            out=penta_col_update_key(out,n,true,key,remaining,remaining==0);
        end
    else,error('Unsupported set operation');end
    return;
end
if any(strcmp(name,{'keyed_keys','keyed_range'}))
    keys=collection.keys;
    if strcmp(name,'keyed_range')
        lower=penta_col_key(a{2},collection.key_sample);upper=penta_col_key(a{3},collection.key_sample);
        if penta_col_order(lower,upper)>0,error('Key range endpoints must be ordered');end
        [lo,~]=penta_col_find(keys,lower);[hi,contains]=penta_col_find(keys,upper);
        keys=keys(lo:(hi-1+contains));
    end
    out=penta_col_make_sequence('list',collection.key_sample,16384,keys);
    return;
end
key=penta_col_key(a{2},collection.key_sample);
[pos,present]=penta_col_find(collection.keys,key);count=0;values={};
if present
    entry=collection.entries{pos};
    if isSet,count=entry;values=repmat({key},1,count);else,count=numel(entry);values=entry;end
end
switch name
case 'keyed_count',out=count;
case 'keyed_contains',out=present;
case 'keyed_values',out=penta_col_make_sequence('list',collection.sample,16384,values);
case 'keyed_get'
    if ~present,error('The requested key is absent');end
    out=values{1};
case 'keyed_remove',out=penta_col_update_key(collection,pos,present,key,[],true);
case 'keyed_add'
    if ~isSet,error('keyed_add requires a set');end
    count=1+count*strcmp(collection.kind,'multiset');
    if count>16384,error('Multiset multiplicity exceeded');end
    out=penta_col_update_key(collection,pos,present,key,count,false);
case 'keyed_put'
    if isSet,error('keyed_put requires a map');end
    if strcmp(collection.kind,'multimap'),values{end+1}=a{3};else,values={a{3}};end
    if numel(values)>16384,error('Multimap entry limit exceeded');end
    out=penta_col_update_key(collection,pos,present,key,values,false);
end
end

function out=penta_col_bitset(name,a)
if strcmp(name,'bitset_new')
    count=penta_col_int(a{1},0,524288);
    out=struct('format','PentaCore/bitset','bit_count',count,'bits',false(1,count));
    return;
end
bitset=penta_col_expect(a{1},'PentaCore/bitset');
bits=bitset.bits;
if strcmp(name,'bitset_count'),out=nnz(bits);return;end
if strcmp(name,'bitset_combine')
    other=penta_col_expect(a{2},'PentaCore/bitset');
    if other.bit_count~=bitset.bit_count,error('Bitsets require equal lengths');end
    switch a{3}
    case 'union',bits=bits|other.bits;
    case 'intersection',bits=bits&other.bits;
    case 'difference',bits=bits&~other.bits;
    case 'xor',bits=xor(bits,other.bits);
    otherwise,error('Unsupported bitset operation');
    end
else
    position=penta_col_int(a{2},1,bitset.bit_count);
    if strcmp(name,'bitset_get'),out=bits(position);return;end
    bits(position)=logical(penta_col_int(a{3},0,1));
end
out=bitset;out.bits=bits;
end

function out=penta_col_named(name,a)
switch name
case {'struct_schema','variant_schema','enum_schema'}
    penta_col_text(a{1},128);shape=a{2};
    if isempty(a{1})||isempty(fieldnames(shape)),error('A schema needs a name and at least one field');end
    kind=name(1:end-7);
    out=struct('format',['PentaCore/',kind,'-schema'],'type_name',a{1});
    if strcmp(kind,'struct'),out.prototype=shape;else,out.cases=shape;end
case 'struct_new'
    schema=penta_col_expect(a{1},'PentaCore/struct-schema');
    if ~isequal(sort(fieldnames(schema.prototype)),sort(fieldnames(a{2}))),error('Named record fields differ');end
    out=struct('format','PentaCore/struct','type_name',schema.type_name,'value',a{2});
case 'struct_set'
    out=penta_col_expect(a{1},'PentaCore/struct');changes=fieldnames(a{2});
    for n=1:numel(changes)
        key=changes{n};
        if ~isfield(out.value,key),error('Unknown named record field');end
        out.value.(key)=a{2}.(key);
    end
case {'variant_new','enum_value'}
    kind='variant';if strcmp(name,'enum_value'),kind='enum';end
    schema=penta_col_expect(a{1},['PentaCore/',kind,'-schema']);tag=a{2};
    if ~isfield(schema.cases,tag),error('The case is absent from the schema');end
    out=struct('format',['PentaCore/',kind],'type_name',schema.type_name,'tag',tag,'cases',schema.cases);
    if strcmp(kind,'variant'),out.payload=a{3};end
case 'enum_label',record=penta_col_expect(a{1},'PentaCore/enum');out=record.tag;
case {'variant_tag','variant_get'}
    record=penta_col_expect(a{1},'PentaCore/variant');
    if strcmp(name,'variant_tag'),out=record.tag;
    else
        if ~strcmp(record.tag,a{2}),error('The requested variant case is inactive');end
        out=record.payload;
    end
case {'option_none','option_some'}
    out=struct('format','PentaCore/option','has',strcmp(name,'option_some'));
    out.sample=a{1};
    if out.has,out.payload=a{1};end
case {'option_has','option_get'}
    record=penta_col_expect(a{1},'PentaCore/option');
    if strcmp(name,'option_has'),out=record.has;
    else
        if ~record.has,error('The option is empty');end
        out=record.payload;
    end
case {'result_ok','result_error'}
    out=struct('format','PentaCore/result','success',strcmp(name,'result_ok'));
    out.ok_sample=a{1};out.error_sample=a{2};out.payload=a{2-out.success};
case {'result_is_ok','result_get','result_get_error'}
    record=penta_col_expect(a{1},'PentaCore/result');
    if strcmp(name,'result_is_ok'),out=record.success;
    else
        if record.success~=strcmp(name,'result_get'),error('The requested result branch is inactive');end
        out=record.payload;
    end
otherwise,error(['No portable collection mapping for ',name]);
end
end

function out=penta_col_table_payload(type,value)
switch type
case 'real',out=penta_col_real(value);
case 'integer',out=penta_col_int64(value);
case 'boolean',out=logical(penta_col_int(value,0,1));
case 'string',penta_col_text(value,262144);out=value;
case 'pentarnion'
    if ~isstruct(value)||~isfield(value,'c')||isfield(value,'table')||numel(value.c)~=5
        error('A Pentarnion table value requires five coefficients');
    end
    out=value;
otherwise,error('Unknown typed table column kind');
end
end

function out=penta_col_make_column(type,values,mask)
if ~any(strcmp(type,{'real','integer','boolean','string','pentarnion'}))||...
        numel(values)>16384||numel(values)~=numel(mask)
    error('Invalid typed table column or missing mask length');
end
sizeBytes=0;
for n=1:numel(values)
    values{n}=penta_col_table_payload(type,values{n});
    if strcmp(type,'string')
        sizeBytes=sizeBytes+numel(unicode2native(values{n},'UTF-8'));
        if sizeBytes>262144,error('Packed table text exceeds its UTF-8 byte limit');end
    end
    mask(n)=penta_col_int(mask(n),0,1);
end
out=struct('format','PentaStructure/TableColumn-v1','type',type,'rows',numel(values),'values',{values},...
           'missing',logical(mask(:)));
end

function out=penta_col_make_table(columns)
names=fieldnames(columns);width=numel(names);
if width<1||width>64,error('A table requires 1 to 64 typed columns');end
for n=1:width
    column=penta_col_expect(columns.(names{n}),'PentaStructure/TableColumn-v1');
    if n==1,rows=column.rows;elseif column.rows~=rows,error('Table column sizes differ');end
end
out=struct('format','PentaStructure/Table-v1','rows',rows,'columns',width,'data',columns);
end

function out=penta_col_table_call(name,a)
if strcmp(name,'table_column')
    values=a{2};
    if ischar(values)||isstruct(values),values={values};
    elseif iscell(values)
        if ~isvector(values)&&~isempty(values),error('Table column data must be a vector');end
    else
        if ~isvector(values)&&~isempty(values),error('Table column data must be a vector');end
        values=num2cell(values);
    end
    mask=zeros(numel(values),1);if numel(a)==3,mask=penta_col_vector(a{3});end
    out=penta_col_make_column(a{1},values(:),mask);
    return;
end
if strcmp(name,'table_create'),out=penta_col_make_table(a{1});return;end
table=penta_col_expect(a{1},'PentaStructure/Table-v1');
if strcmp(name,'table_rows')
    rows=penta_col_vector(a{2});
    for n=1:numel(rows),rows(n)=penta_col_int(rows(n),1,table.rows);end
    columns=table.data;names=fieldnames(columns);
    for n=1:numel(names)
        col=columns.(names{n});
        columns.(names{n})=penta_col_make_column(col.type,col.values(rows),col.missing(rows));
    end
    out=penta_col_make_table(columns);
    return;
end
key=a{2};
if ~isfield(table.data,key),error('No table column has that name');end
col=table.data.(key);idx=penta_col_int(a{3},1,table.rows);
if strcmp(name,'table_get')
    out=struct('format','PentaStructure/TableCell-v1','type',col.type,'missing',col.missing(idx),...
               'real_value',0,'integer_value',int64(0),'boolean_value',false,'text_value','','pentarnion_value',struct('c',zeros(1,5)));
    if ~out.missing
        field=[col.type,'_value'];if strcmp(col.type,'string'),field='text_value';end
        out.(field)=col.values{idx};
    end
else
    col.values{idx}=a{4};
    col.missing(idx)=numel(a)==5&&logical(penta_col_int(a{5},0,1));
    out=table;
    out.data.(key)=penta_col_make_column(col.type,col.values,col.missing);
end
end

function out=penta_col_make_tree(parents,values)
n=numel(parents);
if n<1||n>16384||numel(values)~=n,error('Invalid number of tree nodes or values');end
children=cell(n+1,1);
for index=1:n
    parent=penta_col_int(parents(index),0,n);
    if parent==index,error('A tree parent must refer to another node');end
    children{parent+1}(end+1)=index;
end
if numel(children{1})~=1,error('A rooted tree requires exactly one root');end
root=children{1}(1);work=zeros(n,1);work(1)=root;tail=1;head=1;
while head<=tail
    added=children{work(head)+1};
    work(tail+(1:numel(added)))=added;
    tail=tail+numel(added);head=head+1;
end
if tail~=n,error('Tree contains a parent cycle');end
out=struct('format','PentaStructure/Tree-v1','size',n,'root',root,'parents',parents(:),...
           'values',values(:),'children',{children});
end

function out=penta_col_tree_call(name,a)
if strcmp(name,'tree_create')
    parents=penta_col_vector(a{1});values=(1:numel(parents)).';
    if numel(a)==2,values=penta_col_vector(a{2});end
    out=penta_col_make_tree(parents,values);
    return;
end
tree=penta_col_expect(a{1},'PentaStructure/Tree-v1');
node=penta_col_int(a{2},1,tree.size);
switch name
case 'tree_parent',out=tree.parents(node);
case 'tree_value',out=tree.values(node);
case 'tree_children',out=tree.children{node+1}(:);
case 'tree_subtree'
    pending=node;out=zeros(tree.size,1);length=0;
    while ~isempty(pending)
        index=pending(end);pending(end)=[];
        length=length+1;out(length)=index;
        pending=[pending,fliplr(tree.children{index+1})];
    end
    out=out(1:length);
otherwise
    parents=tree.parents;values=tree.values;
    if strcmp(name,'tree_add')
        parents(end+1)=node;
        value=numel(parents);if numel(a)==3,value=penta_col_real(a{3});end
        values(end+1)=value;
    elseif strcmp(name,'tree_set_parent')
        parents(node)=penta_col_int(a{3},1,tree.size);
    else
        values(node)=penta_col_real(a{3});
    end
    out=penta_col_make_tree(parents,values);
end
end

function out=penta_col_trie(name,a)
if strcmp(name,'trie_create'),out=struct('format','PentaStructure/Trie-v1','size',0,'keys',{{}});return;end
if strcmp(name,'trie_key')
    matches=penta_col_expect(a{1},'PentaStructure/TrieKeys-v1');
    out=matches.keys{penta_col_int(a{2},1,matches.count)};
    return;
end
trie=penta_col_expect(a{1},'PentaStructure/Trie-v1');
key=a{2};penta_col_text(key,1024);keys=trie.keys;
[pos,exists]=penta_col_find(keys,key);
switch name
case 'trie_contains',out=exists;return;
case 'trie_prefix'
    limit=256;if numel(a)==3,limit=penta_col_int(a{3},1,256);end
    matches={};bytes=0;truncated=false;
    for n=pos:numel(keys)
        if numel(keys{n})<numel(key)||~strcmp(keys{n}(1:numel(key)),key),break;end
        bytes=bytes+numel(unicode2native(keys{n},'UTF-8'));
        if numel(matches)==limit||bytes>262144,truncated=true;break;end
        matches{end+1}=keys{n}; %#ok<AGROW>
    end
    out=struct('format','PentaStructure/TrieKeys-v1','count',numel(matches),'truncated',truncated,'keys',{matches});
    return;
case 'trie_remove'
    if exists,keys(pos)=[];end
otherwise
    if ~exists
        keys=[keys(1:pos-1),{key},keys(pos:end)];
        previous=zeros(1,0,'uint8');nodes=1;
        for n=1:numel(keys)
            current=unicode2native(keys{n},'UTF-8');count=min(numel(previous),numel(current));
            first=find(previous(1:count)~=current(1:count),1);
            if ~isempty(first),count=first-1;end
            nodes=nodes+numel(current)-count;
            if nodes>16384,error('Trie node capacity exceeded');end
            previous=current;
        end
    end
end
out=trie;out.keys=keys;out.size=numel(keys);
end

function out=penta_col_spatial(name,a)
interval=startsWith(name,'interval_');
label='PentaStructure/SpatialIndex-v1';if interval,label='PentaStructure/IntervalIndex-v1';end
if any(strcmp(name,{'interval_index','spatial_index'}))
    points=penta_col_matrix(a{1});dim=size(points,2);count=size(points,1);
    if (interval&&(dim~=2||any(points(:,1)>points(:,2))))||(~interval&&(dim<1||dim>8))
        error('Invalid interval endpoints or spatial dimension');
    end
    out=struct('format',label,'size',count,'dimension',dim,'last_id',count,'coords',points,'ids',(1:count).');
    return;
end
index=penta_col_expect(a{1},label);points=index.coords;ids=index.ids;
if endsWith(name,'_remove')
    retained=ids~=penta_col_int(a{2},1,index.last_id);
    if all(retained),error('No entry has the requested ID');end
    out=index;out.size=index.size-1;out.coords=points(retained,:);out.ids=ids(retained);
    return;
end
if interval
    lower=penta_col_real(a{2});upper=lower;
    if numel(a)==3,upper=penta_col_real(a{3});end
    if lower>upper,error('Interval endpoints must be ordered');end
    if strcmp(name,'interval_query'),out=ids(points(:,1)<=upper&points(:,2)>=lower);return;end
    point=[lower,upper];
else
    point=penta_col_vector(a{2}).';
    if numel(point)~=index.dimension,error('Point dimension differs from the index');end
end
if endsWith(name,'_insert')
    if index.size>=16384||index.last_id>=1000000000,error('Index capacity exceeded');end
    out=index;out.size=index.size+1;out.last_id=index.last_id+1;
    out.coords=[points;point];out.ids=[ids;out.last_id];
    return;
end
if strcmp(name,'spatial_box')
    upper=penta_col_vector(a{3}).';
    if numel(upper)~=index.dimension||any(upper<point),error('Invalid closed box endpoints');end
    out=ids(all(points>=point&points<=upper,2));
    return;
end
distance=zeros(numel(ids),1);
for axis=1:index.dimension,distance=hypot(distance,points(:,axis)-point(axis));end
pairs=sortrows([distance,ids],[1,2]);
if strcmp(name,'spatial_query')
    radius=penta_col_real(a{3});
    if radius<0,error('A query radius must be nonnegative');end
    pairs=pairs(pairs(:,1)<=radius,:);
else
    cap=1;if numel(a)==3,cap=penta_col_int(a{3},1,16384);end
    pairs=pairs(1:min(cap,size(pairs,1)),:);
end
if any(~isfinite(pairs(:,1))),error('Requested distance exceeds binary64 range');end
out=struct('format','PentaStructure/Neighbors-v1','count',size(pairs,1),'ids',pairs(:,2),'distances',pairs(:,1));
end

function out=penta_col_disjoint(name,a)
if strcmp(name,'disjoint_set')
    n=penta_col_int(a{1},1,16384);
    out=struct('format','PentaStructure/DisjointSet-v1','size',n,'components',n,'roots',(1:n).');
    return;
end
sets=penta_col_expect(a{1},'PentaStructure/DisjointSet-v1');
roots=sets.roots;
if strcmp(name,'disjoint_groups'),out=roots;return;end
first=roots(penta_col_int(a{2},1,sets.size));
if strcmp(name,'disjoint_find'),out=first;return;end
second=roots(penta_col_int(a{3},1,sets.size));
if strcmp(name,'disjoint_connected'),out=first==second;return;end
out=sets;
if first==second,return;end
firstSize=nnz(roots==first);secondSize=nnz(roots==second);
if firstSize<secondSize||(firstSize==secondSize&&first>second),[first,second]=deal(second,first);end
roots(roots==second)=first;
out.roots=roots;out.components=sets.components-1;
end
)PENTA_M"
