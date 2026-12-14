R"PENTA_PY(
import heapq
from bisect import bisect_left

_COLLECTION_LIMIT = 16384
_COLLECTION_TEXT_LIMIT = 256 * 1024

def _collection_int(value, low, high):
    if isinstance(value,(np.integer,np.bool_)):
        value=int(value)
    if (not isinstance(value,(int,float,np.floating)) or
        (isinstance(value,(float,np.floating)) and (not math.isfinite(value) or value!=math.trunc(value))) or
        not low<=value<=high):
        raise ValueError("Collection integer or index is outside its supported range")
    return int(value)

def _collection_real(value):
    if not isinstance(value,(int,float,np.integer,np.floating)) or not math.isfinite(value):
        raise ValueError("A finite real collection value is required")
    return float(value)

def _collection_text(value, maximum):
    if not isinstance(value,str) or len(value.encode("utf-8"))>maximum:
        raise ValueError("Invalid text or UTF-8 byte limit exceeded")
    return value

def _collection_get(value, expected):
    if not isinstance(value,SimpleNamespace) or value.format!=expected:
        raise ValueError("Expected a checked "+expected+" value")
    return value

def _collection_copy(collection,**updates):
    return SimpleNamespace(**(vars(collection)|updates))

def _collection_column(items):
    return np.asarray(items,dtype=float).reshape(-1,1)

def _collection_vector(value):
    array=np.asarray(value)
    if array.size and (array.ndim>2 or (array.ndim==2 and min(array.shape)>1)):
        raise ValueError("A collection vector is required")
    if array.dtype.kind not in "biuf" or not np.all(np.isfinite(array)):
        raise ValueError("A finite real collection vector is required")
    return array.reshape(-1)

def _collection_matrix(value,width=None):
    array=np.asarray(value)
    if (array.ndim!=2 or (width is not None and array.shape[1]!=width)
        or array.shape[0]>_COLLECTION_LIMIT or array.dtype.kind not in "biuf"
        or not np.all(np.isfinite(array))):
        raise ValueError("Invalid finite collection matrix")
    return array.astype(float,copy=False)

def _collection_sequence(kind,sample,capacity,items=(),serial=0):
    if not 1<=capacity<=_COLLECTION_LIMIT or len(items)>capacity:
        raise ValueError("Sequence capacity is outside its supported range")
    return SimpleNamespace(format="PentaCore/sequence",kind=kind,sample=sample,size=len(items),
        capacity=capacity,_items=tuple(items),_serial=serial)

def _collection_sequence_call(name,args):
    limit=_COLLECTION_LIMIT
    if name=="sequence":
        kind,sample,*maximum=args
        valid=("array","list","stack","queue","deque","priority_queue","ring","bytes")
        if kind not in valid or (kind in ("array","ring") and not maximum):
            raise ValueError("Unknown sequence kind or explicit capacity required")
        capacity=_collection_int(maximum[0],1,limit) if maximum else limit
        if kind=="bytes":
            _collection_int(sample,0,255)
        return _collection_sequence(kind,sample,capacity,(sample,)*capacity if kind=="array" else ())
    if name=="bytes_from_hex":
        value=_collection_text(args[0],limit*2)
        if len(value)%2 or any(c not in "0123456789abcdefABCDEF" for c in value):
            raise ValueError("Hex bytes require pairs of hexadecimal digits")
        return _collection_sequence("bytes",0,limit,bytes.fromhex(value))
    seq=_collection_get(args[0],"PentaCore/sequence")
    entries=list(seq._items)
    kind=seq.kind
    if name=="seq_size":
        return seq.size
    if name=="bytes_hex":
        if kind!="bytes":
            raise ValueError("Expected a byte buffer")
        return bytes(entries).hex()
    if name in ("seq_get","seq_peek","seq_set"):
        idx=_collection_int(args[1],1,seq.size)-1 if name!="seq_peek" else seq.size-1 if kind=="stack" else 0
        if seq.size==0:
            raise ValueError("The sequence is empty")
        if name!="seq_set":
            return entries[idx][2] if kind=="priority_queue" else entries[idx]
        if kind=="priority_queue":
            raise ValueError("A priority queue uses priority-based insertion")
        entries[idx]=_collection_int(args[2],0,255) if kind=="bytes" else args[2]
    elif name in ("seq_push","seq_push_front"):
        front=name=="seq_push_front"
        if kind=="array" or (front and kind not in ("list","deque")) or ((kind=="priority_queue")!=(len(args)==3)):
            raise ValueError("Invalid sequence insertion operation")
        item=_collection_int(args[1],0,255) if kind=="bytes" else args[1]
        if seq.size==seq.capacity:
            if kind!="ring":
                raise ValueError("The sequence is full")
            entries.pop(0)
        if kind=="priority_queue":
            heapq.heappush(entries,(_collection_real(args[2]),seq._serial,item))
            return _collection_sequence(kind,seq.sample,seq.capacity,entries,seq._serial+1)
        if front:
            entries.insert(0,item)
        else:
            entries.append(item)
    else:
        if not entries or kind=="array" or (name=="seq_pop_back" and kind not in ("list","deque")):
            raise ValueError("Invalid sequence removal operation")
        if kind=="priority_queue":
            heapq.heappop(entries)
        else:
            entries.pop(-1 if kind in ("stack","list","bytes") or name=="seq_pop_back" else 0)
    return _collection_sequence(kind,seq.sample,seq.capacity,entries,seq._serial)

def _collection_key(value,sample):
    if isinstance(sample,str):
        return _collection_text(value,_COLLECTION_TEXT_LIMIT)
    return _collection_int(value,-2**63,2**63-1)

def _collection_keyed_call(name,args):
    limit=_COLLECTION_LIMIT
    set_kinds=("set","sorted_set","multiset")
    map_kinds=("dict","sorted_map","multimap")
    if name=="keyed":
        kind=args[0]
        if kind not in set_kinds+map_kinds or ((kind in set_kinds)!=(len(args)==2)):
            raise ValueError("Unknown collection kind or prototype count")
        sample=_collection_key(args[1],args[1])
        return SimpleNamespace(format="PentaCore/keyed",kind=kind,size=0,key_sample=sample,
                               sample=sample if kind in set_kinds else args[2],_items={})
    keyed=_collection_get(args[0],"PentaCore/keyed")
    items=keyed._items
    is_set=keyed.kind in set_kinds
    if name=="set_combine":
        right=_collection_get(args[1],"PentaCore/keyed")
        operation=args[2]
        if (not is_set or right.kind not in set_kinds
            or (keyed.kind=="multiset")!=(right.kind=="multiset")
            or isinstance(keyed.key_sample,str)!=isinstance(right.key_sample,str)):
            raise ValueError("Set operations require compatible key prototypes and multiplicities")
        if operation=="union":
            result={key:max(items.get(key,0),right._items.get(key,0)) for key in items.keys()|right._items.keys()}
        elif operation=="intersection":
            result={key:min(items[key],right._items[key]) for key in items.keys()&right._items.keys()}
        elif operation=="difference":
            result={key:items[key]-right._items.get(key,0) for key in items if items[key]>right._items.get(key,0)}
        else:
            raise ValueError("Unsupported set operation")
        if len(result)>limit:
            raise ValueError("Set capacity exceeded")
        return _collection_copy(keyed,size=len(result),_items=result)
    if name in ("keyed_keys","keyed_range"):
        keys=sorted(items)
        if name=="keyed_range":
            lower=_collection_key(args[1],keyed.key_sample)
            upper=_collection_key(args[2],keyed.key_sample)
            if lower>upper:
                raise ValueError("Key range endpoints must be ordered")
            keys=[key for key in keys if lower<=key<=upper]
        return _collection_sequence("list",keyed.key_sample,limit,keys)
    key=_collection_key(args[1],keyed.key_sample)
    present=key in items
    count=(items[key] if is_set else len(items[key])) if present else 0
    if name=="keyed_count":
        return count
    if name=="keyed_contains":
        return present
    if name=="keyed_values":
        values=((key,)*count if is_set else items[key]) if present else ()
        return _collection_sequence("list",keyed.sample,limit,values)
    if name=="keyed_get":
        if not present:
            raise ValueError("The requested key is absent")
        return key if is_set else items[key][0]
    result=items.copy()
    if name=="keyed_remove":
        result.pop(key,None)
    elif name=="keyed_add" and is_set:
        result[key]=count+1 if keyed.kind=="multiset" else 1
    elif name=="keyed_put" and not is_set:
        result[key]=(items.get(key,())+(args[2],)) if keyed.kind=="multimap" else (args[2],)
    else:
        raise ValueError("The operation is incompatible with this map or set")
    if len(result)>limit or (name!="keyed_remove" and (result[key] if is_set else len(result[key]))>limit):
        raise ValueError("Keyed collection capacity exceeded")
    return _collection_copy(keyed,size=len(result),_items=result)

def _collection_bitset_call(name,args):
    if name=="bitset_new":
        count=_collection_int(args[0],0,32*_COLLECTION_LIMIT)
        return SimpleNamespace(format="PentaCore/bitset",bit_count=count,_bits=0)
    bitset=_collection_get(args[0],"PentaCore/bitset")
    bits=bitset._bits
    if name=="bitset_count":
        return bits.bit_count()
    if name=="bitset_combine":
        other=_collection_get(args[1],"PentaCore/bitset")
        if other.bit_count!=bitset.bit_count:
            raise ValueError("Bitsets require equal lengths")
        operation=args[2]
        if operation=="union":
            bits|=other._bits
        elif operation=="intersection":
            bits&=other._bits
        elif operation=="difference":
            bits&=~other._bits
        elif operation=="xor":
            bits^=other._bits
        else:
            raise ValueError("Unsupported bitset operation")
    else:
        mask=1<<(_collection_int(args[1],1,bitset.bit_count)-1)
        if name=="bitset_get":
            return bool(bits&mask)
        bits=(bits|mask) if _collection_int(args[2],0,1) else (bits&~mask)
    return _collection_copy(bitset,_bits=bits)

def _collection_named_call(name,args):
    if name in ("struct_schema","variant_schema","enum_schema"):
        label=_collection_text(args[0],128)
        shape=args[1]
        if not label or not vars(shape):
            raise ValueError("A named schema requires a name and fields or cases")
        kind=name[:-7]
        return SimpleNamespace(format="PentaCore/"+kind+"-schema",type_name=label,
            **{"prototype" if kind=="struct" else "cases":shape})
    if name=="struct_new":
        schema=_collection_get(args[0],"PentaCore/struct-schema")
        if set(vars(schema.prototype))!=set(vars(args[1])):
            raise ValueError("The named record differs from its field schema")
        return SimpleNamespace(format="PentaCore/struct",type_name=schema.type_name,value=args[1])
    if name=="struct_set":
        record=_collection_get(args[0],"PentaCore/struct")
        fields=vars(record.value)
        if not set(vars(args[1])).issubset(fields):
            raise ValueError("Unknown named record field")
        return _collection_copy(record,value=SimpleNamespace(**(fields|vars(args[1]))))
    if name in ("variant_new","enum_value"):
        kind="variant" if name=="variant_new" else "enum"
        schema=_collection_get(args[0],"PentaCore/"+kind+"-schema")
        tag=args[1]
        if tag not in vars(schema.cases):
            raise ValueError("The case is absent from the named schema")
        return SimpleNamespace(format="PentaCore/"+kind,type_name=schema.type_name,cases=schema.cases,
                               tag=tag,_value=args[2] if kind=="variant" else None)
    if name in ("variant_get","variant_tag","enum_label"):
        record=_collection_get(args[0],"PentaCore/"+("enum" if name=="enum_label" else "variant"))
        if name!="variant_get":
            return record.tag
        if record.tag!=args[1]:
            raise ValueError("The requested variant case is inactive")
        return record._value
    if name in ("option_none","option_some"):
        has=name=="option_some"
        return SimpleNamespace(format="PentaCore/option",has=has,sample=args[0],_value=args[0] if has else None)
    if name in ("option_has","option_get"):
        option=_collection_get(args[0],"PentaCore/option")
        if name=="option_has":
            return option.has
        if not option.has:
            raise ValueError("The option is empty")
        return option._value
    if name in ("result_ok","result_error"):
        success=name=="result_ok"
        return SimpleNamespace(format="PentaCore/result",success=success,
                               ok_sample=args[0],error_sample=args[1],_value=args[0 if success else 1])
    result=_collection_get(args[0],"PentaCore/result")
    if name=="result_is_ok":
        return result.success
    if result.success!=(name=="result_get"):
        raise ValueError("The requested result branch is inactive")
    return result._value

def _collection_table_payload(kind,value):
    if kind=="real":
        return _collection_real(value)
    if kind=="integer":
        return _collection_int(value,-2**63,2**63-1)
    if kind=="boolean":
        return bool(_collection_int(value,0,1))
    if kind=="string":
        return _collection_text(value,_COLLECTION_TEXT_LIMIT)
    if kind=="pentarnion" and type(value) is Penta:
        return value
    raise ValueError("Invalid table column type or entry")

def _collection_make_column(kind,values,mask):
    if kind not in ("real","integer","boolean","string","pentarnion"):
        raise ValueError("Unknown typed table column kind")
    if len(values)>_COLLECTION_LIMIT or len(mask)!=len(values):
        raise ValueError("Invalid table column size or missing mask")
    values=tuple(_collection_table_payload(kind,item) for item in values)
    if kind=="string" and sum(len(value.encode("utf-8")) for value in values)>_COLLECTION_TEXT_LIMIT:
        raise ValueError("Packed table text exceeds its UTF-8 byte limit")
    return SimpleNamespace(format="PentaStructure/TableColumn-v1",type=kind,rows=len(values),
                           _values=values,_missing=tuple(bool(_collection_int(i,0,1)) for i in mask))

def _collection_make_table(columns):
    if not 1<=len(columns)<=64:
        raise ValueError("A table requires 1 to 64 typed columns")
    counts={_collection_get(column,"PentaStructure/TableColumn-v1").rows for column in columns.values()}
    if len(counts)!=1:
        raise ValueError("Table columns must have equal row counts")
    return SimpleNamespace(format="PentaStructure/Table-v1",rows=counts.pop(),columns=len(columns),_columns=columns)

def _collection_table_call(name,args):
    if name=="table_column":
        kind,data=args[:2]
        if isinstance(data,np.ndarray):
            if data.size and (data.ndim>2 or (data.ndim==2 and min(data.shape)>1)):
                raise ValueError("Table column data must be a vector")
            cell_values=tuple(data.flatten(order="F"))
        elif isinstance(data,tuple):
            cell_values=data
        else:
            cell_values=(data,)
        missing=_collection_vector(args[2]) if len(args)==3 else (0,)*len(cell_values)
        return _collection_make_column(kind,cell_values,missing)
    if name=="table_create":
        return _collection_make_table(vars(args[0]).copy())
    table=_collection_get(args[0],"PentaStructure/Table-v1")
    if name=="table_rows":
        indices=[_collection_int(i,1,table.rows)-1 for i in _collection_vector(args[1])]
        return _collection_make_table({key:_collection_make_column(col.type,
                                      [col._values[i] for i in indices],[col._missing[i] for i in indices])
                                      for key,col in table._columns.items()})
    key=args[1]
    if key not in table._columns:
        raise ValueError("No table column has that name")
    col=table._columns[key]
    idx=_collection_int(args[2],1,table.rows)-1
    if name=="table_get":
        result=SimpleNamespace(format="PentaStructure/TableCell-v1",type=col.type,missing=col._missing[idx],
                               real_value=0.,integer_value=0,boolean_value=False,text_value="",pentarnion_value=Penta(0))
        if not result.missing:
            field="text_value" if col.type=="string" else col.type+"_value"
            setattr(result,field,col._values[idx])
        return result
    values=list(col._values)
    values[idx]=args[3]
    missing=list(col._missing)
    missing[idx]=_collection_int(args[4],0,1) if len(args)==5 else 0
    columns=table._columns.copy()
    columns[key]=_collection_make_column(col.type,values,missing)
    return _collection_make_table(columns)

def _collection_tree(parents,values):
    size=len(parents)
    if not 1<=size<=_COLLECTION_LIMIT or size!=len(values):
        raise ValueError("Tree requires 1 to 16384 nodes and one value per node")
    children=[[] for _ in range(size+1)]
    for index,parent in enumerate(parents,1):
        if not 0<=parent<=size or parent==index:
            raise ValueError("Invalid tree parent ID")
        children[parent].append(index)
    if len(children[0])!=1:
        raise ValueError("A tree requires exactly one root")
    root=children[0][0]
    visited=[root]
    for node in visited:
        visited.extend(children[node])
    if len(visited)!=size:
        raise ValueError("Tree contains a parent cycle")
    return SimpleNamespace(format="PentaStructure/Tree-v1",size=size,root=root,
                           _parents=tuple(parents),_values=tuple(values),_children=tuple(map(tuple,children)))

def _collection_tree_call(name,args):
    if name=="tree_create":
        parents=[_collection_int(value,0,_COLLECTION_LIMIT) for value in _collection_vector(args[0])]
        values=_collection_vector(args[1]) if len(args)==2 else range(1,len(parents)+1)
        return _collection_tree(parents,values)
    tree=_collection_get(args[0],"PentaStructure/Tree-v1")
    node=_collection_int(args[1],1,tree.size)
    if name=="tree_parent":
        return tree._parents[node-1]
    if name=="tree_value":
        return float(tree._values[node-1])
    if name=="tree_children":
        return _collection_column(tree._children[node])
    if name=="tree_subtree":
        stack=[node]
        visited=[]
        while stack:
            current=stack.pop()
            visited.append(current)
            stack.extend(reversed(tree._children[current]))
        return _collection_column(visited)
    parents=list(tree._parents)
    values=list(tree._values)
    if name=="tree_add":
        parents.append(node)
        values.append(_collection_real(args[2]) if len(args)==3 else len(parents))
    elif name=="tree_set_parent":
        parents[node-1]=_collection_int(args[2],1,tree.size)
    else:
        values[node-1]=_collection_real(args[2])
    return _collection_tree(parents,values)

def _collection_trie_call(name,args):
    if name=="trie_create":
        return SimpleNamespace(format="PentaStructure/Trie-v1",size=0,_keys=())
    if name=="trie_key":
        matches=_collection_get(args[0],"PentaStructure/TrieKeys-v1")
        return matches._keys[_collection_int(args[1],1,matches.count)-1]
    trie=_collection_get(args[0],"PentaStructure/Trie-v1")
    key=_collection_text(args[1],1024)
    # Valid UTF-8 preserves Unicode code-point ordering lexicographically.
    keys=trie._keys
    loc=bisect_left(keys,key)
    exists=loc<len(keys) and keys[loc]==key
    if name=="trie_contains":
        return exists
    if name=="trie_prefix":
        cap=_collection_int(args[2],1,256) if len(args)==3 else 256
        size=0
        matches=[]
        truncated=False
        for match in keys[loc:]:
            if not match.startswith(key):
                break
            size+=len(match.encode("utf-8"))
            if len(matches)==cap or size>_COLLECTION_TEXT_LIMIT:
                truncated=True
                break
            matches.append(match)
        return SimpleNamespace(format="PentaStructure/TrieKeys-v1",count=len(matches),truncated=truncated,_keys=tuple(matches))
    if name=="trie_remove":
        keys=keys[:loc]+keys[loc+1:] if exists else keys
    elif not exists:
        keys=keys[:loc]+(key,)+keys[loc:]
        size=1
        previous=b""
        for text in keys:
            current=text.encode("utf-8")
            shared=0
            for left,right in zip(previous,current):
                if left!=right:
                    break
                shared+=1
            size+=len(current)-shared
            if size>_COLLECTION_LIMIT:
                raise ValueError("Trie node capacity exceeded")
            previous=current
    return _collection_copy(trie,size=len(keys),_keys=keys)

def _collection_spatial_call(name,args):
    interval=name.startswith("interval_")
    label="PentaStructure/IntervalIndex-v1" if interval else "PentaStructure/SpatialIndex-v1"
    if name in ("interval_index","spatial_index"):
        coords=_collection_matrix(args[0],2 if interval else None)
        dim=coords.shape[1]
        if (not interval and not 1<=dim<=8) or (interval and np.any(coords[:,0]>coords[:,1])):
            raise ValueError("Invalid interval endpoints or spatial dimension")
        return SimpleNamespace(format=label,size=len(coords),dimension=dim,last_id=len(coords),
                               _coords=coords.copy(),_ids=np.arange(1,len(coords)+1,dtype=np.int64))
    index=_collection_get(args[0],label)
    coords,ids=index._coords,index._ids
    if name.endswith("_remove"):
        target=_collection_int(args[1],1,index.last_id)
        retained=ids!=target
        if np.all(retained):
            raise ValueError("No entry has the requested ID")
        return _collection_copy(index,size=index.size-1,_coords=coords[retained],_ids=ids[retained])
    if interval:
        lower=_collection_real(args[1])
        upper=_collection_real(args[2]) if len(args)==3 else lower
        if lower>upper:
            raise ValueError("Interval endpoints must be ordered")
        if name=="interval_query":
            return _collection_column(ids[(coords[:,0]<=upper)&(coords[:,1]>=lower)])
        point=np.asarray([lower,upper])
    else:
        point=_collection_vector(args[1])
        if len(point)!=index.dimension:
            raise ValueError("Point or box dimension differs from the index")
    if name.endswith("_insert"):
        if index.size==_COLLECTION_LIMIT or index.last_id==1000000000:
            raise ValueError("Index capacity exceeded")
        stable=index.last_id+1
        return _collection_copy(index,size=index.size+1,last_id=stable,
                                _coords=np.vstack((coords,point)),_ids=np.append(ids,stable))
    if name=="spatial_box":
        upper=_collection_vector(args[2])
        if len(upper)!=index.dimension or np.any(point>upper):
            raise ValueError("Invalid closed box endpoints")
        return _collection_column(ids[np.all((coords>=point)&(coords<=upper),axis=1)])
    with np.errstate(over="ignore"):
        distances=np.hypot.reduce(coords-point,axis=1)
    order=np.lexsort((ids,distances))
    if name=="spatial_query":
        radius=_collection_real(args[2])
        if radius<0:
            raise ValueError("A query radius must be nonnegative")
        order=order[distances[order]<=radius]
    else:
        cap=_collection_int(args[2],1,_COLLECTION_LIMIT) if len(args)==3 else 1
        order=order[:cap]
    ranked=distances[order]
    if not np.all(np.isfinite(ranked)):
        raise ValueError("Requested spatial distance exceeds binary64 range")
    return SimpleNamespace(format="PentaStructure/Neighbors-v1",count=len(order),ids=_collection_column(ids[order]),
                           distances=_collection_column(ranked))

def _collection_disjoint_call(name,args):
    if name=="disjoint_set":
        size=_collection_int(args[0],1,_COLLECTION_LIMIT)
        return SimpleNamespace(format="PentaStructure/DisjointSet-v1",size=size,components=size,_roots=tuple(range(1,size+1)))
    sets=_collection_get(args[0],"PentaStructure/DisjointSet-v1")
    roots=sets._roots
    if name=="disjoint_groups":
        return _collection_column(roots)
    first=roots[_collection_int(args[1],1,sets.size)-1]
    if name=="disjoint_find":
        return first
    second=roots[_collection_int(args[2],1,sets.size)-1]
    if name=="disjoint_connected":
        return first==second
    if first==second:
        return sets
    first_size=roots.count(first)
    second_size=roots.count(second)
    if first_size<second_size or (first_size==second_size and first>second):
        first,second=second,first
    return _collection_copy(sets,components=sets.components-1,
                            _roots=tuple(first if root==second else root for root in roots))

def p_collection(name,*args):
    if name=="sequence" or name.startswith(("seq_","bytes_")):
        return _collection_sequence_call(name,args)
    if name in ("keyed","set_combine") or name.startswith("keyed_"):
        return _collection_keyed_call(name,args)
    if name.startswith("bitset_"):
        return _collection_bitset_call(name,args)
    if name.startswith("table_"):
        return _collection_table_call(name,args)
    if name.startswith("tree_"):
        return _collection_tree_call(name,args)
    if name.startswith("trie_"):
        return _collection_trie_call(name,args)
    if name.startswith(("interval_","spatial_")):
        return _collection_spatial_call(name,args)
    if name.startswith("disjoint_"):
        return _collection_disjoint_call(name,args)
    return _collection_named_call(name,args)
)PENTA_PY"
