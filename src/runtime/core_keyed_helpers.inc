    struct DsKeyed {
        DsFields fields;
        std::string kind;
        I size;
    };
    bool dsSetKind(const std::string& kind) const {
        return kind=="set"||kind=="sorted_set"||kind=="multiset";
    }
    DsKeyed dsReadKeyed(const Value& value,SourceSpan span) const {
        const auto& fields=dsExpect(value,"PentaCore/keyed",span);
        DsKeyed result{fields,dsText(dsField(fields,"kind",span),span),dsInteger(dsField(fields,"size",span),span)};
        if(result.size<0||result.size>DsLimit||
           (!dsSetKind(result.kind)&&result.kind!="dict"&&result.kind!="sorted_map"&&result.kind!="multimap"))
            fail("R2790","Invalid keyed collection descriptor.",span);
        const auto& key=dsField(fields,"key_sample",span);
        if(!std::holds_alternative<I>(key)&&!std::holds_alternative<std::string>(key))
            fail("R2790","Key prototypes must be integer or string.",span);
        (void)dsField(fields,"sample",span);
        (void)dsField(fields,"_storage",span);
        return result;
    }
    int dsCompareKey(const Value& a,const Value& b,SourceSpan span) const {
        if(const auto* x=std::get_if<I>(&a)){
            const auto y=dsInteger(b,span);
            return (*x>y)-(*x<y);
        }
        return dsText(a,span).compare(dsText(b,span));
    }
    bool dsLeaf(const Value& node,SourceSpan span) const {
        if(const auto* value=std::get_if<I>(&node)){
            if(*value!=0)fail("R2790","Invalid empty search-tree leaf.",span);
            return true;
        }
        return false;
    }
    I dsHeight(const Value& node,SourceSpan span) const {
        if(dsLeaf(node,span))return 0;
        const auto h=dsInteger(dsField(dsRecord(node,span),"height",span),span);
        if(h<1||h>32)fail("R2790","Invalid search-tree height.",span);
        return h;
    }
    Value dsNode(Value key,Value value,Value left,Value right,SourceSpan span) {
        const auto height=1+std::max(dsHeight(left,span),dsHeight(right,span));
        return makeRecord({{"key",std::move(key)},{"item",std::move(value)},{"left",std::move(left)},{"right",std::move(right)},{"height",height}},span);
    }
    Value dsBalance(Value key,Value value,Value left,Value right,SourceSpan span) {
        const auto delta=dsHeight(left,span)-dsHeight(right,span);
        if(delta>1){
            const auto& x=dsRecord(left,span);
            const auto& a=dsField(x,"left",span);const auto& b=dsField(x,"right",span);
            if(dsHeight(a,span)>=dsHeight(b,span))
                return dsNode(dsField(x,"key",span),dsField(x,"item",span),a,dsNode(key,value,b,right,span),span);
            const auto& y=dsRecord(b,span);
            return dsNode(dsField(y,"key",span),dsField(y,"item",span),
                dsNode(dsField(x,"key",span),dsField(x,"item",span),a,dsField(y,"left",span),span),
                dsNode(key,value,dsField(y,"right",span),right,span),span);
        }
        if(delta<-1){
            const auto& x=dsRecord(right,span);
            const auto& a=dsField(x,"left",span);const auto& b=dsField(x,"right",span);
            if(dsHeight(b,span)>=dsHeight(a,span))
                return dsNode(dsField(x,"key",span),dsField(x,"item",span),dsNode(key,value,left,a,span),b,span);
            const auto& y=dsRecord(a,span);
            return dsNode(dsField(y,"key",span),dsField(y,"item",span),
                dsNode(key,value,left,dsField(y,"left",span),span),
                dsNode(dsField(x,"key",span),dsField(x,"item",span),dsField(y,"right",span),b,span),span);
        }
        return dsNode(std::move(key),std::move(value),std::move(left),std::move(right),span);
    }
    std::optional<Value> dsFindKey(const Value& root,const Value& key,SourceSpan span) {
        const auto* node=&root;
        while(!dsLeaf(*node,span)){
            tick(span);
            const auto& fields=dsRecord(*node,span);
            const auto order=dsCompareKey(key,dsField(fields,"key",span),span);
            if(order==0)return dsField(fields,"item",span);
            node=&dsField(fields,order<0?"left":"right",span);
        }
        return {};
    }
    Value dsChangeKey(const Value& root,const Value& key,const std::optional<Value>& item,SourceSpan span) {
        tick(span);
        if(dsLeaf(root,span))return item?dsNode(key,*item,I(0),I(0),span):root;
        const auto& f=dsRecord(root,span);
        const auto& oldKey=dsField(f,"key",span);const auto& previous=dsField(f,"item",span);
        const auto& left=dsField(f,"left",span);const auto& right=dsField(f,"right",span);
        const auto direction=dsCompareKey(key,oldKey,span);
        if(direction<0)return dsBalance(oldKey,previous,dsChangeKey(left,key,item,span),right,span);
        if(direction>0)return dsBalance(oldKey,previous,left,dsChangeKey(right,key,item,span),span);
        if(item)return dsNode(oldKey,*item,left,right,span);
        if(dsLeaf(left,span))return right;
        if(dsLeaf(right,span))return left;
        const auto* successor=&right;
        for(;;){
            tick(span);const auto& next=dsField(dsRecord(*successor,span),"left",span);
            if(dsLeaf(next,span))break;
            successor=&next;
        }
        const auto& replacement=dsRecord(*successor,span);
        const auto& replacementKey=dsField(replacement,"key",span);
        return dsBalance(replacementKey,dsField(replacement,"item",span),left,
                         dsChangeKey(right,replacementKey,{},span),span);
    }
    void dsKeys(const Value& root,const Value* first,const Value* last,std::vector<Value>& keys,SourceSpan span) {
        if(dsLeaf(root,span))return;
        tick(span);
        const auto& fields=dsRecord(root,span);
        const auto& key=dsField(fields,"key",span);
        const auto low=first?dsCompareKey(key,*first,span):1;
        const auto high=last?dsCompareKey(key,*last,span):-1;
        if(low>0)dsKeys(dsField(fields,"left",span),first,last,keys,span);
        if(low>=0&&high<=0){
            if(keys.size()>=std::size_t(DsLimit))fail("R2790","Key output exceeds 16384 entries.",span);
            keys.push_back(key);
        }
        if(high<0)dsKeys(dsField(fields,"right",span),first,last,keys,span);
    }
    I dsKeyCount(const DsKeyed& c,const std::optional<Value>& item,SourceSpan span) const {
        if(!item)return 0;
        if(c.kind=="multimap")return dsReadSequence(*item,span).size;
        if(dsSetKind(c.kind)){
            const auto count=dsInteger(*item,span);
            if(count<1||count>DsLimit||(c.kind!="multiset"&&count!=1))fail("R2790","Invalid set multiplicity.",span);
            return count;
        }
        return 1;
    }
    Value dsCombineSets(DsKeyed current,const DsKeyed& other,const std::string& op,SourceSpan span) {
        if(!dsSetKind(current.kind)||!dsSetKind(other.kind)||(current.kind=="multiset")!=(other.kind=="multiset"))
            fail("R2790","Set operations require compatible sets or multisets.",span);
        if(op!="union"&&op!="intersection"&&op!="difference")fail("R2790","Use union, intersection or difference.",span);
        dsMatch(current.fields.at("key_sample"),other.fields.at("key_sample"),span);
        const auto original=current.fields.at("_storage");
        const auto& otherRoot=other.fields.at("_storage");
        auto& root=current.fields.at("_storage");
        std::vector<Value> keys;
        dsKeys(op=="union"?otherRoot:original,nullptr,nullptr,keys,span);
        for(const auto& key:keys){
            const auto lhs=dsKeyCount(current,dsFindKey(original,key,span),span);
            const auto rhs=dsKeyCount(other,dsFindKey(otherRoot,key,span),span);
            const auto count=op=="union"?std::max(lhs,rhs):op=="intersection"?std::min(lhs,rhs):std::max<I>(0,lhs-rhs);
            if(count==lhs)continue;
            current.size+=(count>0)-(lhs>0);
            if(current.size>DsLimit)fail("R2790","Set capacity is full.",span);
            root=dsChangeKey(root,key,count>0?std::optional<Value>(Value(count)):std::nullopt,span);
        }
        current.fields.at("size")=current.size;
        return makeRecord(std::move(current.fields),span);
    }
    Value dsKeyedOperation(const std::string& name,const std::vector<Value>& a,SourceSpan span) {
        if(name=="keyed"){
            const auto& kind=dsText(a[0],span);
            if(dsSetKind(kind)!=(a.size()==2))fail("R2790","Supply a key prototype for sets and key and value prototypes for maps.",span);
            auto result=makeRecord({{"format",std::string("PentaCore/keyed")},{"kind",kind},{"size",I(0)},
                {"key_sample",a[1]},{"sample",a.back()},{"_storage",I(0)}},span);
            (void)dsReadKeyed(result,span);
            return result;
        }
        auto c=dsReadKeyed(a[0],span);
        if(name=="set_combine")return dsCombineSets(std::move(c),dsReadKeyed(a[1],span),dsText(a[2],span),span);
        auto& root=c.fields.at("_storage");
        const auto& keySample=c.fields.at("key_sample");const auto& sample=c.fields.at("sample");
        if(name=="keyed_keys"||name=="keyed_range"){
            const bool range=name=="keyed_range";
            if(range){
                dsMatch(keySample,a[1],span);dsMatch(keySample,a[2],span);
                if(dsCompareKey(a[1],a[2],span)>0)fail("R2790","The lower key must precede or equal the upper key.",span);
            }
            std::vector<Value> keys;
            dsKeys(root,range?&a[1]:nullptr,range?&a[2]:nullptr,keys,span);
            return dsNewSequence("list",keySample,DsLimit,keys,span);
        }
        const auto& key=a[1];
        dsMatch(keySample,key,span);
        const auto found=dsFindKey(root,key,span);
        const I count=dsKeyCount(c,found,span);
        if(name=="keyed_count")return count;
        if(name=="keyed_contains")return BooleanValue{found.has_value()};
        if(name=="keyed_values"){
            if(found&&c.kind=="multimap")return *found;
            const auto& item=found&&!dsSetKind(c.kind)?*found:key;
            return dsNewSequence("list",sample,DsLimit,std::vector<Value>(static_cast<std::size_t>(count),item),span);
        }
        if(name=="keyed_get"){
            if(!found)fail("R2790","The requested key is absent.",span);
            if(dsSetKind(c.kind))return key;
            return c.kind=="multimap"?dsSequenceCell(dsReadSequence(*found,span),0,span):*found;
        }
        if(name=="keyed_remove"){
            if(!found)return a[0];
            root=dsChangeKey(root,key,{},span);--c.size;
        }else{
            if(!found&&c.size==DsLimit)fail("R2790","Keyed collection capacity is full.",span);
            Value next=I(0);
            if(name=="keyed_add"){
                if(!dsSetKind(c.kind))fail("R2790","keyed_add requires a set or multiset.",span);
                if(c.kind=="multiset"&&count==DsLimit)fail("R2790","Multiset multiplicity is full.",span);
                next=I(c.kind=="multiset"?count+1:1);
            }else{
                if(dsSetKind(c.kind))fail("R2790","keyed_put requires a map or multimap.",span);
                auto item=dsTypedValue(sample,a[2],span);
                next=c.kind=="multimap"?dsSequenceOperation("seq_push",{found?*found:dsNewSequence("list",sample,DsLimit,{},span),std::move(item)},span):std::move(item);
            }
            root=dsChangeKey(root,key,next,span);
            if(!found)++c.size;
        }
        c.fields.at("size")=c.size;
        return makeRecord(std::move(c.fields),span);
    }
