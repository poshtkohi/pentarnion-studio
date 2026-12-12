MlTensorValue mlLossValue(const std::string& kind,const std::optional<FunctionValue>& custom,
            const MlTensorValue& prediction,const MlTensorValue& target,bool training,SourceSpan span) {
        if(custom)return mlRunFunction(*custom,{prediction,target},training,span);
        if(kind=="coordinate_mse")return mlCoordinateLoss(PENTA_ML_MSE,prediction,target,span);
        return mlTrainingOp(kind=="bce_logits"?PENTA_ML_BCE_LOGITS:PENTA_ML_MSE,prediction,target,span);
    }
    std::vector<std::uint64_t> mlOrder(const MlTrainingState& state,SourceSpan span) {
        std::vector<std::uint64_t> order;
        const auto admitted=ThreadBudget::instance().withReservation(1,options_.cancellation,[&](std::size_t){
            order.resize(state.samples);
            std::iota(order.begin(),order.end(),std::uint64_t(0));
            if(!state.shuffle)return;
            std::seed_seq seed{static_cast<std::uint32_t>(state.seed),static_cast<std::uint32_t>(state.seed>>32),
                static_cast<std::uint32_t>(state.epoch),static_cast<std::uint32_t>(state.epoch>>32)};
            std::mt19937_64 random(seed);
            for(auto n=order.size();n>1;--n){
                if((n&4095)==0)tick(span);
                std::uniform_int_distribution<std::size_t> index(0,n-1);
                std::swap(order[n-1],order[index(random)]);
            }
        });
        if(admitted!=tasks::WaitStatus::Ready)fail("R1006","Training cancelled before batch preprocessing.",span);
        return order;
    }
    void mlCheckSamples(const MlTensorMap& inputs,const MlTensorValue& targets,SourceSpan span){
        if(inputs.empty()||targets->shape.empty()||!targets->shape[0]||targets->shape[0]>1000000)
            fail("R2791","Training and validation need a nonempty sample axis and at least one named input.",span);
        for(const auto& [name,value]:inputs)
            if(value->shape.empty()||value->shape[0]!=targets->shape[0])
                fail("R2791","Input "+name+" and the target must have the same first-axis sample count.",span);
    }
    Value mlMetrics(const MlFields& requested,const MlTensorValue& predictions,const MlTensorValue& targets,
            double loss,SourceSpan span){
        MlFields values{{"loss",loss},{"mse",0.0},{"mae",0.0},{"accuracy",0.0}};
        for(const auto& [name,flag]:requested){
            if(!integer(flag,span))continue;
            const auto op=name=="mse"?PENTA_ML_MSE:name=="mae"?PENTA_ML_MAE:PENTA_ML_BINARY_ACCURACY;
            const auto result=mlHasBasis(predictions->type().entry)&&op!=PENTA_ML_BINARY_ACCURACY?
                mlCoordinateLoss(op,predictions,targets,span):mlTrainingOp(op,predictions,targets,span);
            values[name]=mlScalar(result,span);
        }
        return makeRecord(std::move(values),span);
    }

    Value mlFit(const std::vector<Value>& args,SourceSpan span) {
        const auto& original=mlModel(args[0],span);
        const auto& options=mlArgsOptions(args,3,span);
        mlOptions(options,{"epochs","batch_size","seed","shuffle","loss","learning_rate","optimizer",
            "beta1","beta2","epsilon","momentum","validation_inputs","validation_targets","checkpoint",
            "max_steps","metric","metrics","overwrite"},span);
        if(original.parameters.empty())fail("R2791","The model has no trainable parameters.",span);
        const auto inputs=mlModelInputs(original,mlFields(args[1],span),span);
        const auto targets=mlOnDevice(mlTrainingTensor(args[2],span),original.device,span);
        mlCheckSamples(inputs,targets,span);
        if(!targets->native.byte_count)fail("R2791","Targets must contain at least one coordinate per sample.",span);
        const auto* validationInputs=mlField(options,"validation_inputs");
        const auto* validationTargets=mlField(options,"validation_targets");
        if(bool(validationInputs)!=bool(validationTargets))
            fail("R2791","Supply both validation_inputs and validation_targets.",span);
        MlTensorMap validation;
        MlTensorValue validationTarget;
        if(validationInputs){
            validation=mlModelInputs(original,mlFields(*validationInputs,span),span);
            validationTarget=mlOnDevice(mlTrainingTensor(*validationTargets,span),original.device,span);
            mlCheckSamples(validation,validationTarget,span);
        }
        auto model=std::make_shared<MlModelData>(original);
        auto& state=model->trained?*model->trained:model->trained.emplace();
        const auto optimizer=mlOptimizer(options,state.optimizer,span);
        const auto seed=mlCount(options,"seed",state.seed,0,std::numeric_limits<I>::max(),span);
        const auto batch=mlCount(options,"batch_size",state.batch?state.batch:targets->shape[0],1,1000000,span);
        const auto shuffle=mlCount(options,"shuffle",state.shuffle,0,1,span)!=0;
        const auto epochs=mlCount(options,"epochs",state.epoch+1,1,1000000,span);
        const auto maxSteps=mlCount(options,"max_steps",1000000,1,1000000,span);
        const auto* lossOption=mlField(options,"loss");
        std::optional<FunctionValue> custom;
        std::string lossKind=state.loss.empty()?"mse":state.loss;
        if(lossOption){
            if(const auto* text=std::get_if<std::string>(lossOption)){
                lossKind=*text;
                if(lossKind!="mse"&&lossKind!="bce_logits"&&lossKind!="coordinate_mse")
                    fail("R2791","Choose mse, coordinate_mse or bce_logits, or pass a .p loss handle.",span);
            }else{
                custom=mlCheckedFunction(*lossOption,span);
                if(custom->definition->parameters.size()!=2)
                    fail("R2791","A custom fit loss takes two typed tensors, prediction and target.",span);
                lossKind="custom:"+mlFunctionHash(*custom,span);
            }
        }
        if(lossKind.starts_with("custom:")&&!custom)
            fail("R2793","Resume the checkpoint with its checked custom loss handle.",span);
        const auto digest=mlDataFingerprint(inputs,targets,span);
        if(original.trained&&(state.dataset!=digest||state.batch!=batch||state.seed!=seed||
            state.shuffle!=shuffle||state.loss!=lossKind||state.samples!=targets->shape[0]||
            !mlSameOptimizer(state.optimizer,optimizer)))
            fail("R2793","Resume data, optimizer, loss, shuffle seed or batch size differs from the checkpoint.",span);
        if(epochs<state.epoch||(epochs==state.epoch&&state.cursor))
            fail("R2793","The requested final epoch precedes the saved batch cursor.",span);
        state.optimizer=optimizer;
        state.seed=seed;
        state.batch=batch;
        state.shuffle=shuffle;
        state.samples=targets->shape[0];
        state.loss=lossKind;
        state.dataset=digest;
        if(batch<state.samples)
            for(const auto& binding:model->bindings)
                if(binding.role==MlBinding::Role::Input&&binding.descriptor.dimensions->front())
                    fail("R2791","Mini-batch training requires variable_batch=1 for "+binding.name+".",span);
        const auto checkpoint=mlText(options,"checkpoint",{},span);
        std::optional<std::filesystem::path> checkpointPath;
        std::unique_ptr<dataio::FileLease> lease;
        if(!checkpoint.empty()){
            checkpointPath=dataPath(checkpoint,span);
            try{auto separate=*checkpointPath;separate+=".lock";lease=std::make_unique<dataio::FileLease>(separate);}
            catch(const dataio::Error& error){fail("R2793",error.what(),span);}
            if(!original.trained&&std::filesystem::exists(*checkpointPath)&&!mlCount(options,"overwrite",0,0,1,span))
                fail("R2793","The checkpoint path already exists. Load it to resume or select explicit overwrite.",span);
        }
        MlFields metrics;
        if(const auto* selected=mlField(options,"metrics")){
            metrics=mlFields(*selected,span);
            mlOptions(metrics,{"mse","mae","accuracy"},span);
            for(const auto& [name,value]:metrics){
                (void)value;
                (void)mlCount(metrics,name,0,0,1,span);
            }
        }
        const auto metric=mlText(options,"metric",custom?"loss":lossKind=="bce_logits"?"accuracy":"mse",span);
        if(metric!="loss"&&metric!="mse"&&metric!="mae"&&metric!="accuracy")
            fail("R2791","Choose a metric named loss, mse, mae or accuracy.",span);
        if(!mlField(options,"metrics")&&metric!="loss")metrics.emplace(metric,I(1));
        const auto initialPrediction=mlForward(*model,model->parameters,inputs,false,span);
        (void)mlScalar(mlLossValue(lossKind,custom,initialPrediction,targets,false,span),span);
        if(validationTarget) {
            const auto during=mlForward(*model,model->parameters,validation,false,span);
            (void)mlScalar(mlLossValue(lossKind,custom,during,validationTarget,false,span),span);
        }
        if(checkpointPath)mlStoreModel(*model,*checkpointPath,span);
        const auto batches=(state.samples+state.batch-1)/state.batch;
        if(jobObservation_){
            const auto remaining=(epochs-state.epoch)*batches-state.cursor/state.batch;
            jobObservation_->workItemsTotal.fetch_add(std::min(remaining,maxSteps),std::memory_order_release);
        }
        std::uint64_t advanced=0;
        while(state.epoch<epochs&&advanced<maxSteps){
            const auto rows=mlOrder(state,span);
            const auto epoch=state.epoch;
            while(state.epoch==epoch&&advanced<maxSteps){
                tick(span);
                const auto count=std::min(state.batch,state.samples-state.cursor);
                const auto indices=std::span(rows).subspan(state.cursor,count);
                MlTensorMap batchInputs;
                for(const auto& [name,tensor]:inputs)batchInputs.emplace(name,mlSelectRows(tensor,indices,span));
                const auto batchTarget=mlSelectRows(targets,indices,span);
                const auto leaves=mlLeafs(model->parameters,span);
                const auto predicted=mlForward(*model,leaves,batchInputs,true,span);
                const auto loss=mlLossValue(lossKind,custom,predicted,batchTarget,true,span);
                const auto gradients=mlGradients(loss,leaves,span);
                mlUpdate(model->parameters,state.slots,gradients,optimizer,span);
                ++state.steps;
                state.cursor+=count;
                if(state.cursor==state.samples){
                    ++state.epoch;
                    state.cursor=0;
                }
                if(checkpointPath)mlStoreModel(*model,*checkpointPath,span);
                ++advanced;
                if(jobObservation_)jobObservation_->workItemsSucceeded.fetch_add(1,std::memory_order_release);
            }
        }
        const auto predicted=mlForward(*model,model->parameters,inputs,false,span);
        const double loss=mlScalar(mlLossValue(lossKind,custom,predicted,targets,false,span),span);
        const auto trainingMetrics=mlMetrics(metrics,predicted,targets,loss,span);
        double validationLoss=0;
        Value validationMetrics=makeRecord({{"loss",0.0},{"mse",0.0},{"mae",0.0},{"accuracy",0.0}},span);
        if(validationTarget){
            const auto prediction=mlForward(*model,model->parameters,validation,false,span);
            validationLoss=mlScalar(mlLossValue(lossKind,custom,prediction,validationTarget,false,span),span);
            validationMetrics=mlMetrics(metrics,prediction,validationTarget,validationLoss,span);
        }
        return makeRecord({{"model",MlModelValue(model)},{"final_loss",loss},{"validation_loss",validationLoss},
            {"steps",I(state.steps)},{"epochs",I(state.epoch)},{"checkpoint",checkpoint},
            {"training_metrics",trainingMetrics},{"validation_metrics",validationMetrics}},span);
    }

    std::optional<Value> mlModelCall(const Expr& expression,const std::vector<Value>& args) {
        const auto span=expression.span;
        const auto& name=expression.text;
        if(name=="mlistraining"){
            if(!mlForwardActive_)fail("R2791","mlistraining() is available inside a checked ML function.",span);
            return I(mlTrainingMode_);
        }
        if(name=="mltanh"||name=="mlrelu"||name=="mlsub"||name=="mlmse"||name=="mlbce_logits") {
            const auto op=name=="mltanh"?PENTA_ML_TANH:name=="mlrelu"?PENTA_ML_RELU:name=="mlsub"?PENTA_ML_SUBTRACT:
                name=="mlmse"?PENTA_ML_MSE:PENTA_ML_BCE_LOGITS;
            return mlTrainingOp(op,mlTrainingTensor(args[0],span),args.size()==2?mlTrainingTensor(args[1],span):nullptr,span);
        }
        if(name=="mlinput_like"||name=="mlparameter"||name=="mlconstant"){
            const auto& options=mlArgsOptions(args,1,span);
            mlOptions(options,name=="mlinput_like"?std::initializer_list<std::string_view>{"variable_batch"}:
                std::initializer_list<std::string_view>{},span);
            const auto tensor=mlTrainingTensor(args[0],span);
            const auto batch=mlCount(options,"variable_batch",name=="mlinput_like"&&!tensor->shape.empty(),0,1,span);
            const auto* role=name=="mlinput_like"?"input":name=="mlparameter"?"parameter":"constant";
            return makeRecord({{"kind",std::string(role)},{"value",tensor},{"variable_batch",I(batch)}},span);
        }
        if(name=="mlbuild")return mlBuildModel(args,span);
        if(name=="mlvaluegrad")return mlValueAndGrad(args,span);
        if(name=="mlstep")return mlManualStep(args,span);
        if(name=="mlfit")return mlFit(args,span);
        if(name=="mlcontext")return mlModel(args[0],span).context;
        if(name=="mlparams")return mlTensorRecord(mlModel(args[0],span).parameters,span);
        if(name=="mlpredict"){
            const auto& model=mlModel(args[0],span);
            const auto& options=mlArgsOptions(args,2,span);
            mlOptions(options,{"training"},span);
            const auto inputs=mlModelInputs(model,mlFields(args[1],span),span);
            const auto output=mlForward(model,model.parameters,inputs,mlCount(options,"training",0,0,1,span)!=0,span);
            mlFinite(output,span);
            if(output->shape.size()==2&&expression.schema&&expression.schema->ml&&
                output->type().arrayHost!=expression.schema->ml->arrayHost){
                // The checked caller recovered a concrete result type from the bindings.
                // Keep the same resident handle and adopt that matrix-versus-tensor presentation.
                auto presented=std::make_shared<detail::MlTensorData>(*output);
                auto schema=std::make_shared<language::ValueSchema>(*output->schema);
                auto descriptor=std::make_shared<MlDescriptor>(output->type());
                descriptor->arrayHost=expression.schema->ml->arrayHost;
                schema->ml=std::move(descriptor);
                presented->schema=std::move(schema);
                return MlTensorValue(presented);
            }
            return output;
        }
        if(name=="mlsave"){
            const auto& options=mlArgsOptions(args,2,span);
            mlOptions(options,{"overwrite"},span);
            const auto* value=&args[0];
            if(std::holds_alternative<RecordValue>(*value))value=&mlFieldRequired(mlFields(*value,span),"model",span);
            const auto path=dataPath(std::get<std::string>(args[1]),span);
            try{
                auto separate=path;separate+=".lock";
                const dataio::FileLease lease(separate);
                if(std::filesystem::exists(path)&&!mlCount(options,"overwrite",0,0,1,span))
                    fail("R2793","The model destination exists. Use overwrite=1 or a fresh filename.",span);
                mlStoreModel(mlModel(*value,span),path,span);
            }catch(const dataio::Error& error){fail("R2793",error.what(),span);}
            return I(1);
        }
        if(name=="mlload")return mlLoadModel(args,span);
        return {};
    }
