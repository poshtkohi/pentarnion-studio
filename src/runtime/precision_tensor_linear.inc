    SymbolicData workflowMpMatrixValue(const Value& value,SourceSpan span,std::size_t maximumExtent,
                                       WorkflowPrecision* precision=nullptr) {
        const auto* input=std::get_if<TensorValue>(&value);
        if(!input) {
            auto data=workflowLiftValue(value,span);
            if(precision)workflowInheritPrecision(*precision,data);
            return data;
        }
        const auto& tensor=*input;
        if(!language::precisionScalarType(tensor->entryType)||tensor->shape.empty()||tensor->shape.size()>2)
            fail("R2560","A precision linear-algebra input needs a rank-one or rank-two precision tensor.",span);
        SymbolicData data;
        data.type=Type::SymbolicMatrix;
        data.rows=tensor->shape[0];
        data.columns=tensor->shape.size()==2?tensor->shape[1]:1;
        if(data.rows>maximumExtent||data.columns>maximumExtent)
            fail("R2560","Precision tensor rows and columns are limited to "+std::to_string(maximumExtent)+".",span);
        data.complex=language::complexPrecisionType(tensor->entryType);
        data.approximate=language::pointScalarType(tensor->entryType);
        data.entries.reserve(tensor->elements());
        for(std::size_t row=0;row<data.rows;++row)
            for(std::size_t column=0;column<data.columns;++column) {
                tick(span);
                const auto& cell=*tensor->precisionValues[row+data.rows*column];
                data.entries.push_back(cell.entries.front());
                if(precision) {
                    workflowMerge(data,cell);
                    workflowInheritPrecision(*precision,cell);
                }
            }
        return data;
    }

    SymbolicData workflowMpMatrix(const Expr& argument,std::size_t depth,std::size_t maximumExtent=16) {
        if(argument.type!=Type::Tensor)return workflowLift(argument,depth+1);
        return workflowMpMatrixValue(evaluate(argument,depth+1),argument.span,maximumExtent);
    }

    void workflowMpTensorResults(std::map<std::string,Value>& fields,const Expr& expression,I digits,
                                 std::initializer_list<const char*> names) {
        if(std::none_of(expression.children.begin(),expression.children.end(),[](const auto& argument){
            return argument->type==Type::Tensor;
        }))return;
        bool available=true;
        for(const auto* name:names) {
            const auto data=std::get<SymbolicValue>(fields.at(name));
            if(!data->rows||!data->columns||data->entries.empty()) {
                available=false;
                continue;
            }
            if(data->rows>16||data->columns>16||data->entries.size()!=data->rows*data->columns)
                fail("R2560","The multiprecision solver returned an invalid tensor shape.",expression.span);
            const auto entryType=data->complex?Type::MpComplex:Type::MpReal;
            std::vector<SymbolicValue> entries;
            entries.reserve(data->entries.size());
            for(std::size_t column=0;column<data->columns;++column)
                for(std::size_t row=0;row<data->rows;++row) {
                    SymbolicData entry;
                    entry.type=entryType;
                    entry.complex=data->complex;
                    entry.entries={data->entries[row*data->columns+column]};
                    workflowSetPointPolicy(entry,digits,"nearest_even",data->complex?"mpc":"mpfr");
                    entries.push_back(workflowStore(std::move(entry),expression.span,false));
                }
            std::vector<std::size_t> shape{data->rows,data->columns};
            fields[std::string(name)+"_tensor"]=precisionTensorValue(entryType,std::move(shape),
                std::move(entries),expression.span);
        }
        fields["has_tensor_outputs"]=I(available);
    }