std::vector<Expr> ScalarContext::precisionTensorSymmetry(const std::vector<Expr>& input,
    const std::vector<std::size_t>& shape,std::size_t a,std::size_t b,bool alternating,
    unsigned digits,std::string_view roundingName) {
    if(shape.size()<2||shape.size()>8||a>=shape.size()||b>=shape.size()||a==b||shape[a]!=shape[b])
        throw Error(1,"Select two distinct equal-extent axes of a rank-two through rank-eight precision tensor.");
    std::vector<std::size_t> stride;
    stride.reserve(shape.size());
    std::size_t count=1;
    for(const auto extent:shape) {
        if(!extent||extent>4096/count)throw Error(1,"Precision tensor symmetry requires 1 to 4096 cells.");
        stride.push_back(count);
        count*=extent;
    }
    if(input.size()!=count||!conditions().empty())
        throw Error(1,"Precision tensor symmetry requires every cell and no unresolved scalar guards.");
    const auto partner=[&](std::size_t index){
        const auto i=index/stride[a]%shape[a],j=index/stride[b]%shape[b];
        const auto fixed=index-i*stride[a]-j*stride[b];
        return fixed+j*stride[a]+i*stride[b];
    };
    std::vector<Expr> output(count);
    if(!digits&&complex()) {
        const auto values=readGaussianTensor(*this,input);
        for(std::size_t i=0;i<count;++i) {
            tick();
            const auto j=partner(i);
            if(j<i)continue;
            const auto value=j==i?(alternating?GaussianRational{}:values[i]):
                gaussianScale(alternating?gaussianSubtract(values[i],values[j]):gaussianAdd(values[i],values[j]),2);
            output[i]=storeGaussianRational(*this,value);
            if(j!=i)output[j]=alternating?storeGaussianRational(*this,{-value.re,-value.im}):output[i];
        }
        return output;
    }
    if(!digits) {
        if(approximate()||!std::all_of(input.begin(),input.end(),
                                                 [](const auto& cell){return cell->kind==Kind::rational;}))
            throw Error(1,"Exact tensor symmetry requires closed real rational cells.");
        for(std::size_t i=0;i<count;++i) {
            tick();
            const auto j=partner(i);
            if(j<i)continue;
            Rational value=input[i]->value;
            if(j==i) {
                if(alternating)value=0;
            } else {
                if(alternating)value-=input[j]->value;
                else value+=input[j]->value;
                bound(value);
                value/=2;
            }
            bound(value);
            output[i]=state_->number(value);
            if(j!=i)output[j]=alternating?state_->number(-value):output[i];
        }
        return output;
    }
#ifdef PENTA_HAVE_MPFR
    const auto bits=workingBits(digits);
    const auto mode=pointRounding(roundingName);
    std::vector<MpFloat> real,imaginary;
    real.reserve(count);
    if(complex()) {
#ifdef PENTA_HAVE_MPC
        std::vector<std::pair<Expr,Expr>> components;
        evaluateComplexPoint(*this,input,bits,{},mode,&components);
        imaginary.reserve(count);
        for(const auto& [re,im]:components) {
            tick(2);
            real.push_back(readPoint(*re,bits,mode));
            imaginary.push_back(readPoint(*im,bits,mode));
        }
#else
        throw Error(4,"Complex precision tensor symmetry requires the optional MPC backend.");
#endif
    } else {
        for(const auto& cell:evaluatePoint(input,digits,{},roundingName)) {
            tick();
            real.push_back(readPoint(*cell,bits,mode));
        }
    }
    MpFloat projectedReal(bits),projectedImaginary(bits);
    const auto project=[&](mpfr_ptr result,const std::vector<MpFloat>& cells,std::size_t i,std::size_t j) {
        tick(2+bits/64);
        if(i==j) {
            if(alternating)mpfr_set_zero(result,1);
            else mpfr_set(result,cells[i].value,mode);
        } else {
            if(alternating)mpfr_sub(result,cells[i].value,cells[j].value,mode);
            else mpfr_add(result,cells[i].value,cells[j].value,mode);
            mpfr_div_2ui(result,result,1,mode);
        }
        validatePoint(result);
    };
#ifdef PENTA_HAVE_MPC
    const auto unit=imaginary.empty()?Expr{}:parse("I");
#endif
    const auto store=[&]{
        const auto realPart=storePoint(*this,projectedReal.value);
#ifdef PENTA_HAVE_MPC
        if(!imaginary.empty())
            return combineComplexPoint(*this,realPart,storePoint(*this,projectedImaginary.value),unit);
#endif
        return realPart;
    };
    for(std::size_t i=0;i<count;++i) {
        tick();
        const auto j=partner(i);
        if(j<i)continue;
        project(projectedReal.value,real,i,j);
        if(!imaginary.empty())project(projectedImaginary.value,imaginary,i,j);
        output[i]=store();
        if(j==i)continue;
        if(alternating) {
            mpfr_neg(projectedReal.value,projectedReal.value,mode);
            if(!imaginary.empty())mpfr_neg(projectedImaginary.value,projectedImaginary.value,mode);
            output[j]=store();
        } else output[j]=output[i];
    }
    return output;
#else
    (void)roundingName;
    throw Error(4,"Point precision tensor symmetry requires the optional MPFR backend.");
#endif
}
