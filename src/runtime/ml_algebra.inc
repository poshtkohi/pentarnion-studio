    static bool mlFloatingEntry(Type entry) {
        return entry==Type::Real||mlHasBasis(entry);
    }

    static bool mlSameEntry(const MlDescriptor& a,const MlDescriptor& b) {
        if(a.entry!=b.entry)return false;
        if(a.entry==Type::Pentarnion)return a.gamma==b.gamma;
        if(a.entry==Type::Element)return a.algebra&&b.algebra&&a.algebra->hash()==b.algebra->hash();
        return true;
    }

    static void mlRequirePair(const detail::MlTensorData& a,const detail::MlTensorData& b,SourceSpan span) {
        mlRequireFloat(a,span);
        mlRequireFloat(b,span);
        if(a.api!=b.api||!mlSameDevice(a.native.device,b.native.device))
            fail("R2781","ML operands must reside on the same device. Use mlto explicitly.",span);
        if(a.native.dtype!=b.native.dtype)
            fail("R2782","ML operands must have the same dtype.",span);
    }

    MlTensorValue mlRelabel(const detail::MlTensorData& value,MlDescriptor type,
            std::vector<std::size_t> shape,double gamma,SourceSpan span) {
        const auto physical=mlPhysicalShape(shape,type,span);
        if(value.native.rank!=physical.size()||value.native.dtype!=mlDtype(type.dtype,span)||
            !std::equal(physical.begin(),physical.end(),value.native.shape))
            fail("R2782","The requested coordinate view differs from the resident storage layout.",span);
        type.gamma=type.entry==Type::Pentarnion?std::optional<double>(gamma):std::nullopt;
        type.dimensions=MlDescriptor::Dimensions(shape.begin(),shape.end());
        auto schema=std::make_shared<language::ValueSchema>();
        schema->ml=std::make_shared<MlDescriptor>(std::move(type));
        auto result=std::make_shared<detail::MlTensorData>(value);
        result->schema=std::move(schema);
        result->shape=std::move(shape);
        result->gamma=gamma;
        return result;
    }

    MlTensorValue mlCoordinates(const MlTensorValue& value,SourceSpan span) {
        mlRequireFloat(*value,span);
        if(value->type().entry==Type::Real)return value;
        if(!mlHasBasis(value->type().entry))fail("R2782","ML coordinates require a real floating or algebra tensor.",span);
        auto shape=value->shape;
        shape.push_back(mlBasisWidth(value->type(),span));
        MlDescriptor result;
        result.entry=Type::Real;
        result.dtype=value->type().dtype;
        result.arrayHost=Type::Tensor;
        return mlRelabel(*value,std::move(result),std::move(shape),1.0,span);
    }

    MlTensorValue mlWrap(const detail::MlTensorData& coords,const detail::MlTensorData& witness,SourceSpan span) {
        mlRequirePair(coords,witness,span);
        auto type=witness.type();
        if(!mlHasBasis(type.entry)||coords.type().entry!=Type::Real||coords.shape.empty()||
            coords.shape.back()!=mlBasisWidth(type,span))
            fail("R2782","Supply a real coordinate tensor with the witnessed trailing basis width.",span);
        auto shape=coords.shape;
        shape.pop_back();
        if(shape.size()!=2||witness.shape.size()!=2)type.arrayHost=Type::Tensor;
        return mlRelabel(coords,std::move(type),std::move(shape),witness.gamma,span);
    }

    static Type mlBinaryPresentation(const detail::MlTensorData& left,const detail::MlTensorData& right,
            const std::vector<std::size_t>& shape) {
        if(shape.size()!=2)return Type::Tensor;
        if(left.shape.empty())return right.type().arrayHost;
        if(!right.shape.empty()&&right.type().arrayHost==Type::Tensor)return Type::Tensor;
        return left.type().arrayHost;
    }

    MlTensorValue mlCoordinateBinary(std::uint32_t operation,const detail::MlTensorData& left,
            const detail::MlTensorData& right,SourceSpan span) {
        mlRequirePair(left,right,span);
        mlCapability(*left.api,operation==PENTA_ML_SUBTRACT?PENTA_ML_CAP_TRAINING:PENTA_ML_CAP_ARITHMETIC,span);
        if(!mlSameEntry(left.type(),right.type()))
            fail("R2782","ML operands must share the same immutable entry algebra and family parameter.",span);
        auto shape=mlBroadcast(left.shape,right.shape,span);
        auto descriptor=left.type();
        descriptor.arrayHost=mlBinaryPresentation(left,right,shape);
        return mlExecute(left,&right,std::move(descriptor),std::move(shape),mlRequest(operation),span);
    }

    const penta_ml_algebra_api_v1& mlAlgebraApi(const penta_ml_api_v1& base,SourceSpan span) {
        mlCapability(base,PENTA_ML_CAP_ALGEBRA,span);
        try {
            return detail::NativeModuleRegistry<penta_ml_algebra_api_v1>::get(
                detail::mlModulePath(options_.numericModuleDirectory),"penta_ml_query_algebra_v1",
                PENTA_ML_ALGEBRA_ABI_V1,[](const auto* api){return api->product!=nullptr;});
        }catch(const std::exception& error){fail("R2780",error.what(),span);}
    }

    void mlWriteStructurePair(const detail::MlTensorData& source,std::size_t width,std::size_t i,std::size_t j,
            std::span<std::byte> data,SourceSpan span) {
        const auto write=[&](std::size_t k,double coefficient) {
            mlWriteCoordinate(data,(i*width+j)*width+k,source.native.dtype,coefficient,span);
        };
        if(source.type().entry==Type::Pentarnion){
            const algebra::Context context(source.gamma);
            const auto product=algebra::multiply(P::basis(context,i),P::basis(context,j));
            for(std::size_t k=0;k<width;++k)write(k,product.coefficients()[k]);
        }else if(source.type().entry==Type::Element){
            const auto& definition=*source.type().algebra;
            for(std::size_t k=0;k<width;++k)write(k,definition.coefficient(i,j,k));
        }else {
            // The legacy complex coordinates are ordered (1,i).
            write((i+j)%2,i==1&&j==1?-1.0:1.0);
        }
    }

    MlTensorValue mlStructureTable(const detail::MlTensorData& source,SourceSpan span) {
        // Cache only this immutable, non-gradient tensor. Bound retention for each process.
        struct Entry {
            const penta_ml_api_v1* api;
            penta_ml_device_v1 device;
            std::uint32_t dtype;
            MlDescriptor algebra;
            MlTensorValue value;
        };
        static std::mutex mutex;
        static std::deque<Entry> cache;
        const auto matches=[&](const Entry& e){
            return e.api==source.api&&e.dtype==source.native.dtype&&mlSameDevice(e.device,source.native.device)&&
                mlSameEntry(e.algebra,source.type());
        };
        const auto width=mlBasisWidth(source.type(),span);
        const std::vector<std::size_t> shape{width,width,width};
        const auto info=mlAbiDescriptor(shape,source.native.dtype,source.native.device,span);
        {
            const std::scoped_lock lock(mutex);
            const auto existing=std::find_if(cache.begin(),cache.end(),matches);
            if(existing!=cache.end()){
                auto value=existing->value;
                auto recent=std::move(*existing);
                cache.erase(existing);
                cache.push_back(std::move(recent));
                return value;
            }
        }
        std::vector<std::byte> bytes(info.byte_count);
        for(std::size_t i=0;i<width;++i){
            tick(span);
            for(std::size_t j=0;j<width;++j)mlWriteStructurePair(source,width,i,j,bytes,span);
        }
        MlDescriptor type;
        type.entry=Type::Real;
        type.dtype=source.type().dtype;
        type.arrayHost=Type::Tensor;
        // With a maximum algebra width of 64, four cached tables occupy at most 8 MiB.
        // Their reservations are included in the same budget as ordinary resident tensors.
        constexpr auto maximumTables=4;
        {
            const std::scoped_lock lock(mutex);
            if(cache.size()==maximumTables)cache.pop_front();
        }
        auto result=mlCreateHandle(*source.api,std::move(type),shape,1.0,source.native.device,
            [&](auto** out,char* error,std::uint64_t length){
                return source.api->create(&info,bytes.data(),bytes.size(),mlTensorByteLimit(),out,error,length);
            },span);
        {
            const std::scoped_lock lock(mutex);
            const auto existing=std::find_if(cache.begin(),cache.end(),matches);
            if(existing!=cache.end()){
                auto value=existing->value;
                auto recent=std::move(*existing);
                cache.erase(existing);
                cache.push_back(std::move(recent));
                return value;
            }
            if(cache.size()==maximumTables)cache.pop_front();
            cache.push_back({source.api,source.native.device,source.native.dtype,source.type(),result});
        }
        return result;
    }

    MlTensorValue mlAlgebraMultiply(const detail::MlTensorData& left,const detail::MlTensorData& right,
            const Expr& expression) {
        const auto span=expression.span;
        mlRequirePair(left,right,span);
        if(!mlHasBasis(left.type().entry)||!mlSameEntry(left.type(),right.type()))
            fail("R2782","Ordered ML multiplication requires a matching immutable algebra, basis and family parameter.",span);
        auto shape=mlBroadcast(left.shape,right.shape,span);
        auto type=left.type();
        type.arrayHost=mlBinaryPresentation(left,right,shape);
        const auto& api=mlAlgebraApi(*left.api,span);
        const auto table=mlStructureTable(left,span);
        return mlCreateHandle(*left.api,std::move(type),std::move(shape),left.gamma,left.native.device,
            [&](auto** out,char* error,std::uint64_t length){
                return api.product(left.value.get(),right.value.get(),table->value.get(),
                    mlTensorByteLimit(),out,error,length);
            },span);
    }

    MlTensorValue mlCoordinateLoss(std::uint32_t operation,const MlTensorValue& left,
            const MlTensorValue& right,SourceSpan span) {
        mlRequirePair(*left,*right,span);
        if(left->shape!=right->shape||!mlSameEntry(left->type(),right->type())||!left->native.byte_count)
            fail("R2790","Coordinate loss requires nonempty operands with identical logical shape and algebra.",span);
        const auto a=mlCoordinates(left,span);
        const auto b=mlCoordinates(right,span);
        auto result=a->type();
        result.arrayHost=Type::Tensor;
        return mlExecute(*a,b.get(),std::move(result),{},mlRequest(operation),span);
    }

    std::optional<Value> mlAlgebraCall(const Expr& expression,const std::vector<Value>& args) {
        const auto& name=expression.text;
        const auto span=expression.span;
        if(name=="mlcoords")return mlCoordinates(std::get<MlTensorValue>(args[0]),span);
        if(name=="mlwrap")return mlWrap(mlRead(args[0],span),mlRead(args[1],span),span);
        if(name=="mlalgmul")return mlAlgebraMultiply(mlRead(args[0],span),mlRead(args[1],span),expression);
        if(name=="coordinate_mse"){
            (void)mlTrainingApi(span);
            return mlCoordinateLoss(PENTA_ML_MSE,std::get<MlTensorValue>(args[0]),std::get<MlTensorValue>(args[1]),span);
        }
        if((name=="mladd"||name=="mlsub")&&args.size()==2&&std::holds_alternative<MlTensorValue>(args[0])&&
            std::holds_alternative<MlTensorValue>(args[1]))
            return mlCoordinateBinary(name=="mladd"?PENTA_ML_ADD:PENTA_ML_SUBTRACT,mlRead(args[0],span),mlRead(args[1],span),span);
        if(name=="mlscale"&&args.size()==2&&std::holds_alternative<MlTensorValue>(args[1])){
            const auto& theta=mlRead(args[0],span);
            const auto& field=mlRead(args[1],span);
            mlRequirePair(theta,field,span);
            mlCapability(*field.api,PENTA_ML_CAP_ARITHMETIC,span);
            if(theta.type().entry!=Type::Real||!theta.shape.empty())
                fail("R2782","A differentiable ML scale must be a rank-zero real floating tensor.",span);
            return mlExecute(field,&theta,field.type(),field.shape,mlRequest(PENTA_ML_MULTIPLY),span);
        }
        return {};
    }

