    std::vector<std::size_t> mlBroadcast(const std::vector<std::size_t>& a,const std::vector<std::size_t>& b,SourceSpan span) {
        const auto rank=std::max(a.size(),b.size());
        std::vector<std::size_t> result(rank);
        for(std::size_t i=0;i<rank;++i){
            const auto left=i<a.size()?a[a.size()-1-i]:1;
            const auto right=i<b.size()?b[b.size()-1-i]:1;
            if(left!=right&&left!=1&&right!=1)
                fail("R2782","ML operand shapes cannot broadcast. Trailing dimensions must match or have extent one.",span);
            result[rank-1-i]=left==1?right:left;
        }
        return result;
    }

    static bool mlMatchingAlgebra(const detail::MlTensorData& a,const detail::MlTensorData& b) {
        if(a.type().entry!=b.type().entry)return false;
        if(a.type().entry==Type::Pentarnion)return a.gamma==b.gamma;
        if(a.type().entry==Type::Element)
            return a.type().algebra->hash()==b.type().algebra->hash();
        return true;
    }

    static void mlRequireFloat(const detail::MlTensorData& value,SourceSpan span) {
        if(value.native.dtype!=PENTA_ML_F32&&value.native.dtype!=PENTA_ML_F64)
            fail("R2782","This ML operation requires a floating tensor. Int64 and bool support transfer, reshape and host recovery.",span);
    }

    std::vector<std::size_t> mlReshapeDimensions(const Value& value,SourceSpan span) {
        const auto* vector=std::get_if<MatrixValue>(&value);
        if(!vector||(*vector)->pentarnion||((*vector)->rows>1&&(*vector)->columns>1)||
            (*vector)->values.size()>PENTA_ML_MAX_RANK-1)
            fail("R2782","Supply a real shape vector with at most eight logical dimensions.",span);
        std::vector<std::size_t> shape;
        for(const auto& extent:(*vector)->values){
            const auto n=extent.coefficients()[0];
            if(!std::isfinite(n)||n<0||n>static_cast<double>(mlTensorByteLimit())||std::trunc(n)!=n)
                fail("R2782","ML dimensions must be nonnegative whole numbers within the allocation limit.",span);
            shape.push_back(static_cast<std::size_t>(n));
        }
        return shape;
    }

    penta_ml_request_v1 mlRequest(std::uint32_t operation)const {
        penta_ml_request_v1 request{};
        request.struct_size=sizeof(request);
        request.operation=operation;
        request.max_bytes=mlTensorByteLimit();
        return request;
    }

    MlTensorValue mlExecute(const detail::MlTensorData& left,const detail::MlTensorData* right,
            MlDescriptor target,std::vector<std::size_t> shape,const penta_ml_request_v1& request,
            SourceSpan span) {
        const auto* secondary=right?right->value.get():nullptr;
        return mlCreateHandle(*left.api,std::move(target),std::move(shape),left.gamma,left.native.device,
            [&](auto** tensor,char* error,std::uint64_t length){
                return left.api->execute(&request,left.value.get(),secondary,tensor,error,length);
            },span);
    }

    Value mlTensorInfo(const detail::MlTensorData& tensor,SourceSpan span) {
        const auto entry=tensor.type().entry;
        std::string id,hash,basis;
        if(entry==Type::Pentarnion){
            id="A_gamma_v1";
            hash=ode::detail::sha256(id+":"+std::to_string(std::bit_cast<std::uint64_t>(tensor.gamma==0.0?0.0:tensor.gamma)));
            basis="1,i,j,k,ell";
        }else if(entry==Type::Complex){
            id="complex";
            hash=ode::detail::sha256("complex:Studio binary64 coordinates 1,i");
            basis="1,i";
        }else if(entry==Type::Element){
            const auto& definition=*tensor.type().algebra;
            id=definition.id();hash=definition.hash();
            for(const auto& label:definition.basis()){
                if(!basis.empty())basis+=",";
                basis+=label;
            }
        }
        const auto logical=tensor.native.byte_count/mlDtypeBytes(tensor.native.dtype)/mlBasisWidth(tensor.type(),span);
        const std::vector<double> shape(tensor.shape.begin(),tensor.shape.end());
        return makeRecord({{"dtype",tensor.type().dtype},{"device",mlDeviceText(tensor.native.device)},
            {"rank",I(tensor.shape.size())},{"shape",numericResult(shape,1,shape.size(),1,span)},
            {"elements",I(logical)},{"bytes",I(tensor.native.byte_count)},
            {"entry_kind",std::string(language::typeName(entry))},{"algebra_id",std::move(id)},
            {"algebra_hash",std::move(hash)},{"basis",std::move(basis)},{"has_gamma",I(entry==Type::Pentarnion)},
            {"gamma",entry==Type::Pentarnion?tensor.gamma:0.0},
            {"coefficient_evidence",std::string(mlHasBasis(entry)?"floating_approximation":
                tensor.native.dtype==PENTA_ML_F32||tensor.native.dtype==PENTA_ML_F64?"floating_coordinates":"integer_or_logical_coordinates")}},span);
    }

    static Type mlArrayHost(const Expr& expression,Type fallback) {
        return expression.schema&&expression.schema->ml?expression.schema->ml->arrayHost:fallback;
    }

    Value mlReduction(const Expr& expression,const std::vector<Value>& args) {
        const auto span=expression.span;
        auto current=std::get<MlTensorValue>(args.front());
        const auto& source=*current;
        mlRequireFloat(source,span);
        mlCapability(*source.api,PENTA_ML_CAP_REDUCTION,span);
        if(args.size()==1&&source.shape.empty())return current;
        auto request=mlRequest(expression.text=="mlsum"?PENTA_ML_SUM:PENTA_ML_MEAN);
        auto target=source.type();
        target.arrayHost=mlArrayHost(expression,target.arrayHost);
        if(args.size()==1){
            if(!mlHasBasis(target.entry)){
                request.axis=PENTA_ML_AXIS_ALL;
                return mlExecute(source,nullptr,std::move(target),{},request,span);
            }
            // Each reduction removes one logical dimension. The trailing basis
            // axis remains in the same order and never enters the reduction.
            for(auto rank=source.shape.size();rank>0;--rank){
                request.axis=static_cast<std::uint32_t>(rank-1);
                auto shape=current->shape;
                shape.pop_back();
                current=mlExecute(*current,nullptr,target,std::move(shape),request,span);
            }
            return current;
        }
        const auto axis=integer(args[1],span);
        const auto keep=args.size()==3?integer(args[2],span):0;
        if(axis<1||static_cast<std::uint64_t>(axis)>source.shape.size()||(keep!=0&&keep!=1))
            fail("R2782","The reduction axis must be one-based and inside the logical rank. Use keep_dimension=0 or 1.",span);
        request.axis=static_cast<std::uint32_t>(axis-1);
        request.keep_dimension=static_cast<std::uint32_t>(keep);
        auto shape=source.shape;
        if(keep)shape[request.axis]=1;
        else shape.erase(shape.begin()+request.axis);
        return mlExecute(source,nullptr,std::move(target),std::move(shape),request,span);
    }

#include "ml_tree_plan.inc"

    std::optional<Value> mlCall(const Expr& expression,const std::vector<Value>& args) {
        const auto& name=expression.text;
        const auto span=expression.span;
        if(name=="mltreeplan")return mlTreePlan(args,span);
        if(name=="mltensor")return mlImport(args,span);
        if(name=="mldevices"){
            const auto& api=mlApi(span);
            std::uint32_t count=0;
            mlNativeCall([&](char* error,std::uint64_t length){return api.devices(&count,error,length);},span);
            if(count&&!(api.capabilities&PENTA_ML_CAP_CUDA))
                fail("R2780","The CPU provider reported inconsistent CUDA device capabilities.",span);
            return makeRecord({{"cpu",I(1)},{"cuda_count",I(count)},{"cuda_capable",I(bool(api.capabilities&PENTA_ML_CAP_CUDA))},
                {"auto_device",std::string(count?"cuda:0":"cpu")},{"backend",std::string(api.backend)}},span);
        }
        const bool pageMatmul=name=="mlpagematmul";
        const bool binary=name=="mladd"||name=="mlmul"||name=="mlmatmul"||pageMatmul;
        const bool reduce=name=="mlsum"||name=="mlmean";
        if(!binary&&!reduce&&name!="mlinfo"&&name!="mlhost"&&name!="mlto"&&
            name!="mlsync"&&name!="mlreshape"&&name!="mlscale")return {};
        const auto& left=mlRead(args.front(),span);
        if(name=="mlinfo")return mlTensorInfo(left,span);
        if(name=="mlhost"){
            if(args.size()==2&&std::get<std::string>(args[1])=="matrix"&&
               (left.type().entry!=Type::Real||(left.native.dtype!=PENTA_ML_F32&&left.native.dtype!=PENTA_ML_F64)))
                fail("R2782","Explicit ML matrix recovery requires real floating coordinates.",span);
            return mlRecover(left,expression.type,span);
        }
        if(name=="mlsync"){
            mlNativeCall([&](char* error,std::uint64_t length){
                return left.api->sync(left.value.get(),error,length);
            },span);
            return Value(I(0));
        }
        if(name=="mlto"){
            const auto requested=mlDevice(std::get<std::string>(args[1]),span);
            if(mlSameDevice(left.native.device,requested))return args.front();
            if(requested.kind==PENTA_ML_CUDA&&!(left.api->capabilities&PENTA_ML_CAP_CUDA))
                fail("R2781","The installed CPU ML profile does not support CUDA.",span);
            return mlCreateHandle(*left.api,left.type(),left.shape,left.gamma,requested,
                [&](auto** tensor,char* error,std::uint64_t length){
                    return left.api->transfer(left.value.get(),requested,mlTensorByteLimit(),tensor,error,length);
                },span);
        }
        auto target=left.type();
        target.arrayHost=mlArrayHost(expression,target.arrayHost);
        if(name=="mlreshape"){
            mlCapability(*left.api,PENTA_ML_CAP_RESHAPE,span);
            auto shape=mlReshapeDimensions(args[1],span);
            if(mlElements(shape,mlTensorByteLimit(),span)!=mlElements(left.shape,mlTensorByteLimit(),span))
                fail("R2782","ML reshape preserves the number of logical entries.",span);
            const auto physical=mlPhysicalShape(shape,target,span);
            auto request=mlRequest(PENTA_ML_RESHAPE);
            request.rank=static_cast<std::uint32_t>(physical.size());
            std::copy(physical.begin(),physical.end(),request.shape);
            return mlExecute(left,nullptr,std::move(target),std::move(shape),request,span);
        }
        if(reduce)return mlReduction(expression,args);
        mlRequireFloat(left,span);
        if(name=="mlscale"){
            mlCapability(*left.api,PENTA_ML_CAP_ARITHMETIC,span);
            auto request=mlRequest(PENTA_ML_SCALE);
            if(const auto* scalar=std::get_if<I>(&args[1]);scalar&&!mlIntFitsFloat(*scalar,left.native.dtype==PENTA_ML_F32?24:53))
                fail("R2782","The integer scale is not exactly representable in the floating coordinate dtype.",span);
            request.scalar=real(args[1],span);
            if(!std::isfinite(request.scalar)||(left.native.dtype==PENTA_ML_F32&&
                std::abs(request.scalar)>std::numeric_limits<float>::max()))
                fail("R2782","The scale is outside the finite coordinate dtype.",span);
            return mlExecute(left,nullptr,std::move(target),left.shape,request,span);
        }
        const auto& right=mlRead(args[1],span);
        if(left.api!=right.api||!mlSameDevice(left.native.device,right.native.device))
            fail("R2781","ML operands must reside on the same device. Use mlto explicitly.",span);
        if(left.native.dtype!=right.native.dtype)
            fail("R2782","ML operands must have the same dtype.",span);
        if(!mlMatchingAlgebra(left,right))
            fail("R2782","ML operands must share the same immutable entry algebra and family parameter.",span);
        if(pageMatmul){
            mlCapability(*left.api,PENTA_ML_CAP_MATMUL,span);
            if(left.type().entry!=Type::Real||right.type().entry!=Type::Real||
               left.shape.size()<2||right.shape.size()<2||left.shape.back()!=right.shape[right.shape.size()-2])
                fail("R2782","Paged ML multiplication needs compatible trailing matrix axes and real floating entries.",span);
            auto shape=mlBroadcast({left.shape.begin(),left.shape.end()-2},{right.shape.begin(),right.shape.end()-2},span);
            shape.push_back(left.shape[left.shape.size()-2]);
            shape.push_back(right.shape.back());
            target.arrayHost=Type::Tensor;
            return mlExecute(left,&right,std::move(target),std::move(shape),mlRequest(PENTA_ML_MATMUL),span);
        }
        if(name=="mlmatmul"){
            mlCapability(*left.api,PENTA_ML_CAP_MATMUL,span);
            if(mlHasBasis(target.entry)||left.shape.size()!=2||right.shape.size()!=2||left.shape[1]!=right.shape[0])
                fail("R2782","ML matrix multiplication requires compatible rank-two real-coordinate matrices.",span);
            return mlExecute(left,&right,std::move(target),{left.shape[0],right.shape[1]},mlRequest(PENTA_ML_MATMUL),span);
        }
        mlCapability(*left.api,PENTA_ML_CAP_ARITHMETIC,span);
        return mlExecute(left,&right,std::move(target),mlBroadcast(left.shape,right.shape,span),
            mlRequest(name=="mladd"?PENTA_ML_ADD:PENTA_ML_MULTIPLY),span);
    }
