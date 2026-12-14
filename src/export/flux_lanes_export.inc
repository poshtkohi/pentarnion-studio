    struct FluxBatch {
        std::shared_ptr<const FunctionDefinition> definition;
        std::string name;
        bool planar;
    };
    std::vector<FluxBatch> fluxBatches_;

    static bool laneScalar(Type type){
        return type==Type::Real||type==Type::Integer||type==Type::Boolean;
    }
    static std::size_t laneWidth(Type type,const std::shared_ptr<const ValueSchema>& schema){
        if(laneScalar(type))return 1;
        if(type==Type::Element)
            if(const auto table=checkedTable(schema);table&&table->dimension()<=16)return table->dimension();
        return 0;
    }
    std::string lane(const std::string& operation,std::vector<std::string> values={})const{
        values.insert(values.begin(),q(operation));
        return helper("flux_lane",values);
    }
    std::string laneKey(const Expr& expression)const{
        const auto table=expression.type==Type::Element?checkedTable(expression.schema):nullptr;
        return q(table?table->hash():"");
    }
    bool laneExpressionSupported(const ExprPtr& ptr)const{
        if(!ptr||!laneWidth(ptr->type,ptr->schema))return false;
        const auto& expression=*ptr;
        const auto& children=expression.children;
        switch(expression.kind){
        case ExprKind::Reference:case ExprKind::IntegerLiteral:case ExprKind::RealLiteral:return true;
        case ExprKind::Group:return laneExpressionSupported(children.at(0));
        case ExprKind::Unary:
            return (expression.text=="+"||expression.text=="-"||expression.text=="!")&&laneExpressionSupported(children.at(0));
        case ExprKind::Binary:{
            static const std::set<std::string> operations{"+","-","*","/","^","<",">","<=",">=","==","!=","~="};
            if(!operations.contains(expression.text))return false;
            if((expression.text=="/"||expression.text=="^")&&children[1]->type==Type::Element)return false;
            if(expression.text=="^"&&children[0]->type==Type::Element)return false;
            return laneExpressionSupported(children.at(0))&&laneExpressionSupported(children.at(1));
        }
        case ExprKind::Call:{
            static const std::set<std::string> scalarFunctions{"sqrt","abs","log","exp","sin","cos","sinh","cosh","asinh","floor"};
            if(expression.function)return false;
            if(expression.text=="coeff")
                return children.size()==2&&children[0]->type==Type::Element&&laneExpressionSupported(children[0])&&children[1]->kind==ExprKind::IntegerLiteral;
            if(expression.text=="norm2"){
                if(children.size()!=1||children[0]->type!=Type::Element||!laneExpressionSupported(children[0]))return false;
                const auto table=checkedTable(children[0]->schema);
                return table&&!table->metric().empty();
            }
            return scalarFunctions.contains(expression.text)&&children.size()==1&&laneScalar(children[0]->type)&&laneExpressionSupported(children[0]);
        }
        default:return false;
        }
    }
    bool laneStatementsSupported(const std::vector<Statement>& body,std::set<std::string>& declared,
                                 bool inLoop)const{
        for(const auto& statement:body){
            switch(statement.kind){
            case StatementKind::Declaration:
                if(!declared.insert(statement.name).second)return false;
                [[fallthrough]];
            case StatementKind::Assignment:
                if(!laneWidth(statement.declaredType,statementSchema(statement))||!laneExpressionSupported(statement.expression))return false;
                break;
            case StatementKind::If:
                if(!laneExpressionSupported(statement.expression)||
                   !laneStatementsSupported(statement.body,declared,inLoop)||
                   !laneStatementsSupported(statement.alternative,declared,inLoop))return false;
                break;
            case StatementKind::While:
                if(inLoop||!laneExpressionSupported(statement.expression)||!laneStatementsSupported(statement.body,declared,true))return false;
                break;
            case StatementKind::Break:if(!inLoop)return false;break;
            default:return false;
            }
        }
        return true;
    }
    std::vector<ExprPtr> laneOutputs(const FunctionDefinition& definition)const{
        if(definition.body.empty()||definition.body.back().kind!=StatementKind::Return)return {};
        const auto& result=definition.body.back().expression;
        if(!result)return {};
        return result->kind==ExprKind::TupleLiteral?result->children:std::vector<ExprPtr>{result};
    }
    void prepareFluxBatches(){
        if(!options_.allowScientificAdapters)return;
        for(const auto& entry:functions_){
            const auto& definition=*entry.definition;
            if(!definition.native||!definition.captureNames.empty()||definition.body.empty())continue;
            bool parametersSupported=true;
            std::set<std::string> names;
            for(const auto& variable:definition.parameters){
                if(!laneWidth(variable.type,variable.schema))parametersSupported=false;
                names.insert(variable.name);
            }
            if(!parametersSupported)continue;
            const auto output=laneOutputs(definition);
            if(output.empty()||!std::all_of(output.begin(),output.end(),[&](const auto& argument){return laneExpressionSupported(argument);}))continue;
            const std::vector<Statement> body(definition.body.begin(),definition.body.end()-1);
            if(!laneStatementsSupported(body,names,false))continue;
            for(const bool planar:{false,true}){
                const auto signature=pdeFluxSignature(definition,planar);
                if(signature.error.empty()&&signature.fields.size()==output.size())
                    fluxBatches_.push_back({entry.definition,"p_batch_flux_"+std::to_string(fluxBatches_.size()),planar});
            }
        }
    }
    std::string fluxBatchHandle(const std::shared_ptr<const FunctionDefinition>& definition,bool planar,SourceSpan)const{
        for(const auto& batch:fluxBatches_)
            if(batch.definition==definition&&batch.planar==planar)return (python()?"":"@")+batch.name;
        return python()?"None":"[]";
    }
    std::string emitLaneExpression(const ExprPtr& ptr,const std::string& mask)const{
        const auto& expression=*ptr;
        const auto child=[&](std::size_t i){return emitLaneExpression(expression.children.at(i),mask);};
        switch(expression.kind){
        case ExprKind::IntegerLiteral:case ExprKind::RealLiteral:
            if(expression.text=="true"||expression.text=="false")return boolean(expression.text=="true");
            return expression.text;
        case ExprKind::Reference:return lane("get",{identifier(expression.text),mask});
        case ExprKind::Group:return "("+child(0)+")";
        case ExprKind::Unary:return lane("unary",{q(expression.text),child(0)});
        case ExprKind::Binary:
            return lane("bin",{q(expression.text=="~="?"!=":expression.text),child(0),child(1),
                laneKey(*expression.children[0]),laneKey(*expression.children[1])});
        case ExprKind::Call:
            if(expression.text=="coeff")return lane("coeff",{child(0),child(1)});
            if(expression.text=="norm2")return lane("norm2",{child(0),laneKey(*expression.children[0])});
            return lane("scalar",{q(expression.text),child(0)});
        default:unsupported("Unmapped batched flux expression.",expression.span);
        }
    }
    void laneIf(const std::string& mask,SourceSpan span){emit("if any("+mask+")"+(python()?":":""),span);++depth_;}
    void laneEnd(SourceSpan span){--depth_;if(!python())emit("end",span);}
    void laneBlock(const std::vector<Statement>& body,const std::string& mask,const std::string& live){
        for(const auto& statement:body){
            const auto active=live.empty()?mask:"("+mask+"&"+live+")";
            const auto id="p_lane_"+std::to_string(temporary_++);
            switch(statement.kind){
            case StatementKind::Declaration:case StatementKind::Assignment:{
                const auto variable=identifier(statement.name);
                if(statement.kind==StatementKind::Declaration)
                    emit(variable+" = "+lane("new",{"p_all_lanes",std::to_string(laneWidth(statement.declaredType,statementSchema(statement)))}),statement.span);
                laneIf(active,statement.span);
                emit(variable+" = "+lane("put",{variable,active,emitLaneExpression(statement.expression,active)}),statement.span);
                laneEnd(statement.span);
                break;
            }
            case StatementKind::If:{
                laneIf(active,statement.span);
                const auto yes=id+"_yes";
                const auto no=id+"_no";
                emit(yes+" = "+lane("select",{active,emitLaneExpression(statement.expression,active)}),statement.span);
                if(!statement.alternative.empty())emit(no+" = "+active+" & ~"+yes,statement.span);
                laneIf(yes,statement.span);
                laneBlock(statement.body,yes,live);
                laneEnd(statement.span);
                if(!statement.alternative.empty()){
                    laneIf(no,statement.span);
                    laneBlock(statement.alternative,no,live);
                    laneEnd(statement.span);
                }
                laneEnd(statement.span);
                break;
            }
            case StatementKind::While:{
                const auto running=id+"_running",counter=id+"_count";
                emit(running+" = "+(python()?active+".copy()":active),statement.span);
                emit(counter+" = 0",statement.span);
                emit("while any("+running+")"+(python()?":":""),statement.span);++depth_;
                emit(running+" = "+lane("select",{running,emitLaneExpression(statement.expression,running)}),statement.span);
                laneIf(running,statement.span);
                emit(counter+" = "+counter+"+1",statement.span);
                emit(lane("count_limit",{counter}),statement.span);
                laneBlock(statement.body,running,running);
                laneEnd(statement.span);
                laneEnd(statement.span);
                break;
            }
            case StatementKind::Break:
                emit(live+" = "+live+" & ~"+active,statement.span);
                break;
            default:unsupported("Unmapped batched flux statement.",statement.span);
            }
        }
    }
    void emitFluxBatches(){
        for(const auto& batch:fluxBatches_){
            const auto& definition=*batch.definition;
            if(definition.origin)source_=definition.origin->identity;
            const auto signature=pdeFluxSignature(definition,batch.planar);
            const std::string arguments="(p_time,p_x,p_y,p_nx,p_ny,p_state,p_parameters)";
            emit(python()?"def "+batch.name+arguments+":":"function p_result = "+batch.name+arguments,definition.span);
            ++depth_;
            emit("p_all_lanes = "+lane("all",{"p_state"}),definition.span);
            const auto bind=[&](std::size_t param,const std::string& value){
                emit(identifier(definition.parameters[param].name)+" = "+lane("rect",{value}),definition.parameters[param].span);
            };
            bind(0,"p_time");bind(1,"p_x");
            std::size_t offset=0,parameter=2;
            if(batch.planar){bind(parameter++,"p_y");bind(parameter++,"p_nx");bind(parameter++,"p_ny");}
            else bind(parameter++,"p_nx");
            for(const auto& field:signature.fields){
                const auto width=laneWidth(field.type,field.schema);
                bind(parameter++,lane("col",{"p_state",std::to_string(offset),std::to_string(offset+width)}));
                offset+=width;
            }
            for(std::size_t fixed=0;parameter<definition.parameters.size();++parameter,++fixed)
                bind(parameter,"p_parameters"+(python()?"["+std::to_string(fixed)+"]":"{"+std::to_string(fixed+1)+"}"));
            laneBlock(std::vector<Statement>(definition.body.begin(),definition.body.end()-1),"p_all_lanes",{});
            std::vector<std::string> results;
            const auto outputs=laneOutputs(definition);
            for(std::size_t i=0;i<outputs.size();++i)
                results.push_back(lane("repeat",{emitLaneExpression(outputs[i],"p_all_lanes"),"p_all_lanes",
                    std::to_string(laneWidth(signature.fields[i].type,signature.fields[i].schema))}));
            emit(python()?"return np.concatenate("+list(results,true)+",axis=1)":"p_result = ["+joinArguments(results)+"]",definition.body.back().span);
            --depth_;if(!python())emit("end",definition.span);
        }
    }
