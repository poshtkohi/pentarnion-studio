    struct MlImportSource {
        MlDescriptor type;
        std::vector<std::size_t> shape;
        double gamma=1;
        std::function<MlCoordinate(std::size_t,std::size_t)> coordinate;
    };

    I mlExactInt64(const SymbolicValue& input,SourceSpan span)const {
        if(!input||input->type!=Type::BigInteger||input->entries.size()!=1)
            fail("R2782","Use an exact bigint for checked int64 import.",span);
        auto text=std::string_view(input->entries.front());
        // The symbolic integer codec writes negative numerals in parentheses.
        if(text.starts_with("(-")&&text.ends_with(")")){
            text.remove_prefix(1);
            text.remove_suffix(1);
        }
        if(text.starts_with("+"))text.remove_prefix(1);
        I number=0;
        const auto parsed=std::from_chars(text.data(),text.data()+text.size(),number);
        if(parsed.ec!=std::errc()||parsed.ptr!=text.data()+text.size())
            fail("R2782","The exact integer cannot be represented as an ML int64.",span);
        return number;
    }

    MlImportSource mlInput(const Value& input,SourceSpan span) {
        MlImportSource result;
        result.type.entry=valueType(input);
        result.gamma=context_.gamma();
        if(const auto* number=std::get_if<I>(&input)){
            result.coordinate=[number](auto,auto){return MlCoordinate(*number);};
        }else if(const auto* number=std::get_if<double>(&input)){
            result.coordinate=[number](auto,auto){return MlCoordinate(*number);};
        }else if(const auto* number=std::get_if<SymbolicValue>(&input)){
            const auto exact=mlExactInt64(*number,span);
            result.coordinate=[exact](auto,auto){return MlCoordinate(exact);};
        }else if(const auto* number=std::get_if<P>(&input)){
            result.gamma=number->context().gamma();
            result.coordinate=[number](auto,std::size_t basis){return MlCoordinate(number->coefficients()[basis]);};
        }else if(const auto* number=std::get_if<UniversalElement>(&input)){
            result.type.algebra=number->definition();
            result.coordinate=[number](auto,std::size_t basis){return MlCoordinate(number->coefficients()[basis]);};
        }else if(const auto* number=std::get_if<std::complex<double>>(&input)){
            result.coordinate=[number](auto,std::size_t basis){return MlCoordinate(basis?number->imag():number->real());};
        }else if(const auto* dense=std::get_if<MatrixValue>(&input)){
            const auto* matrix=dense->get();
            result.type.arrayHost=valueType(input);
            result.type.entry=matrix->pentarnion?Type::Pentarnion:Type::Real;
            result.shape={matrix->rows,matrix->columns};
            if(matrix->pentarnion&&!matrix->values.empty())result.gamma=matrix->values.front().context().gamma();
            result.coordinate=[matrix](std::size_t index,std::size_t basis){return MlCoordinate(matrix->values[index].coefficients()[basis]);};
        }else if(const auto* dense=std::get_if<UniversalMatrix>(&input)){
            const auto* matrix=dense->get();
            result.type.arrayHost=Type::ElementMatrix;
            result.type.entry=Type::Element;
            result.type.algebra=matrix->algebra;
            result.shape={matrix->rows,matrix->columns};
            const auto width=mlBasisWidth(result.type,span);
            result.coordinate=[matrix,width](std::size_t index,std::size_t basis){return MlCoordinate(matrix->values[index*width+basis]);};
        }else if(const auto* source=std::get_if<TensorValue>(&input)){
            const auto* tensor=source->get();
            result.type.entry=tensor->entryType;
            result.type.algebra=tensor->algebra;
            result.shape=tensor->shape;
            result.gamma=tensor->gamma;
            const auto strides=mlColumnStrides(result.shape);
            if(result.type.entry==Type::BigInteger){
                result.coordinate=[this,tensor,strides,span](std::size_t index,std::size_t){
                    const auto at=mlColumnIndex(index,tensor->shape,strides);
                    return MlCoordinate(mlExactInt64(tensor->precisionValues[at],span));
                };
            }else if(language::precisionScalarType(result.type.entry)){
                fail("R2782","Convert rationals and multiprecision coordinates explicitly before ML import.",span);
            }else{
                const auto width=mlBasisWidth(result.type,span);
                result.coordinate=[tensor,strides,width](std::size_t index,std::size_t basis){
                    const auto at=mlColumnIndex(index,tensor->shape,strides);
                    return MlCoordinate(tensor->values[at*width+basis]);
                };
            }
        }else fail("R2782","This value has no ML tensor import representation.",span);

        const bool exact=result.type.entry==Type::Integer||result.type.entry==Type::BigInteger;
        result.type.dtype=result.type.arrayHost==Type::LogicalMatrix?"bool":exact?"int64":"float64";
        return result;
    }

    template<class Number> static void mlWrite(std::span<std::byte> data,std::size_t index,Number value) {
        std::memcpy(data.data()+index*sizeof(value),&value,sizeof(value));
    }

    template<class Number> static Number mlReadNumber(std::span<const std::byte> data,std::size_t index) {
        Number value{};
        std::memcpy(&value,data.data()+index*sizeof(value),sizeof(value));
        return value;
    }

    static bool mlIntFitsFloat(I integer,int bits) {
        const auto raw=static_cast<std::uint64_t>(integer);
        const auto magnitude=integer<0?std::uint64_t(0)-raw:raw;
        const int size=static_cast<int>(std::bit_width(magnitude));
        return size<=bits||std::countr_zero(magnitude)>=size-bits;
    }

    void mlWriteCoordinate(std::span<std::byte> buffer,std::size_t index,std::uint32_t dtype,
            const MlCoordinate& cell,SourceSpan span) {
        const auto* exact=std::get_if<I>(&cell);
        if(dtype==PENTA_ML_I64){
            if(exact){mlWrite(buffer,index,*exact);return;}
            const auto number=std::get<double>(cell);
            if(!std::isfinite(number)||std::trunc(number)!=number||number<-0x1p63||number>=0x1p63)
                fail("R2782","Conversion to int64 requires a finite whole number in the signed 64-bit range.",span);
            mlWrite(buffer,index,static_cast<I>(number));
            return;
        }
        if(dtype==PENTA_ML_BOOL){
            if(exact&&(*exact!=0&&*exact!=1))fail("R2782","Conversion to bool requires exact 0 or 1.",span);
            const auto number=exact?static_cast<double>(*exact):std::get<double>(cell);
            if(number!=0&&number!=1)fail("R2782","Conversion to bool requires exact 0 or 1.",span);
            mlWrite(buffer,index,static_cast<std::uint8_t>(number!=0));
            return;
        }
        if(exact&&!mlIntFitsFloat(*exact,dtype==PENTA_ML_F32?24:53))
            fail("R2782","This integer is not exactly representable in the requested floating dtype. Use int64.",span);
        const auto number=exact?static_cast<double>(*exact):std::get<double>(cell);
        if(!std::isfinite(number))fail("R2782","ML import requires finite coordinates.",span);
        if(dtype==PENTA_ML_F32){
            if(std::abs(number)>std::numeric_limits<float>::max())fail("R2782","Coordinate exceeds the float32 range.",span);
            mlWrite(buffer,index,static_cast<float>(number));
        }else mlWrite(buffer,index,number);
    }

    Value mlImport(const std::vector<Value>& args,SourceSpan span) {
        auto input=mlInput(args.front(),span);
        auto requested=penta_ml_device_v1{PENTA_ML_CPU,0};
        if(args.size()==2){
            const auto* fields=recordFields(args[1]);
            if(!fields)fail("R2782","ML tensor options must be a record.",span);
            for(const auto& [field,value]:*fields){
                const auto* text=std::get_if<std::string>(&value);
                if(!text)fail("R2782","ML option values must be strings.",span);
                if(field=="dtype")input.type.dtype=*text;
                else if(field=="device")requested=mlDevice(*text,span);
                else fail("R2782","Unknown ML tensor option: "+field+".",span);
            }
        }
        const auto dtype=mlDtype(input.type.dtype,span);
        if(mlHasBasis(input.type.entry)&&(dtype==PENTA_ML_I64||dtype==PENTA_ML_BOOL))
            fail("R2782","Algebra payloads require a floating coordinate dtype.",span);
        if(input.type.entry==Type::BigInteger&&dtype!=PENTA_ML_I64)
            fail("R2782","Use checked int64 import for an exact bigint.",span);
        if(dtype==PENTA_ML_I64){input.type.entry=Type::BigInteger;input.type.arrayHost=Type::Tensor;}
        else if(dtype==PENTA_ML_BOOL){
            input.type.entry=Type::Real;
            if(input.shape.size()==2)input.type.arrayHost=Type::LogicalMatrix;
        }else if(!mlHasBasis(input.type.entry)){
            input.type.entry=Type::Real;
            if(input.type.arrayHost==Type::LogicalMatrix)input.type.arrayHost=Type::RealMatrix;
        }
        const auto& api=mlApi(span);
        if(requested.kind==PENTA_ML_CUDA&&!(api.capabilities&PENTA_ML_CAP_CUDA))
            fail("R2781","The installed CPU ML profile does not support CUDA.",span);
        const auto width=mlBasisWidth(input.type,span);
        const auto physical=mlPhysicalShape(input.shape,input.type,span);
        const auto packed=mlAbiDescriptor(physical,dtype,requested,span);
        std::vector<std::uint64_t> storage((packed.byte_count+7)/8);
        auto bytes=std::as_writable_bytes(std::span(storage)).first(static_cast<std::size_t>(packed.byte_count));
        const auto cells=static_cast<std::size_t>(packed.byte_count)/mlDtypeBytes(dtype)/width;
        for(std::size_t index=0;index<cells;++index){
            tick(span);
            for(std::size_t basis=0;basis<width;++basis)
                mlWriteCoordinate(bytes,index*width+basis,dtype,input.coordinate(index,basis),span);
        }
        const auto create=[&](auto** tensor,char* error,std::uint64_t length){
            return api.create(&packed,bytes.data(),packed.byte_count,mlTensorByteLimit(),tensor,error,length);
        };
        return mlCreateHandle(api,std::move(input.type),std::move(input.shape),input.gamma,requested,create,span);
    }

    static double mlHostReal(std::span<const std::byte> bytes,std::size_t index,std::uint32_t dtype,SourceSpan span) {
        double value=0;
        if(dtype==PENTA_ML_F32)value=mlReadNumber<float>(bytes,index);
        else if(dtype==PENTA_ML_F64)value=mlReadNumber<double>(bytes,index);
        else if(dtype==PENTA_ML_BOOL){
            const auto byte=mlReadNumber<std::uint8_t>(bytes,index);
            if(byte>1)fail("R2780","The ML provider returned invalid bool storage.",span);
            return byte;
        }else fail("R2782","Recover int64 as an exact integer instead of a binary64 coordinate.",span);
        if(!std::isfinite(value))fail("R2782","ML result is nonfinite and cannot enter the native Studio value domain.",span);
        return value;
    }

    Value mlRecover(const detail::MlTensorData& source,Type output,SourceSpan span) {
        const auto dtype=source.native.dtype;
        const auto count=mlElements(source.shape,mlTensorByteLimit(),span);
        const auto width=mlBasisWidth(source.type(),span);
        if(source.native.byte_count>mlTensorByteLimit())fail("R2783","ML transfer exceeds the allocation budget.",span);
        if(output==Type::Tensor){
            if(source.shape.empty())fail("R2782","Use scalar recovery for a rank-zero ML tensor.",span);
            (void)checkedTensorCount(source.shape,width,span);
            if(dtype==PENTA_ML_I64&&count>4096)
                fail("R2782","Studio exact host tensors support at most 4096 elements. Keep larger arrays resident.",span);
        }
        const bool matrix=output==Type::RealMatrix||output==Type::PentarnionMatrix||
            output==Type::LogicalMatrix||output==Type::ElementMatrix;
        if(matrix){
            if(source.shape.size()!=2)fail("R2782","Host matrix recovery requires ML rank two.",span);
            if(count>options_.maxMatrixElements||count>options_.maxMatrixCoordinates/width)
                fail("R2782","The ML payload exceeds the native Studio matrix allowance.",span);
        }else if(output!=Type::Tensor&&!source.shape.empty())
            fail("R2782","Host scalar recovery requires ML rank zero.",span);
        std::vector<std::uint64_t> storage((source.native.byte_count+7)/8);
        auto bytes=std::as_writable_bytes(std::span(storage)).first(static_cast<std::size_t>(source.native.byte_count));
        mlNativeCall([&](char* error,std::uint64_t length){
            return source.api->copy_to_host(source.value.get(),bytes.data(),bytes.size(),error,length);
        },span);

        if(dtype==PENTA_ML_I64){
            if(output==Type::Integer)return mlReadNumber<I>(bytes,0);
            if(output!=Type::Tensor)fail("R2782","The int64 host result requires an exact native tensor.",span);
            std::vector<SymbolicValue> values(count);
            const auto strides=mlColumnStrides(source.shape);
            for(std::size_t n=0;n<count;++n){
                tick(span);
                const auto number=mlReadNumber<I>(bytes,n);
                auto exact=workflowLiftValue(Value(number),span);
                exact.type=Type::BigInteger;
                if(number<0)exact.entries.front()="("+exact.entries.front()+")";
                values[mlColumnIndex(n,source.shape,strides)]=workflowStore(std::move(exact),span,false);
            }
            return precisionTensorValue(Type::BigInteger,source.shape,std::move(values),span);
        }

        const auto coordinate=[&](std::size_t index){return mlHostReal(bytes,index,dtype,span);};
        if(output==Type::Real)return coordinate(0);
        if(output==Type::Integer)return I(coordinate(0));
        if(output==Type::Complex)return std::complex<double>(coordinate(0),coordinate(1));
        if(output==Type::Pentarnion){
            algebra::Coefficients parts{};
            for(std::size_t basis=0;basis<parts.size();++basis)parts[basis]=coordinate(basis);
            return P(algebra::Context(source.gamma),parts);
        }
        std::vector<double> cells(count*width);
        if(output==Type::Tensor){
            const auto strides=mlColumnStrides(source.shape);
            for(std::size_t n=0;n<count;++n){
                tick(span);
                const auto destination=mlColumnIndex(n,source.shape,strides)*width;
                for(std::size_t k=0;k<width;++k)cells[destination+k]=coordinate(n*width+k);
            }
            return tensorValue(source.type().entry,source.type().algebra,source.gamma,source.shape,std::move(cells),span);
        }
        for(std::size_t n=0;n<cells.size();++n){tick(span);cells[n]=coordinate(n);}
        if(output==Type::Element)return UniversalElement(source.type().algebra,std::move(cells));
        if(output==Type::ElementMatrix){
            auto result=std::make_shared<UniversalMatrixData>();
            result->rows=source.shape[0];result->columns=source.shape[1];
            result->algebra=source.type().algebra;result->values=std::move(cells);
            return UniversalMatrix(result);
        }
        if(matrix){
            auto result=newMatrix(source.shape[0],source.shape[1],output==Type::PentarnionMatrix,span);
            result->logical=output==Type::LogicalMatrix;
            const algebra::Context context(source.gamma);
            for(std::size_t n=0;n<count;++n){
                algebra::Coefficients parts{};
                std::copy_n(cells.begin()+n*width,width,parts.begin());
                result->values.emplace_back(context,parts);
            }
            return MatrixValue(result);
        }
        fail("R2782","This ML tensor has no checked Studio host representation.",span);
    }
