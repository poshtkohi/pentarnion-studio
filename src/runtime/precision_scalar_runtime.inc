    SymbolicValue exactPrecisionScalar(SymbolicData data,Type type,SourceSpan span,
                                      std::string_view coordinate={}) {
        const bool gaussian=type==Type::GaussianRational||!coordinate.empty();
        if(data.entries.size()!=1||data.type!=Type::Symbolic||(!gaussian&&data.complex)||data.approximate)
            fail("R2560","A dedicated exact scalar requires closed rational coordinates.",span);
        data.complex=gaussian;
        auto request=workflowRequest(data,gaussian?"precision_gaussian":"precision_exact");
        if(gaussian)request["coordinate"]=coordinate;
        else request["integer"]=type==Type::BigInteger;
        workflowApply(data,workflowInvoke(std::move(request),span));
        data.type=type;
        data.complex=language::complexPrecisionType(type);
        data.metadata=SymbolicJson::object();
        data.names.clear();
        return workflowStore(std::move(data),span,false);
    }

    SymbolicValue restorePrecisionScalar(SymbolicData data,SourceSpan span) {
        const auto type=data.type;
        if(data.rows!=1||data.columns!=1||data.entries.size()!=1||!data.names.empty()||
           !data.conditions.empty()||data.algebra||!data.gamma.empty()||
           data.complex!=language::complexPrecisionType(type)||data.approximate!=language::pointScalarType(type))
            fail("R2001","Saved precision scalar has invalid domain or shape.",span);
        data.type=Type::Symbolic;
        if(!language::pointScalarType(type))
            return exactPrecisionScalar(std::move(data),type,span);
        WorkflowPrecision policy;
        workflowInheritPrecision(policy,data);
        if(!policy.digits||data.metadata.value("point_backend",std::string{})!=(data.complex?"mpc":"mpfr"))
            fail("R2001","Saved precision point policy is invalid.",span);
        auto request=workflowRequest(data,"precision_point_archive");
        request["digits"]=policy.digits;
        request["rounding"]=policy.rounding;
        workflowApply(data,workflowInvoke(std::move(request),span));
        data.type=type;
        return workflowStore(std::move(data),span,false);
    }

    SymbolicData precisionScalarInput(const Value& value,SourceSpan span) {
        if(const auto* source=std::get_if<std::string>(&value)) {
            SymbolicData data;
            data.entries={*source};
            return data;
        }
        return workflowLiftValue(value,span);
    }

    SymbolicValue finishPrecisionPoint(SymbolicData value,Type type,SourceSpan span) {
        WorkflowPrecision policy;
        workflowInheritPrecision(policy,value);
        if(!policy.digits||value.entries.size()!=1)
            fail("R2560","Precision arithmetic requires finite point operands.",span);
        value.type=type;
        value.names.clear();
        value.complex=type==Type::MpComplex;
        workflowSetPointPolicy(value,policy.digits,policy.rounding,value.complex?"mpc":"mpfr");
        return workflowStore(std::move(value),span,false);
    }

    std::optional<Value> evaluatePrecisionScalar(const Expr& expression,std::size_t depth) {
        const auto span=expression.span;
        const auto read=[&](std::size_t index){return evaluate(*expression.children.at(index),depth+1);};
        const auto scalar=[&](std::size_t index){return workflowLiftValue(read(index),span);};
        const auto type=expression.type;
        if(expression.kind==ExprKind::Call) {
            if(const auto requested=language::precisionScalarKind(expression.text);
               requested!=Type::Invalid&&requested==type) {
                auto input=precisionScalarInput(read(0),span);
                if(!language::pointScalarType(type)) {
                    if(expression.children.size()==2) {
                        auto other=scalar(1);
                        if(type==Type::GaussianRational) {
                            input.entries={"("+input.entries.at(0)+")+I*("+other.entries.at(0)+")"};
                            workflowMerge(input,other);
                        } else input=workflowBinary(std::move(input),std::move(other),"/",span);
                    }
                    return Value(exactPrecisionScalar(std::move(input),type,span));
                }
                if(input.type!=Type::Symbolic||input.entries.size()!=1||
                   (type==Type::MpReal&&input.complex))
                    fail("R2560","The point constructor requires a scalar of the requested domain.",span);
                input.complex=type==Type::MpComplex;
                WorkflowPrecision policy;
                policy.digits=integer(read(1),span);
                if(policy.digits<2||policy.digits>1000)
                    fail("R2560","Working precision must be 2 to 1000 decimal digits.",span);
                if(expression.children.size()==3)policy.rounding=std::get<std::string>(read(2));
                if(!workflowPromotePoint(input,policy,span))
                    fail("R2560","The point constructor requires a closed scalar.",span);
                return Value(finishPrecisionPoint(std::move(input),type,span));
            }
            if(expression.children.size()==1&&expression.children[0]->type==Type::GaussianRational&&
               (expression.text=="realpart"||expression.text=="imagpart"||expression.text=="conj"))
                return Value(exactPrecisionScalar(scalar(0),type,span,expression.text));
            if(language::pointScalarType(type)&&expression.children.size()==1&&
               language::pointScalarType(expression.children.front()->type)&&workflowElementary(expression.text)) {
                auto input=scalar(0);
                WorkflowPrecision policy;
                workflowInheritPrecision(policy,input);
                input.entries={expression.text+"("+input.entries.at(0)+")"};
                if(!workflowPromotePoint(input,policy,span))
                    fail("R2560","Precision elementary functions require a finite closed point.",span);
                return Value(finishPrecisionPoint(std::move(input),type,span));
            }
        }
        if(expression.kind==ExprKind::Unary&&language::precisionScalarType(type)) {
            if(expression.text=="+")return read(0);
            SymbolicData zero;
            zero.entries={"0"};
            auto right=scalar(0);
            if(language::pointScalarType(type))
                return Value(finishPrecisionPoint(workflowRuntimeBinary(std::move(zero),std::move(right),"-",span),type,span));
            return Value(exactPrecisionScalar(workflowBinary(std::move(zero),std::move(right),"-",span),type,span));
        }
        if(expression.kind!=ExprKind::Binary||
           (!language::precisionScalarType(type)&&(type!=Type::Integer||
             std::none_of(expression.children.begin(),expression.children.end(),[](const auto& child) {
                 return language::precisionScalarType(child->type);
             }))))return {};
        auto left=scalar(0),right=scalar(1);
        if(type==Type::Integer) {
            workflowMerge(left,right);
            left.entries.push_back(right.entries.at(0));
            auto request=workflowRequest(left,"precision_compare");
            request["relation"]=expression.text;
            return Value(I(workflowInvoke(std::move(request),span).at("truth").get<bool>()));
        }
        if(language::pointScalarType(type))
            return Value(finishPrecisionPoint(workflowRuntimeBinary(std::move(left),std::move(right),expression.text,span),type,span));
        return Value(exactPrecisionScalar(workflowBinary(std::move(left),std::move(right),expression.text,span),type,span));
    }

