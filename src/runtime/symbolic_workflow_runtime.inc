    using SymbolicJson=nlohmann::json;

    static std::string workflowApprox(double value) {
        char buffer[64];
        const auto result=std::to_chars(buffer,buffer+sizeof(buffer),value,std::chars_format::general,
                                        std::numeric_limits<double>::max_digits10);
        return "approx("+std::string(buffer,result.ptr)+")";
    }

    std::string workflowGamma() const {
        const auto& program=result_.analysis.program;
        if(!program.gammaSource.empty())return program.gammaSource;
        if(program.gamma==0||program.gamma==1)return program.gamma==0?"0":"1";
        return workflowApprox(program.gamma);
    }

    SymbolicJson workflowInvoke(SymbolicJson request,SourceSpan span,std::size_t workLimit=2000000) {
        try {
            request["operation"]="symbolic_workflow";
            symbolic::CasModule module(options_.numericModuleDirectory,symbolic::CasModule::Extension::Workflow);
            return SymbolicJson::parse(module.execute(request.dump(),workLimit,options_.cancellation,
                [&](std::size_t work){
                    // The backend independently bounds exact DAG work per request.
                    // Charge in groups because one algebra operation visits many scalar nodes.
                    if(work)chargeNumericWork(1+(work-1)/16,span);
                }));
        } catch(const symbolic::CasError& error) {
            if(options_.cancellation&&options_.cancellation->load(std::memory_order_relaxed))
                fail("R1006","Execution cancelled.",span);
            if(error.status==7)fail("R1005",error.what(),span);
            if(error.status==4)fail("R2562",error.what(),span);
            fail("R2560",error.what(),span);
        } catch(const SymbolicJson::exception& error) {
            fail("R2560",error.what(),span);
        }
    }

    SymbolicJson workflowRequest(const SymbolicData& value,std::string action) {
        return {{"action",std::move(action)},{"entries",value.entries},{"conditions",value.conditions},
                {"domain",value.complex?"complex":"real"},{"names",value.names},{"approximate",value.approximate}};
    }

    void workflowApply(SymbolicData& value,const SymbolicJson& response) {
        if(response.contains("entries"))value.entries=response.at("entries").get<std::vector<std::string>>();
        if(response.contains("conditions"))value.conditions=response.at("conditions");
        value.approximate=value.approximate||response.value("approximate",false);
        if(response.contains("status"))value.metadata["operation_status"]=response.at("status");
    }

    SymbolicValue workflowStore(SymbolicData value,SourceSpan span,bool simplify=true) {
        if(value.entries.size()>4096||value.names.size()>4096)fail("R2560","Symbolic array or symbol count exceeds 4096.",span);
        if(simplify&&!value.entries.empty())workflowApply(value,workflowInvoke(workflowRequest(value,"simplify"),span));
        std::size_t bytes=0;
        for(const auto& entry:value.entries)bytes+=entry.size();
        if(bytes>2000000)fail("R2560","A symbolic value exceeds its expression size allowance.",span);
        return std::make_shared<const SymbolicData>(std::move(value));
    }

    static void workflowMerge(SymbolicData& target,const SymbolicData& source) {
        target.names.insert(source.names.begin(),source.names.end());
        for(const auto& condition:source.conditions)
            if(std::find(target.conditions.begin(),target.conditions.end(),condition)==target.conditions.end())
                target.conditions.push_back(condition);
        target.complex=target.complex||source.complex;
        target.approximate=target.approximate||source.approximate;
    }

    struct WorkflowPrecision {
        I digits=0;
        std::string rounding="nearest_even";
    };

    static void workflowInheritPrecision(WorkflowPrecision& policy,const SymbolicData& value) {
        if(value.metadata.value("point_version",0)!=1)return;
        const auto digits=value.metadata.value("point_precision_digits",I(0));
        if(digits<2||digits>1000||digits<policy.digits)return;
        const auto rounding=value.metadata.value("point_rounding",std::string("nearest_even"));
        if(digits>policy.digits)policy={digits,rounding};
        else if(rounding!=policy.rounding)policy.rounding="nearest_even";
    }

    static void workflowSetPointPolicy(SymbolicData& value,I digits,
                                       const std::string& rounding="nearest_even",const std::string& backend="mpfr") {
        value.metadata["point_version"]=1;
        value.metadata["point_precision_digits"]=digits;
        value.metadata["point_rounding"]=rounding;
        value.metadata["point_backend"]=backend;
        value.approximate=true;
    }

    bool workflowPromotePoint(SymbolicData& value,const WorkflowPrecision& policy,SourceSpan span) {
        if(!policy.digits||value.entries.empty())return false;
        auto request=workflowRequest(value,"evaluate_point");
        request["bindings"]=SymbolicJson::object();
        request["digits"]=policy.digits;
        request["rounding"]=policy.rounding;
        request["runtime_operators"]=true;
        const auto evaluated=workflowInvoke(std::move(request),span);
        if(evaluated.value("unbound",false))return false;
        workflowSetPointPolicy(value,policy.digits,policy.rounding,evaluated.at("backend").get<std::string>());
        value.metadata["point_input_approximate"]=evaluated.at("input_approximate");
        value.metadata["point_input_conditions"]=evaluated.at("provenance_conditions");
        if(value.metadata.contains("ordered")) {
            value.metadata["point_input_ordered"]=std::move(value.metadata.at("ordered"));
            value.metadata.erase("ordered");
        }
        workflowApply(value,evaluated);
        return true;
    }

    std::string workflowSymbol(SymbolicData& value,std::string name) {
        const auto internal=symbolicIdentifier();
        value.names.emplace(internal,std::move(name));
        return internal;
    }

    void workflowDeclareElementCoefficients(SymbolicData& data, const std::string& prefix) {
        data.type=Type::SymbolicElement;
        data.rows=data.algebra?data.algebra->dimension():5;
        for(std::size_t i=0;i<data.rows;++i)
            data.entries.push_back(workflowSymbol(data,prefix+"_"+std::to_string(i)));
    }

    void declareSymbols(const language::Statement& statement) {
        if(variables_.size()+statement.names.size()>options_.maxWorkspaceVariables)
            fail("R1005","The workspace variable limit was reached.",statement.span);
        // Probe the backend before mutating the workspace, so disabled installations fail atomically.
        SymbolicData probe;
        probe.entries={"0"};
        workflowStore(std::move(probe),statement.span);
        for(const auto& name:statement.names) {
            SymbolicData data;
            if(statement.declaredType==Type::SymbolicElement) {
                if(statement.declaredSchema)data.algebra=statement.declaredSchema->algebra;
                if(!data.algebra)data.gamma=workflowGamma();
                workflowDeclareElementCoefficients(data,name);
            } else {
                data.complex=statement.text=="complex";
                data.entries={workflowSymbol(data,name)};
            }
            variables_.emplace(name,workflowStore(std::move(data),statement.span,false));
        }
    }

    static std::string workflowOperation(std::string_view op,const std::string& left,const std::string& right) {
        if(op=="+"&&left=="0")return right;
        if((op=="+"||op=="-")&&right=="0")return left;
        if(op=="*"&&left=="0"&&right=="0")return "0";
        if(op=="*"&&left=="1")return right;
        if((op=="*"||op=="/")&&right=="1")return left;
        if(left.size()+right.size()>180000)throw std::length_error("Symbolic expression expansion exceeds its size allowance.");
        return "("+left+")"+std::string(op)+"("+right+")";
    }

    std::vector<algebra::universal::Term> workflowLegacyTerms(const std::string& gamma) {
        std::vector<algebra::universal::Term> terms;
        for(std::size_t d=0;d<5;++d) {
            terms.push_back({0,d,d,0,"1"});
            if(d) {
                terms.push_back({d,0,d,0,"1"});
                terms.push_back({d,d,0,0,"-1"});
            }
        }
        const auto put=[&](std::size_t a,std::size_t b,std::size_t k,const std::string& factor) {
            terms.push_back({a,b,k,0,factor});
            terms.push_back({b,a,k,0,"-("+factor+")"});
        };
        const auto c="1/sqrt(1+("+gamma+")^2)";
        const auto s="("+gamma+")*("+c+")";
        const std::string h="1/sqrt(2)";
        put(1,2,3,c);put(1,2,4,s);
        put(1,3,2,"-("+c+")");put(1,3,4,"-("+s+")");
        put(2,3,1,c);put(2,3,4,s);
        put(1,4,2,"-("+h+")");put(1,4,3,"-("+h+")");
        put(2,4,1,"-("+h+")");put(2,4,3,"-("+h+")");
        put(3,4,1,"-("+h+")");put(3,4,2,"-("+h+")");
        return terms;
    }

    Value workflowCheckGammaOneTable(const UniversalDefinition& definition,SourceSpan span) {
        if(definition->dimension()!=5)
            fail("R2560","Gamma-1 comparison requires the ordered five-dimensional basis (1,i,j,k,ell).",span);
        const auto& basis=definition->basis();
        if((basis[0]!="one"&&basis[0]!="1")||basis[1]!="i"||basis[2]!="j"||basis[3]!="k"||basis[4]!="ell")
            fail("R2560","Order the imported basis as (one,i,j,k,ell) before comparison.",span);

        constexpr std::size_t width=5, pairCount=width*width;
        const auto index=[](const auto& term){return (term.left*width+term.right)*width+term.output;};
        SymbolicData residual;
        residual.entries.assign(pairCount*width,"0");
        for(const auto& term:definition->terms()) {
            if(term.exact.empty())
                fail("R2560","Exact comparison requires an exact imported table.",span);
            residual.entries.at(index(term))=term.exact;
        }

        // This is the independent built-in symbolic law, not a table sampled
        // from the imported definition or from its numerical embedding.
        for(const auto& term:workflowLegacyTerms("1")) {
            auto& entry=residual.entries.at(index(term));
            entry=workflowOperation("-",entry,term.exact);
        }
        const auto statuses=workflowInvoke(workflowRequest(residual,"zero"),span).at("status");
        std::vector<double> pairs(pairCount,1);
        std::size_t matches=pairCount;
        std::string mismatches;
        for(std::size_t pair=0;pair<pairCount;++pair) {
            std::string coordinates;
            for(std::size_t k=0;k<width;++k) {
                const auto& state=statuses.at(pair*width+k);
                if(state=="proved")continue;
                if(state!="disproved")
                    fail("R2560","The exact comparator could not decide a coefficient residual.",span);
                if(!coordinates.empty())coordinates+=", ";
                coordinates+=basis[k];
            }
            if(coordinates.empty())continue;
            pairs[pair]=0;
            --matches;
            if(!mismatches.empty())mismatches+="; ";
            mismatches+=basis[pair/width]+"*"+basis[pair%width]+" ("+coordinates+")";
        }
        return makeRecord({{"total",I(pairCount)},{"matches",I(matches)},{"mismatch_count",I(pairCount-matches)},
            {"pairs",numericResult(pairs,width,width,1,span)},{"mismatches",mismatches}},span);
    }

    SymbolicValue workflowCheckDeclaredPentarnion(const SymbolicValue& value, SourceSpan span) {
        if(value->algebra)
            fail("R2560","A Pentarnion declaration requires the selected A_gamma algebra.",span);
        const auto gamma=workflowGamma();
        if(value->gamma==gamma)return value;
        auto request=workflowRequest(*value,"zero");
        request["entries"]={workflowOperation("-",value->gamma,gamma)};
        if(workflowInvoke(std::move(request),span).at("status").at(0)!="proved")
            fail("R2560","The symbolic initializer must use the gamma selected by use_algebra.",span);
        auto normalized=*value;
        normalized.gamma=gamma;
        return workflowStore(std::move(normalized),span,false);
    }

    static bool workflowSameElementAlgebra(const SymbolicData& left,const SymbolicData& right) {
        if(left.algebra&&right.algebra)return left.algebra->hash()==right.algebra->hash();
        return !left.algebra&&!right.algebra&&left.gamma==right.gamma;
    }

    static SymbolicJson orderedOperand(const SymbolicData& operand) {
        if(operand.metadata.contains("ordered"))return operand.metadata.at("ordered");
        auto node=SymbolicJson{{"kind",operand.type==Type::SymbolicElement?"coefficients":"scalar"},
                               {"entries",operand.entries}};
        if(operand.metadata.contains("operand_name"))node["label"]=operand.metadata.at("operand_name");
        return node;
    }

    static void setOrderedStructure(SymbolicData& result,const std::string& op,
                                    const SymbolicData& left,const SymbolicData& right) {
        auto first=orderedOperand(left), second=orderedOperand(right);
        const auto depth=1+std::max(first.value("depth",std::size_t{0}),second.value("depth",std::size_t{0}));
        if(depth>32||first.dump().size()+second.dump().size()>100000) {
            result.metadata.erase("ordered");
            return;
        }
        result.metadata["ordered"]={{"kind","binary"},{"operation",op},{"depth",depth},
                                     {"left",std::move(first)},{"right",std::move(second)}};
    }

    SymbolicValue workflowExactAlgebraOperator(SymbolicData operand,std::string_view side,SourceSpan span) {
        const auto dimension=operand.entries.size();
        if(operand.type!=Type::SymbolicElement||operand.complex||dimension==0||dimension>64||
           dimension!=(operand.algebra?operand.algebra->dimension():5))
            fail("R2560","An exact multiplication operator needs a real symbolic element of dimension 1 through 64.",span);
        if(side!="left"&&side!="right")
            fail("R2560","Choose left for p*x or right for x*p.",span);
        workflowApply(operand,workflowInvoke(workflowRequest(operand,"simplify"),span));
        if(operand.approximate)
            fail("R2560","An exact multiplication operator cannot use approximate coordinates.",span);

        const auto legacy=operand.algebra?std::vector<algebra::universal::Term>{}:workflowLegacyTerms(operand.gamma);
        const auto& terms=operand.algebra?operand.algebra->terms():legacy;
        SymbolicData result;
        result.type=Type::SymbolicMatrix;
        result.rows=dimension;
        result.columns=dimension;
        result.entries.assign(dimension*dimension,"0");
        workflowMerge(result,operand);
        for(const auto& term:terms) {
            tick(span);
            if(term.exact.empty())
                fail("R2560","An exact multiplication operator needs exact algebra structure constants.",span);
            const auto& coordinate=operand.entries.at(side=="left"?term.left:term.right);
            if(coordinate=="0")continue;
            const auto column=side=="left"?term.right:term.left;
            auto& entry=result.entries.at(term.output*dimension+column);
            entry=workflowOperation("+",entry,workflowOperation("*",term.exact,coordinate));
        }
        auto checked=workflowStore(std::move(result),span);
        if(checked->approximate)
            fail("R2560","An exact multiplication operator needs an exact algebra parameter.",span);
        return checked;
    }

    SymbolicData workflowBinary(SymbolicData left,SymbolicData right,std::string op,SourceSpan span,
                                bool pointOperators=false,bool normalizeInputs=true) {
        SymbolicData value;
        const bool aElement=left.type==Type::SymbolicElement,bElement=right.type==Type::SymbolicElement;
        if(op=="*"&&aElement&&bElement) {
            if(!workflowSameElementAlgebra(left,right))
                fail("R2560","Symbolic elements must share the same algebra definition and gamma.",span);
            // The sparse contraction may skip an entire component because its
            // partner is zero. Capture its conditions before dropping the term.
            if(normalizeInputs) {
                workflowApply(left,workflowInvoke(workflowRequest(left,"simplify"),span));
                workflowApply(right,workflowInvoke(workflowRequest(right,"simplify"),span));
            }
        }
        workflowMerge(value,left);
        workflowMerge(value,right);
        const auto operation=[&](std::string_view token,const std::string& a,const std::string& b) {
            if(!pointOperators)return workflowOperation(token,a,b);
            if(!token.empty()&&token.front()=='.')token.remove_prefix(1);
            const auto name=token=="+"?"mpadd":token=="-"?"mpsub":token=="*"?"mpmul":
                            token=="/"?"mpdiv":"mppow";
            if(a.size()+b.size()>180000)fail("R2560","Point expression exceeds its size allowance.",span);
            return std::string(name)+"("+a+","+b+")";
        };
        const auto binary=[&](const std::string& a,const std::string& b){return operation(op,a,b);};
        if(aElement||bElement) {
            const auto& basis=aElement?left:right;
            value.type=Type::SymbolicElement;
            value.algebra=basis.algebra;
            value.gamma=basis.gamma;
            value.rows=basis.entries.size();
            value.entries.assign(value.rows,"0");
            setOrderedStructure(value,op,left,right);
            if(aElement&&bElement&&!workflowSameElementAlgebra(left,right))
                fail("R2560","Symbolic elements must share the same algebra definition and gamma.",span);
            if(op=="^"&&aElement&&!bElement) {
                long long power=0;
                const auto& text=right.entries.at(0);
                const auto parsed=std::from_chars(text.data(),text.data()+text.size(),power);
                if(parsed.ec!=std::errc{}||parsed.ptr!=text.data()+text.size()||power<1||power>16)
                    fail("R2560","Symbolic algebra powers in this workflow require a literal exponent from 1 to 16.",span);
                if(power>2&&(!left.algebra||!left.algebra->properties().powerAssociative.value||
                             left.algebra->properties().powerAssociative.evidence!=algebra::universal::Evidence::ProvedExact))
                    fail("R2560","Bracket this algebra power explicitly.",span);
                auto result=left;
                for(long long exponent=1;exponent<power;++exponent)
                    result=workflowBinary(std::move(result),left,"*",span,pointOperators,!pointOperators);
                setOrderedStructure(result,op,left,right);
                return result;
            }
            if(op=="*"&&aElement&&bElement) {
                const auto accumulate=[&](const auto& terms) {
                    for(const auto& term:terms) {
                        tick(span);
                        const auto& a=left.entries.at(term.left);
                        const auto& b=right.entries.at(term.right);
                        if(a=="0"||b=="0")continue;
                        if(pointOperators&&term.exact.empty())
                            fail("R2560","Point algebra multiplication requires an exact structure constant for every active term.",span);
                        const auto factor=term.exact.empty()?workflowApprox(term.coefficient):term.exact;
                        value.approximate=value.approximate||term.exact.empty();
                        const auto product=operation("*",factor,operation("*",a,b));
                        auto& out=value.entries.at(term.output);
                        out=operation("+",out,product);
                    }
                };
                if(value.algebra)accumulate(value.algebra->terms());
                else accumulate(workflowLegacyTerms(value.gamma));
                return value;
            }
            const auto embed=[&](SymbolicData& operand) {
                if(operand.type==Type::SymbolicElement)return;
                const auto scalar=operand.entries.at(0);
                operand.entries.assign(value.rows,"0");
                if(!value.algebra){operand.entries[0]=scalar;return;}
                const auto& unit=value.algebra->unit();
                if(unit.empty())fail("R2560","Adding a real scalar requires a validated algebra unit.",span);
                const auto exactUnit=SymbolicJson::parse(value.algebra->json()).at("unit");
                for(std::size_t i=0;i<unit.size();++i) {
                    const auto& coordinate=exactUnit.at(i);
                    std::string factor;
                    if(coordinate.is_array()) {
                        const auto rational=coordinate.at(0).get<std::string>();
                        const auto radical=coordinate.at(1).get<std::string>();
                        if(rational=="0"&&radical=="0")continue;
                        factor=radical=="0"?rational:"("+rational+")+("+radical+")*sqrt(2)";
                    } else if(coordinate.is_string()) {
                        factor=coordinate.get<std::string>();
                        if(factor=="0")continue;
                    } else {
                        if(unit[i]==0)continue;
                        if(unit[i]==1||unit[i]==-1)factor=unit[i]==1?"1":"-1";
                        else {
                            if(pointOperators)
                                fail("R2560","Point scalar embedding requires exact unit coordinates.",span);
                            factor=workflowApprox(unit[i]);
                        }
                    }
                    operand.entries[i]=operation("*",factor,scalar);
                }
            };
            if(!aElement||!bElement) {
                if(op=="*"||op=="/") {
                    if(op=="/"&&!aElement)fail("R2560","Symbolic division requires a central scalar divisor.",span);
                    const auto& scalar=(aElement?right:left).entries.at(0);
                    for(std::size_t i=0;i<value.rows;++i)value.entries[i]=binary(basis.entries[i],scalar);
                    return value;
                }
                embed(left);
                embed(right);
            }
            for(std::size_t i=0;i<value.rows;++i)value.entries[i]=binary(left.entries[i],right.entries[i]);
            return value;
        }
        const bool aMatrix=left.type==Type::SymbolicMatrix,bMatrix=right.type==Type::SymbolicMatrix;
        if(aMatrix||bMatrix) {
            value.type=Type::SymbolicMatrix;
            const auto& shape=aMatrix?left:right;
            value.rows=shape.rows;
            value.columns=shape.columns;
            if(op=="*"&&aMatrix&&bMatrix) {
                if(left.columns!=right.rows||left.rows*right.columns>4096)
                    fail("R2560","Symbolic matrix product has incompatible or excessive dimensions.",span);
                value.columns=right.columns;
                value.entries.assign(value.rows*value.columns,"0");
                for(std::size_t i=0;i<value.rows;++i)for(std::size_t j=0;j<value.columns;++j)
                    for(std::size_t k=0;k<left.columns;++k) {
                        tick(span);
                        auto& v=value.entries[i*value.columns+j];
                        v=operation("+",v,binary(left.entries[i*left.columns+k],right.entries[k*right.columns+j]));
                    }
            } else {
                if(aMatrix&&bMatrix&&(left.rows!=right.rows||left.columns!=right.columns))
                    fail("R2560","Symbolic matrices require matching shapes.",span);
                if(!op.empty()&&op[0]=='.')op.erase(0,1);
                for(std::size_t i=0;i<shape.entries.size();++i)
                    value.entries.push_back(binary(left.entries[aMatrix?i:0],right.entries[bMatrix?i:0]));
            }
            return value;
        }
        if(!op.empty()&&op[0]=='.')op.erase(0,1);
        value.entries={binary(left.entries.at(0),right.entries.at(0))};
        return value;
    }

    SymbolicData workflowRuntimeBinary(SymbolicData left,SymbolicData right,const std::string& op,SourceSpan span) {
        WorkflowPrecision policy;
        workflowInheritPrecision(policy,left);
        workflowInheritPrecision(policy,right);
        if(policy.digits) {
            auto candidate=workflowBinary(left,right,op,span,true);
            if(workflowPromotePoint(candidate,policy,span))return candidate;
        }
        return workflowBinary(std::move(left),std::move(right),op,span);
    }

    SymbolicData workflowLiftValue(const Value& input,SourceSpan span) {
        if(const auto* item=std::get_if<SymbolicValue>(&input)) {
            auto data=**item;
            if(language::precisionScalarType(data.type))data.type=Type::Symbolic;
            return data;
        }
        SymbolicData data;
        const auto coefficients=[&](const auto& values) {
            data.type=Type::SymbolicElement;
            data.rows=values.size();
            for(const auto coefficient:values)
                data.entries.push_back(coefficient==0?"0":workflowApprox(coefficient));
            data.approximate=true;
        };
        if(const auto* i=std::get_if<I>(&input))data.entries={std::to_string(*i)};
        else if(const auto* d=std::get_if<double>(&input)){data.entries={workflowApprox(*d)};data.approximate=true;}
        else if(const auto* c=std::get_if<std::complex<double>>(&input)){
            const auto real=c->real()==0?"0":workflowApprox(c->real());
            const auto imaginary=c->imag()==0?"0":workflowApprox(c->imag());
            data.entries={"("+real+")+I*("+imaginary+")"};
            data.complex=true;
            data.approximate=true;
        } else if(const auto* p=std::get_if<P>(&input)){coefficients(p->coefficients());data.gamma=workflowGamma();}
        else if(const auto* e=std::get_if<UniversalElement>(&input)){coefficients(e->coefficients());data.algebra=e->definition();}
        else if(const auto* m=std::get_if<MatrixValue>(&input);m&&!(*m)->pentarnion) {
            data.type=Type::SymbolicMatrix;
            data.rows=(*m)->rows;
            data.columns=(*m)->columns;
            for(const auto& coefficient:(*m)->values)data.entries.push_back(workflowApprox(coefficient.coefficients()[0]));
            data.approximate=true;
        } else fail("R2560","The checked value cannot be lifted to a symbolic expression.",span);
        return data;
    }

    static bool workflowElementary(std::string_view name) {
        return algebra::scalar_math::hasRealUnary(name)||symbolic::jacobiName(name)||name=="atan2"||name=="hypot"||
            name=="conj"||name=="arg"||name=="realpart"||name=="imagpart";
    }

#include "precision_scalar_runtime.inc"

    SymbolicData workflowLift(const Expr& expression,std::size_t depth,std::string relativeTo={},bool ordinaryPoint=false) {
        const auto span=expression.span;
        tick(span);
        if(depth>256)fail("R1005","Symbolic expression depth limit exceeded.",span);
        if(language::precisionScalarType(expression.type))
            return workflowLiftValue(evaluate(expression,depth+1),span);
        const auto lift=[&](std::size_t i){return workflowLift(*expression.children.at(i),depth+1,{},ordinaryPoint);};
        SymbolicData data;
        switch(expression.kind) {
        case ExprKind::RealLiteral:
            if(symbolicDecimalLiterals_)return workflowLiftValue(evaluate(expression,depth+1),span);
            [[fallthrough]];
        case ExprKind::IntegerLiteral:
            data.entries={expression.text};return data;
        case ExprKind::StringLiteral: {
            std::map<std::string,std::string> aliases;
            std::map<std::string,SymbolicValue> symbols;
            aliases.emplace("I","I");
            for(const auto& [display,value]:variables_)
                if(const auto* symbol=std::get_if<SymbolicValue>(&value);symbol&&
                   (*symbol)->entries.size()==1&&(*symbol)->names.contains((*symbol)->entries[0])) {
                    aliases[display]=(*symbol)->entries[0];
                    symbols.emplace(display,*symbol);
                }
            std::set<std::string> referenced;
            data.entries={symbolicReplaceNames(expression.text,aliases,&referenced)};
            for(const auto& name:referenced) {
                if(const auto match=symbols.find(name);match!=symbols.end())workflowMerge(data,*match->second);
                else if(name=="I")data.complex=true;
            }
            return data;
        }
        case ExprKind::Reference: {
            if(const auto found=variables_.find(expression.text);found!=variables_.end()) {
                auto operand=workflowLiftValue(found->second,span);
                if(operand.type==Type::SymbolicElement&&!operand.metadata.contains("ordered"))
                    operand.metadata["operand_name"]=expression.text;
                return operand;
            }
            if(expression.text=="pi"){data.entries={"pi"};return data;}
            const std::array<std::string_view,5> basis{"1","i","j","k","ell"};
            const auto found=std::find(basis.begin(),basis.end(),expression.text);
            if(found!=basis.end()) {
                data.type=Type::SymbolicElement;data.rows=5;data.gamma=workflowGamma();
                data.entries.assign(5,"0");data.entries[static_cast<std::size_t>(found-basis.begin())]="1";
                return data;
            }
            break;
        }
        case ExprKind::Member:
            if(expression.type==Type::Element&&expression.children[0]->type==Type::Algebra&&expression.schema&&expression.schema->algebra) {
                data.type=Type::SymbolicElement;
                data.algebra=expression.schema->algebra;
                data.rows=data.algebra->dimension();
                data.entries.assign(data.rows,"0");
                const auto& basis=data.algebra->basis();
                if(const auto it=std::find(basis.begin(),basis.end(),expression.text);it!=basis.end())
                    data.entries[static_cast<std::size_t>(it-basis.begin())]="1";
                return data;
            }
            break;
        case ExprKind::Group:return lift(0);
        case ExprKind::Unary:
            if(expression.text=="-"||expression.text=="+") {
                data=lift(0);
                if(expression.text=="-") {
                    for(auto& entry:data.entries)if(entry!="0")entry="-("+entry+")";
                    data.metadata.erase("ordered");
                    data.metadata.erase("operand_name");
                    WorkflowPrecision policy;
                    if(ordinaryPoint)workflowInheritPrecision(policy,data);
                    if(policy.digits)workflowPromotePoint(data,policy,span);
                }
                return data;
            }
            break;
        case ExprKind::Binary:
            if(symbolicDecimalLiterals_&&(expression.text=="^"||expression.text==".^")&&
               (expression.type==Type::Real||expression.type==Type::Complex)&&
               expression.children[1]->type==Type::Real)
                return workflowLiftValue(evaluate(expression,depth+1),span);
            if(expression.text=="+"||expression.text=="-"||expression.text=="*"||expression.text=="/"||
               expression.text=="^"||expression.text==".*"||expression.text=="./"||expression.text==".^")
                return ordinaryPoint?workflowRuntimeBinary(lift(0),lift(1),expression.text,span):
                                     workflowBinary(lift(0),lift(1),expression.text,span);
            break;
        case ExprKind::PentConstructor:
            data.type=Type::SymbolicElement;
            data.gamma=workflowGamma();
            data.rows=5;
            [[fallthrough]];
        case ExprKind::MatrixLiteral: {
            if(expression.kind==ExprKind::MatrixLiteral) {
                data.type=Type::SymbolicMatrix;
                data.rows=expression.rows;
                data.columns=expression.columns;
            }
            if(data.rows*data.columns>4096)fail("R2560","Symbolic matrix exceeds 4096 entries.",span);
            WorkflowPrecision policy;
            for(std::size_t i=0;i<expression.children.size();++i) {
                const auto entry=lift(i);
                if(entry.type!=Type::Symbolic||entry.entries.size()!=1)fail("R2560","A symbolic coordinate must be scalar.",span);
                if(ordinaryPoint)workflowInheritPrecision(policy,entry);
                workflowMerge(data,entry);
                data.entries.push_back(entry.entries[0]);
            }
            if(data.entries.size()!=data.rows*data.columns)fail("R2560","A symbolic matrix requires explicit scalar entries.",span);
            if(policy.digits)workflowPromotePoint(data,policy,span);
            return data;
        }
        case ExprKind::Call:
            if(expression.text=="evalf")return workflowLiftValue(evaluate(expression,depth+1),span);
            if(expression.text=="complex"&&expression.children.size()==2) {
                const auto real=lift(0), imaginary=lift(1);
                if(real.type!=Type::Symbolic||imaginary.type!=Type::Symbolic||real.complex||imaginary.complex)
                    fail("R2560","A complex value needs real scalar coordinates.",span);
                workflowMerge(data,real);
                workflowMerge(data,imaginary);
                data.complex=true;
                data.entries={"("+real.entries.at(0)+")+I*("+imaginary.entries.at(0)+")"};
                WorkflowPrecision policy;
                if(ordinaryPoint) {
                    workflowInheritPrecision(policy,real);
                    workflowInheritPrecision(policy,imaginary);
                }
                if(policy.digits)workflowPromotePoint(data,policy,span);
                return data;
            }
            if(workflowElementary(expression.text)) {
                const auto numericalElement=[](const auto& child){
                    return child->type==Type::Pentarnion||child->type==Type::Element;
                };
                if(std::any_of(expression.children.begin(),expression.children.end(),numericalElement))
                    return workflowLiftValue(evaluate(expression,depth+1),span);
                std::string text=expression.text+"(";
                WorkflowPrecision policy;
                for(std::size_t i=0;i<expression.children.size();++i) {
                    const auto entry=lift(i);
                    if(entry.type!=Type::Symbolic)fail("R2560","Symbolic elementary functions require scalars.",span);
                    if(ordinaryPoint)workflowInheritPrecision(policy,entry);
                    workflowMerge(data,entry);
                    if(i)text+=',';
                    text+=entry.entries.at(0);
                }
                data.entries={text+")"};
                if(policy.digits)workflowPromotePoint(data,policy,span);
                return data;
            }
            break;
        default:break;
        }
        // For a checked user-symbolic call, use its existing typed runtime result.
        if(language::symbolicType(expression.type)&&(expression.kind==ExprKind::Call||expression.kind==ExprKind::Index||expression.kind==ExprKind::Transpose||
           expression.kind==ExprKind::Member||expression.kind==ExprKind::Invoke))
            return workflowLiftValue(evaluate(expression,depth+1),span);
        if(symbolicDecimalLiterals_&&(expression.type==Type::Real||expression.type==Type::Integer||
            expression.type==Type::Complex||expression.type==Type::RealMatrix||
            expression.type==Type::Pentarnion||expression.type==Type::Element))
            return workflowLiftValue(evaluate(expression,depth+1),span);
        fail("R2560",relativeTo.empty()?"This checked expression is outside the exact symbolic subset.":"Unsupported expression in "+relativeTo+".",span);
    }
#include "symbolic_workflow_source.inc"
#include "advanced_symbolic_helpers.inc"
#include "symbolic_mp_ode_runtime.inc"
#include "symbolic_mp_fractional_runtime.inc"
#include "symbolic_mp_boundary_runtime.inc"
#include "symbolic_predicate_runtime.inc"
#include "symbolic_rewrite_runtime.inc"
#include "precision_tensor_linear.inc"
#include "symbolic_workflow_calls.inc"
