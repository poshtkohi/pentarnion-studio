    using SignalSamples = InterpolationSamples;

    bool signalAlgebraData(const Value& value) const {
        return std::holds_alternative<P>(value) || std::holds_alternative<PentSeries>(value) ||
               std::holds_alternative<UniversalElement>(value) || std::holds_alternative<UniversalMatrix>(value) ||
               std::holds_alternative<UniversalSeries>(value) || std::holds_alternative<std::complex<double>>(value) ||
               std::holds_alternative<TensorValue>(value) ||
               (std::holds_alternative<MatrixValue>(value) && std::get<MatrixValue>(value)->pentarnion);
    }

    signal::filters::Budget signalFilterBudget(SourceSpan span) {
        signal::filters::Budget budget;
        budget.maxWork = std::min<std::size_t>(budget.maxWork, options_.maxNativeOperations);
        budget.charge = [this,span](std::size_t work) { chargeNumericWork(work,span); };
        return budget;
    }

    signal::TransformOptions signalTransformBudget(SourceSpan span) {
        signal::TransformOptions budget;
        budget.maxWork = std::min<std::size_t>(budget.maxWork, options_.maxNativeOperations);
        budget.charge = [this,span](std::size_t work) { chargeNumericWork(work,span); };
        return budget;
    }

    const Value* signalOption(const std::map<std::string,Value>* options, const char* key) const {
        if (!options) return nullptr;
        const auto it=options->find(key);
        return it==options->end()?nullptr:&it->second;
    }

    void checkSignalOptions(const std::map<std::string,Value>* options,
                            std::initializer_list<std::string_view> allowed, SourceSpan span) {
        if (!options) return;
        for (const auto& [key, value] : *options) {
            if (std::find(allowed.begin(),allowed.end(),key)==allowed.end())
                fail("R2021","Unknown Signal Processing option: "+key,span);
            if (key=="threads") {
                const auto threads=integer(value,span);
                if (threads<0 || threads>64) fail("R2021","Signal threads must be in 0..64.",span);
            }
        }
    }

    double signalNumber(const std::map<std::string,Value>* options,const char* key,double fallback,SourceSpan span) {
        return signalOption(options,key)?finite(real(*signalOption(options,key),span),span):fallback;
    }
    std::string signalString(const std::map<std::string,Value>* options,const char* key,std::string fallback,SourceSpan span) {
        const auto* field=signalOption(options,key);
        if (!field) return fallback;
        if (const auto* string=std::get_if<std::string>(field)) return *string;
        fail("R2021",std::string(key)+" requires a string.",span);
    }
    std::size_t signalCount(const Value& value,std::size_t minimum,std::size_t maximum,SourceSpan span) {
        const auto n=integer(value,span);
        if (n<0 || static_cast<std::uint64_t>(n)<minimum || static_cast<std::uint64_t>(n)>maximum)
            fail("R2021","Signal count or dimension exceeds its allowed range.",span);
        return static_cast<std::size_t>(n);
    }

    SignalSamples signalVector(const Value& value,SourceSpan span) {
        if (std::holds_alternative<TensorValue>(value))
            fail("R2021","Use a row or column vector for this signal command.",span);
        auto result=interpolationSamples(value,span);
        if (result.data.rows>1 && result.data.columns>1)
            fail("R2021","Signal filtering, resampling and wavelets require a vector.",span);
        return result;
    }

    bool sameSignalType(const SignalSamples& first,const SignalSamples& second,bool splitFourier=true) const {
        return first.data.components==second.data.components &&
            (!splitFourier || first.legacyComplex==second.legacyComplex) &&
            ((!first.definition && !second.definition) ||
             (first.definition && second.definition && first.definition->hash()==second.definition->hash())) &&
            (first.data.components!=5 || first.gamma==second.gamma);
    }

    bool signalRow(const SignalSamples& source) const {
        return !source.data.scalar && source.data.rows==1;
    }

    Value signalVectorResult(std::vector<double> data,const SignalSamples& source,bool row,bool scalar,SourceSpan span) {
        const auto width=source.data.components;
        if (!width || data.size()%width) fail("R2021","Invalid signal coefficient packing.",span);
        const auto count=data.size()/width;
        return interpolationResult(std::move(data),source,row?1:count,row?count:1,scalar,span);
    }

    Value signalRealVector(std::vector<double> data,bool row,SourceSpan span) {
        const auto count=data.size();
        return numericResult(data,row?1:count,row?count:1,1,span,false);
    }

    Value signalDesign(const Expr& expression,const std::vector<Value>& arguments) {
        const auto& name=expression.text;
        const auto span=expression.span;
        const bool pole=name=="iirnotch"||name=="iirpeak";
        const bool cheby=name=="cheby1"||name=="cheby2",elliptic=name=="ellip";
        const std::size_t base=elliptic?4:cheby?3:2;
        if (arguments.size()!=base && arguments.size()!=base+1)
            fail("R2021","Incorrect filter design argument count.",span);
        const auto* settings=arguments.size()>base?recordFields(arguments[base]):nullptr;
        if (pole) checkSignalOptions(settings,{"fs"},span);
        else if (name=="fir1") checkSignalOptions(settings,{"fs","type","window"},span);
        else checkSignalOptions(settings,{"fs","type"},span);
        signal::filters::DesignOptions design;
        design.fs=signalNumber(settings,"fs",2,span);
        const auto type=signalString(settings,"type","low",span);
        const auto window=signalString(settings,"window","hamming",span);
        design.type=type;
        design.window=window;
        if (name=="cheby1"||elliptic) design.ripple=real(arguments[1],span);
        if (name=="cheby2"||elliptic) design.attenuation=real(arguments[elliptic?2:1],span);
        std::vector<double> cutoff;
        std::size_t order=2;
        signal::filters::Coefficients result;
        std::string resolvedType=type;
        if (pole) {
            const auto frequency=finite(real(arguments[0],span),span);
            const auto quality=finite(real(arguments[1],span),span);
            cutoff={frequency};
            resolvedType=name=="iirnotch"?"notch":"peak";
            result=name=="iirnotch"?signal::filters::notch(frequency,quality,design.fs)
                                  :signal::filters::peak(frequency,quality,design.fs);
        } else {
            order=signalCount(arguments[0],1,name=="fir1"?1024:12,span);
            cutoff=numericVector(arguments[base-1],span,false);
            if (name=="fir1") result=signal::filters::fir(order,cutoff,design,signalFilterBudget(span));
            else result=signal::filters::iir(name,order,cutoff,design,signalFilterBudget(span));
        }
        return makeRecord({
            {"b",signalRealVector(std::move(result.b),true,span)},
            {"a",signalRealVector(std::move(result.a),true,span)},
            {"order",I(order)},{"fs",design.fs},{"cutoff",signalRealVector(std::move(cutoff),true,span)},
            {"type",resolvedType},{"family",name}},span);
    }

    Value signalResponse(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        const auto b=numericVector(arguments[0],span,false),a=numericVector(arguments[1],span,false);
        if (expression.text=="impz") {
            const auto count=arguments.size()>2?signalCount(arguments[2],1,1000000,span):64;
            return signalRealVector(signal::filters::impulseResponse(b,a,count,signalFilterBudget(span)),false,span);
        }
        const bool optionsOnly=arguments.size()==3 && recordFields(arguments[2]);
        const auto* settings=arguments.size()==4?recordFields(arguments[3]):optionsOnly?recordFields(arguments[2]):nullptr;
        checkSignalOptions(settings,{"fs"},span);
        const double fs=signalNumber(settings,"fs",2,span);
        if (!(fs>0)) fail("R2021","Sampling frequency must be positive.",span);
        std::vector<double> frequencies;
        if (arguments.size()<3 || optionsOnly || std::holds_alternative<I>(arguments[2])) {
            const auto count=arguments.size()>=3&&!optionsOnly?signalCount(arguments[2],1,1000000,span):512;
            frequencies.resize(count);
            for (std::size_t k=0;k<count;++k) frequencies[k]=(fs/2)*(static_cast<double>(k)/count);
        } else frequencies=numericVector(arguments[2],span,false);
        auto response=signal::filters::frequencyResponse(b,a,frequencies,fs,signalFilterBudget(span));
        std::vector<double> re,im,magnitude,phase;
        for (const auto& h : response) {
            re.push_back(h.real()); im.push_back(h.imag());
            magnitude.push_back(finite(std::abs(h),span)); phase.push_back(std::arg(h));
        }
        return makeRecord({{"frequency",signalRealVector(std::move(frequencies),false,span)},
            {"real",signalRealVector(std::move(re),false,span)},{"imag",signalRealVector(std::move(im),false,span)},
            {"magnitude",signalRealVector(std::move(magnitude),false,span)},{"phase",signalRealVector(std::move(phase),false,span)}},span);
    }

    Value signalFiltering(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        const auto b=numericVector(arguments[0],span,false),a=numericVector(arguments[1],span,false);
        const auto sample=signalVector(arguments[2],span);
        const auto width=sample.data.components;
        const auto* settings=arguments.size()==4?recordFields(arguments[3]):nullptr;
        if (expression.text=="filtfilt") {
            checkSignalOptions(settings,{"padding","threads"},span);
            std::optional<std::size_t> padding;
            if (const auto* value=signalOption(settings,"padding")) padding=signalCount(*value,0,1000000,span);
            auto result=signal::filters::filtfilt(b,a,sample.data.values,width,padding,signalFilterBudget(span));
            return signalVectorResult(std::move(result),sample,signalRow(sample),sample.data.scalar,span);
        }
        checkSignalOptions(settings,{"initial_state","threads"},span);
        std::vector<double> state;
        if (const auto* initial=signalOption(settings,"initial_state")) {
            auto stored=signalVector(*initial,span);
            if (!stored.data.values.empty() && !sameSignalType(sample,stored,false))
                fail("R2021","Filter initial state must use the signal's algebra and coefficient layout.",span);
            state=std::move(stored.data.values);
        }
        auto filtered=signal::filters::filter(b,a,sample.data.values,width,state,signalFilterBudget(span));
        if (expression.text=="filter")
            return signalVectorResult(std::move(filtered.values),sample,signalRow(sample),sample.data.scalar,span);
        return makeRecord({
            {"values",signalVectorResult(std::move(filtered.values),sample,signalRow(sample),false,span)},
            {"final_state",signalVectorResult(std::move(filtered.state),sample,false,false,span)},
            {"method",std::string("direct_form_II_transposed")}},span);
    }

    Value signalRateConversion(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        const bool decimate=expression.text=="decimate";
        const std::size_t base=decimate?2:3;
        const auto* settings=arguments.size()>base?recordFields(arguments[base]):nullptr;
        checkSignalOptions(settings,{"half_width"},span);
        const auto up=decimate?std::size_t{1}:signalCount(arguments[1],1,4096,span);
        const auto down=signalCount(arguments[decimate?1:2],1,4096,span);
        const auto halfWidth=signalOption(settings,"half_width")?
            signalCount(*signalOption(settings,"half_width"),2,64,span):12;
        const auto sample=signalVector(arguments[0],span);
        auto result=signal::filters::resample(sample.data.values,sample.data.components,up,down,halfWidth,signalFilterBudget(span));
        return signalVectorResult(std::move(result),sample,signalRow(sample),false,span);
    }

    struct FourierData {
        SignalSamples sample;
        bool tensor=false;
        bool conventional=true;
        std::vector<std::size_t> shape;
        std::vector<double> real,imag;
    };

    FourierData signalFourierData(const Value& argument,SourceSpan span) {
        FourierData input;
        const auto* split=recordFields(argument);
        const Value& primary=split && split->contains("real")?split->at("real"):argument;
        if (split && (!split->contains("real") || !split->contains("imag")))
            fail("R2021","Fourier records require real and imaginary arrays.",span);
        input.tensor=std::holds_alternative<TensorValue>(primary);
        input.sample=interpolationSamples(primary,span);
        input.shape=input.tensor?input.sample.tensorShape:
            std::vector<std::size_t>{input.sample.data.columns,input.sample.data.rows};
        if (std::any_of(input.shape.begin(),input.shape.end(),[](auto n){return n==0;}))
            fail("R2021","Fourier arrays cannot have an empty dimension.",span);
        input.conventional=input.sample.legacyComplex ||
            (!input.sample.definition && input.sample.data.components==1);
        if (split) {
            auto imaginary=interpolationSamples(split->at("imag"),span);
            const bool tensorImag=std::holds_alternative<TensorValue>(split->at("imag"));
            if (input.sample.legacyComplex || !sameSignalType(input.sample,imaginary) ||
                tensorImag!=input.tensor || input.sample.data.rows!=imaginary.data.rows ||
                input.sample.data.columns!=imaginary.data.columns || input.sample.tensorShape!=imaginary.tensorShape)
                fail("R2021","Fourier real/imaginary arrays must have identical shapes and algebra definitions.",span);
            input.real=std::move(input.sample.data.values);
            input.imag=std::move(imaginary.data.values);
        } else if (input.sample.legacyComplex) {
            for (std::size_t i=0;i<input.sample.data.values.size();i+=2) {
                input.real.push_back(input.sample.data.values[i]);
                input.imag.push_back(input.sample.data.values[i+1]);
            }
            input.sample.data.values.clear();
        } else {
            input.real=std::move(input.sample.data.values);
        }
        return input;
    }

    std::size_t signalFourierWidth(const FourierData& input) const {
        return input.conventional?1:input.sample.data.components;
    }

    std::size_t signalFourierSize(const std::vector<std::size_t>& shape,std::size_t width,SourceSpan span) {
        std::size_t count=1;
        const auto limit=std::min<std::size_t>(1000000,options_.maxMatrixElements);
        const auto coordinateLimit=std::min<std::size_t>(8000000,options_.maxMatrixCoordinates);
        for (auto dim:shape) {
            if (!dim || dim>262144 || count>limit/dim) fail("R2021","Fourier shape exceeds its bounded array allowance.",span);
            count*=dim;
        }
        if (!width || count>coordinateLimit/width/2)
            fail("R2021","Split Fourier coefficients exceed the configured coordinate allowance.",span);
        return count;
    }

    std::vector<double> resizeSignalFourier(const std::vector<double>& input,
        const std::vector<std::size_t>& oldShape,const std::vector<std::size_t>& newShape,
        std::size_t width,SourceSpan span) {
        if (input.empty() || oldShape==newShape) return input;
        const auto count=signalFourierSize(newShape,width,span);
        std::vector<double> output(count*width);
        std::vector<std::size_t> oldStride(oldShape.size(),1);
        for (std::size_t d=1;d<oldShape.size();++d) oldStride[d]=oldStride[d-1]*oldShape[d-1];
        chargeNumericWork(count,span);
        for (std::size_t i=0;i<count;++i) {
            std::size_t index=i,original=0;
            bool inside=true;
            for (std::size_t d=0;d<newShape.size();++d) {
                const auto coordinate=index%newShape[d];
                index/=newShape[d];
                if (coordinate>=oldShape[d]) {inside=false;break;}
                original+=coordinate*oldStride[d];
            }
            if (inside) std::copy_n(input.begin()+original*width,width,output.begin()+i*width);
        }
        return output;
    }

    signal::Spectrum signalFourierAxis(const FourierData& input,std::size_t axis,bool inverse,SourceSpan span) {
        const auto width=signalFourierWidth(input);
        const auto length=input.shape[axis];
        std::size_t stride=1;
        for (std::size_t d=0;d<axis;++d) stride*=input.shape[d];
        const auto count=input.real.size()/width;
        signal::Spectrum output;
        output.real.resize(input.real.size());
        output.imag.resize(input.real.size());
        std::vector<double> re(length*width),im(input.imag.empty()?0:length*width);
        const std::vector<std::size_t> shape{length};
        auto budget=signalTransformBudget(span);
        const auto charge=budget.charge;
        auto remaining=budget.maxWork;
        budget.charge=[&](std::size_t work) {
            if (work>remaining) throw std::length_error("FFT work exceeds its per-transform allowance.");
            remaining-=work;
            charge(work);
        };
        for (std::size_t base=0;base<count;base+=stride*length) {
            for (std::size_t offset=0;offset<stride;++offset) {
                budget.charge(length*width);
                for (std::size_t k=0;k<length;++k) {
                    const auto at=(base+offset+k*stride)*width;
                    std::copy_n(input.real.begin()+at,width,re.begin()+k*width);
                    if (!im.empty()) std::copy_n(input.imag.begin()+at,width,im.begin()+k*width);
                }
                auto line=signal::fft(re,im,width,shape,inverse,budget);
                for (std::size_t k=0;k<length;++k) {
                    const auto at=(base+offset+k*stride)*width;
                    std::copy_n(line.real.begin()+k*width,width,output.real.begin()+at);
                    std::copy_n(line.imag.begin()+k*width,width,output.imag.begin()+at);
                }
            }
        }
        return output;
    }

    Value signalFourierOutput(std::vector<double> coefficients,const FourierData& input,SourceSpan span) {
        if (input.tensor) {
            const auto type=input.conventional?Type::Real:input.sample.definition?Type::Element:Type::Pentarnion;
            return tensorValue(type,input.conventional?UniversalDefinition{}:input.sample.definition,
                input.sample.gamma,input.shape,std::move(coefficients),span);
        }
        const auto rows=input.shape[1],columns=input.shape[0];
        if (input.conventional) return numericResult(coefficients,rows,columns,1,span,false);
        return interpolationResult(std::move(coefficients),input.sample,rows,columns,false,span);
    }

    Value signalFourier(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        const auto& name=expression.text;
        const bool inverse=name=="ifft"||name=="ifft2"||name=="ifftn";
        const bool one=name=="fft"||name=="ifft";
        const bool two=name=="fft2"||name=="ifft2";
        auto input=signalFourierData(arguments[0],span);
        if (two && input.shape.size()!=2) fail("R2021","fft2/ifft2 require a two-dimensional array.",span);
        auto shape=input.shape;
        std::size_t axis=0;
        if (one) {
            if (input.tensor) {
                while (axis+1<shape.size() && shape[axis]==1) ++axis;
            } else axis=shape[1]>1?1:0;
            if (arguments.size()>=2) {
                std::optional<std::size_t> length;
                std::optional<std::size_t> selected;
                if (const auto* options=recordFields(arguments[1])) {
                    checkSignalOptions(options,{"nfft","axis","threads"},span);
                    if (const auto* n=signalOption(options,"nfft")) length=signalCount(*n,1,262144,span);
                    if (const auto* n=signalOption(options,"axis")) selected=signalCount(*n,1,shape.size(),span);
                } else length=signalCount(arguments[1],1,262144,span);
                if (arguments.size()==3) selected=signalCount(arguments[2],1,shape.size(),span);
                if (selected) axis=input.tensor?*selected-1:2-*selected;
                if (length) shape[axis]=*length;
            }
        } else if (two && arguments.size()>=2) {
            const auto first=signalCount(arguments[1],1,262144,span);
            shape[input.tensor?0:1]=first;
            if (arguments.size()==3) shape[input.tensor?1:0]=signalCount(arguments[2],1,262144,span);
        } else if (!two && arguments.size()==2) {
            shape=tensorShape(arguments[1],span);
            if (!input.tensor) std::reverse(shape.begin(),shape.end());
            if (shape.size()!=input.shape.size()) fail("R2021","FFT size vector must match the input rank.",span);
        }
        const auto width=signalFourierWidth(input);
        const auto count=signalFourierSize(shape,width,span);
        input.real=resizeSignalFourier(input.real,input.shape,shape,width,span);
        input.imag=resizeSignalFourier(input.imag,input.shape,shape,width,span);
        input.shape=std::move(shape);
        auto transformed=one?signalFourierAxis(input,axis,inverse,span):
            signal::fft(input.real,input.imag,width,input.shape,inverse,signalTransformBudget(span));
        std::map<std::string,Value> fields;
        if (input.conventional) {
            std::vector<double> magnitude(count),phase(count);
            for (std::size_t k=0;k<count;++k) {
                magnitude[k]=finite(std::hypot(transformed.real[k],transformed.imag[k]),span);
                phase[k]=std::atan2(transformed.imag[k],transformed.real[k]);
            }
            fields.emplace("magnitude",signalFourierOutput(std::move(magnitude),input,span));
            fields.emplace("phase",signalFourierOutput(std::move(phase),input,span));
        }
        fields.emplace("real",signalFourierOutput(std::move(transformed.real),input,span));
        fields.emplace("imag",signalFourierOutput(std::move(transformed.imag),input,span));
        fields.emplace("samples",I(one?input.shape[axis]:count));
        fields.emplace("normalization",std::string(inverse?"inverse_divided_by_n":"unscaled_forward"));
        return makeRecord(std::move(fields),span);
    }

    Value signalWaveletDecomposition(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        const auto sample=signalVector(arguments[0],span);
        const std::size_t base=expression.text=="dwt"?1:2;
        const auto levels=base==1?std::size_t{1}:signalCount(arguments[1],1,32,span);
        const bool optionsOnly=arguments.size()==base+1 && recordFields(arguments[base]);
        const auto* settings=arguments.size()==base+2?recordFields(arguments[base+1]):
            optionsOnly?recordFields(arguments[base]):nullptr;
        checkSignalOptions(settings,{"boundary"},span);
        const auto wavelet=arguments.size()>base&&!optionsOnly?std::get<std::string>(arguments[base]):std::string("haar");
        const auto boundary=signalString(settings,"boundary","periodic",span);
        auto result=signal::waveletDecompose(sample.data.values,sample.data.components,levels,wavelet,boundary,signalTransformBudget(span));
        std::vector<double> lengths(result.lengths.begin(),result.lengths.end());
        return makeRecord({
            {"coefficients",signalVectorResult(std::move(result.coefficients),sample,signalRow(sample),false,span)},
            {"lengths",signalRealVector(std::move(lengths),true,span)},
            {"wavelet",wavelet},{"boundary",boundary},{"levels",I(levels)},
            {"original_count",I(sample.data.values.size()/sample.data.components)},{"row_vector",I(signalRow(sample)?1:0)}},span);
    }

    Value signalWaveletReconstruction(const Expr& expression,const std::vector<Value>& arguments) {
        const auto span=expression.span;
        const auto* record=recordFields(arguments[0]);
        if (!record) fail("R2021","Inverse wavelet transform requires a decomposition record.",span);
        for (const auto* key:{"coefficients","lengths","wavelet","boundary","levels","original_count","row_vector"})
            if (!record->contains(key)) fail("R2021",std::string("Wavelet record lacks ")+key+".",span);
        const auto levels=signalCount(record->at("levels"),1,32,span);
        const auto original=signalCount(record->at("original_count"),1,1000000,span);
        const bool row=signalCount(record->at("row_vector"),0,1,span)!=0;
        if (expression.text=="idwt" && levels!=1)
            fail("R2021","idwt requires a single-level wavelet record.",span);
        const auto stored=numericVector(record->at("lengths"),span,false);
        std::vector<std::size_t> lengths;
        for (auto count:stored) {
            if (!std::isfinite(count) || count<1 || count>1000000 || count!=std::floor(count))
                fail("R2021","Invalid wavelet coefficient length metadata.",span);
            lengths.push_back(static_cast<std::size_t>(count));
        }
        if (lengths.size()!=levels+2 || lengths.back()!=original)
            fail("R2021","Wavelet level/count metadata is inconsistent.",span);
        const auto sample=signalVector(record->at("coefficients"),span);
        auto reconstructed=signal::waveletReconstruct(sample.data.values,sample.data.components,lengths,
            std::get<std::string>(record->at("wavelet")),std::get<std::string>(record->at("boundary")),signalTransformBudget(span));
        return signalVectorResult(std::move(reconstructed),sample,row,false,span);
    }

    std::optional<Value> signalProcessingCall(const Expr& expression,const std::vector<Value>& arguments) {
        const auto& name=expression.text;
        const auto span=expression.span;
        try {
            if (name=="fir1"||name=="cheby1"||name=="cheby2"||name=="ellip"||name=="iirnotch"||name=="iirpeak"||
                (name=="butter" && arguments.size()>=2 && !std::holds_alternative<double>(arguments[1]) &&
                 !std::holds_alternative<I>(arguments[1]))) return signalDesign(expression,arguments);
            if (name=="freqz"||name=="impz") return signalResponse(expression,arguments);
            if (name=="filter"||name=="filterstate"||name=="filtfilt") {
                if (arguments.size()<3) return {};
                if (!signalAlgebraData(arguments[2]) &&
                    numericVector(arguments[0],span,false).size()<=129 &&
                    numericVector(arguments[1],span,false).size()<=129) return {};
                return signalFiltering(expression,arguments);
            }
            if (name=="resample"||name=="decimate") return signalRateConversion(expression,arguments);
            if (name=="fft2"||name=="ifft2"||name=="fftn"||name=="ifftn") return signalFourier(expression,arguments);
            if ((name=="fft"||name=="ifft") && !arguments.empty()) {
                if (signalAlgebraData(arguments[0])) return signalFourier(expression,arguments);
                if (const auto* split=recordFields(arguments[0]))
                    if (split->contains("real") && signalAlgebraData(split->at("real")))
                        return signalFourier(expression,arguments);
            }
            if (name=="dwt"||name=="wavedec") return signalWaveletDecomposition(expression,arguments);
            if (name=="idwt"||name=="waverec") return signalWaveletReconstruction(expression,arguments);
            return {};
        } catch (const Failure&) {
            throw;
        } catch (const algebra::universal::Error& error) {
            fail(error.code,error.what(),span);
        } catch (const std::exception& error) {
            fail("R2021",error.what(),span);
        }
    }
