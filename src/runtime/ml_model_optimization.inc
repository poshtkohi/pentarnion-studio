struct MlHandleBatch {
        const penta_ml_api_v1& api;
        std::vector<penta_ml_tensor_v1*> handles;
        ~MlHandleBatch(){for(auto* handle:handles)if(handle)api.release(handle);}
    };
    MlTensorValue mlAdopt(const MlTensorValue& expected,penta_ml_tensor_v1*& raw,SourceSpan span) {
        return mlCreateHandle(*expected->api,expected->type(),expected->shape,expected->gamma,expected->native.device,
            [&](auto** wouldOwn,char*,std::uint64_t) {
                *wouldOwn=std::exchange(raw,nullptr);
                return PENTA_ML_OK;
            },span);
    }
    MlTensorMap mlTensorFields(const MlFields& fields,SourceSpan span) {
        MlTensorMap result;
        for(const auto& [name,value]:fields)result.emplace(name,mlTrainingTensor(value,span));
        return result;
    }
    Value mlTensorRecord(const MlTensorMap& values,SourceSpan span) {
        MlFields fields;
        for(const auto& [name,value]:values)fields.emplace(name,value);
        return makeRecord(std::move(fields),span);
    }
    MlTensorMap mlLeafs(const MlTensorMap& parameters,SourceSpan span) {
        if(parameters.empty()||parameters.size()>PENTA_ML_MAX_GRADIENTS)
            fail("R2791","A gradient request needs between one and 1024 named parameters.",span);
        MlTensorMap leaves;
        for(const auto& [name,value]:parameters)leaves.emplace(name,mlSnapshot(value,true,span));
        return leaves;
    }
    MlTensorMap mlGradients(const MlTensorValue& loss,const MlTensorMap& leaves,SourceSpan span) {
        if(!loss->shape.empty()||loss->type().entry!=Type::Real)
            fail("R2791","An ML objective must return a rank-zero real floating tensor.",span);
        mlFinite(loss,span);
        const auto& train=mlTrainingApi(span);
        std::vector<const penta_ml_tensor_v1*> inputs;
        for(const auto& [name,value]:leaves){
            (void)name;
            if(!mlSameDevice(value->native.device,loss->native.device))
                fail("R2791","The objective scalar and its parameters must be on the same device.",span);
            inputs.push_back(value->value.get());
        }
        MlHandleBatch result{*loss->api,std::vector<penta_ml_tensor_v1*>(leaves.size(),nullptr)};
        mlNativeCall([&](char* error,std::uint64_t length) {
            return train.grad(loss->value.get(),inputs.data(),inputs.size(),mlTensorByteLimit(),
                result.handles.data(),error,length);
        },span);
        MlTensorMap gradients;
        std::size_t i=0;
        for(const auto& [name,tensor]:leaves) {
            auto& handle=result.handles[i++];
            if(handle)gradients.emplace(name,mlAdopt(tensor,handle,span));
        }
        return gradients;
    }
    Value mlValueAndGrad(const std::vector<Value>& args,SourceSpan span) {
        const auto objective=mlCheckedFunction(args[0],span);
        const auto params=mlTensorFields(mlFields(args[1],span),span);
        const auto batch=mlTensorFields(mlFields(args[2],span),span);
        const auto& options=mlArgsOptions(args,3,span);
        mlOptions(options,{"training"},span);
        auto leaves=mlLeafs(params,span);
        std::vector<Value> inputs;
        for(const auto& formal:objective.definition->parameters) {
            const auto row=batch.find(formal.name);
            const auto weight=leaves.find(formal.name);
            if((row==batch.end())==(weight==leaves.end()))
                fail("R2791","Supply exactly one gradient parameter or batch binding for "+formal.name+".",span);
            inputs.emplace_back(weight==leaves.end()?row->second:weight->second);
        }
        if(inputs.size()!=params.size()+batch.size())fail("R2791","Surplus named objective parameter or batch field.",span);
        const auto loss=mlRunFunction(objective,inputs,mlCount(options,"training",1,0,1,span)!=0,span);
        const auto gradients=mlGradients(loss,leaves,span);
        MlFields used;
        std::string unused;
        for(const auto& [name,tensor]:leaves) {
            (void)tensor;
            const bool active=gradients.contains(name);
            if(!active) {
                if(!unused.empty())unused+=",";
                unused+=name;
            }
            used.emplace(name,I(active));
        }
        return makeRecord({{"loss",mlSnapshot(loss,false,span)},{"gradients",mlTensorRecord(gradients,span)},
            {"used",makeRecord(std::move(used),span)},{"unused",std::move(unused)}},span);
    }
    MlOptimizer mlOptimizer(const MlFields& options,MlOptimizer fallback,SourceSpan span){
        const auto name=mlText(options,"optimizer",fallback.kind==PENTA_ML_ADAM?"adam":"sgd",span);
        if(name!="adam"&&name!="sgd")fail("R2792","Choose SGD (sgd) or Adam (adam).",span);
        fallback.kind=name=="adam"?PENTA_ML_ADAM:PENTA_ML_SGD;
        fallback.rate=mlNumber(options,"learning_rate",fallback.rate,span);
        fallback.beta1=mlNumber(options,"beta1",fallback.beta1,span);
        fallback.beta2=mlNumber(options,"beta2",fallback.beta2,span);
        fallback.epsilon=mlNumber(options,"epsilon",fallback.epsilon,span);
        fallback.momentum=mlNumber(options,"momentum",fallback.momentum,span);
        if(fallback.rate<=0||fallback.beta1<0||fallback.beta1>=1||fallback.beta2<0||fallback.beta2>=1||
           fallback.momentum<0||fallback.momentum>=1||fallback.epsilon<=0||
           (fallback.kind==PENTA_ML_ADAM&&fallback.momentum!=0))
            fail("R2792","Invalid learning rate, Adam beta/epsilon, or SGD momentum.",span);
        return fallback;
    }
    static bool mlSameOptimizer(const MlOptimizer& l,const MlOptimizer& r){
        return l.kind==r.kind&&l.rate==r.rate&&l.beta1==r.beta1&&l.beta2==r.beta2&&
            l.epsilon==r.epsilon&&l.momentum==r.momentum;
    }
    void mlUpdate(MlTensorMap& weights,MlSlots& slots,const MlTensorMap& gradients,
            const MlOptimizer& optimizer,SourceSpan span) {
        const auto& train=mlTrainingApi(span);
        auto candidate=weights;
        auto candidateSlots=slots;
        for(const auto& [name,gradient]:gradients) {
            const auto it=weights.find(name);
            if(it==weights.end())fail("R2792","Gradient without matching named parameter: "+name+".",span);
            const auto& weight=it->second;
            mlMatch(weight,gradient,span);
            auto& next=candidateSlots[name];
            penta_ml_update_v1 request{};
            request.struct_size=sizeof(request);
            request.optimizer=optimizer.kind;
            request.step=next.step+1;
            request.max_bytes=mlTensorByteLimit();
            request.learning_rate=optimizer.rate;
            request.beta1=optimizer.beta1;
            request.beta2=optimizer.beta2;
            request.epsilon=optimizer.epsilon;
            request.momentum=optimizer.momentum;
            MlHandleBatch outputs{*weight->api,std::vector<penta_ml_tensor_v1*>(3,nullptr)};
            mlNativeCall([&](char* error,std::uint64_t length){
                return train.update(&request,weight->value.get(),gradient->value.get(),
                    next.first?next.first->value.get():nullptr,next.second?next.second->value.get():nullptr,
                    &outputs.handles[0],&outputs.handles[1],&outputs.handles[2],error,length);
            },span);
            candidate.at(name)=mlAdopt(weight,outputs.handles[0],span);
            next.first=outputs.handles[1]?mlAdopt(weight,outputs.handles[1],span):nullptr;
            next.second=outputs.handles[2]?mlAdopt(weight,outputs.handles[2],span):nullptr;
            next.step=request.step;
        }
        weights=std::move(candidate);
        slots=std::move(candidateSlots);
    }
    Value mlManualStep(const std::vector<Value>& args,SourceSpan span) {
        auto params=mlTensorFields(mlFields(args[0],span),span);
        const auto gradients=mlTensorFields(mlFields(args[1],span),span);
        const auto& config=mlArgsOptions(args,2,span);
        mlOptions(config,{"state","optimizer","learning_rate","beta1","beta2","epsilon","momentum"},span);
        MlSlots slots;
        MlOptimizer previous;
        if(const auto* state=mlField(config,"state")){
            const auto& fields=mlFields(*state,span);
            previous=mlOptimizer(mlFields(mlFieldRequired(fields,"config",span),span),{},span);
            const auto& steps=mlFields(mlFieldRequired(fields,"steps",span),span);
            const auto first=mlTensorFields(mlFields(mlFieldRequired(fields,"first",span),span),span);
            const auto second=mlTensorFields(mlFields(mlFieldRequired(fields,"second",span),span),span);
            for(const auto& [name,step]:steps) {
                (void)step;
                if(!params.contains(name))fail("R2792","Optimizer state names do not match the supplied parameters.",span);
                auto& slot=slots[name];
                slot.step=mlCount(steps,name,0,1,1000000000,span);
                if(first.contains(name))slot.first=first.at(name);
                if(second.contains(name))slot.second=second.at(name);
            }
        }
        const auto optimizer=mlOptimizer(config,previous,span);
        if(!slots.empty()&&!mlSameOptimizer(previous,optimizer))
            fail("R2792","Optimizer configuration changed. Start with a fresh state to change it.",span);
        mlUpdate(params,slots,gradients,optimizer,span);
        MlFields steps;
        MlTensorMap first,second;
        for(const auto& [name,slot]:slots) {
            steps.emplace(name,I(slot.step));
            if(slot.first)first.emplace(name,slot.first);
            if(slot.second)second.emplace(name,slot.second);
        }
        auto setting=makeRecord({{"optimizer",std::string(optimizer.kind==PENTA_ML_ADAM?"adam":"sgd")},
            {"learning_rate",optimizer.rate},{"beta1",optimizer.beta1},{"beta2",optimizer.beta2},
            {"epsilon",optimizer.epsilon},{"momentum",optimizer.momentum}},span);
        return makeRecord({{"params",mlTensorRecord(params,span)},
            {"state",makeRecord({{"config",setting},{"steps",makeRecord(std::move(steps),span)},
                {"first",mlTensorRecord(first,span)},{"second",mlTensorRecord(second,span)}},span)}},span);
    }
