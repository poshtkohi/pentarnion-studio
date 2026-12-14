R"PENTA_LANE_PY(

_lane_table_cache={}

def _lane_table(key):
    if key not in _lane_table_cache:
        table=_portable_tables[key]
        operator=np.zeros((table.width,table.width,table.width))
        for left,right,output,coefficient in table.terms:
            operator[left,right,output]+=coefficient
        _lane_table_cache[key]=(table,operator)
    return _lane_table_cache[key]

def _lane_matrix(value):
    if isinstance(value,TableElement):
        return np.asarray(value.c,dtype=float).reshape(1,-1)
    array=np.asarray(value)
    return array.reshape(-1,1) if array.ndim<2 else array

def p_flux_lane(operation,*args):
    if operation=="rect":
        return _lane_matrix(args[0])
    if operation=="all":
        return np.ones(args[0].shape[0],dtype=bool)
    if operation=="get":
        values,mask=args
        return values if values.shape[0]==1 else values[mask,:]
    if operation=="select":
        mask,choice=args
        result=np.zeros_like(mask)
        result[mask]=np.asarray(choice).reshape(-1)!=0
        return result
    if operation=="new":
        mask,width=args
        return np.zeros((len(mask),width))
    if operation=="put":
        array,mask,value=args
        array[mask,:]=_lane_matrix(value)
        return array
    if operation=="repeat":
        return np.broadcast_to(_lane_matrix(args[0]),(len(args[1]),args[2]))
    if operation=="col":
        array,first,last=args
        return array[:,first:last]
    if operation=="count_limit":
        if args[0]>256:raise RuntimeError("Batched flux callback exceeded 256 iterations")
        return 0
    if operation=="coeff":
        value,index=args
        return _lane_matrix(value)[:,int(index):int(index)+1]
    if operation=="norm2":
        value,key=args
        table,_=_lane_table(key)
        metric=np.asarray(table.metric).reshape(table.width,table.width)
        value=_lane_matrix(value)
        return np.sum((value@metric)*value,axis=1,keepdims=True)
    if operation=="bin":
        op,left,right,left_key,right_key=args
        a,b=_lane_matrix(left),_lane_matrix(right)
        if op=="*" and left_key and right_key:
            _,tensor=_lane_table(left_key)
            if a.shape[0]==1:return b@np.tensordot(a[0],tensor,axes=1)
            if b.shape[0]==1:return a@np.tensordot(tensor,b[0],axes=(1,0))
            return np.einsum("ni,nj,ijk->nk",a,b,tensor,optimize=True)
        if op in ("+","-","==","!=") and bool(left_key)!=bool(right_key):
            table,_=_lane_table(left_key or right_key)
            if not left_key:a=a*np.asarray(table.unit)
            if not right_key:b=b*np.asarray(table.unit)
        numeric={"+":np.add,"-":np.subtract,"*":np.multiply,"/":np.divide,
                 "^":np.power,"<":np.less,">":np.greater,"<=":np.less_equal,
                 ">=":np.greater_equal,"==":np.equal,"!=":np.not_equal}
        value=numeric[op](a,b)
        if op in ("==","!=") and (left_key or right_key):
            return np.any(value,axis=1,keepdims=True) if op=="!=" else np.all(value,axis=1,keepdims=True)
        return value
    if operation=="unary":
        op,value=args
        return {"-":np.negative,"+":np.positive,"!":np.logical_not}[op](_lane_matrix(value))
    if operation=="scalar":
        name,value=args
        return getattr(np,name if name!="asinh" else "arcsinh")(_lane_matrix(value))
    raise ValueError("Unknown batched flux lane operation")
)PENTA_LANE_PY"
