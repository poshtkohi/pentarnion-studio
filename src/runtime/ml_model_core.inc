using MlFields = std::map<std::string,Value>;

    const penta_ml_training_api_v1& mlTrainingApi(SourceSpan span) {
        const auto& base=mlApi(span);
        if(!(base.capabilities&PENTA_ML_CAP_TRAINING))
            fail("R2790","The installed tensor provider does not include ML training. Rebuild or install a training-capable profile.",span);
        try {
            return detail::NativeModuleRegistry<penta_ml_training_api_v1>::get(
                detail::mlModulePath(options_.numericModuleDirectory),"penta_ml_query_training_v1",
                PENTA_ML_TRAINING_ABI_V1,[](const penta_ml_training_api_v1* api) {
                    return api->snapshot&&api->grad&&api->rows&&api->update&&api->finite;
                });
        } catch(const std::exception& error) {fail("R2790",error.what(),span);}
    }

    static const MlFields& mlFields(const Value& value,SourceSpan span) {
        if(const auto* record=std::get_if<RecordValue>(&value);record&&*record)return (*record)->fields;
        fail("R2790","Supply named values in options(...).",span);
    }
    static const Value* mlField(const MlFields& fields,std::string_view key) {
        const auto it=fields.find(std::string(key));
        return it==fields.end()?nullptr:&it->second;
    }
    static void mlOptions(const MlFields& fields,std::initializer_list<std::string_view> keys,SourceSpan span) {
        for(const auto& [key,value]:fields) {
            (void)value;
            if(std::find(keys.begin(),keys.end(),key)==keys.end())
                fail("R2790","Unknown ML training option: "+key+".",span);
        }
    }
    static std::string mlText(const MlFields& fields,std::string_view key,std::string fallback,SourceSpan span) {
        const auto* item=mlField(fields,key);
        if(!item)return fallback;
        if(const auto* value=std::get_if<std::string>(item))return *value;
        fail("R2790","ML option "+std::string(key)+" requires text.",span);
    }
    std::uint64_t mlCount(const MlFields& fields,std::string_view key,std::uint64_t fallback,
            std::uint64_t minimum,std::uint64_t maximum,SourceSpan span) {
        const auto* item=mlField(fields,key);
        const auto count=item?integer(*item,span):static_cast<I>(fallback);
        if(count<0||static_cast<std::uint64_t>(count)<minimum||static_cast<std::uint64_t>(count)>maximum)
            fail("R2790","ML option "+std::string(key)+" is outside the supported integer range.",span);
        return static_cast<std::uint64_t>(count);
    }
    double mlNumber(const MlFields& fields,std::string_view key,double fallback,SourceSpan span) {
        const auto* item=mlField(fields,key);
        const auto value=item?real(*item,span):fallback;
        if(!std::isfinite(value))fail("R2790","ML option "+std::string(key)+" must be finite.",span);
        return value;
    }
    static const MlFields& mlEmptyFields() {static const MlFields empty;return empty;}
    const MlFields& mlArgsOptions(const std::vector<Value>& args,std::size_t slot,SourceSpan span) {
        return args.size()>slot?mlFields(args[slot],span):mlEmptyFields();
    }
    static const Value& mlFieldRequired(const MlFields& fields,std::string_view key,SourceSpan span) {
        if(const auto* item=mlField(fields,key))return *item;
        fail("R2790","Missing ML binding for "+std::string(key)+".",span);
    }

    MlTensorValue mlTrainingTensor(const Value& value,SourceSpan span) {
        MlTensorValue tensor;
        if(const auto* resident=std::get_if<MlTensorValue>(&value))tensor=*resident;
        else {
            std::vector<Value> args{value,makeRecord({{"device",std::string("cpu")},{"dtype",std::string("float64")}},span)};
            tensor=std::get<MlTensorValue>(mlImport(args,span));
        }
        if(!tensor||!mlFloatingEntry(tensor->type().entry)||
           (tensor->native.dtype!=PENTA_ML_F32&&tensor->native.dtype!=PENTA_ML_F64))
            fail("R2790","Training requires real or algebra float32 or float64 tensors. Use explicit floating conversion.",span);
        return tensor;
    }
    MlTensorValue mlOnDevice(MlTensorValue tensor,penta_ml_device_v1 device,SourceSpan span) {
        if(mlSameDevice(tensor->native.device,device))return tensor;
        const auto& source=*tensor;
        return mlCreateHandle(*source.api,source.type(),source.shape,source.gamma,device,
            [&](auto** out,char* error,std::uint64_t length) {
                return source.api->transfer(source.value.get(),device,mlTensorByteLimit(),out,error,length);
            },span);
    }
    MlTensorValue mlSnapshot(const MlTensorValue& tensor,bool gradient,SourceSpan span) {
        const auto& api=mlTrainingApi(span);
        return mlCreateHandle(*tensor->api,tensor->type(),tensor->shape,tensor->gamma,tensor->native.device,
            [&](auto** out,char* error,std::uint64_t length) {
                return api.snapshot(tensor->value.get(),gradient,mlTensorByteLimit(),out,error,length);
            },span);
    }
    void mlFinite(const MlTensorValue& tensor,SourceSpan span) {
        const auto& api=mlTrainingApi(span);
        mlNativeCall([&](char* error,std::uint64_t length) {
            return api.finite(tensor->value.get(),error,length);
        },span);
    }
    static void mlMatch(const MlTensorValue& left,const MlTensorValue& right,SourceSpan span) {
        if(left->shape!=right->shape||left->native.dtype!=right->native.dtype||
           !mlSameDevice(left->native.device,right->native.device)||!mlSameEntry(left->type(),right->type()))
            fail("R2790","ML losses and gradients require identical shapes, dtypes, devices and immutable entry algebras.",span);
    }
    MlTensorValue mlTrainingOp(std::uint32_t operation,const MlTensorValue& left,const MlTensorValue& right,SourceSpan span) {
        (void)mlTrainingApi(span);
        if(operation==PENTA_ML_SUBTRACT)return mlCoordinateBinary(operation,*left,*right,span);
        if(left->type().entry!=Type::Real||(right&&right->type().entry!=Type::Real))
            fail("R2790","This operation requires real floating tensors. Use mlcoords or coordinate_mse for algebra coordinates.",span);
        auto resultType=left->type();
        auto resultShape=left->shape;
        if(right){
            mlMatch(left,right,span);
            resultShape.clear();
        }
        return mlExecute(*left,right.get(),std::move(resultType),std::move(resultShape),mlRequest(operation),span);
    }
    double mlScalar(const MlTensorValue& tensor,SourceSpan span) {
        if(!tensor->shape.empty()||tensor->type().entry!=Type::Real)fail("R2790","An ML loss must return one rank-zero real floating tensor.",span);
        const auto value=std::get<double>(mlRecover(*tensor,Type::Real,span));
        if(!std::isfinite(value))fail("R2790","The loss or metric is nonfinite.",span);
        return value;
    }
    MlTensorValue mlSelectRows(const MlTensorValue& source,std::span<const std::uint64_t> indices,SourceSpan span) {
        const auto& api=mlTrainingApi(span);
        auto shape=source->shape;
        if(shape.empty())fail("R2790","A minibatch tensor must have a sample axis.",span);
        shape.front()=indices.size();
        return mlCreateHandle(*source->api,source->type(),std::move(shape),source->gamma,source->native.device,
            [&](auto** out,char* error,std::uint64_t length) {
                return api.rows(source->value.get(),indices.data(),indices.size(),mlTensorByteLimit(),out,error,length);
            },span);
    }

    static bool mlAllowedCall(std::string_view name) {
        constexpr std::array<std::string_view,18> allowed{
            "mladd","mlmul","mlscale","mlmatmul","mlreshape","mlsum","mlmean",
            "mlsub","mltanh","mlrelu","mlmse","mlbce_logits","mlistraining",
            "mlalgmul","mlcoords","mlwrap","coordinate_mse","mlpagematmul"};
        return std::find(allowed.begin(),allowed.end(),name)!=allowed.end();
    }
    FunctionValue mlCheckedFunction(const Value& value,SourceSpan span) {
        const auto* root=std::get_if<FunctionValue>(&value);
        if(!root||!root->definition)fail("R2791","Supply a checked .p function handle such as @forward.",span);
        auto frozen=std::make_shared<CapturedEnvironment>();
        std::set<const language::FunctionDefinition*> active, checked;
        std::function<void(const FunctionValue&,const Environment*)> visit;
        visit=[&](const FunctionValue& current,const Environment* parent) {
            const auto* fn=current.definition.get();
            if(!fn||fn->native||!current.builtin.empty()||fn->result!=Type::MlTensor||
               fn->parameters.size()>64||!fn->captureNames.empty()||
               std::any_of(fn->parameters.begin(),fn->parameters.end(),[](const auto& p){return p.type!=Type::MlTensor;})||
               std::any_of(fn->parameterDefaults.begin(),fn->parameterDefaults.end(),[](const auto& e){return bool(e);}))
                fail("R2791","ML functions must be ordinary .p functions with explicitly typed mltensor inputs and one mltensor result. Pass constants as named bindings.",span);
            if(current.captures&&std::any_of(current.captures->values.begin(),current.captures->values.end(),
                    [](const auto& item){return !std::holds_alternative<FunctionValue>(item.second);}))
                fail("R2791","Pass data captures as explicit named ML constants.",span);
            const auto* scope=current.captures?&current.captures->values:parent;
            if(active.contains(fn)||active.size()>=24)
                fail("R2791","ML function graphs must be nonrecursive and at most 24 calls deep.",span);
            if(checked.contains(fn))return;
            if(fn->body.empty())fail("R2791","The checked ML function body is unavailable.",span);
            active.insert(fn);
            std::set<std::string> names;
            for(const auto& param:fn->parameters)names.insert(param.name);
            std::function<void(const Expr&,const std::set<std::string>&)> expression;
            expression=[&](const Expr& expr,const std::set<std::string>& local) {
                tick(span);
                switch(expr.kind){
                case ExprKind::IntegerLiteral:case ExprKind::RealLiteral:case ExprKind::Group:case ExprKind::MatrixLiteral:
                    break;
                case ExprKind::Reference:
                    if(!local.contains(expr.text))
                        throw functionFailure("R2791","Pass "+expr.text+" as an explicit ML argument or constant.",span,*fn,expr.span);
                    break;
                case ExprKind::Unary:case ExprKind::Binary:
                    if(expr.type!=Type::Integer&&expr.type!=Type::Real&&
                       !(expr.kind==ExprKind::Binary&&expr.type==Type::MlTensor&&(expr.text=="+"||expr.text=="-")))
                        throw functionFailure("R2791","Use the ML tensor operations for trainable tensor arithmetic.",span,*fn,expr.span);
                    break;
                case ExprKind::Call:
                    if(!mlAllowedCall(expr.text)){
                        const FunctionValue* helper=nullptr;
                        if(scope){const auto existing=scope->find(expr.text);if(existing!=scope->end())helper=std::get_if<FunctionValue>(&existing->second);}
                        if(!helper&&!scope){const auto existing=variables_.find(expr.text);if(existing!=variables_.end())helper=std::get_if<FunctionValue>(&existing->second);}
                        if(!helper)throw functionFailure("R2791","Unsupported call "+expr.text+" in a trainable function. Use checked ML tensor operations; copy to the host only after evaluation.",span,*fn,expr.span);
                        visit(*helper,scope);
                        const auto [it,added]=frozen->values.emplace(expr.text,FunctionValue{helper->definition,{},helper->builtin});
                        if(!added&&std::get<FunctionValue>(it->second).definition!=helper->definition)
                            fail("R2791","One ML function graph cannot contain different helper definitions under the same name.",span);
                    }
                    break;
                default:
                    throw functionFailure("R2791","Unsupported expression in an ML function.",span,*fn,expr.span);
                }
                for(const auto& child:expr.children)expression(*child,local);
            };
            std::function<void(const std::vector<language::Statement>&,std::set<std::string>)> block;
            block=[&](const auto& statements,std::set<std::string> local) {
                for(const auto& statement:statements){
                    if(statement.kind==language::StatementKind::If){
                        const auto& condition=*statement.expression;
                        if(condition.kind!=ExprKind::Call||condition.text!="mlistraining"||!condition.children.empty())
                            throw functionFailure("R2791","ML functions can branch only on mlistraining(). Data-dependent control flow and loops are unsupported.",span,*fn,statement.span);
                        block(statement.body,local);
                        block(statement.alternative,local);
                        continue;
                    }
                    if(!statement.expression||(statement.kind!=language::StatementKind::Declaration&&
                       statement.kind!=language::StatementKind::Assignment&&statement.kind!=language::StatementKind::Return))
                        throw functionFailure("R2791","Use only local assignments, a return, or if(mlistraining()) in an ML function.",span,*fn,statement.span);
                    expression(*statement.expression,local);
                    if(statement.kind==language::StatementKind::Assignment&&!local.contains(statement.name))
                        throw functionFailure("R2791","ML functions may assign only to existing local values.",span,*fn,statement.span);
                    if(statement.kind==language::StatementKind::Declaration)local.insert(statement.name);
                }
            };
            block(fn->body,std::move(names));
            active.erase(fn);
            checked.insert(fn);
        };
        visit(*root,nullptr);
        auto result=*root;
        result.captures=frozen->values.empty()?nullptr:std::move(frozen);
        return result;
    }
    std::string mlFunctionHash(const FunctionValue& forward,SourceSpan span) {
        nlohmann::json closure=nlohmann::json::object();
        const auto hash=[&](const FunctionValue& function) {
            const auto& def=*function.definition;
            if(!def.origin||!def.origin->source||def.span.offset>def.origin->source->size()||
                def.span.length>def.origin->source->size()-def.span.offset)
                fail("R2791","The model needs a checked source reference for its forward function and helpers.",span);
            return ode::detail::sha256(std::string_view(*def.origin->source).substr(def.span.offset,def.span.length));
        };
        closure["forward"]=hash(forward);
        if(forward.captures)for(const auto& [name,value]:forward.captures->values)
            closure["helpers"][name]=hash(std::get<FunctionValue>(value));
        return ode::detail::sha256(closure.dump());
    }

    bool mlTrainingMode_=false, mlForwardActive_=false;
    MlTensorValue mlRunFunction(const FunctionValue& callback,const std::vector<Value>& arguments,bool training,SourceSpan span) {
        struct Restore {
            Evaluator& owner;
            bool training, active;
            ~Restore(){owner.mlTrainingMode_=training;owner.mlForwardActive_=active;}
        } restore{*this,mlTrainingMode_,mlForwardActive_};
        mlTrainingMode_=training;
        mlForwardActive_=true;
        const auto result=callFunction(callback,arguments,span);
        if(const auto* value=std::get_if<MlTensorValue>(&result);value&&*value&&mlFloatingEntry((*value)->type().entry)){
            mlRequireFloat(**value,span);
            return *value;
        }
        fail("R2791","The checked ML function did not return a real or algebra floating tensor.",span);
    }

    static const MlModelData& mlModel(const Value& value,SourceSpan span) {
        if(const auto* model=std::get_if<MlModelValue>(&value);model&&*model)return **model;
        fail("R2790","Supply a model returned by mlbuild, mlfit or mlload.",span);
    }
    static const char* mlRoleName(MlBinding::Role role) {
        switch(role){
        case MlBinding::Role::Input:return "input";
        case MlBinding::Role::Parameter:return "parameter";
        case MlBinding::Role::Constant:return "constant";
        }
        return "";
    }
    static MlBinding::Role mlRole(std::string_view name,SourceSpan span) {
        if(name=="input")return MlBinding::Role::Input;
        if(name=="parameter")return MlBinding::Role::Parameter;
        if(name=="constant")return MlBinding::Role::Constant;
        fail("R2791","Use mlinput_like, mlparameter or mlconstant for each model binding.",span);
    }
    void mlFinishSchema(MlModelData& model,const MlTensorValue& output){
        auto schema=std::make_shared<language::ValueSchema>();
        schema->function=model.forward.definition;
        auto out=std::make_shared<MlDescriptor>(output->type());
        // Runtime mode and dynamic batch extents can both affect the result.
        out->dimensions.reset();
        schema->ml=out;
        std::map<std::string,std::shared_ptr<const language::ValueSchema>> slots;
        for(const auto& binding:model.bindings){
            auto tensor=std::make_shared<language::ValueSchema>();
            tensor->ml=std::make_shared<MlDescriptor>(binding.descriptor);
            const auto [slot,fresh]=slots.emplace(binding.slot,tensor);
            (void)fresh;
            auto bind=std::make_shared<language::ValueSchema>();
            bind->ml=tensor->ml;
            bind->mlBinding=binding.role==MlBinding::Role::Input?language::MlBindingKind::Input:
                binding.role==MlBinding::Role::Parameter?language::MlBindingKind::Parameter:language::MlBindingKind::Constant;
            bind->fields={{"kind",Type::String,{}},{"value",Type::MlTensor,slot->second},{"variable_batch",Type::Integer,{}}};
            schema->fields.push_back({binding.name,Type::Record,std::move(bind)});
        }
        model.schema=std::move(schema);
    }
    MlTensorMap mlModelInputs(const MlModelData& model,const MlFields& fields,SourceSpan span){
        MlTensorMap inputs;
        for(const auto& binding:model.bindings) {
            if(binding.role!=MlBinding::Role::Input)continue;
            auto tensor=mlTrainingTensor(mlFieldRequired(fields,binding.name,span),span);
            if(tensor->native.dtype!=mlDtype(binding.descriptor.dtype,span)||tensor->shape.size()!=binding.prototype.size())
                fail("R2791","ML input "+binding.name+" has the wrong rank or dtype.",span);
            if(!mlSameEntry(binding.descriptor,tensor->type()))
                fail("R2791","ML input "+binding.name+" has a different immutable algebra, basis or family parameter.",span);
            for(std::size_t axis=0;axis<tensor->shape.size();++axis) {
                const auto extent=binding.descriptor.dimensions->at(axis);
                if(extent&&tensor->shape[axis]!=*extent)
                    fail("R2791","ML input "+binding.name+" has an incompatible extent on axis "+std::to_string(axis+1)+".",span);
            }
            inputs.emplace(binding.name,mlOnDevice(std::move(tensor),model.device,span));
        }
        if(fields.size()!=inputs.size())fail("R2791","The model received surplus or unknown named inputs.",span);
        return inputs;
    }
    MlTensorValue mlForward(const MlModelData& model,const MlTensorMap& weights,const MlTensorMap& inputs,
            bool training,SourceSpan span) {
        std::vector<Value> arguments;
        for(const auto& binding:model.bindings){
            if(binding.role==MlBinding::Role::Input)arguments.emplace_back(inputs.at(binding.name));
            else if(binding.role==MlBinding::Role::Parameter)arguments.emplace_back(weights.at(binding.slot));
            else arguments.emplace_back(binding.constant);
        }
        return mlRunFunction(model.forward,arguments,training,span);
    }
    MlModelValue mlBuildModel(const std::vector<Value>& args,SourceSpan span) {
        auto model=std::make_shared<MlModelData>();
        model->forward=mlCheckedFunction(args[0],span);
        model->architecture=mlFunctionHash(model->forward,span);
        const auto& named=mlFields(args[1],span);
        const auto& options=mlArgsOptions(args,2,span);
        mlOptions(options,{"device","context"},span);
        model->context=mlText(options,"context",{},span);
        if(model->context.size()>4096)fail("R2791","ML model context is limited to 4096 UTF-8 bytes.",span);
        if(named.size()!=model->forward.definition->parameters.size()||named.empty())
            fail("R2791","Bind every formal argument exactly once, with no surplus names.",span);
        const auto optionDevice=mlText(options,"device",{},span);
        std::map<const RecordData*,std::string> identities;
        MlTensorMap prototypes;
        for(const auto& param:model->forward.definition->parameters){
            const auto& record=mlFieldRequired(named,param.name,span);
            const auto& fields=mlFields(record,span);
            if(fields.size()!=3)fail("R2791","Invalid binding record for "+param.name+".",span);
            const auto role=mlRole(mlText(fields,"kind",{},span),span);
            auto tensor=mlTrainingTensor(mlFieldRequired(fields,"value",span),span);
            if(model->bindings.empty())
                model->device=optionDevice.empty()?tensor->native.device:mlDevice(optionDevice,span);
            if(model->device.kind==PENTA_ML_AUTO)model->device=mlOnDevice(tensor,model->device,span)->native.device;
            tensor=mlOnDevice(tensor,model->device,span);
            mlFinite(tensor,span);
            MlBinding binding;
            binding.name=param.name;
            binding.slot=param.name;
            binding.role=role;
            binding.prototype=tensor->shape;
            binding.descriptor=tensor->type();
            const auto batch=mlCount(fields,"variable_batch",0,0,1,span);
            if(role==MlBinding::Role::Input) {
                if(batch&&tensor->shape.empty())fail("R2791","A variable batch input needs a first axis.",span);
                if(batch)binding.descriptor.dimensions->front().reset();
                prototypes.emplace(param.name,tensor);
            }else if(role==MlBinding::Role::Parameter){
                const auto identity=std::get<RecordValue>(record).get();
                const auto [it,fresh]=identities.emplace(identity,param.name);
                binding.slot=it->second;
                if(fresh)model->parameters.emplace(param.name,mlSnapshot(tensor,false,span));
            }else binding.constant=mlSnapshot(tensor,false,span);
            model->bindings.push_back(std::move(binding));
        }
        const auto output=mlForward(*model,model->parameters,prototypes,false,span);
        mlFinite(output,span);
        mlFinishSchema(*model,output);
        return model;
    }
