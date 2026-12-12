std::vector<char> mlCopyBytes(const MlTensorValue& tensor,SourceSpan span) {
        std::vector<char> bytes(tensor->native.byte_count);
        mlNativeCall([&](char* error,std::uint64_t length){
            return tensor->api->copy_to_host(tensor->value.get(),bytes.data(),bytes.size(),error,length);
        },span);
        return bytes;
    }
    static std::string mlDefinitionKey(const MlDescriptor& type) {
        if(type.entry==Type::Element)return type.algebra->hash();
        if(type.entry==Type::Pentarnion){
            const auto gamma=type.gamma.value_or(1.0);
            return "A_gamma_v1:"+std::to_string(std::bit_cast<std::uint64_t>(gamma==0.0?0.0:gamma));
        }
        return "studio_complex_1_i";
    }

    void mlEncodeEntry(nlohmann::json& entry,const MlDescriptor& descriptor,SourceSpan span) {
        entry["entry_kind"]=language::typeName(descriptor.entry);
        entry["array_host"]=language::typeName(descriptor.arrayHost);
        if(mlHasBasis(descriptor.entry))entry["coefficient_evidence"]="floating_approximation";
        if(descriptor.entry==Type::Pentarnion)entry["gamma"]=descriptor.gamma.value();
        if(descriptor.entry==Type::Element)entry["algebra"]=encodeWorkspaceAlgebra(descriptor.algebra,span);
    }

    MlDescriptor mlDecodeEntry(const nlohmann::json& entry,bool legacy,SourceSpan span) {
        MlDescriptor descriptor;
        descriptor.dtype=entry.at("dtype").get<std::string>();
        if(descriptor.dtype!="float32"&&descriptor.dtype!="float64")
            fail("R2793","Saved ML parameters and constants must use float32 or float64.",span);
        descriptor.entry=Type::Real;
        descriptor.arrayHost=Type::Tensor;
        if(legacy){
            if(entry.at("matrix").get<bool>())descriptor.arrayHost=Type::RealMatrix;
            return descriptor;
        }
        const auto kind=entry.at("entry_kind").get<std::string>();
        for(const auto candidate:{Type::Real,Type::Complex,Type::Pentarnion,Type::Element})
            if(kind==language::typeName(candidate))descriptor.entry=candidate;
        if(kind!=language::typeName(descriptor.entry))
            fail("R2793","The saved ML entry kind is unsupported.",span);
        const auto host=entry.at("array_host").get<std::string>();
        const auto matrix=descriptor.entry==Type::Pentarnion?Type::PentarnionMatrix:
            descriptor.entry==Type::Element?Type::ElementMatrix:Type::RealMatrix;
        if(descriptor.entry!=Type::Complex&&host==language::typeName(matrix))
            descriptor.arrayHost=matrix;
        else if(host!=language::typeName(Type::Tensor))
            fail("R2793","The saved ML array presentation is incompatible with its entry kind.",span);
        if(entry.contains("gamma")!=(descriptor.entry==Type::Pentarnion)||
            entry.contains("algebra")!=(descriptor.entry==Type::Element)||
            entry.contains("coefficient_evidence")!=mlHasBasis(descriptor.entry))
            fail("R2793","The saved ML algebra descriptor is incomplete or inconsistent.",span);
        if(mlHasBasis(descriptor.entry)&&entry.at("coefficient_evidence")!="floating_approximation")
            fail("R2793","Saved floating coordinates must be marked as approximate.",span);
        if(descriptor.entry==Type::Pentarnion){
            const auto gamma=entry.at("gamma").get<double>();
            if(!std::isfinite(gamma)||gamma<0.0||gamma>1.0)
                fail("R2793","The saved Pentarnion family parameter is outside [0,1].",span);
            descriptor.gamma=gamma;
        }else if(descriptor.entry==Type::Element)
            descriptor.algebra=decodeWorkspaceAlgebra(entry.at("algebra"),span);
        return descriptor;
    }

    std::string mlDataFingerprint(const MlTensorMap& inputs,const MlTensorValue& targets,SourceSpan span) {
        const auto fingerprint=[&](const auto& tensor) {
            const auto bytes=mlCopyBytes(tensor,span);
            nlohmann::json identity={{"shape",tensor->shape},{"dtype",tensor->type().dtype},
                {"sha256",ode::detail::sha256(std::string_view(bytes.data(),bytes.size()))}};
            if(mlHasBasis(tensor->type().entry))identity["algebra"]=mlDefinitionKey(tensor->type());
            return identity;
        };
        nlohmann::json identity{{"targets",fingerprint(targets)},{"inputs",nlohmann::json::object()}};
        for(const auto& [name,tensor]:inputs)identity["inputs"][name]=fingerprint(tensor);
        return ode::detail::sha256(identity.dump());
    }
    nlohmann::json mlEncodeTensor(const MlTensorValue& tensor,std::size_t& budget,SourceSpan span) {
        const auto count=tensor->native.byte_count;
        if(count>budget)fail("R2793","ML checkpoint tensors exceed the 24 MiB raw-data limit.",span);
        budget-=count;
        const auto bytes=mlCopyBytes(tensor,span);
        static constexpr std::string_view hex="0123456789abcdef";
        std::string encoded;
        encoded.resize(bytes.size()*2);
        for(std::size_t i=0;i<bytes.size();++i){
            const auto byte=static_cast<unsigned char>(bytes[i]);
            encoded[2*i]=hex[byte>>4];
            encoded[2*i+1]=hex[byte&15];
        }
        nlohmann::json entry={{"dtype",tensor->type().dtype},{"shape",tensor->shape},{"bytes",std::move(encoded)}};
        mlEncodeEntry(entry,tensor->type(),span);
        return entry;
    }
    MlTensorValue mlRestoreTensor(const nlohmann::json& entry,penta_ml_device_v1 device,
            std::size_t& budget,bool legacy,SourceSpan span){
        auto shape=entry.at("shape").get<std::vector<std::size_t>>();
        auto descriptor=mlDecodeEntry(entry,legacy,span);
        const auto physical=mlPhysicalShape(shape,descriptor,span);
        const auto info=mlAbiDescriptor(physical,mlDtype(descriptor.dtype,span),device,span);
        const auto& encoded=entry.at("bytes").get_ref<const std::string&>();
        if(info.byte_count>budget||encoded.size()!=info.byte_count*2)
            fail("R2793","Invalid ML checkpoint tensor data length.",span);
        budget-=info.byte_count;
        const auto digit=[&](char c)->unsigned {
            if(c>='0'&&c<='9')return c-'0';
            if(c>='a'&&c<='f')return 10+c-'a';
            fail("R2793","Invalid hexadecimal ML checkpoint value.",span);
        };
        std::vector<char> data(info.byte_count);
        for(std::size_t n=0;n<data.size();++n)data[n]=static_cast<char>((digit(encoded[2*n])<<4)|digit(encoded[2*n+1]));
        const auto& api=mlApi(span);
        const auto gamma=descriptor.gamma.value_or(1.0);
        auto tensor=mlCreateHandle(api,std::move(descriptor),std::move(shape),gamma,device,
            [&](auto** out,char* error,std::uint64_t length){
                return api.create(&info,data.data(),data.size(),mlTensorByteLimit(),out,error,length);
            },span);
        mlFinite(tensor,span);
        return tensor;
    }
    MlTensorValue mlZeroPrototype(MlDescriptor descriptor,std::vector<std::size_t> shape,penta_ml_device_v1 device,SourceSpan span){
        const auto physical=mlPhysicalShape(shape,descriptor,span);
        const auto info=mlAbiDescriptor(physical,mlDtype(descriptor.dtype,span),device,span);
        std::vector<char> zero(info.byte_count,0);
        const auto& api=mlApi(span);
        const auto gamma=descriptor.gamma.value_or(1.0);
        return mlCreateHandle(api,std::move(descriptor),std::move(shape),gamma,device,
            [&](auto** out,char* error,std::uint64_t length){return api.create(&info,zero.data(),zero.size(),mlTensorByteLimit(),out,error,length);},span);
    }

    void mlStoreModel(const MlModelData& model,const std::filesystem::path& path,SourceSpan span){
        (void)mlTrainingApi(span);
        auto allowance=std::size_t(24)*1024*1024;
        nlohmann::json weights=nlohmann::json::object(),bindings=nlohmann::json::array();
        for(const auto& [name,value]:model.parameters)weights[name]=mlEncodeTensor(value,allowance,span);
        for(const auto& item:model.bindings){
            const auto& shape=*item.descriptor.dimensions;
            const auto variable=!shape.empty()&&!shape.front().has_value();
            nlohmann::json binding={{"name",item.name},{"slot",item.slot},{"role",mlRoleName(item.role)},
                {"shape",item.prototype},{"dtype",item.descriptor.dtype},{"variable_batch",variable}};
            mlEncodeEntry(binding,item.descriptor,span);
            if(item.constant)binding["constant"]=mlEncodeTensor(item.constant,allowance,span);
            bindings.push_back(std::move(binding));
        }
        nlohmann::json document={{"format","PentarnionMlModel"},{"version",2},{"encoding","native-ieee-hex"},
            {"training_abi",PENTA_ML_TRAINING_ABI_V1},{"backend_family","LibTorch 2.10.0"},
            {"forward",model.forward.definition->name},{"architecture",model.architecture},
            {"device",mlDeviceText(model.device)},{"bindings",std::move(bindings)},{"weights",std::move(weights)}};
        if(!model.context.empty())document["context"]=model.context;
        if(model.trained){
            const auto& state=*model.trained;
            const auto& opt=state.optimizer;
            nlohmann::json slots=nlohmann::json::object();
            for(const auto& [name,slot]:state.slots){
                nlohmann::json entry={{"step",slot.step}};
                if(slot.first)entry["first"]=mlEncodeTensor(slot.first,allowance,span);
                if(slot.second)entry["second"]=mlEncodeTensor(slot.second,allowance,span);
                slots[name]=std::move(entry);
            }
            document["training"]={{"steps",state.steps},{"epoch",state.epoch},{"cursor",state.cursor},
                {"seed",state.seed},{"batch",state.batch},{"samples",state.samples},{"shuffle",state.shuffle},
                {"sampler","mt19937_64_epoch_v1"},{"loss",state.loss},{"dataset",state.dataset},
                {"opt",{{"kind",opt.kind},{"rate",opt.rate},{"beta1",opt.beta1},{"beta2",opt.beta2},
                        {"epsilon",opt.epsilon},{"momentum",opt.momentum}}},{"slots",std::move(slots)}};
        }
        document["integrity"]=ode::detail::sha256(document.dump());
        try{dataio::writeBytesAtomic(path,document.dump(),dataOptions());}
        catch(const dataio::Error& error){fail("R2793",error.what(),span);}
    }

    MlModelValue mlLoadModel(const std::vector<Value>& args,SourceSpan span){
        const auto& options=mlArgsOptions(args,2,span);
        mlOptions(options,{"device","schema"},span);
        (void)mlTrainingApi(span);
        auto model=std::make_shared<MlModelData>();
        model->forward=mlCheckedFunction(args[0],span);
        model->architecture=mlFunctionHash(model->forward,span);
        try{
            const auto bytes=dataio::readBytes(dataPath(std::get<std::string>(args[1]),span),dataOptions());
            auto payload=nlohmann::json::parse(bytes,[&](int depth,nlohmann::json::parse_event_t,nlohmann::json&){
                if(depth>32)fail("R2793","The ML checkpoint is nested too deeply.",span);
                return true;
            });
            const auto integrity=payload.at("integrity").get<std::string>();
            payload.erase("integrity");
            const auto version=payload.at("version").get<int>();
            const bool legacy=version==1;
            if(payload.at("format")!="PentarnionMlModel"||(!legacy&&version!=2)||
                payload.at("encoding")!="native-ieee-hex"||payload.at("backend_family")!="LibTorch 2.10.0"||
                payload.at("training_abi")!=PENTA_ML_TRAINING_ABI_V1||ode::detail::sha256(payload.dump())!=integrity)
                fail("R2793","The ML checkpoint failed its integrity, format or backend-compatibility check.",span);
            model->context=payload.value("context",std::string{});
            if(model->context.size()>4096)fail("R2793","Saved ML context exceeds its storage limit.",span);
            if(payload.at("architecture")!=model->architecture||payload.at("forward")!=model->forward.definition->name)
                fail("R2793","The forward source fingerprint, helper sources or signature differs from the saved model.",span);
            const auto& formal=model->forward.definition->parameters;
            const auto& bindingList=payload.at("bindings");
            const auto& weights=payload.at("weights");
            if(!bindingList.is_array()||bindingList.size()!=formal.size()||!weights.is_object()||weights.size()>formal.size())
                fail("R2793","The saved model binding schema is incompatible.",span);
            model->device=mlDevice(mlText(options,"device",payload.at("device").get<std::string>(),span),span);
            if(model->device.kind==PENTA_ML_AUTO){
                const auto& api=mlApi(span);
                std::uint32_t count=0;
                mlNativeCall([&](char* error,std::uint64_t length){return api.devices(&count,error,length);},span);
                model->device={count?PENTA_ML_CUDA:PENTA_ML_CPU,0};
            }
            auto allowance=std::size_t(24)*1024*1024;
            MlTensorMap prototype;
            std::set<std::string> used;
            for(std::size_t n=0;n<formal.size();++n){
                const auto& item=bindingList.at(n);
                MlBinding binding;
                binding.name=item.at("name").get<std::string>();
                binding.role=mlRole(item.at("role").get<std::string>(),span);
                binding.slot=item.at("slot").get<std::string>();
                binding.prototype=item.at("shape").get<std::vector<std::size_t>>();
                binding.descriptor=mlDecodeEntry(item,legacy,span);
                binding.descriptor.dimensions=MlDescriptor::Dimensions(binding.prototype.begin(),binding.prototype.end());
                const bool variable=item.at("variable_batch").get<bool>();
                if(binding.name!=formal[n].name||binding.prototype.size()>PENTA_ML_MAX_RANK||
                    (variable&&(binding.role!=MlBinding::Role::Input||binding.prototype.empty())))
                    fail("R2793","A saved model binding has incompatible metadata.",span);
                if(variable)binding.descriptor.dimensions->front().reset();
                if(binding.role==MlBinding::Role::Input)
                    prototype.emplace(binding.name,mlZeroPrototype(binding.descriptor,binding.prototype,model->device,span));
                else{
                    MlTensorValue value;
                    if(binding.role==MlBinding::Role::Constant){
                        value=mlRestoreTensor(item.at("constant"),model->device,allowance,legacy,span);
                        binding.constant=value;
                    }else {
                        if(!model->parameters.contains(binding.slot)){
                            if(binding.slot!=binding.name)fail("R2793","A saved shared parameter slot must follow its defining argument.",span);
                            model->parameters.emplace(binding.slot,mlRestoreTensor(weights.at(binding.slot),model->device,allowance,legacy,span));
                            used.insert(binding.slot);
                        }
                        value=model->parameters.at(binding.slot);
                    }
                    if(value->shape!=binding.prototype||value->type().dtype!=binding.descriptor.dtype||
                       !mlSameEntry(value->type(),binding.descriptor))
                        fail("R2793","Saved model weights differ from the checked binding shapes, dtypes or algebras.",span);
                }
                model->bindings.push_back(std::move(binding));
            }
            if(used.size()!=weights.size())fail("R2793","The checkpoint contains unrelated parameter slots.",span);
            if(payload.contains("training")){
                const auto& checked=payload.at("training");
                if(checked.at("sampler")!="mt19937_64_epoch_v1")fail("R2793","Unknown checkpoint sampler.",span);
                MlTrainingState state;
                state.steps=checked.at("steps").get<std::uint64_t>();
                state.epoch=checked.at("epoch").get<std::uint64_t>();
                state.cursor=checked.at("cursor").get<std::uint64_t>();
                state.seed=checked.at("seed").get<std::uint64_t>();
                state.batch=checked.at("batch").get<std::uint64_t>();
                state.samples=checked.at("samples").get<std::uint64_t>();
                state.shuffle=checked.at("shuffle").get<bool>();
                state.loss=checked.at("loss").get<std::string>();
                state.dataset=checked.at("dataset").get<std::string>();
                const auto& config=checked.at("opt");
                const auto kind=config.at("kind").get<std::uint32_t>();
                if(kind!=PENTA_ML_ADAM&&kind!=PENTA_ML_SGD)fail("R2793","Unknown saved ML optimizer.",span);
                MlFields opt{{"optimizer",std::string(kind==PENTA_ML_ADAM?"adam":"sgd")},{"learning_rate",config.at("rate").get<double>()},
                    {"beta1",config.at("beta1").get<double>()},{"beta2",config.at("beta2").get<double>()},
                    {"epsilon",config.at("epsilon").get<double>()},{"momentum",config.at("momentum").get<double>()}};
                state.optimizer=mlOptimizer(opt,{},span);
                if(!state.samples||state.samples>1000000||!state.batch||state.batch>1000000||
                    state.cursor>=state.samples||state.epoch>1000000||state.dataset.size()!=64||
                    state.cursor%state.batch||state.steps!=state.epoch*((state.samples+state.batch-1)/state.batch)+state.cursor/state.batch)
                    fail("R2793","The checkpoint has an invalid completed-step or batch cursor.",span);
                const auto& slots=checked.at("slots");
                if(!slots.is_object()||slots.size()>weights.size())fail("R2793","Invalid saved optimizer slots.",span);
                for(auto it=slots.begin();it!=slots.end();++it){
                    if(!model->parameters.contains(it.key()))fail("R2793","Unknown parameter in saved optimizer state.",span);
                    MlSlot slot;
                    slot.step=it.value().at("step").get<std::uint64_t>();
                    if(!slot.step||slot.step>state.steps)fail("R2793","Invalid optimizer step.",span);
                    const bool first=kind==PENTA_ML_ADAM||state.optimizer.momentum!=0;
                    if(it.value().contains("first")!=first||it.value().contains("second")!=(kind==PENTA_ML_ADAM))
                        fail("R2793","A checkpoint optimizer is missing a moment or contains an extra moment.",span);
                    if(first)slot.first=mlRestoreTensor(it.value().at("first"),model->device,allowance,legacy,span);
                    if(kind==PENTA_ML_ADAM)slot.second=mlRestoreTensor(it.value().at("second"),model->device,allowance,legacy,span);
                    const auto& weight=model->parameters.at(it.key());
                    if(slot.first)mlMatch(weight,slot.first,span);
                    if(slot.second)mlMatch(weight,slot.second,span);
                    state.slots.emplace(it.key(),std::move(slot));
                }
                model->trained=std::move(state);
            }
            if(const auto* schema=mlField(options,"schema")){
                const auto& expected=mlModel(*schema,span);
                if(expected.architecture!=model->architecture||expected.context!=model->context||expected.bindings.size()!=model->bindings.size())
                    fail("R2793","The requested model schema has incompatible source, context or binding count.",span);
                for(std::size_t n=0;n<expected.bindings.size();++n){
                    const auto& left=expected.bindings[n];
                    const auto& right=model->bindings[n];
                    if(left.name!=right.name||left.role!=right.role||left.slot!=right.slot||
                       left.descriptor.dimensions!=right.descriptor.dimensions||left.descriptor.dtype!=right.descriptor.dtype||
                       !mlSameEntry(left.descriptor,right.descriptor))
                        fail("R2793","The checkpoint does not match the requested model schema.",span);
                }
            }
            const auto result=mlForward(*model,model->parameters,prototype,false,span);
            mlFinite(result,span);
            mlFinishSchema(*model,result);
        }catch(const nlohmann::json::exception& error){fail("R2793",std::string("Invalid ML checkpoint: ")+error.what(),span);}
        catch(const dataio::Error& error){fail("R2793",error.what(),span);}
        return model;
    }
