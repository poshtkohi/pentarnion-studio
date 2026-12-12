    static constexpr std::size_t specialEntries=16384;
    static constexpr std::size_t specialTextBytes=256*1024;
    using SpecialFields=std::map<std::string,Value>;

    const Value& specialField(const SpecialFields& fields,const char* key,SourceSpan span) {
        const auto found=fields.find(key);
        if(found==fields.end())fail("R2821","A stored data structure is missing a field.",span);
        return found->second;
    }
    const std::string& specialText(const Value& value,SourceSpan span) {
        const auto* text=std::get_if<std::string>(&value);
        if(!text)fail("R2821","Expected text for this data structure.",span);
        return *text;
    }
    std::size_t specialSize(const Value& value,std::size_t minimum,std::size_t maximum,SourceSpan span) {
        const auto* number=std::get_if<I>(&value);
        if(!number||*number<0||static_cast<std::uint64_t>(*number)<minimum||static_cast<std::uint64_t>(*number)>maximum)
            fail("R2821","A data structure index or size is outside its allowed range.",span);
        return static_cast<std::size_t>(*number);
    }
    std::size_t specialIndex(double value,std::size_t minimum,std::size_t maximum,SourceSpan span) {
        if(!std::isfinite(value)||value!=std::floor(value)||value<static_cast<double>(minimum)||value>static_cast<double>(maximum))
            fail("R2821","A numeric ID must be a whole number in the allowed range.",span);
        return static_cast<std::size_t>(value);
    }
    bool specialBoolean(const Value& value,SourceSpan span) {
        if(const auto* flag=std::get_if<BooleanValue>(&value))return flag->value;
        if(const auto* flag=std::get_if<I>(&value);flag&&(*flag==0||*flag==1))return *flag==1;
        fail("R2821","A Boolean data structure value must be true, false, 0 or 1.",span);
    }
    const SpecialFields& specialRecord(const Value& value,std::string_view format,SourceSpan span) {
        const auto* fields=recordFields(value);
        if(!fields||specialText(specialField(*fields,"format",span),span)!=format)
            fail("R2821","The supplied record is not the requested data structure.",span);
        return *fields;
    }
    Value specialOutput(std::string format,SpecialFields fields,SourceSpan span) {
        fields.emplace("format",std::move(format));
        return makeRecord(std::move(fields),span);
    }
    std::vector<double> specialVector(const Value& value,SourceSpan span,std::size_t limit=specialEntries+1) {
        const auto view=numericVector(value,span);
        if(view.size()>limit)fail("R2821","The vector exceeds the data structure entry limit.",span);
        return view;
    }
    Value specialVectorResult(const std::vector<double>& values,SourceSpan span) {
        return numericResult(values,values.size(),1,1,span);
    }
    std::vector<double> specialIds(const std::vector<std::size_t>& ids) {
        return {ids.begin(),ids.end()};
    }
    std::vector<std::size_t> specialIntegerVector(const Value& value,std::size_t minimum,std::size_t maximum,SourceSpan span) {
        const auto contents=specialVector(value,span);
        std::vector<std::size_t> entries;
        entries.reserve(contents.size());
        for(const auto number:contents)entries.push_back(specialIndex(number,minimum,maximum,span));
        return entries;
    }

    // Packed strings store byte offsets and allow arbitrary embedded whitespace.
    struct SpecialPackedText {
        std::string data;
        std::vector<std::size_t> offsets{0};
        [[nodiscard]] std::size_t size() const {return offsets.size()-1;}
        [[nodiscard]] std::string_view at(std::size_t n) const {
            return std::string_view(data).substr(offsets[n],offsets[n+1]-offsets[n]);
        }
    };
    void specialAppendText(SpecialPackedText& text,std::string_view data,SourceSpan span) {
        if(data.size()>specialTextBytes-text.data.size())fail("R2821","Packed text exceeds 256 KiB.",span);
        text.data.append(data);
        text.offsets.push_back(text.data.size());
    }
    SpecialPackedText specialReadText(const SpecialFields& fields,SourceSpan span) {
        const auto& text=specialText(specialField(fields,"text",span),span);
        if(text.size()>specialTextBytes)fail("R2821","Packed text exceeds 256 KiB.",span);
        auto offsets=specialIntegerVector(specialField(fields,"offsets",span),0,text.size(),span);
        if(offsets.empty()||offsets.front()!=0||offsets.back()!=text.size()||!std::is_sorted(offsets.begin(),offsets.end()))
            fail("R2821","Invalid packed text offsets.",span);
        return {text,std::move(offsets)};
    }
    I specialReadInteger(std::string_view text,SourceSpan span) {
        I result=0;
        const auto end=text.data()+text.size();
        const auto converted=std::from_chars(text.data(),end,result);
        if(converted.ec!=std::errc{}||converted.ptr!=end)
            fail("R2821","Invalid exact integer stored in a table column.",span);
        return result;
    }

    enum class SpecialColumnKind {Real,Integer,Boolean,String,Pentarnion};
    struct SpecialColumn {
        SpecialColumnKind kind;
        std::vector<double> missing,numeric;
        SpecialPackedText text;
    };
    SpecialColumnKind specialColumnKind(std::string_view name,SourceSpan span) {
        if(name=="real")return SpecialColumnKind::Real;
        if(name=="integer")return SpecialColumnKind::Integer;
        if(name=="boolean")return SpecialColumnKind::Boolean;
        if(name=="string")return SpecialColumnKind::String;
        if(name=="pentarnion")return SpecialColumnKind::Pentarnion;
        fail("R2821","Supported table column types are real, integer, boolean, string and pentarnion.",span);
    }
    const char* specialColumnType(SpecialColumnKind kind) {
        switch(kind){
        case SpecialColumnKind::Real:return "real";
        case SpecialColumnKind::Integer:return "integer";
        case SpecialColumnKind::Boolean:return "boolean";
        case SpecialColumnKind::String:return "string";
        case SpecialColumnKind::Pentarnion:return "pentarnion";
        }
        return "";
    }
    std::size_t specialColumnWidth(SpecialColumnKind kind) {
        if(kind==SpecialColumnKind::Integer||kind==SpecialColumnKind::String)return 0;
        return kind==SpecialColumnKind::Pentarnion?5:1;
    }
    void specialCheckPentarnionColumn(const Value& value,SourceSpan span) {
        const auto* matrix=std::get_if<MatrixValue>(&value);
        if(!matrix)fail("R2821","A Pentarnion column must contain a Pentarnion matrix.",span);
        for(const auto& element:(*matrix)->values){
            tick(span);
            if(element.context().gamma()!=context_.gamma())
                fail("R2821","A Pentarnion column cannot change its algebra parameter.",span);
        }
    }
    SpecialColumn specialReadColumn(const Value& value,SourceSpan span) {
        const auto& fields=specialRecord(value,"PentaStructure/TableColumn-v1",span);
        SpecialColumn column{specialColumnKind(specialText(specialField(fields,"type",span),span),span),{},{},{}};
        const auto rows=specialSize(specialField(fields,"rows",span),0,specialEntries,span);
        column.missing=specialVector(specialField(fields,"mask",span),span);
        if(column.missing.size()!=rows)fail("R2821","Table mask shape does not match the column.",span);
        for(const auto mask:column.missing)specialIndex(mask,0,1,span);
        const auto width=specialColumnWidth(column.kind);
        if(width){
            const auto& storage=specialField(fields,"data",span);
            auto data=numericArray(storage,span);
            if(data.rows!=rows||data.columns!=1||data.components!=width)
                fail("R2821","Table numeric storage has an invalid shape or entry kind.",span);
            if(column.kind==SpecialColumnKind::Boolean)
                for(const auto bit:data.values)specialIndex(bit,0,1,span);
            else if(column.kind==SpecialColumnKind::Pentarnion){
                if(real(specialField(fields,"gamma",span),span)!=context_.gamma())
                    fail("R2821","A Pentarnion column cannot change its algebra parameter.",span);
                specialCheckPentarnionColumn(storage,span);
            }
            column.numeric=std::move(data.values);
        }else {
            column.text=specialReadText(fields,span);
            if(column.text.size()!=rows)fail("R2821","Table text storage does not match the column.",span);
            if(column.kind==SpecialColumnKind::Integer)
                for(std::size_t n=0;n<rows;++n){tick(span);(void)specialReadInteger(column.text.at(n),span);}
        }
        return column;
    }
    Value specialColumnResult(const SpecialColumn& column,SourceSpan span) {
        SpecialFields fields{{"type",std::string(specialColumnType(column.kind))},{"rows",I(column.missing.size())},
            {"mask",specialVectorResult(column.missing,span)}};
        const auto width=specialColumnWidth(column.kind);
        if(width)fields.emplace("data",numericResult(column.numeric,column.missing.size(),1,width,span));
        else {
            fields.emplace("text",column.text.data);
            fields.emplace("offsets",specialVectorResult(specialIds(column.text.offsets),span));
        }
        if(column.kind==SpecialColumnKind::Pentarnion)fields.emplace("gamma",context_.gamma());
        return specialOutput("PentaStructure/TableColumn-v1",std::move(fields),span);
    }
    void specialColumnAppend(SpecialColumn& column,const Value& value,SourceSpan span) {
        tick(span);
        switch(column.kind){
        case SpecialColumnKind::String:
            specialAppendText(column.text,specialText(value,span),span);break;
        case SpecialColumnKind::Integer:
            if(const auto* number=std::get_if<I>(&value))
                specialAppendText(column.text,std::to_string(*number),span);
            else fail("R2821","Supply an integer value for the integer column.",span);
            break;
        case SpecialColumnKind::Real:
            if(!std::holds_alternative<I>(value)&&!std::holds_alternative<double>(value))
                fail("R2821","Supply a real number for the real column.",span);
            column.numeric.push_back(real(value,span));break;
        case SpecialColumnKind::Boolean:
            column.numeric.push_back(specialBoolean(value,span)?1.0:0.0);break;
        case SpecialColumnKind::Pentarnion: {
            if(!std::holds_alternative<P>(value)&&!std::holds_alternative<I>(value)&&!std::holds_alternative<double>(value))
                fail("R2821","Supply a real or Pentarnion entry for the Pentarnion column.",span);
            const auto entry=element(value,span);
            if(entry.context().gamma()!=context_.gamma())
                fail("R2821","A Pentarnion column cannot change its algebra parameter.",span);
            column.numeric.insert(column.numeric.end(),entry.coefficients().begin(),entry.coefficients().end());
            break;
        }}
    }
    SpecialColumn specialMakeColumn(const std::vector<Value>& args,SourceSpan span) {
        SpecialColumn column{specialColumnKind(specialText(args[0],span),span),{},{},{}};
        const auto& value=args[1];
        std::size_t count=1;
        if(const auto* tuple=std::get_if<TupleValue>(&value)){
            count=(*tuple)->values.size();
            for(const auto& cell:(*tuple)->values)specialColumnAppend(column,cell,span);
        }else if(std::holds_alternative<MatrixValue>(value)||rangeValue(value)){
            const auto array=numericArray(value,span);
            count=array.rows*array.columns;
            if((array.rows>1&&array.columns>1)||count>specialEntries||
                (array.components!=1&&column.kind!=SpecialColumnKind::Pentarnion)||
                column.kind==SpecialColumnKind::String)
                fail("R2821","A table column requires a vector of the selected type.",span);
            if(column.kind==SpecialColumnKind::Integer||column.kind==SpecialColumnKind::Boolean){
                for(const auto number:array.values){
                    tick(span);
                    // Matrices have binary64 entries. Use integer literals in a tuple for larger exact values.
                    if(number!=std::floor(number)||std::abs(number)>9007199254740991.0)
                        fail("R2821","Use a tuple of integer values beyond the exact matrix integer range.",span);
                    specialColumnAppend(column,I(number),span);
                }
            }else if(array.components==5||column.kind==SpecialColumnKind::Real){
                if(array.components==5)specialCheckPentarnionColumn(value,span);
                column.numeric=array.values;
            }
            else for(const auto number:array.values)specialColumnAppend(column,number,span);
        }else specialColumnAppend(column,value,span);
        column.missing.assign(count,0);
        if(args.size()==3){
            column.missing=specialVector(args[2],span);
            if(column.missing.size()!=count)fail("R2821","Supply one missing-mask flag per table row.",span);
            for(const auto mask:column.missing)specialIndex(mask,0,1,span);
        }
        return column;
    }
    const SpecialFields& specialTableData(const Value& object,std::size_t& rows,SourceSpan span) {
        const auto& table=specialRecord(object,"PentaStructure/Table-v1",span);
        rows=specialSize(specialField(table,"rows",span),0,specialEntries,span);
        const auto count=specialSize(specialField(table,"columns",span),1,64,span);
        const auto* columns=recordFields(specialField(table,"columns_data",span));
        if(!columns||columns->size()!=count)fail("R2821","Invalid stored table columns.",span);
        return *columns;
    }
    Value specialTableResult(SpecialFields columns,std::size_t rows,SourceSpan span) {
        const auto count=columns.size();
        return specialOutput("PentaStructure/Table-v1",{{"rows",I(rows)},{"columns",I(count)},
            {"columns_data",makeRecord(std::move(columns),span)}},span);
    }
    void specialCopyColumnCell(SpecialColumn& destination,const SpecialColumn& source,std::size_t row,SourceSpan span) {
        tick(span);
        destination.missing.push_back(source.missing[row]);
        const auto width=specialColumnWidth(source.kind);
        if(width){
            const auto begin=source.numeric.begin()+static_cast<std::ptrdiff_t>(row*width);
            destination.numeric.insert(destination.numeric.end(),begin,begin+static_cast<std::ptrdiff_t>(width));
        }else specialAppendText(destination.text,source.text.at(row),span);
    }
    Value specialTableCall(std::string_view name,const std::vector<Value>& args,SourceSpan span) {
        if(name=="table_column")return specialColumnResult(specialMakeColumn(args,span),span);
        if(name=="table_create"){
            const auto* columns=recordFields(args[0]);
            if(!columns||columns->empty()||columns->size()>64)fail("R2821","Supply 1 to 64 named typed columns.",span);
            std::optional<std::size_t> rows;
            for(const auto& [key,value]:*columns){
                (void)key;
                const auto column=specialReadColumn(value,span);
                if(rows&&*rows!=column.missing.size())fail("R2821","All table columns must have the same number of rows.",span);
                rows=column.missing.size();
            }
            return specialTableResult(*columns,*rows,span);
        }
        std::size_t rows=0;
        const auto& columns=specialTableData(args[0],rows,span);
        if(name=="table_rows"){
            const auto selection=specialIntegerVector(args[1],1,rows,span);
            if(selection.size()>specialEntries)fail("R2821","The selected table exceeds the row limit.",span);
            SpecialFields result;
            for(const auto& [key,value]:columns){
                const auto source=specialReadColumn(value,span);
                if(source.missing.size()!=rows)fail("R2821","Invalid stored table row count.",span);
                SpecialColumn target{source.kind,{},{},{}};
                for(const auto row:selection)specialCopyColumnCell(target,source,row-1,span);
                result.emplace(key,specialColumnResult(target,span));
            }
            return specialTableResult(std::move(result),selection.size(),span);
        }
        const auto found=columns.find(specialText(args[1],span));
        if(found==columns.end())fail("R2821","No table column has that name.",span);
        const auto row=specialSize(args[2],1,rows,span)-1;
        auto column=specialReadColumn(found->second,span);
        if(column.missing.size()!=rows)fail("R2821","Invalid stored table row count.",span);
        if(name=="table_get"){
            const auto missing=column.missing[row]!=0;
            SpecialFields result{{"type",std::string(specialColumnType(column.kind))},{"missing",BooleanValue{missing}},
                {"real_value",0.0},{"integer_value",I(0)},{"boolean_value",BooleanValue{false}},
                {"text_value",std::string()},{"pentarnion_value",P(context_,algebra::Coefficients{})}};
            if(!missing)switch(column.kind){
            case SpecialColumnKind::Real:result["real_value"]=column.numeric[row];break;
            case SpecialColumnKind::Integer:result["integer_value"]=specialReadInteger(column.text.at(row),span);break;
            case SpecialColumnKind::Boolean:result["boolean_value"]=BooleanValue{column.numeric[row]!=0};break;
            case SpecialColumnKind::String:result["text_value"]=std::string(column.text.at(row));break;
            case SpecialColumnKind::Pentarnion:{
                algebra::Coefficients coefficients{};
                std::copy_n(column.numeric.begin()+static_cast<std::ptrdiff_t>(row*5),5,coefficients.begin());
                result["pentarnion_value"]=P(context_,coefficients);
                break;
            }}
            return specialOutput("PentaStructure/TableCell-v1",std::move(result),span);
        }
        SpecialColumn replacement{column.kind,{},{},{}};
        specialColumnAppend(replacement,args[3],span);
        column.missing[row]=args.size()==5&&specialBoolean(args[4],span)?1:0;
        const auto width=specialColumnWidth(column.kind);
        if(width)std::copy(replacement.numeric.begin(),replacement.numeric.end(),column.numeric.begin()+static_cast<std::ptrdiff_t>(row*width));
        else {
            SpecialPackedText updated;
            for(std::size_t n=0;n<rows;++n){
                tick(span);
                specialAppendText(updated,n==row?replacement.text.at(0):column.text.at(n),span);
            }
            column.text=std::move(updated);
        }
        auto updated=columns;
        updated.insert_or_assign(found->first,specialColumnResult(column,span));
        return specialTableResult(std::move(updated),rows,span);
    }

    struct SpecialTree {
        std::vector<std::size_t> parents;
        std::vector<double> values;
        std::vector<std::vector<std::size_t>> children;
        std::size_t root=0;
    };
    SpecialTree specialBuildTree(std::vector<std::size_t> parents,std::vector<double> values,SourceSpan span) {
        const auto size=parents.size();
        if(size==0||size>specialEntries||values.size()!=size)
            fail("R2821","A tree requires 1 to 16384 nodes and one value per node.",span);
        SpecialTree tree{std::move(parents),std::move(values),std::vector<std::vector<std::size_t>>(size+1),0};
        for(std::size_t n=1;n<=size;++n){
            tick(span);
            const auto parent=tree.parents[n-1];
            if(parent>size||parent==n)fail("R2821","A tree parent must refer to another node or be zero.",span);
            tree.children[parent].push_back(n);
        }
        if(tree.children[0].size()!=1)fail("R2821","A tree requires exactly one root with parent zero.",span);
        tree.root=tree.children[0].front();
        std::vector<std::size_t> pending{tree.root};
        for(std::size_t current=0;current<pending.size();++current){
            tick(span);
            const auto& children=tree.children[pending[current]];
            pending.insert(pending.end(),children.begin(),children.end());
        }
        if(pending.size()!=size)fail("R2821","The tree parents form a cycle or disconnected nodes.",span);
        return tree;
    }
    Value specialTreeResult(const SpecialTree& tree,SourceSpan span) {
        return specialOutput("PentaStructure/Tree-v1",{{"size",I(tree.parents.size())},{"root",I(tree.root)},
            {"parents",specialVectorResult(specialIds(tree.parents),span)},{"values",specialVectorResult(tree.values,span)}},span);
    }
    Value specialTreeCall(std::string_view name,const std::vector<Value>& args,SourceSpan span) {
        if(name=="tree_create"){
            auto parents=specialIntegerVector(args[0],0,specialEntries,span);
            std::vector<double> values(parents.size());
            if(args.size()==2)values=specialVector(args[1],span);
            else std::iota(values.begin(),values.end(),1.0);
            return specialTreeResult(specialBuildTree(std::move(parents),std::move(values),span),span);
        }
        const auto& fields=specialRecord(args[0],"PentaStructure/Tree-v1",span);
        auto parents=specialIntegerVector(specialField(fields,"parents",span),0,specialEntries,span);
        auto values=specialVector(specialField(fields,"values",span),span);
        auto tree=specialBuildTree(std::move(parents),std::move(values),span);
        const auto node=specialSize(args[1],1,tree.parents.size(),span);
        if(name=="tree_parent")return I(tree.parents[node-1]);
        if(name=="tree_value")return tree.values[node-1];
        if(name=="tree_children")return specialVectorResult(specialIds(tree.children[node]),span);
        if(name=="tree_subtree"){
            std::vector<std::size_t> stack{node};
            std::vector<double> visited;
            while(!stack.empty()){
                tick(span);
                const auto next=stack.back();
                stack.pop_back();
                visited.push_back(static_cast<double>(next));
                const auto& children=tree.children[next];
                stack.insert(stack.end(),children.rbegin(),children.rend());
            }
            return specialVectorResult(visited,span);
        }
        if(name=="tree_set_value"){
            tree.values[node-1]=real(args[2],span);
            return specialTreeResult(tree,span);
        }
        if(name=="tree_add"){
            tree.parents.push_back(node);
            tree.values.push_back(args.size()==3?real(args[2],span):static_cast<double>(tree.parents.size()));
        }else tree.parents[node-1]=specialSize(args[2],1,tree.parents.size(),span);
        return specialTreeResult(specialBuildTree(std::move(tree.parents),std::move(tree.values),span),span);
    }

    struct SpecialTrieNode {
        std::map<unsigned char,std::size_t> children;
        bool terminal=false;
    };
    using SpecialTrie=std::vector<SpecialTrieNode>;
    SpecialTrie specialReadTrie(const Value& object,SourceSpan span) {
        const auto& fields=specialRecord(object,"PentaStructure/Trie-v1",span);
        const auto packed=numericArray(specialField(fields,"nodes",span),span);
        if(packed.rows==0||packed.rows>specialEntries||packed.columns!=3||packed.components!=1)
            fail("R2821","Invalid stored trie nodes.",span);
        SpecialTrie trie(packed.rows);
        std::vector<std::size_t> depth(packed.rows,0);
        if(packed.values[0]!=0||packed.values[1]!=0)fail("R2821","Invalid trie root.",span);
        trie[0].terminal=specialIndex(packed.values[2],0,1,span)!=0;
        for(std::size_t n=1;n<trie.size();++n){
            tick(span);
            const auto parent=specialIndex(packed.values[3*n],0,n-1,span);
            depth[n]=depth[parent]+1;
            if(depth[n]>1024)fail("R2821","A stored trie key exceeds 1024 UTF-8 bytes.",span);
            const auto letter=static_cast<unsigned char>(specialIndex(packed.values[3*n+1],0,255,span));
            if(!trie[parent].children.emplace(letter,n).second)fail("R2821","Duplicate stored trie edge.",span);
            trie[n].terminal=specialIndex(packed.values[3*n+2],0,1,span)!=0;
        }
        return trie;
    }
    Value specialTrieResult(const SpecialTrie& trie,SourceSpan span) {
        std::vector<double> packed{0,0,trie.front().terminal?1.0:0.0};
        std::vector<std::size_t> order{0};
        std::size_t count=0;
        for(std::size_t parent=0;parent<order.size();++parent){
            tick(span);
            const auto& node=trie[order[parent]];
            if(node.terminal)++count;
            for(const auto& [letter,next]:node.children){
                packed.insert(packed.end(),{static_cast<double>(parent),static_cast<double>(letter),trie[next].terminal?1.0:0.0});
                order.push_back(next);
            }
        }
        return specialOutput("PentaStructure/Trie-v1",{{"size",I(count)},{"nodes",numericResult(packed,order.size(),3,1,span)}},span);
    }
    Value specialTrieCall(std::string_view name,const std::vector<Value>& args,SourceSpan span) {
        if(name=="trie_create")return specialTrieResult(SpecialTrie(1),span);
        if(name=="trie_key"){
            const auto& fields=specialRecord(args[0],"PentaStructure/TrieKeys-v1",span);
            const auto text=specialReadText(fields,span);
            return std::string(text.at(specialSize(args[1],1,text.size(),span)-1));
        }
        auto trie=specialReadTrie(args[0],span);
        const auto& key=specialText(args[1],span);
        if(key.size()>1024)fail("R2821","A trie key or prefix exceeds 1024 UTF-8 bytes.",span);
        std::vector<std::size_t> path{0};
        bool found=true;
        for(const unsigned char letter:key){
            tick(span);
            auto& children=trie[path.back()].children;
            const auto edge=children.find(letter);
            if(edge!=children.end())path.push_back(edge->second);
            else if(name=="trie_insert"){
                if(trie.size()>=specialEntries)fail("R2821","Trie exceeds its 16384-node limit.",span);
                const auto target=trie.size();
                children.emplace(letter,target);
                trie.emplace_back();
                path.push_back(target);
            }else{found=false;break;}
        }
        if(name=="trie_contains")return BooleanValue{found&&trie[path.back()].terminal};
        if(name=="trie_insert"){
            trie[path.back()].terminal=true;
            return specialTrieResult(trie,span);
        }
        if(name=="trie_remove"){
            if(!found||!trie[path.back()].terminal)return args[0];
            trie[path.back()].terminal=false;
            for(std::size_t depth=key.size();depth>0;--depth){
                const auto& node=trie[path[depth]];
                if(node.terminal||!node.children.empty())break;
                trie[path[depth-1]].children.erase(static_cast<unsigned char>(key[depth-1]));
            }
            return specialTrieResult(trie,span);
        }
        const auto limit=args.size()==3?specialSize(args[2],1,256,span):std::size_t(256);
        SpecialPackedText text;
        bool truncated=false;
        std::vector<std::pair<std::size_t,std::string>> pending;
        if(found)pending.emplace_back(path.back(),key);
        while(!pending.empty()){
            tick(span);
            auto entry=std::move(pending.back());
            pending.pop_back();
            const auto& node=trie[entry.first];
            if(node.terminal){
                if(text.size()==limit||entry.second.size()>specialTextBytes-text.data.size()){truncated=true;break;}
                specialAppendText(text,entry.second,span);
            }
            for(auto edge=node.children.rbegin();edge!=node.children.rend();++edge)
                pending.emplace_back(edge->second,entry.second+static_cast<char>(edge->first));
        }
        return specialOutput("PentaStructure/TrieKeys-v1",{{"count",I(text.size())},{"truncated",BooleanValue{truncated}},
            {"text",std::move(text.data)},{"offsets",specialVectorResult(specialIds(text.offsets),span)}},span);
    }

    static constexpr std::size_t specialStableId=1000000000;
    struct SpecialInterval {
        double lower,upper,maxUpper;
        std::size_t id;
    };
    double specialIntervalAugment(std::vector<SpecialInterval>& entries,std::size_t begin,std::size_t end,SourceSpan span) {
        if(begin==end)return -std::numeric_limits<double>::infinity();
        tick(span);
        const auto middle=begin+(end-begin)/2;
        auto& interval=entries[middle];
        interval.maxUpper=std::max({interval.upper,specialIntervalAugment(entries,begin,middle,span),
            specialIntervalAugment(entries,middle+1,end,span)});
        return interval.maxUpper;
    }
    void specialIntervalSearch(const std::vector<SpecialInterval>& entries,std::size_t begin,std::size_t end,
                               double lower,double upper,std::vector<std::size_t>& ids,SourceSpan span) {
        if(begin==end)return;
        tick(span);
        const auto middle=begin+(end-begin)/2;
        const auto& interval=entries[middle];
        if(interval.maxUpper<lower||entries[begin].lower>upper)return;
        if(interval.lower<=upper&&interval.upper>=lower)ids.push_back(interval.id);
        specialIntervalSearch(entries,begin,middle,lower,upper,ids,span);
        specialIntervalSearch(entries,middle+1,end,lower,upper,ids,span);
    }
    Value specialIntervalResult(const std::vector<SpecialInterval>& entries,std::size_t last,SourceSpan span) {
        std::vector<double> packed;
        packed.reserve(entries.size()*3);
        for(const auto& interval:entries)packed.insert(packed.end(),{interval.lower,interval.upper,static_cast<double>(interval.id)});
        return specialOutput("PentaStructure/IntervalIndex-v1",{{"size",I(entries.size())},{"last_id",I(last)},
            {"intervals",numericResult(packed,entries.size(),3,1,span)}},span);
    }
    Value specialIntervalCall(std::string_view name,const std::vector<Value>& args,SourceSpan span) {
        const bool create=name=="interval_index";
        const auto* fields=create?nullptr:&specialRecord(args[0],"PentaStructure/IntervalIndex-v1",span);
        const auto packed=numericArray(create?args[0]:specialField(*fields,"intervals",span),span);
        const auto width=create?2u:3u;
        if(packed.columns!=width||packed.rows>specialEntries||packed.components!=1)
            fail("R2821","An interval index requires at most 16384 rows of lower and upper endpoints.",span);
        auto last=create?packed.rows:specialSize(specialField(*fields,"last_id",span),0,specialStableId,span);
        std::vector<SpecialInterval> entries;
        entries.reserve(packed.rows);
        std::set<std::size_t> known;
        for(std::size_t n=0;n<packed.rows;++n){
            tick(span);
            const auto index=n*width;
            const auto lower=packed.values[index],upper=packed.values[index+1];
            const auto id=create?n+1:specialIndex(packed.values[index+2],1,last,span);
            if(lower>upper||!known.insert(id).second)fail("R2821","Interval endpoints must be ordered and IDs unique.",span);
            entries.push_back({lower,upper,upper,id});
        }
        if(create)return specialIntervalResult(entries,last,span);
        if(name=="interval_insert"){
            const auto lower=real(args[1],span),upper=real(args[2],span);
            if(lower>upper||entries.size()==specialEntries||last==specialStableId)
                fail("R2821","Interval endpoints must be ordered and the index must have capacity.",span);
            entries.push_back({lower,upper,upper,++last});
        }else if(name=="interval_remove"){
            const auto id=specialSize(args[1],1,last,span);
            if(!known.contains(id))fail("R2821","No interval has that ID.",span);
            std::erase_if(entries,[&](const auto& interval){return interval.id==id;});
        }else {
            const auto lower=real(args[1],span),upper=args.size()==3?real(args[2],span):lower;
            if(lower>upper)fail("R2821","Closed query bounds must be ordered.",span);
            chargeNumericWork(entries.size()*std::bit_width(entries.size()),span);
            std::sort(entries.begin(),entries.end(),[](const auto& left,const auto& right){
                return std::pair{left.lower,left.id}<std::pair{right.lower,right.id};
            });
            specialIntervalAugment(entries,0,entries.size(),span);
            std::vector<std::size_t> ids;
            specialIntervalSearch(entries,0,entries.size(),lower,upper,ids,span);
            std::sort(ids.begin(),ids.end());
            return specialVectorResult(specialIds(ids),span);
        }
        return specialIntervalResult(entries,last,span);
    }

    struct SpecialPoint {std::vector<double> coordinates;std::size_t id;};
    using SpecialNeighbor=std::pair<long double,std::size_t>;
    Value specialSpatialResult(const std::vector<SpecialPoint>& points,std::size_t dimension,std::size_t last,SourceSpan span) {
        std::vector<double> data;
        data.reserve(points.size()*(dimension+1));
        for(const auto& point:points){
            data.insert(data.end(),point.coordinates.begin(),point.coordinates.end());
            data.push_back(static_cast<double>(point.id));
        }
        return specialOutput("PentaStructure/SpatialIndex-v1",{{"size",I(points.size())},{"dimension",I(dimension)},{"last_id",I(last)},
            {"points",numericResult(data,points.size(),dimension+1,1,span)}},span);
    }
    void specialSpatialBuild(std::vector<SpecialPoint>& points,std::size_t begin,std::size_t end,
                             std::size_t axis,std::size_t dimension,SourceSpan span) {
        if(end-begin<2)return;
        chargeNumericWork(end-begin,span);
        const auto middle=begin+(end-begin)/2;
        std::nth_element(points.begin()+static_cast<std::ptrdiff_t>(begin),
            points.begin()+static_cast<std::ptrdiff_t>(middle),points.begin()+static_cast<std::ptrdiff_t>(end),
            [axis](const auto& left,const auto& right){
                return std::pair{left.coordinates[axis],left.id}<std::pair{right.coordinates[axis],right.id};
            });
        const auto next=(axis+1)%dimension;
        specialSpatialBuild(points,begin,middle,next,dimension,span);
        specialSpatialBuild(points,middle+1,end,next,dimension,span);
    }
    void specialSpatialNeighbors(const std::vector<SpecialPoint>& points,std::size_t begin,std::size_t end,
                                 std::size_t axis,const std::vector<double>& centre,
                                 long double radius,std::size_t nearest,std::vector<SpecialNeighbor>& hits,SourceSpan span) {
        if(begin==end)return;
        chargeNumericWork(centre.size(),span);
        const auto middle=begin+(end-begin)/2;
        const auto& point=points[middle];
        const long double delta=static_cast<long double>(point.coordinates[axis])-centre[axis];
        long double distance=0;
        for(std::size_t dim=0;dim<centre.size();++dim)
            distance=std::hypot(distance,static_cast<long double>(point.coordinates[dim])-centre[dim]);
        const SpecialNeighbor candidate{distance,point.id};
        if(nearest){
            if(hits.size()<nearest){hits.push_back(candidate);std::push_heap(hits.begin(),hits.end());}
            else if(candidate<hits.front()){
                std::pop_heap(hits.begin(),hits.end());
                hits.back()=candidate;
                std::push_heap(hits.begin(),hits.end());
            }
        }else if(distance<=radius)hits.push_back(candidate);
        const auto next=(axis+1)%centre.size();
        const bool lowerFirst=delta>=0;
        specialSpatialNeighbors(points,lowerFirst?begin:middle+1,lowerFirst?middle:end,next,centre,radius,nearest,hits,span);
        const auto reach=nearest&&hits.size()==nearest?hits.front().first:radius;
        if(std::abs(delta)<=reach)
            specialSpatialNeighbors(points,lowerFirst?middle+1:begin,lowerFirst?end:middle,next,centre,radius,nearest,hits,span);
    }
    void specialSpatialBox(const std::vector<SpecialPoint>& points,std::size_t begin,std::size_t end,
                           std::size_t axis,const std::vector<double>& lower,const std::vector<double>& upper,
                           std::vector<std::size_t>& hits,SourceSpan span) {
        if(begin==end)return;
        chargeNumericWork(lower.size(),span);
        const auto middle=begin+(end-begin)/2;
        const auto& point=points[middle];
        bool contains=true;
        for(std::size_t dim=0;dim<lower.size();++dim)
            contains=contains&&point.coordinates[dim]>=lower[dim]&&point.coordinates[dim]<=upper[dim];
        if(contains)hits.push_back(point.id);
        const auto next=(axis+1)%lower.size();
        if(lower[axis]<=point.coordinates[axis])specialSpatialBox(points,begin,middle,next,lower,upper,hits,span);
        if(upper[axis]>=point.coordinates[axis])specialSpatialBox(points,middle+1,end,next,lower,upper,hits,span);
    }
    Value specialSpatialCall(std::string_view name,const std::vector<Value>& args,SourceSpan span) {
        const bool create=name=="spatial_index";
        const auto* fields=create?nullptr:&specialRecord(args[0],"PentaStructure/SpatialIndex-v1",span);
        const auto packed=numericArray(create?args[0]:specialField(*fields,"points",span),span);
        const auto dimension=create?packed.columns:specialSize(specialField(*fields,"dimension",span),1,8,span);
        const auto width=dimension+(create?0:1);
        if(dimension<1||dimension>8||packed.rows>specialEntries||packed.columns!=width||packed.components!=1)
            fail("R2821","A spatial index requires at most 16384 real points in dimensions 1 through 8.",span);
        auto last=create?packed.rows:specialSize(specialField(*fields,"last_id",span),0,specialStableId,span);
        std::vector<SpecialPoint> points;
        points.reserve(packed.rows);
        std::set<std::size_t> known;
        for(std::size_t n=0;n<packed.rows;++n){
            tick(span);
            const auto id=create?n+1:specialIndex(packed.values[n*width+dimension],1,last,span);
            if(!known.insert(id).second)fail("R2821","Stored spatial point IDs must be unique.",span);
            const auto begin=packed.values.begin()+static_cast<std::ptrdiff_t>(n*width);
            points.push_back({std::vector<double>(begin,begin+static_cast<std::ptrdiff_t>(dimension)),id});
        }
        if(create)return specialSpatialResult(points,dimension,last,span);
        if(name=="spatial_remove"){
            const auto id=specialSize(args[1],1,last,span);
            if(!known.contains(id))fail("R2821","No spatial point has that ID.",span);
            std::erase_if(points,[&](const auto& point){return point.id==id;});
            return specialSpatialResult(points,dimension,last,span);
        }
        auto position=specialVector(args[1],span,8);
        if(position.size()!=dimension)fail("R2821","A query or inserted point must have the index's dimension.",span);
        if(name=="spatial_insert"){
            if(points.size()==specialEntries||last==specialStableId)fail("R2821","The spatial index has reached its capacity.",span);
            points.push_back({std::move(position),++last});
            return specialSpatialResult(points,dimension,last,span);
        }
        specialSpatialBuild(points,0,points.size(),0,dimension,span);
        if(name=="spatial_box"){
            const auto upper=specialVector(args[2],span,8);
            if(upper.size()!=dimension)fail("R2821","Spatial box endpoints must have the index's dimension.",span);
            for(std::size_t n=0;n<dimension;++n)if(position[n]>upper[n])fail("R2821","Spatial box endpoints must be ordered.",span);
            std::vector<std::size_t> hits;
            specialSpatialBox(points,0,points.size(),0,position,upper,hits,span);
            std::sort(hits.begin(),hits.end());
            return specialVectorResult(specialIds(hits),span);
        }
        const bool nearest=name=="spatial_nearest";
        const auto count=nearest?(args.size()==3?specialSize(args[2],1,specialEntries,span):std::size_t(1)):std::size_t(0);
        const long double radius=nearest?std::numeric_limits<long double>::infinity():real(args[2],span);
        if(radius<0)fail("R2821","A spatial radius must be nonnegative.",span);
        std::vector<SpecialNeighbor> hits;
        specialSpatialNeighbors(points,0,points.size(),0,position,radius,count,hits,span);
        std::sort(hits.begin(),hits.end());
        std::vector<double> ids,distances;
        ids.reserve(hits.size());
        distances.reserve(hits.size());
        for(const auto& [distance,id]:hits){
            ids.push_back(static_cast<double>(id));
            distances.push_back(finite(static_cast<double>(distance),span));
        }
        return specialOutput("PentaStructure/Neighbors-v1",{{"count",I(hits.size())},{"ids",specialVectorResult(ids,span)},
            {"distances",specialVectorResult(distances,span)}},span);
    }

    std::vector<std::size_t> specialDisjointRoots(const SpecialFields& fields,SourceSpan span) {
        const auto parents=specialIntegerVector(specialField(fields,"parents",span),1,specialEntries,span);
        if(parents.empty()||parents.size()>specialEntries)
            fail("R2821","A disjoint set requires 1 to 16384 elements.",span);
        const auto size=parents.size();
        std::vector<std::size_t> roots(size);
        std::vector<unsigned char> visited(size,0);
        for(std::size_t n=0;n<size;++n){
            if(roots[n])continue;
            std::vector<std::size_t> path;
            auto node=n;
            while(!roots[node]){
                tick(span);
                const auto parent=parents[node]-1;
                if(parent>=size||visited[node])fail("R2821","Disjoint-set parents must form a rooted forest.",span);
                if(parent==node){roots[node]=node+1;break;}
                visited[node]=1;
                path.push_back(node);
                node=parent;
            }
            for(const auto entry:path)roots[entry]=roots[node];
        }
        return roots;
    }
    Value specialDisjointResult(const std::vector<std::size_t>& roots,SourceSpan span) {
        std::size_t count=0;
        for(std::size_t n=0;n<roots.size();++n)if(roots[n]==n+1)++count;
        return specialOutput("PentaStructure/DisjointSet-v1",{{"size",I(roots.size())},{"components",I(count)},
            {"parents",specialVectorResult(specialIds(roots),span)}},span);
    }
    Value specialDisjointCall(std::string_view name,const std::vector<Value>& args,SourceSpan span) {
        if(name=="disjoint_set"){
            std::vector<std::size_t> roots(specialSize(args[0],1,specialEntries,span));
            std::iota(roots.begin(),roots.end(),std::size_t(1));
            return specialDisjointResult(roots,span);
        }
        const auto& fields=specialRecord(args[0],"PentaStructure/DisjointSet-v1",span);
        auto roots=specialDisjointRoots(fields,span);
        if(name=="disjoint_groups")return specialVectorResult(specialIds(roots),span);
        auto first=roots[specialSize(args[1],1,roots.size(),span)-1];
        if(name=="disjoint_find")return I(first);
        auto second=roots[specialSize(args[2],1,roots.size(),span)-1];
        if(name=="disjoint_connected")return BooleanValue{first==second};
        if(first==second)return args[0];
        const auto firstSize=std::count(roots.begin(),roots.end(),first);
        const auto secondSize=std::count(roots.begin(),roots.end(),second);
        if(firstSize<secondSize||(firstSize==secondSize&&first>second))std::swap(first,second);
        for(auto& root:roots)if(root==second)root=first;
        return specialDisjointResult(roots,span);
    }

    std::optional<Value> specialStructureCall(const Expr& expression,const std::vector<Value>& args) {
        const std::string_view name=expression.text;
        if(!language::specialStructureBuiltin(name))return {};
        const auto span=expression.span;
        if(name.starts_with("table_"))return specialTableCall(name,args,span);
        if(name.starts_with("tree_"))return specialTreeCall(name,args,span);
        if(name.starts_with("trie_"))return specialTrieCall(name,args,span);
        if(name.starts_with("interval_"))return specialIntervalCall(name,args,span);
        if(name.starts_with("spatial_"))return specialSpatialCall(name,args,span);
        return specialDisjointCall(name,args,span);
    }
