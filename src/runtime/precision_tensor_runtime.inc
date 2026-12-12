    TensorValue precisionTensorValue(Type type,std::vector<std::size_t> shape,
                                    std::vector<SymbolicValue> entries,SourceSpan span) {
        const auto count=checkedTensorCount(shape,1,span);
        if(count>4096||entries.size()!=count)
            fail("R2550","Precision tensor entries must match the checked shape within the 4096-entry limit.",span);
        const auto result=std::make_shared<TensorData>();
        result->entryType=type;
        result->shape=std::move(shape);
        result->precisionValues=std::move(entries);
        std::unordered_set<const SymbolicData*> distinct;
        for(const auto& item:result->precisionValues) {
            tick(span);
            if(!item||item->type!=type||item->entries.size()!=1)
                fail("R2550","Precision tensor cells require the declared scalar type.",span);
            if(!distinct.insert(item.get()).second)continue;
            result->precisionEntryBytes+=sizeof(SymbolicData)+item->entries.front().capacity()+
                item->metadata.dump().size()+item->conditions.dump().size();
            if(result->retainedBytes()>tensorLimits().bytes)
                fail("R1005","Typed tensor retained allocation exceeds its memory allowance.",span);
        }
        return result;
    }

    Value constructPrecisionTensor(const Value& source,Type type,
                                   std::vector<std::size_t> shape,SourceSpan span) {
        const auto count=checkedTensorCount(shape,1,span);
        if(count>4096)fail("R2550","Precision tensors support up to 4096 cells.",span);
        if(const auto* tensor=std::get_if<TensorValue>(&source)) {
            if((*tensor)->entryType!=type||(*tensor)->elements()!=count)
                fail("R2550","A precision tensor reshape preserves entry kind and count.",span);
            return precisionTensorValue(type,std::move(shape),(*tensor)->precisionValues,span);
        }
        std::vector<SymbolicValue> values;
        if(const auto* tuple=std::get_if<TupleValue>(&source)) {
            if((*tuple)->values.size()!=count)fail("R2550","Tuple entry count differs from the precision tensor shape.",span);
            values.reserve(count);
            for(const auto& item:(*tuple)->values)
                values.push_back(std::get<SymbolicValue>(convert(item,type,span)));
        } else {
            values.assign(count,std::get<SymbolicValue>(convert(source,type,span)));
        }
        return precisionTensorValue(type,std::move(shape),std::move(values),span);
    }

    bool precisionTensorCellsEqual(const Value& left,const Value& right,SourceSpan span) {
        auto coordinates=workflowLiftValue(left,span);
        const auto second=workflowLiftValue(right,span);
        workflowMerge(coordinates,second);
        coordinates.entries.push_back(second.entries.front());
        auto request=workflowRequest(coordinates,"precision_compare");
        request["relation"]="==";
        return workflowInvoke(std::move(request),span).at("truth").get<bool>();
    }

    bool precisionTensorsEqual(const TensorData& left,const TensorData& right,SourceSpan span) {
        for(std::size_t n=0;n<left.precisionValues.size();++n) {
            tick(span);
            const auto& a=left.precisionValues[n];
            const auto& b=right.precisionValues[n];
            if(a!=b&&a->entries!=b->entries&&!precisionTensorCellsEqual(a,b,span))return false;
        }
        return true;
    }

    SymbolicValue precisionTensorOperation(Type type,const Value& left,const Value& right,
                                           std::string_view token,SourceSpan span) {
        auto a=workflowLiftValue(left,span);
        auto b=workflowLiftValue(right,span);
        const std::string op(token.starts_with('.')?token.substr(1):token);
        if(language::pointScalarType(type))
            return finishPrecisionPoint(workflowRuntimeBinary(std::move(a),std::move(b),op,span),type,span);
        return exactPrecisionScalar(workflowBinary(std::move(a),std::move(b),op,span),type,span);
    }

    Value precisionTensorBinary(const TensorData& source,const TensorValue* left,const TensorValue* right,
                                const Value& a,const Value& b,std::string_view op,SourceSpan span) {
        const auto aType=left?(*left)->entryType:valueType(a);
        const auto bType=right?(*right)->entryType:valueType(b);
        const auto type=language::precisionTensorArithmeticType(aType,bType,op);
        if(type==Type::Invalid||(left&&right&&(*left)->shape!=(*right)->shape))
            fail("R2550","Precision tensor operations require supported entry types and equal tensor shapes.",span);
        if(op=="=="||op=="!="||op=="~=")
            return I((op=="==")==(left&&right&&precisionTensorsEqual(**left,**right,span)));
        if(op!="+"&&op!="-"&&op!=".*"&&op!="./"&&
           !(op=="*"&&(!left||!right))&&!(op=="/"&&left&&!right))
            fail("R2550","Unsupported operator for dedicated precision tensors.",span);
        std::vector<SymbolicValue> entries;
        entries.reserve(source.precisionValues.size());
        for(std::size_t n=0;n<source.precisionValues.size();++n) {
            tick(span);
            entries.push_back(precisionTensorOperation(type,
                left?Value((*left)->precisionValues[n]):a,right?Value((*right)->precisionValues[n]):b,op,span));
        }
        return precisionTensorValue(type,source.shape,std::move(entries),span);
    }

    Value reducePrecisionTensor(const TensorData& source,bool mean,SourceSpan span) {
        auto total=source.precisionValues.front();
        for(std::size_t n=1;n<source.precisionValues.size();++n) {
            tick(span);
            total=precisionTensorOperation(source.entryType,total,source.precisionValues[n],"+",span);
        }
        const auto target=source.entryType==Type::BigInteger?Type::Rational:source.entryType;
        if(mean)return precisionTensorOperation(target,total,I(source.precisionValues.size()),"/",span);
        return total;
    }
