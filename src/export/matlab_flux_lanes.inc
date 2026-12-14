R"PENTA_LANE_M(
function out=penta_flux_lane(operation,varargin)
switch operation
case 'rect'
    out=penta_lane_matrix(varargin{1});
case 'all'
    out=true(size(varargin{1},1),1);
case 'get'
    values=varargin{1};mask=varargin{2};
    if size(values,1)==1,out=values;else,out=values(mask,:);end
case 'select'
    mask=varargin{1};result=false(size(mask));result(mask)=logical(varargin{2});out=result;
case 'new'
    out=zeros(numel(varargin{1}),varargin{2});
case 'put'
    out=varargin{1};mask=varargin{2};value=penta_lane_matrix(varargin{3});
    if size(value,1)==1&&size(value,2)>1,value=repmat(value,nnz(mask),1);end
    out(mask,:)=value;
case 'repeat'
    out=penta_lane_matrix(varargin{1});
    if size(out,1)==1&&numel(varargin{2})>1,out=repmat(out,numel(varargin{2}),1);end
    if size(out,2)~=varargin{3},error('Incorrect batched flux return width');end
case 'col'
    out=varargin{1}(:,varargin{2}+1:varargin{3});
case 'count_limit'
    if varargin{1}>256,error('Batched flux callback exceeded 256 iterations');end
    out=0;
case 'coeff'
    value=penta_lane_matrix(varargin{1});out=value(:,varargin{2}+1);
case 'norm2'
    value=penta_lane_matrix(varargin{1});table=penta_table_registry(varargin{2});
    metric=reshape(table.metric,table.width,table.width).';
    out=sum((value*metric).*value,2);
case 'bin'
    op=varargin{1};a=penta_lane_matrix(varargin{2});b=penta_lane_matrix(varargin{3});
    left=varargin{4};right=varargin{5};
    if strcmp(op,'*')&&~isempty(left)&&~isempty(right)
        out=penta_lane_product(a,b,penta_table_registry(left));return;
    end
    if any(strcmp(op,{'+','-','==','!='}))&&(isempty(left)~=isempty(right))
        if isempty(left),table=penta_table_registry(right);a=a.*table.unit;
        else,table=penta_table_registry(left);b=b.*table.unit;end
    end
    switch op
    case '+',out=a+b;
    case '-',out=a-b;
    case '*',out=a.*b;
    case '/',out=a./b;
    case '^',out=a.^b;
    case '<',out=a<b;
    case '>',out=a>b;
    case '<=',out=a<=b;
    case '>=',out=a>=b;
    case '==',out=all(a==b,2);
    case '!=',out=any(a~=b,2);
    otherwise,error('Unknown batched flux binary operator');
    end
case 'unary'
    value=penta_lane_matrix(varargin{2});
    switch varargin{1}
    case '-',out=-value;
    case '+',out=value;
    case '!',out=~value;
    otherwise,error('Unknown batched flux unary operator');
    end
case 'scalar'
    out=feval(varargin{1},penta_lane_matrix(varargin{2}));
otherwise,error('Unknown batched flux lane operation');
end
end

function out=penta_lane_matrix(value)
if penta_is_table(value),out=value.c;else,out=value;end
end

function out=penta_lane_product(a,b,table)
terms=table.terms;
if size(a,1)==1
    op=accumarray(terms(:,[2,3]),terms(:,4).*reshape(a(terms(:,1)),[],1),[table.width,table.width]);
    out=b*op;
elseif size(b,1)==1
    op=accumarray(terms(:,[1,3]),terms(:,4).*reshape(b(terms(:,2)),[],1),[table.width,table.width]);
    out=a*op;
else
    out=zeros(size(a,1),table.width);
    for i=1:size(terms,1)
        out(:,terms(i,3))=out(:,terms(i,3))+a(:,terms(i,1)).*b(:,terms(i,2))*terms(i,4);
    end
end
end
)PENTA_LANE_M"
