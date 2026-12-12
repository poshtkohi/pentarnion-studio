std::vector<Expr> ScalarContext::precisionTensorCovariance(const std::vector<Expr>& input,
    std::size_t observations,std::size_t variables,unsigned digits,std::string_view roundingName,bool sample) {
    if(!observations||!variables||variables>32||observations>4096/variables||
       input.size()!=observations*variables)
        throw Error(1,"Precision covariance needs a nonempty matrix of at most 4096 entries and 32 variables.");
    if(sample&&observations<2)throw Error(1,"Sample covariance requires at least two observations.");
    if(observations*variables*(variables+1)/2>65536)
        throw Error(7,"Precision covariance exceeds its 65536 dot-product term limit.");
    if(!conditions().empty())
        throw Error(1,"Precision covariance expects closed scalar cells without unresolved guards.");
    const auto divisor=observations-static_cast<std::size_t>(sample);
    std::vector<Expr> output(variables*variables);
    if(!digits&&complex()) {
        auto values=readGaussianTensor(*this,input);
        for(std::size_t j=0;j<variables;++j)
            centerGaussianGroup(*this,values,j*observations,1,observations);
        for(std::size_t j=0;j<variables;++j)for(std::size_t i=0;i<=j;++i) {
            GaussianRational sum;
            for(std::size_t k=0;k<observations;++k) {
                tick();
                sum=gaussianAdd(sum,gaussianMultiply(gaussianConjugate(values[i*observations+k]),
                                                     values[j*observations+k]));
            }
            const auto value=gaussianScale(sum,Rational(divisor));
            output[i+variables*j]=storeGaussianRational(*this,value);
            output[j+variables*i]=storeGaussianRational(*this,gaussianConjugate(value));
        }
        return output;
    }
    if(!digits) {
        if(approximate()||!std::all_of(input.begin(),input.end(),
                                                  [](const auto& entry){return entry->kind==Kind::rational;}))
            throw Error(1,"Exact covariance expects rational entries.");
        std::vector<Rational> centered;
        centered.reserve(input.size());
        for(std::size_t j=0;j<variables;++j) {
            const auto offset=j*observations;
            const auto& origin=input[offset]->value;
            Rational mean=0;
            for(std::size_t k=0;k<observations;++k) {
                tick();
                centered.push_back(input[offset+k]->value-origin);
                mean+=centered.back();
                bound(mean);
            }
            mean/=observations;
            bound(mean);
            for(std::size_t k=0;k<observations;++k) {
                tick();
                centered[offset+k]-=mean;
                bound(centered[offset+k]);
            }
        }
        for(std::size_t j=0;j<variables;++j)for(std::size_t i=0;i<=j;++i) {
            Rational sum=0;
            for(std::size_t k=0;k<observations;++k) {
                tick();
                const Rational product=centered[i*observations+k]*centered[j*observations+k];
                bound(product);
                sum+=product;
                bound(sum);
            }
            sum/=divisor;
            bound(sum);
            output[i+variables*j]=output[j+variables*i]=state_->number(sum);
        }
        return output;
    }
#ifdef PENTA_HAVE_MPFR
    const auto bits=workingBits(digits);
    const auto mode=pointRounding(roundingName);
    std::vector<MpFloat> real,imaginary;
    real.reserve(input.size());
    if(complex()) {
#ifdef PENTA_HAVE_MPC
        std::vector<std::pair<Expr,Expr>> components;
        evaluateComplexPoint(*this,input,bits,{},mode,&components);
        imaginary.reserve(input.size());
        for(const auto& [re,im]:components) {
            tick(2);
            real.push_back(readPoint(*re,bits,mode));
            imaginary.push_back(readPoint(*im,bits,mode));
        }
#else
        throw Error(4,"Complex precision covariance requires the optional MPC backend.");
#endif
    } else {
        const auto points=evaluatePoint(input,digits,{},roundingName);
        for(const auto& entry:points) {
            tick();
            real.push_back(readPoint(*entry,bits,mode));
        }
    }
    MpFloat origin(bits),mean(bits),reSum(bits),imSum(bits),term(bits);
    const auto center=[&](std::vector<MpFloat>& values) {
        for(std::size_t j=0;j<variables;++j) {
            const auto offset=j*observations;
            mpfr_set(origin.value,values[offset].value,mode);
            mpfr_set_zero(mean.value,1);
            for(std::size_t k=0;k<observations;++k) {
                tick(2+bits/64);
                auto entry=values[offset+k].value;
                mpfr_sub(entry,entry,origin.value,mode);
                validatePoint(entry);
                mpfr_add(mean.value,mean.value,entry,mode);
                validatePoint(mean.value);
            }
            mpfr_div_ui(mean.value,mean.value,static_cast<unsigned long>(observations),mode);
            for(std::size_t k=0;k<observations;++k) {
                tick(1+bits/64);
                auto entry=values[offset+k].value;
                mpfr_sub(entry,entry,mean.value,mode);
                validatePoint(entry);
            }
        }
    };
    center(real);
    const bool complexInput=!imaginary.empty();
#ifdef PENTA_HAVE_MPC
    const auto unit=complexInput?parse("I"):Expr{};
#endif
    if(complexInput)center(imaginary);
    const auto accumulate=[&](mpfr_ptr sum,mpfr_srcptr a,mpfr_srcptr b,bool negative=false) {
        tick(2+bits/64);
        mpfr_mul(term.value,a,b,mode);
        validatePoint(term.value);
        if(negative)mpfr_sub(sum,sum,term.value,mode);
        else mpfr_add(sum,sum,term.value,mode);
        validatePoint(sum);
    };
    for(std::size_t j=0;j<variables;++j)for(std::size_t i=0;i<=j;++i) {
        mpfr_set_zero(reSum.value,1);
        mpfr_set_zero(imSum.value,1);
        for(std::size_t k=0;k<observations;++k) {
            const auto a=i*observations+k,b=j*observations+k;
            accumulate(reSum.value,real[a].value,real[b].value);
            if(!complexInput)continue;
            accumulate(reSum.value,imaginary[a].value,imaginary[b].value);
            if(i!=j) {
                accumulate(imSum.value,real[a].value,imaginary[b].value);
                accumulate(imSum.value,imaginary[a].value,real[b].value,true);
            }
        }
        mpfr_div_ui(reSum.value,reSum.value,static_cast<unsigned long>(divisor),mode);
        validatePoint(reSum.value);
        const auto realResult=storePoint(*this,reSum.value);
        output[i+variables*j]=output[j+variables*i]=realResult;
#ifdef PENTA_HAVE_MPC
        if(complexInput&&i!=j) {
            mpfr_div_ui(imSum.value,imSum.value,static_cast<unsigned long>(divisor),mode);
            validatePoint(imSum.value);
            output[i+variables*j]=combineComplexPoint(*this,realResult,storePoint(*this,imSum.value),unit);
            mpfr_neg(imSum.value,imSum.value,mode);
            output[j+variables*i]=combineComplexPoint(*this,realResult,storePoint(*this,imSum.value),unit);
        }
#endif
    }
    return output;
#else
    (void)roundingName;
    throw Error(4,"Point precision covariance requires the optional MPFR backend.");
#endif
}