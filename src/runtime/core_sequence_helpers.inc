    using DsFields=std::map<std::string,Value>;
    static constexpr I DsPage=128, DsLimit=DsPage*DsPage;
    const DsFields& dsRecord(const Value& value,SourceSpan span) const {
        const auto* fields=recordFields(value);
        if(!fields)fail("R2790","Expected a data structure record.",span);
        return *fields;
    }
    const Value& dsField(const DsFields& fields,std::string_view name,SourceSpan span) const {
        const auto item=fields.find(std::string(name));
        if(item==fields.end())fail("R2790","Missing structure field "+std::string(name)+".",span);
        return item->second;
    }
    const std::string& dsText(const Value& value,SourceSpan span) const {
        const auto* text=std::get_if<std::string>(&value);
        if(!text)fail("R2790","Expected a string.",span);
        return *text;
    }
    I dsInteger(const Value& value,SourceSpan span) const {
        const auto* number=std::get_if<I>(&value);
        if(!number)fail("R2790","Expected an integer.",span);
        return *number;
    }
    const DsFields& dsExpect(const Value& value,std::string_view format,SourceSpan span) const {
        const auto& fields=dsRecord(value,span);
        if(dsText(dsField(fields,"format",span),span)!=format)
            fail("R2790","The operation requires "+std::string(format)+".",span);
        return fields;
    }
    void dsMatch(const Value& model,const Value& value,SourceSpan span) const {
        if(!sameDataSchema(model,value))fail("R2790","The value differs from the checked prototype type.",span);
    }
    Value dsTypedValue(const Value& model,const Value& value,SourceSpan span) {
        dsMatch(model,value,span);
        const auto* prototype=std::get_if<RecordValue>(&model);
        if(prototype&&(*prototype)->objectFields)
            return convert(value,Type::Record,span,runtimeSchema(model));
        return value;
    }
    static std::string dsCellName(I n){return "i"+std::to_string(n);}
    Value dsCell(const Value& storage,I index,SourceSpan span) const {
        if(index<0||index>=DsLimit)fail("R2790","Structure index out of bounds.",span);
        const auto& pages=dsRecord(storage,span);
        const auto& page=dsRecord(dsField(pages,dsCellName(index/DsPage),span),span);
        return dsField(page,dsCellName(index%DsPage),span);
    }
    Value dsStore(const Value& storage,I index,std::optional<Value> value,SourceSpan span) {
        if(index<0||index>=DsLimit)fail("R2790","Structure index out of bounds.",span);
        DsFields pages=dsRecord(storage,span);
        const auto pageName=dsCellName(index/DsPage), cellName=dsCellName(index%DsPage);
        DsFields page;
        if(const auto at=pages.find(pageName);at!=pages.end())page=dsRecord(at->second,span);
        if(value)page.insert_or_assign(cellName,std::move(*value));else page.erase(cellName);
        if(page.empty())pages.erase(pageName);else pages.insert_or_assign(pageName,makeRecord(std::move(page),span));
        return makeRecord(std::move(pages),span);
    }
    Value dsPacked(const std::vector<Value>& values,SourceSpan span) {
        if(values.size()>std::size_t(DsLimit))fail("R2790","Structure exceeds 16384 entries.",span);
        DsFields pages;
        for(std::size_t start=0;start<values.size();start+=DsPage){
            DsFields page;
            for(std::size_t cell=0;cell<std::min<std::size_t>(DsPage,values.size()-start);++cell){
                tick(span);page.emplace(dsCellName(static_cast<I>(cell)),values[start+cell]);
            }
            pages.emplace(dsCellName(static_cast<I>(start/DsPage)),makeRecord(std::move(page),span));
        }
        return makeRecord(std::move(pages),span);
    }
    Value dsNewSequence(std::string kind,Value sample,I cap,const std::vector<Value>& entries,SourceSpan span) {
        if(cap<1||cap>DsLimit||entries.size()>std::size_t(cap))fail("R2790","Invalid sequence capacity or length.",span);
        return makeRecord({{"format",std::string("PentaCore/sequence")},{"kind",std::move(kind)},
            {"sample",std::move(sample)},{"size",I(entries.size())},{"capacity",cap},{"head",I(0)},
            {"serial",I(0)},{"_storage",dsPacked(entries,span)}},span);
    }
    void dsCheckByte(const Value& value,SourceSpan span) const {
        const auto byte=dsInteger(value,span);
        if(byte<0||byte>255)fail("R2790","Byte values must be integers in 0..255.",span);
    }
    struct DsSequence {
        DsFields fields;
        std::string kind;
        I size,cap,head,serial;
    };
    DsSequence dsReadSequence(const Value& value,SourceSpan span) const {
        const auto& f=dsExpect(value,"PentaCore/sequence",span);
        DsSequence s{f,dsText(dsField(f,"kind",span),span),dsInteger(dsField(f,"size",span),span),
            dsInteger(dsField(f,"capacity",span),span),dsInteger(dsField(f,"head",span),span),
            dsInteger(dsField(f,"serial",span),span)};
        if(s.cap<1||s.cap>DsLimit||s.size<0||s.size>s.cap||s.head<0||s.head>=s.cap||s.serial<0||
           (s.kind!="list"&&s.kind!="array"&&s.kind!="stack"&&s.kind!="queue"&&s.kind!="deque"&&
            s.kind!="priority_queue"&&s.kind!="ring"&&s.kind!="bytes")||
           (s.kind=="array"&&(s.size!=s.cap||s.head!=0))||(s.kind=="priority_queue"&&s.head!=0))
            fail("R2790","Invalid sequence descriptor.",span);
        (void)dsField(f,"sample",span);
        (void)dsRecord(dsField(f,"_storage",span),span);
        return s;
    }
    Value dsSequenceCell(const DsSequence& s,I index,SourceSpan span,bool unwrap=true) const {
        if(index<0||index>=s.size)fail("R2790","Sequence index out of bounds or sequence is empty.",span);
        auto item=dsCell(s.fields.at("_storage"),(s.head+index)%s.cap,span);
        if(s.kind=="priority_queue"&&unwrap)return dsField(dsRecord(item,span),"value",span);
        return item;
    }
    bool dsPriorityBefore(const Value& a,const Value& b,SourceSpan span) {
        const auto& x=dsRecord(a,span);const auto& y=dsRecord(b,span);
        const double px=real(dsField(x,"priority",span),span),py=real(dsField(y,"priority",span),span);
        if(!std::isfinite(px)||!std::isfinite(py))fail("R2790","Priority must be finite.",span);
        return px<py||(px==py&&dsInteger(dsField(x,"order",span),span)<dsInteger(dsField(y,"order",span),span));
    }
    void dsSwapSequence(DsSequence& s,I first,I second,SourceSpan span) {
        auto a=dsSequenceCell(s,first,span,false),b=dsSequenceCell(s,second,span,false);
        auto& storage=s.fields.at("_storage");
        storage=dsStore(storage,first,std::move(b),span);
        storage=dsStore(storage,second,std::move(a),span);
    }
    Value dsCommitSequence(DsSequence s,SourceSpan span) {
        s.fields.at("size")=s.size;s.fields.at("head")=s.head;s.fields.at("serial")=s.serial;
        return makeRecord(std::move(s.fields),span);
    }
    Value dsSequenceOperation(const std::string& name,const std::vector<Value>& a,SourceSpan span) {
        if(name=="sequence"){
            const auto kind=dsText(a[0],span);
            if((kind=="array"||kind=="ring")&&a.size()!=3)fail("R2790","Fixed arrays and rings require a capacity.",span);
            if(kind=="bytes")dsCheckByte(a[1],span);
            const auto cap=a.size()==3?dsInteger(a[2],span):DsLimit;
            if(cap<=0||cap>DsLimit)fail("R2790","Sequence capacity must be in 1..16384.",span);
            const auto count=kind=="array"?cap:I(0);
            auto result=dsNewSequence(kind,a[1],cap,std::vector<Value>(static_cast<std::size_t>(count),a[1]),span);
            (void)dsReadSequence(result,span);
            return result;
        }
        if(name=="bytes_from_hex"){
            const auto& string=dsText(a[0],span);
            if(string.size()>2*std::size_t(DsLimit)||string.size()%2!=0)fail("R2790","Hex bytes need up to 16384 two-digit pairs.",span);
            auto nibble=[](char c)->I{if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;};
            std::vector<Value> bytes;
            bytes.reserve(string.size()/2);
            for(std::size_t p=0;p<string.size();p+=2){
                const auto hi=nibble(string[p]),lo=nibble(string[p+1]);
                if(hi<0||lo<0)fail("R2790","Invalid hexadecimal byte.",span);
                bytes.emplace_back(16*hi+lo);
            }
            return dsNewSequence("bytes",I(0),DsLimit,bytes,span);
        }
        auto s=dsReadSequence(a[0],span);
        if(name=="seq_size")return s.size;
        if(name=="seq_get"){
            const auto index=dsInteger(a[1],span);
            if(index<1||index>s.size)fail("R2790","Sequence index must be in 1..size.",span);
            return dsSequenceCell(s,index-1,span);
        }
        if(name=="seq_peek")return dsSequenceCell(s,s.kind=="stack"?s.size-1:0,span);
        if(name=="bytes_hex"){
            if(s.kind!="bytes")fail("R2790","bytes_hex requires a byte buffer.",span);
            constexpr auto digits="0123456789abcdef";
            std::string result;
            result.reserve(2*static_cast<std::size_t>(s.size));
            for(I i=0;i<s.size;++i){
                tick(span);const auto item=dsSequenceCell(s,i,span);
                dsCheckByte(item,span);const auto v=dsInteger(item,span);
                result+=digits[v/16];result+=digits[v%16];
            }
            return result;
        }
        auto& storage=s.fields.at("_storage");
        if(name=="seq_set"){
            const auto index=dsInteger(a[1],span);
            if(s.kind=="priority_queue"||index<1||index>s.size)fail("R2790","Invalid writable sequence index or priority queue.",span);
            auto item=dsTypedValue(s.fields.at("sample"),a[2],span);
            if(s.kind=="bytes")dsCheckByte(item,span);
            storage=dsStore(storage,(s.head+index-1)%s.cap,std::move(item),span);
        }else if(name=="seq_push"||name=="seq_push_front"){
            const bool front=name=="seq_push_front",heap=s.kind=="priority_queue";
            if(s.kind=="array"||(front&&s.kind!="deque"&&s.kind!="list")||heap!=(a.size()==3))
                fail("R2790","Use the insertion operation appropriate to this sequence and provide priority only for a priority queue.",span);
            auto value=dsTypedValue(s.fields.at("sample"),a[1],span);
            if(s.kind=="bytes")dsCheckByte(value,span);
            if(s.size==s.cap){
                if(s.kind!="ring")fail("R2790","Sequence capacity is full.",span);
                storage=dsStore(storage,s.head,std::move(value),span);s.head=(s.head+1)%s.cap;
            }else if(heap){
                const double priority=real(a[2],span);
                if(!std::isfinite(priority)||s.serial==std::numeric_limits<I>::max())fail("R2790","Invalid priority or exhausted insertion order.",span);
                auto item=makeRecord({{"value",std::move(value)},{"priority",priority},{"order",s.serial++}},span);
                I child=s.size++;
                storage=dsStore(storage,child,std::move(item),span);
                while(child>0){
                    tick(span);const auto parent=(child-1)/2;
                    if(!dsPriorityBefore(dsSequenceCell(s,child,span,false),dsSequenceCell(s,parent,span,false),span))break;
                    dsSwapSequence(s,child,parent,span);child=parent;
                }
            }else{
                if(front)s.head=(s.head+s.cap-1)%s.cap;
                const auto index=front?s.head:(s.head+s.size)%s.cap;
                storage=dsStore(storage,index,std::move(value),span);++s.size;
            }
        }else{
            if(s.size==0||s.kind=="array")fail("R2790","Cannot remove from an empty or fixed-size sequence.",span);
            if(name=="seq_pop_back"&&s.kind!="list"&&s.kind!="deque")
                fail("R2790","seq_pop_back requires a list or deque.",span);
            if(s.kind=="priority_queue"){
                auto last=dsSequenceCell(s,s.size-1,span,false);
                storage=dsStore(storage,--s.size,{},span);
                if(s.size>0)storage=dsStore(storage,0,std::move(last),span);
                I parent=0;
                while(2*parent+1<s.size){
                    tick(span);I child=2*parent+1;
                    if(child+1<s.size&&dsPriorityBefore(dsSequenceCell(s,child+1,span,false),dsSequenceCell(s,child,span,false),span))++child;
                    if(!dsPriorityBefore(dsSequenceCell(s,child,span,false),dsSequenceCell(s,parent,span,false),span))break;
                    dsSwapSequence(s,parent,child,span);parent=child;
                }
            }else{
                const bool back=s.kind=="stack"||s.kind=="list"||s.kind=="bytes"||name=="seq_pop_back";
                const auto index=back?(s.head+s.size-1)%s.cap:s.head;
                storage=dsStore(storage,index,{},span);
                if(!back)s.head=(s.head+1)%s.cap;
                --s.size;
            }
        }
        return dsCommitSequence(std::move(s),span);
    }
