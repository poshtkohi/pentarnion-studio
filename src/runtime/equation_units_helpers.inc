    struct EquationExponent {
        int numerator=0;
        int denominator=1;
        bool operator==(const EquationExponent&) const=default;
    };
    struct EquationUnit {
        std::array<EquationExponent,7> dimensions{};
        bool zero=false;
    };

    EquationExponent equationExponent(long long numerator,long long denominator,
                                      SourceSpan span,int limit=128) {
        if(!denominator)fail("R2521","An exact equation unit exponent has a nonzero denominator.",span);
        if(denominator<0){numerator=-numerator;denominator=-denominator;}
        const auto divisor=std::gcd(numerator,denominator);
        numerator/=divisor;
        denominator/=divisor;
        if(denominator>32||std::abs(numerator)>limit*denominator)
            fail("R2521","The propagated equation unit exceeds its exponent or denominator allowance.",span);
        return {static_cast<int>(numerator),static_cast<int>(denominator)};
    }

    EquationUnit combineEquationUnits(const EquationUnit& a,const EquationUnit& b,int sign,
                                      SourceSpan span,int limit=128) {
        EquationUnit unit;
        unit.zero=a.zero||b.zero;
        for(std::size_t axis=0;axis<unit.dimensions.size();++axis){
            const auto x=a.dimensions[axis],y=b.dimensions[axis];
            unit.dimensions[axis]=equationExponent(
                static_cast<long long>(x.numerator)*y.denominator+sign*static_cast<long long>(y.numerator)*x.denominator,
                x.denominator*y.denominator,span,limit);
        }
        return unit;
    }

    EquationUnit powerEquationUnit(EquationUnit unit,EquationExponent power,SourceSpan span) {
        for(auto& exponent:unit.dimensions)
            exponent=equationExponent(static_cast<long long>(exponent.numerator)*power.numerator,
                                      exponent.denominator*power.denominator,span);
        return unit;
    }

    std::optional<EquationExponent> exactEquationPower(const Expr& expression,SourceSpan span) {
        if(expression.kind==ExprKind::Group)
            return exactEquationPower(*expression.children[0],span);
        if(expression.kind==ExprKind::Unary&&(expression.text=="+"||expression.text=="-")){
            auto power=exactEquationPower(*expression.children[0],span);
            if(power&&expression.text=="-")power->numerator=-power->numerator;
            return power;
        }
        if(expression.kind==ExprKind::IntegerLiteral){
            int numerator=0;
            const auto parsed=std::from_chars(expression.text.data(),expression.text.data()+expression.text.size(),numerator);
            if(parsed.ec!=std::errc{}||parsed.ptr!=expression.text.data()+expression.text.size()||
               numerator< -1024||numerator>1024)
                return {};
            return EquationExponent{numerator,1};
        }
        if(expression.kind!=ExprKind::Binary||expression.text!="/")return {};
        const auto left=exactEquationPower(*expression.children[0],span);
        const auto right=exactEquationPower(*expression.children[1],span);
        if(!left||!right||left->denominator!=1||right->denominator!=1)return {};
        return equationExponent(left->numerator,right->numerator,span,32);
    }

    std::vector<EquationUnit> equationParameterUnits(const language::FunctionDefinition& function,
            const std::map<std::string,Value>& declarations,SourceSpan span) {
        units::Module module(options_.numericModuleDirectory);
        std::vector<EquationUnit> inputs;
        inputs.reserve(function.parameters.size());
        for(const auto& parameter:function.parameters){
            const auto found=declarations.find(parameter.name);
            if(found==declarations.end())
                fail("R2521","Missing equation unit annotation for parameter: "+parameter.name,span);
            const auto* text=std::get_if<std::string>(&found->second);
            if(!text)fail("R2521","Equation annotations require SI unit strings.",span);

            EquationUnit input;
            constexpr auto scaleDiagnostic="Equation annotations use coherent linear SI units; convert scaled, affine or logarithmic magnitudes before native execution.";
            try{
                // Keep the original parser and module entry point for existing integer labels.
                const auto legacy=module.parse(*text);
                if(legacy.scale!=1)fail("R2521",scaleDiagnostic,span);
                for(std::size_t axis=0;axis<input.dimensions.size();++axis)
                    input.dimensions[axis]={legacy.dimensions[axis],1};
            }catch(const units::Error& error){
                if(error.status!=1)throw;
                const auto parsed=module.parseExtended(*text);
                if(parsed.kind!=PENTA_UNIT_LINEAR||parsed.scale!=1)fail("R2521",scaleDiagnostic,span);
                for(std::size_t axis=0;axis<input.dimensions.size();++axis)
                    input.dimensions[axis]=equationExponent(parsed.numerator[axis],parsed.denominator[axis],span);
            }
            inputs.push_back(input);
        }
        if(declarations.size()!=inputs.size())
            fail("R2521","Equation unit annotations contain an unknown parameter.",span);
        return inputs;
    }

    std::vector<EquationUnit> equationFunctionUnits(const language::FunctionDefinition& function,
            const std::vector<EquationUnit>& inputs,SourceSpan span) {
        std::map<std::string,EquationUnit> environment;
        for(std::size_t index=0;index<inputs.size();++index)
            environment.emplace(function.parameters[index].name,inputs[index]);
        std::vector<EquationUnit> returned;
        std::size_t visited=0;
        const auto compatible=[](const EquationUnit& a,const EquationUnit& b){
            return a.zero||b.zero||a.dimensions==b.dimensions;
        };
        const auto dimensionless=[](const EquationUnit& unit){
            return unit.zero||unit.dimensions==EquationUnit{}.dimensions;
        };
        std::function<EquationUnit(const language::ExprPtr&,std::size_t)> expression;
        expression=[&](const auto& value,std::size_t depth)->EquationUnit{
            if(!value||depth>128||++visited>20000)
                fail("R2521","Equation unit propagation exceeds its checked AST allowance.",span);
            tick(value->span);
            const auto& node=*value;
            const auto child=[&](std::size_t index){return expression(node.children.at(index),depth+1);};
            const auto combine=[&](const EquationUnit& a,const EquationUnit& b,int sign){
                return combineEquationUnits(a,b,sign,node.span);
            };
            switch(node.kind){
            case ExprKind::IntegerLiteral:case ExprKind::RealLiteral:{
                double number=0;
                const auto parsed=std::from_chars(node.text.data(),node.text.data()+node.text.size(),number);
                return {{},parsed.ec==std::errc{}&&number==0};
            }
            case ExprKind::Reference:{
                const auto found=environment.find(node.text);
                if(found!=environment.end())return found->second;
                if(node.type==Type::Pentarnion&&(node.text=="i"||node.text=="j"||node.text=="k"||node.text=="ell"))return {};
                fail("R2521","No equation unit annotation/local unit is available for: "+node.text,node.span);
            }
            case ExprKind::Member:
                if(node.type==Type::Element&&!node.children.empty()&&node.children[0]->type==Type::Algebra)return {};
                break;
            case ExprKind::Group:case ExprKind::Transpose:case ExprKind::Index:return child(0);
            case ExprKind::Unary:{
                const auto unit=child(0);
                if(node.text!="!"&&node.text!="~")return unit;
                if(!dimensionless(unit))fail("R2521","Logical conditions require dimensionless operands.",node.span);
                return {};
            }
            case ExprKind::MatrixLiteral:{
                EquationUnit result{{},true};
                for(const auto& item:node.children){
                    const auto unit=expression(item,depth+1);
                    if(!compatible(result,unit))
                        fail("R2521","Every entry in a homogeneous physical matrix must have matching dimensions.",node.span);
                    if(!unit.zero)result=unit;
                }
                return result;
            }
            case ExprKind::PentConstructor:return child(0);
            case ExprKind::Binary:{
                const auto a=child(0),b=child(1);
                const auto& op=node.text;
                const bool additive=op=="+"||op=="-";
                if(additive||op=="=="||op=="!="||op=="~="||op=="<"||op=="<="||op==">"||op==">="){
                    if(!compatible(a,b))fail("R2521","Addition/comparison combines incompatible physical dimensions.",node.span);
                    return additive?(a.zero?b:a):EquationUnit{};
                }
                if(op=="*"||op==".*")return combine(a,b,1);
                if(op=="/"||op=="./")return combine(a,b,-1);
                if(op=="\\")return combine(b,a,-1);
                if(op=="^"||op==".^"){
                    if(!dimensionless(b))fail("R2521","A physical exponent must be dimensionless.",node.span);
                    if(dimensionless(a))return {};
                    const auto power=exactEquationPower(*node.children[1],node.span);
                    if(!power||std::abs(power->numerator)>32*power->denominator)
                        fail("R2521","A dimensional power needs an exact literal integer or a fraction of signed integer literals, with magnitude and denominator at most 32.",node.span);
                    return powerEquationUnit(a,*power,node.span);
                }
                if(op=="&&"||op=="||"){
                    if(!dimensionless(a)||!dimensionless(b))
                        fail("R2521","Logical conditions require dimensionless operands.",node.span);
                    return {};
                }
                break;
            }
            case ExprKind::Call:{
                const auto& name=node.text;
                if(name=="element"){
                    if(node.children.size()<2)break;
                    if(node.children.size()==2)return child(1);
                    EquationUnit result{{},true};
                    for(std::size_t index=1;index<node.children.size();++index){
                        const auto unit=child(index);
                        if(!compatible(result,unit))fail("R2521","Element coefficients have incompatible units.",node.span);
                        if(!unit.zero)result=unit;
                    }
                    return result;
                }
                if(name=="algebra_basis"||name=="size"||name=="numel"||name=="length")return {};
                if(node.children.empty())break;
                const auto a=child(0);
                if(name=="coeff"||name=="algebra_coefficients"||name=="scalar"||name=="pure"||name=="conj"||
                   name=="transpose"||name=="sum"||name=="mean"||name=="norm"||name=="algebra_norm"||name=="abs")return a;
                if(name=="norm2")return combine(a,a,1);
                if(name=="inv")return combine(EquationUnit{},a,-1);
                if(name=="commutator")return combine(a,child(1),1);
                if(name=="associator")return combine(combine(a,child(1),1),child(2),1);
                if(name=="hypot"||name=="atan2"){
                    const auto b=child(1);
                    if(!compatible(a,b))fail("R2521","hypot/atan2 operands require compatible dimensions.",node.span);
                    return name=="hypot"?(a.zero?b:a):EquationUnit{};
                }
                if(name=="sqrt"||name=="cbrt")return powerEquationUnit(a,{1,name=="sqrt"?2:3},node.span);
                if(algebra::scalar_math::hasRealUnary(name)){
                    if(!dimensionless(a))fail("R2521",name+" requires a dimensionless argument.",node.span);
                    return {};
                }
                break;
            }
            default:break;
            }
            fail("R2521","No equation-level dimensional rule is defined for this checked expression.",node.span);
        };
        std::function<void(const std::vector<language::Statement>&)> body;
        body=[&](const auto& statements){
            for(const auto& statement:statements){
                switch(statement.kind){
                case language::StatementKind::Declaration:
                    environment.insert_or_assign(statement.name,expression(statement.expression,0));
                    break;
                case language::StatementKind::Assignment:case language::StatementKind::IndexedAssignment:{
                    const auto found=environment.find(statement.name);
                    const auto unit=expression(statement.expression,0);
                    if(found==environment.end()||!compatible(found->second,unit))
                        fail("R2521","Assignment changes a local physical dimension.",statement.span);
                    if(found->second.zero&&!unit.zero)found->second=unit;
                    break;
                }
                case language::StatementKind::If:{
                    if(!dimensionless(expression(statement.expression,0)))
                        fail("R2521","An if condition must be dimensionless.",statement.span);
                    const auto outer=environment;
                    body(statement.body);
                    auto thenUnits=std::move(environment);
                    environment=outer;
                    body(statement.alternative);
                    auto merged=outer;
                    for(auto& [name,unit]:merged){
                        const auto& thenUnit=thenUnits.at(name);
                        const auto& elseUnit=environment.at(name);
                        if(!compatible(elseUnit,thenUnit))
                            fail("R2521","Branches assign incompatible physical dimensions.",statement.span);
                        unit=thenUnit.zero?elseUnit:thenUnit;
                    }
                    environment=std::move(merged);
                    break;
                }
                case language::StatementKind::Return:{
                    std::vector<EquationUnit> result;
                    if(statement.expression->kind==ExprKind::TupleLiteral)
                        for(const auto& value:statement.expression->children)result.push_back(expression(value,0));
                    else result.push_back(expression(statement.expression,0));
                    if(returned.empty()){
                        returned=std::move(result);
                        break;
                    }
                    if(result.size()!=returned.size())
                        fail("R2521","Return branches have different physical result arity.",statement.span);
                    for(std::size_t index=0;index<result.size();++index){
                        if(!compatible(returned[index],result[index]))
                            fail("R2521","Return branches have incompatible physical dimensions.",statement.span);
                        if(returned[index].zero&&!result[index].zero)returned[index]=result[index];
                    }
                    break;
                }
                default:
                    fail("R2521","Equation unit propagation supports checked native numeric declarations, assignment, if and return.",statement.span);
                }
            }
        };
        body(function.body);
        if(returned.empty())fail("R2521","Equation unit checking requires a numeric return body.",span);
        return returned;
    }

    Value equationScaleAdvice(const Value& value,std::size_t states,SourceSpan span) {
        const auto* settings=recordFields(value);
        if(!settings||!settings->contains("state_scales")||!settings->contains("time_scale"))
            fail("R2521","ODE scale advice requires options(state_scales=...,time_scale=...[,relative_tolerance=...]).",span);
        for(const auto& [key,entry]:*settings){
            (void)entry;
            if(key!="state_scales"&&key!="time_scale"&&key!="relative_tolerance")
                fail("R2521","Unknown ODE scale advice option: "+key,span);
        }
        const auto scales=numericVector(settings->at("state_scales"),span,false);
        const auto timeScale=real(settings->at("time_scale"),span);
        const auto relativeTolerance=settings->contains("relative_tolerance")?
            real(settings->at("relative_tolerance"),span):ode::SolveOptions{}.rtol;
        const auto positive=[](double number){return std::isfinite(number)&&number>0;};
        if(scales.size()!=states||!std::all_of(scales.begin(),scales.end(),positive)||
           !positive(timeScale)||!positive(relativeTolerance)||relativeTolerance>1)
            fail("R2521","Supply one positive finite scale per ODE state, a positive finite time scale and a relative tolerance in (0,1].",span);

        std::vector<double> derivativeScales,absoluteTargets;
        derivativeScales.reserve(states);
        absoluteTargets.reserve(states);
        for(const auto scale:scales){
            const double derivative=scale/timeScale,absolute=relativeTolerance*scale;
            if(!positive(derivative)||!positive(absolute))
                fail("R2521","The characteristic derivative or tolerance scale exceeds binary64 range.",span);
            derivativeScales.push_back(derivative);
            absoluteTargets.push_back(absolute);
        }
        const auto [smallest,largest]=std::minmax_element(absoluteTargets.begin(),absoluteTargets.end());
        return makeRecord({
            {"relative_tolerance",relativeTolerance},{"time_scale",timeScale},
            {"state_scales",numericResult(scales,states,1,1,span)},
            {"derivative_scales",numericResult(derivativeScales,states,1,1,span)},
            {"absolute_tolerance_targets",numericResult(absoluteTargets,states,1,1,span)},
            {"conservative_scalar_atol",*smallest},
            {"advice",std::string(*smallest==*largest?
                "A single scalar atol matches the requested scale at every characteristic state.":
                "A single scalar atol must be no larger than the smallest target. Rescaling can avoid excessive resolution of larger coordinates.")}
        },span);
    }

    Value equationUnitsCall(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        if(arguments.size()!=2&&arguments.size()!=3)
            fail("R2521","Use unitcheck(callback_or_ode,options(parameter_name=\"SI_unit\",...)[,scale_options]).",span);
        const auto* declarations=recordFields(arguments[1]);
        if(!declarations)fail("R2521","Equation unit declarations require an options record.",span);
        try{
            std::vector<EquationUnit> outputs,inputs;
            std::string name;
            bool isOde=false;
            if(const auto* function=std::get_if<FunctionValue>(&arguments[0])){
                if(!function->definition||!function->builtin.empty())
                    fail("R2521","Equation units require a typed source function.",span);
                if(arguments.size()!=2)fail("R2521","Characteristic scale advice requires an ODE model.",span);
                inputs=equationParameterUnits(*function->definition,*declarations,span);
                outputs=equationFunctionUnits(*function->definition,inputs,span);
                name=function->definition->name;
            }else if(const auto* model=std::get_if<ModelValue>(&arguments[0])){
                isOde=true;
                const auto function=ode::rhsFunction(*model->definition);
                inputs=equationParameterUnits(function,*declarations,span);
                outputs=equationFunctionUnits(function,inputs,span);
                name=model->definition->name;
                if(outputs.size()!=model->definition->states.size())
                    fail("R2521","ODE dimensional result layout is incomplete.",span);
                for(std::size_t index=0;index<outputs.size();++index){
                    // rhsFunction orders state, fixed parameters, and then time.
                    const auto expected=combineEquationUnits(inputs[index],inputs.back(),-1,span,256);
                    if(!outputs[index].zero&&outputs[index].dimensions!=expected.dimensions)
                        fail("R2521","ODE right-hand side dimensions must equal state/time for: "+model->definition->states[index].name,span);
                    outputs[index]=expected;
                }
            }else fail("R2521","unitcheck requires a checked function or ODE model.",span);

            struct DimensionRows {
                std::vector<double> values,numerators,denominators;
                void append(const EquationUnit& unit){
                    for(const auto& exponent:unit.dimensions){
                        values.push_back(static_cast<double>(exponent.numerator)/exponent.denominator);
                        numerators.push_back(exponent.numerator);
                        denominators.push_back(exponent.denominator);
                    }
                }
            };
            DimensionRows results,parameters,jacobian;
            for(const auto& output:outputs)results.append(output);
            for(const auto& input:inputs){
                parameters.append(input);
                for(const auto& output:outputs)jacobian.append(combineEquationUnits(output,input,-1,span,256));
            }
            const bool rationalDimensions=std::any_of(jacobian.denominators.begin(),jacobian.denominators.end(),
                    [](double denominator){return denominator!=1;})||
                std::any_of(results.denominators.begin(),results.denominators.end(),[](double denominator){return denominator!=1;})||
                std::any_of(parameters.denominators.begin(),parameters.denominators.end(),[](double denominator){return denominator!=1;});
            std::map<std::string,Value> report{
                {"valid",I(1)},{"name",name},{"dimension_order",std::string("m,kg,s,A,K,mol,cd")},
                {"derivative_order",std::string("parameter_major_then_result; d(output)/d(parameter)")},
                {"status",std::string("dimensions_verified")},
                {"contract",std::string(rationalDimensions?
                    "coherent_si_exact_rational_dimensions; homogeneous_array_entries; numeric_execution_unchanged":
                    "coherent_si_integer_dimensions; homogeneous_array_entries; numeric_execution_unchanged")}
            };
            const auto appendRows=[&](std::string prefix,const DimensionRows& rows,std::size_t count){
                report.emplace(prefix+"_dimensions",numericResult(rows.values,count,7,1,span));
                report.emplace(prefix+"_numerators",numericResult(rows.numerators,count,7,1,span));
                report.emplace(prefix+"_denominators",numericResult(rows.denominators,count,7,1,span));
            };
            appendRows("result",results,outputs.size());
            appendRows("parameter",parameters,inputs.size());
            appendRows("jacobian",jacobian,inputs.size()*outputs.size());
            if(isOde&&arguments.size()==3)
                report.emplace("scale_advice",equationScaleAdvice(arguments[2],outputs.size(),span));
            return makeRecord(std::move(report),span);
        }catch(const units::Error& error){fail("R2521",error.what(),span);}
    }
