    using MlDescriptor=language::MlTensorSchema;
    using MlCoordinate=std::variant<double,I>;

    static bool mlHasBasis(Type entry) {
        return entry==Type::Pentarnion||entry==Type::Element||entry==Type::Complex;
    }

    static const char* mlDtypeText(std::uint32_t dtype) {
        switch(dtype){
        case PENTA_ML_F32:return "float32";
        case PENTA_ML_F64:return "float64";
        case PENTA_ML_I64:return "int64";
        case PENTA_ML_BOOL:return "bool";
        default:return "";
        }
    }

    static std::size_t mlDtypeBytes(std::uint32_t dtype) {
        switch(dtype){
        case PENTA_ML_F32:return 4;
        case PENTA_ML_F64:case PENTA_ML_I64:return 8;
        case PENTA_ML_BOOL:return 1;
        default:return 0;
        }
    }

    static std::uint32_t mlDtype(std::string_view name,SourceSpan span) {
        for(const auto kind:{PENTA_ML_F32,PENTA_ML_F64,PENTA_ML_I64,PENTA_ML_BOOL})
            if(name==mlDtypeText(kind))return kind;
        fail("R2782","Choose float32, float64, int64 or bool for ML dtype.",span);
    }

    static penta_ml_device_v1 mlDevice(std::string_view device,SourceSpan span) {
        if(device=="cpu")return {PENTA_ML_CPU,0};
        if(device=="auto")return {PENTA_ML_AUTO,0};
        if(device.starts_with("cuda:")){
            std::int32_t index=-1;
            const auto parsed=std::from_chars(device.data()+5,device.data()+device.size(),index);
            if(parsed.ec==std::errc()&&parsed.ptr==device.data()+device.size()&&index>=0)
                return {PENTA_ML_CUDA,index};
        }
        fail("R2781","Choose cpu, auto or an explicit CUDA device such as cuda:0.",span);
    }

    static std::string mlDeviceText(penta_ml_device_v1 device) {
        return device.kind==PENTA_ML_CPU?"cpu":"cuda:"+std::to_string(device.index);
    }

    static bool mlSameDevice(penta_ml_device_v1 a,penta_ml_device_v1 b) {
        return a.kind==b.kind&&a.index==b.index;
    }

    std::size_t mlTensorByteLimit()const {
        return std::min<std::size_t>(options_.maxMlTensorBytes,PENTA_ML_MAX_TENSOR_BYTES);
    }

    std::size_t mlElements(std::span<const std::size_t> shape,std::size_t limit,SourceSpan span)const {
        std::size_t count=1;
        for(const auto extent:shape){
            if(extent>limit||(extent&&count>limit/extent))
                fail("R2783","ML tensor shape exceeds the allocation limit.",span);
            count*=extent;
        }
        if(count>limit)fail("R2783","ML tensor shape exceeds the allocation limit.",span);
        return count;
    }

    std::size_t mlBasisWidth(const MlDescriptor& descriptor,SourceSpan span)const {
        if(descriptor.entry==Type::Pentarnion)return 5;
        if(descriptor.entry==Type::Complex)return 2;
        if(descriptor.entry==Type::Element){
            if(!descriptor.algebra||descriptor.algebra->dimension()==0||descriptor.algebra->dimension()>64)
                fail("R2782","The ML entry algebra has no supported coefficient layout.",span);
            return descriptor.algebra->dimension();
        }
        return 1;
    }

    std::vector<std::size_t> mlPhysicalShape(std::vector<std::size_t> shape,const MlDescriptor& type,SourceSpan span)const {
        const auto rankLimit=PENTA_ML_MAX_RANK-(mlHasBasis(type.entry)?1u:0u);
        if(shape.size()>rankLimit)fail("R2782","ML tensor rank exceeds the supported coordinate layout.",span);
        if(mlHasBasis(type.entry))shape.push_back(mlBasisWidth(type,span));
        return shape;
    }

    penta_ml_tensor_desc_v1 mlAbiDescriptor(const std::vector<std::size_t>& physical,std::uint32_t dtype,
            penta_ml_device_v1 device,SourceSpan span)const {
        penta_ml_tensor_desc_v1 desc{};
        desc.struct_size=sizeof(desc);
        desc.dtype=dtype;
        desc.device=device;
        desc.rank=static_cast<std::uint32_t>(physical.size());
        const auto width=mlDtypeBytes(dtype);
        if(!width)fail("R2782","Unknown ML tensor dtype.",span);
        const auto limit=mlTensorByteLimit();
        if(width>limit)fail("R2783","The configured ML allocation budget is too small for this dtype.",span);
        desc.byte_count=mlElements(physical,limit/width,span)*width;
        std::copy(physical.begin(),physical.end(),desc.shape);
        return desc;
    }

    std::shared_ptr<const detail::MlRetained> mlReserve(std::size_t bytes,SourceSpan span) {
        auto retained=std::make_shared<detail::MlRetained>();
        const auto limit=std::min(options_.maxMlRetainedBytes,detail::mlProcessBytes);
        if(!chargeTaskLimit(detail::mlLiveBytes,bytes,limit))
            fail("R2783","Live ML tensors exceed the aggregate retained-storage budget.",span);
        retained->bytes=bytes;
        return retained;
    }

    const penta_ml_api_v1& mlApi(SourceSpan span) {
        try {return detail::mlModule(options_.numericModuleDirectory);}
        catch(const std::exception& error){
            fail("R2780",error.what(),span);
        }
    }

    static void mlCapability(const penta_ml_api_v1& api,std::uint64_t capability,SourceSpan span) {
        if(!(api.capabilities&capability))fail("R2780","The installed ML toolbox does not provide this operation.",span);
    }

    void mlNativeCall(const std::function<std::int32_t(char*,std::uint64_t)>& call,SourceSpan span) {
        tick(span);
        std::array<char,768> error{};
        std::int32_t status=PENTA_ML_OK;
        const auto admission=ThreadBudget::instance().withReservation(1,options_.cancellation,[&](std::size_t){
            status=call(error.data(),error.size());
        });
        if(admission!=tasks::WaitStatus::Ready)fail("R1006","ML execution cancelled before native admission.",span);
        if(status==PENTA_ML_OK)return;
        error.back()=0;
        const auto code=status==PENTA_ML_ERROR_DEVICE?"R2781":status==PENTA_ML_ERROR_LIMIT?"R2783":
            status==PENTA_ML_ERROR_ARGUMENT?"R2782":"R2780";
        fail(code,error.front()?error.data():"The ML provider could not complete the operation.",span);
    }

    using MlFactory=std::function<std::int32_t(penta_ml_tensor_v1**,char*,std::uint64_t)>;

    MlTensorValue mlCreateHandle(const penta_ml_api_v1& api,MlDescriptor type,std::vector<std::size_t> shape,
            double gamma,penta_ml_device_v1 device,const MlFactory& factory,SourceSpan span) {
        const auto physical=mlPhysicalShape(shape,type,span);
        const auto expected=mlAbiDescriptor(physical,mlDtype(type.dtype,span),device,span);
        const auto lease=mlReserve(static_cast<std::size_t>(expected.byte_count),span);
        penta_ml_tensor_v1* handle=nullptr;
        // Adopt before validating metadata and on every possible failed path.
        std::unique_ptr<penta_ml_tensor_v1,decltype(api.release)> guard(nullptr,api.release);
        try {mlNativeCall([&](char* error,std::uint64_t length){return factory(&handle,error,length);},span);}
        catch(...){guard.reset(handle);throw;}
        guard.reset(handle);
        if(!guard)fail("R2780","The ML provider returned no tensor handle.",span);
        penta_ml_tensor_desc_v1 native{};
        native.struct_size=sizeof(native);
        mlNativeCall([&](char* error,std::uint64_t length){return api.describe(handle,&native,error,length);},span);
        if(native.struct_size<sizeof(native)||native.dtype!=expected.dtype||native.rank!=expected.rank||
            native.byte_count!=expected.byte_count||
            !std::equal(physical.begin(),physical.end(),native.shape)||
            (native.device.kind!=PENTA_ML_CPU&&native.device.kind!=PENTA_ML_CUDA)||
            native.device.index<0||(native.device.kind==PENTA_ML_CPU&&native.device.index!=0)||
            (device.kind!=PENTA_ML_AUTO&&!mlSameDevice(device,native.device)))
            fail("R2780","The ML provider returned inconsistent tensor metadata or changed the selected device.",span);

        type.gamma=type.entry==Type::Pentarnion?std::optional<double>(gamma):std::nullopt;
        type.dimensions=MlDescriptor::Dimensions(shape.begin(),shape.end());
        auto schema=std::make_shared<language::ValueSchema>();
        schema->ml=std::make_shared<MlDescriptor>(std::move(type));
        auto result=std::make_shared<detail::MlTensorData>();
        result->api=&api;
        result->native=native;
        result->shape=std::move(shape);
        result->schema=std::move(schema);
        result->gamma=gamma;
        result->retained=lease;
        result->value=std::move(guard);
        return result;
    }

    static const detail::MlTensorData& mlRead(const Value& value,SourceSpan span) {
        const auto* item=std::get_if<MlTensorValue>(&value);
        if(!item||!*item)fail("R2782","Expected a valid resident ML tensor.",span);
        return **item;
    }

    static std::size_t mlColumnIndex(std::size_t rowIndex,const std::vector<std::size_t>& shape,
            const std::vector<std::size_t>& columnStrides) {
        std::size_t linear=0;
        for(auto axis=shape.size();axis>0;--axis){
            const auto extent=shape[axis-1];
            linear+=(rowIndex%extent)*columnStrides[axis-1];
            rowIndex/=extent;
        }
        return linear;
    }

    static std::vector<std::size_t> mlColumnStrides(const std::vector<std::size_t>& shape) {
        std::vector<std::size_t> strides(shape.size(),1);
        for(std::size_t axis=1;axis<shape.size();++axis)strides[axis]=strides[axis-1]*shape[axis-1];
        return strides;
    }

#include "ml_conversion.inc"
#include "ml_operations.inc"
